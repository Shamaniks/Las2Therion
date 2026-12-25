#include "StepDownsamplingJob.h"
#include "PythonBridge.h"

#include <ccPointCloud.h>

#include <ReferenceCloud.h>

#include <QApplication>
#include <QEventLoop>
#include <QThread>

#include <memory>
#include <new>
#include <vector>

namespace
{
// While it lives, events are still processed (painting, timers, the worker's result),
// but nothing the user does reaches the application: it must not change or delete
// clouds, start Python (the GIL is released) or close the window. ExportJob gets the
// same from its modal dialog; here there is no dialog.
class InputBlocker : public QObject
{
public:
    InputBlocker()
    {
        qApp->installEventFilter(this); // removed by ~QObject
        QApplication::setOverrideCursor(Qt::WaitCursor);
    }
    ~InputBlocker() override { QApplication::restoreOverrideCursor(); }

    bool eventFilter(QObject *, QEvent *event) override
    {
        switch (event->type())
        {
        case QEvent::Close:
            if (!event->spontaneous()) // only the window manager's requests
                return false;
            [[fallthrough]];
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::Wheel:
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
        case QEvent::Shortcut:
        case QEvent::ContextMenu:
        case QEvent::DragEnter:
        case QEvent::Drop:
        case QEvent::TouchBegin:
        case QEvent::TabletPress:
            event->ignore();
            return true;
        default:
            return false;
        }
    }
};

// 'xyz' is the only input, so the worker never touches CloudCompare objects.
PythonBridge::StepResult runInWorker(const std::string &packageDir,
                                     const std::vector<double> &xyz,
                                     double step,
                                     bool cumulative)
{
    PythonBridge::StepResult result;
    std::unique_ptr<QThread> worker(QThread::create([&] {
        try
        {
            result = PythonBridge::runStepDownsampling(packageDir, xyz, step, cumulative);
        }
        catch (const std::bad_alloc &)
        {
            result.error = "Not enough memory.";
        }
    }));
    QEventLoop loop;
    QObject::connect(worker.get(), &QThread::finished, &loop, &QEventLoop::quit);

    InputBlocker blocker;
    // Runtime expects the GUI thread to hold the GIL: give it up only while input is blocked.
    PythonBridge::GilYield yield;
    worker->start();
    loop.exec();
    worker->wait(); // before the locals it uses, and the GilYield, go away
    return result;
}
} // namespace

ccPointCloud *createStepDownsampledCloud(ccPointCloud &source,
                                         double step,
                                         bool cumulative,
                                         const std::string &packageDir,
                                         QString &error,
                                         ccHObject *dbRoot)
{
    error.clear();
    if (source.size() == 0)
    {
        error = "The cloud has no points.";
        return nullptr;
    }

    std::string pythonError;
    if (!PythonBridge::interpreterReady(pythonError))
    {
        error = QString::fromStdString(pythonError);
        return nullptr;
    }
    if (!PythonBridge::callerHoldsGil())
    {
        error = "Python Runtime is busy (a script is running or plugins are still loading). Try again.";
        return nullptr;
    }

    try
    {
        const PythonBridge::Report environment = PythonBridge::checkEnvironment(packageDir);
        if (!environment.ok)
        {
            error = QString::fromStdString(environment.error);
            return nullptr;
        }

        // Stored coordinates, with the step converted to their unit: local = (global +
        // shift) * scale. Distances do not depend on the shift, and leaving coordinates
        // untouched adds no rounding.
        const unsigned count = source.size();
        const double scale = source.getGlobalScale();
        std::vector<double> xyz;
        xyz.reserve(3 * static_cast<size_t>(count));
        for (unsigned i = 0; i < count; ++i)
        {
            const CCVector3 *P = source.getPoint(i);
            xyz.push_back(P->x);
            xyz.push_back(P->y);
            xyz.push_back(P->z);
        }

        const unsigned sourceID = source.getUniqueID();
        const PythonBridge::StepResult result = runInWorker(packageDir, xyz, step * scale, cumulative);

        // Events ran meanwhile. Input was blocked, but other code could have acted.
        if (dbRoot && dbRoot->find(sourceID) != &source)
        {
            error = "The cloud was removed while it was being processed.";
            return nullptr;
        }
        if (source.size() != count)
        {
            error = "The cloud changed while it was being processed.";
            return nullptr;
        }
        if (!result.error.empty())
        {
            error = QString::fromStdString(result.error);
            return nullptr;
        }

        CCCoreLib::ReferenceCloud retained(&source);
        for (unsigned index : result.indices)
        {
            // ReferenceCloud does not check its indices.
            if (index >= count || !retained.addPointIndex(index))
            {
                error = index >= count ? "The backend returned an invalid point index." : "Not enough memory.";
                return nullptr;
            }
        }

        int warnings = 0;
        std::unique_ptr<ccPointCloud> output(source.partialClone(&retained, &warnings));

        // A scalar field that cannot be added is skipped without a warning, so count them.
        if (!output || warnings != 0 || output->size() != retained.size()
            || output->getNumberOfScalarFields() != source.getNumberOfScalarFields())
        {
            error = "Not enough memory to copy the points and all their attributes.";
            return nullptr;
        }

        // One arg() call, so that a '%2' inside the cloud's name is left alone.
        output->setName(QString("%1.step_%2m").arg(source.getName(), QString::number(step)));
        // partialClone copies these; a hidden or disabled input must not hide the result.
        output->setEnabled(true);
        output->setVisible(true);
        return output.release();
    }
    catch (const std::bad_alloc &)
    {
        error = "Not enough memory.";
        return nullptr;
    }
}

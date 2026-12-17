#include "ExportJob.h"
#include "PythonBridge.h"

#include <ReferenceCloud.h>

#include <ccMainAppInterface.h>
#include <ccPointCloud.h>
#include <ccProgressDialog.h>

#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QThread>
#include <QVBoxLayout>

#include <atomic>
#include <memory>
#include <new>

namespace
{
// Modal window shown while Python works. It cannot be closed, only asked to cancel.
class JobDialog : public QDialog
{
public:
    explicit JobDialog(QWidget *parent)
        : QDialog(parent)
        , m_label(new QLabel("Starting Python...", this))
        , m_bar(new QProgressBar(this))
        , m_cancel(new QPushButton("Cancel", this))
    {
        setWindowTitle("Las2Therion");
        setWindowModality(Qt::ApplicationModal);
        setMinimumWidth(360);
        m_bar->setRange(0, 0);
        auto *layout = new QVBoxLayout(this);
        layout->addWidget(m_label);
        layout->addWidget(m_bar);
        layout->addWidget(m_cancel, 0, Qt::AlignRight);
        connect(m_cancel, &QPushButton::clicked, this, [this] { reject(); });
    }

    void reject() override
    {
        cancelRequested = true;
        m_cancel->setEnabled(false);
        m_label->setText("Cancelling after the current step...");
    }

    void show(const QString &stage, int done, int total)
    {
        if (cancelRequested)
            return;
        m_label->setText(total > 0 ? QString("%1 (station %2 of %3)").arg(stage).arg(done + 1).arg(total)
                                   : stage);
        m_bar->setRange(0, total > 0 ? total : 0); // 0..0 is Qt's "busy" bar
        m_bar->setValue(done);
    }

    std::atomic<bool> cancelRequested{false};

private:
    QLabel *m_label;
    QProgressBar *m_bar;
    QPushButton *m_cancel;
};

void log(ccMainAppInterface &app, const QString &message)
{
    app.dispToConsole("[Las2Therion] " + message);
}

void warn(ccMainAppInterface &app, const QString &message)
{
    app.dispToConsole("[Las2Therion] " + message, ccMainAppInterface::WRN_CONSOLE_MESSAGE);
}

bool readCloud(ccMainAppInterface &app,
               const ccPointCloud &cloud,
               const CCCoreLib::ReferenceCloud *selection,
               CloudData::Arrays &out,
               QString &error)
{
    if (!CloudData::extract(cloud, selection, out, error))
        return false;
    // Resolution of CloudCompare's storage, reading GPS Time as nanoseconds.
    const double step = out.timeResolution / 1.0e9;
    log(app, QString("%1: %2 points extracted; GPS Time storage resolution %3 s")
                 .arg(cloud.getName())
                 .arg(out.time.size())
                 .arg(step, 0, 'g', 3));
    if (step > 0.1)
        warn(app, QString("%1: CloudCompare can only resolve GPS Time to %2 s here. Finer differences in the "
                          "file were rounded when it was loaded.").arg(cloud.getName()).arg(step, 0, 'g', 3));
    return true;
}

bool run(ccMainAppInterface &app,
         QWidget *parent,
         const ExportSettings &settings,
         QString &summary,
         QString &error)
{
    std::string pythonError;
    if (!PythonBridge::interpreterReady(pythonError))
    {
        error = QString::fromStdString(pythonError);
        return false;
    }
    if (!PythonBridge::callerHoldsGil())
    {
        error = "Python Runtime is busy (a script is running or plugins are still loading). Try again.";
        return false;
    }

    const std::string packageDir = pythonPackageDir().toStdString();
    const PythonBridge::Report environment = PythonBridge::checkEnvironment(packageDir);
    if (!environment.ok)
    {
        error = QString::fromStdString(environment.error);
        return false;
    }
    for (const std::string &line : environment.lines)
        log(app, QString::fromStdString(line));

    ccPointCloud &cloud = *settings.cloud;
    ccPointCloud &trajectory = *settings.trajectory;
    QElapsedTimer timer;
    timer.start();

    // Preprocessing (measurement cloud only; the trajectory is never subsampled here).
    std::unique_ptr<CCCoreLib::ReferenceCloud> selection;
    if (settings.sampling.mode != CloudData::Sampling::None)
    {
        ccProgressDialog progress(true, parent);
        selection = CloudData::subsample(cloud, settings.sampling, app, progress, error);
        if (!selection)
            return false;
        const QString how = settings.sampling.mode == CloudData::Sampling::Spatial
                                ? QString("spatial, min. distance %1 m").arg(settings.sampling.minDistance)
                                : QString("octree level %1").arg(settings.sampling.octreeLevel);
        log(app, QString("Subsampling (%1): %2 -> %3 points").arg(how).arg(cloud.size()).arg(selection->size()));
    }
    else
    {
        log(app, QString("No subsampling: %1 points").arg(cloud.size()));
    }

    CloudData::Arrays measurement, track;
    if (!readCloud(app, cloud, selection.get(), measurement, error)
        || !readCloud(app, trajectory, nullptr, track, error))
        return false;
    selection.reset();

    // Processing in a worker thread so the window stays responsive.
    JobDialog dialog(parent);
    PythonBridge::ExportRequest request;
    request.packageDir = packageDir;
    request.cloudXyz = &measurement.xyz;
    request.cloudTime = &measurement.time;
    request.trackXyz = &track.xyz;
    request.trackTime = &track.time;
    request.stepMeters = settings.stepMeters;
    request.surveyName = settings.surveyName.toStdString();
    request.outputPath = settings.outputPath.toStdString();
    request.progress = [&dialog](const std::string &stage, int done, int total) {
        const QString text = QString::fromStdString(stage);
        QMetaObject::invokeMethod(
            &dialog, [&dialog, text, done, total] { dialog.show(text, done, total); }, Qt::QueuedConnection);
        return !dialog.cancelRequested.load();
    };

    PythonBridge::ExportResult result;
    {
        std::unique_ptr<QThread> worker(QThread::create([&request, &result] {
            try
            {
                result = PythonBridge::runExport(request);
            }
            catch (const std::bad_alloc &)
            {
                result.error = "Not enough memory.";
            }
        }));
        QEventLoop loop;
        QObject::connect(worker.get(), &QThread::finished, &loop, &QEventLoop::quit);
        dialog.QDialog::show();

        // Runtime expects the GUI thread to hold the GIL. Give it up only while the
        // modal dialog blocks all other actions, and take it back right after.
        PythonBridge::GilYield yield;
        worker->start();
        loop.exec();
        worker->wait();
    }
    dialog.hide();

    if (result.cancelled)
    {
        log(app, "Cancelled; no file was written.");
        return false;
    }
    if (!result.ok)
    {
        error = QString::fromStdString(result.error);
        return false;
    }

    const QJsonObject stats = QJsonDocument::fromJson(QByteArray::fromStdString(result.statsJson)).object();
    const auto count = [&stats](const char *key) { return QString::number(static_cast<qint64>(stats[key].toDouble())); };
    summary = QString("Stations: %1\nCenterline legs: %2\nWall shots: %3\nStations without wall shots: %4\n"
                      "Cloud points used: %5\n\n%6")
                  .arg(count("stations"), count("legs"), count("wall_shots"), count("stations_without_wall_shots"),
                       count("cloud_points"), stats["output_path"].toString());
    log(app, "Statistics: " + QString::fromStdString(result.statsJson));
    for (const QJsonValue &warning : stats["warnings"].toArray())
    {
        warn(app, warning.toString());
        summary += "\n\nWarning: " + warning.toString();
    }
    log(app, QString("Finished in %1 s").arg(timer.elapsed() / 1000.0, 0, 'f', 1));
    return true;
}
} // namespace

QString pythonPackageDir()
{
    // 1. explicit override, 2. next to the plugin library (installed layout), 3. source tree
    const QString overridden = qEnvironmentVariable("LAS2THERION_PYTHON_DIR");
    if (!overridden.isEmpty())
        return overridden;

    const QString beside = QString::fromStdString(PythonBridge::pluginDirectory()) + "/Las2Therion_python";
    if (QFileInfo::exists(beside + "/las2therion/__init__.py"))
        return beside;
    return QString::fromUtf8(LAS2THERION_DEFAULT_PYTHON_DIR);
}

bool runExportJob(ccMainAppInterface &app,
                  QWidget *parent,
                  const ExportSettings &settings,
                  QString &summary,
                  QString &error)
{
    bool ok = false;
    try
    {
        ok = run(app, parent, settings, summary, error);
    }
    catch (const std::bad_alloc &)
    {
        error = "Not enough memory.";
    }
    if (!ok && !error.isEmpty())
        warn(app, error); // ERR level would open CloudCompare's own popup on top of ours
    return ok;
}

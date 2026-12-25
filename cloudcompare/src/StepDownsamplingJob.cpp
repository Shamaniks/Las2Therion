#include "StepDownsamplingJob.h"
#include "PythonBridge.h"

#include <ccPointCloud.h>
#include <ccProgressDialog.h>

#include <ReferenceCloud.h>

#include <memory>
#include <new>
#include <vector>

ccPointCloud *createStepDownsampledCloud(ccPointCloud &source,
                                         double step,
                                         const std::string &packageDir,
                                         QWidget *parent,
                                         QString &error)
{
    error.clear();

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

        PythonBridge::StepResult result;
        {
            ccProgressDialog progress(true, parent);
            progress.setMethodTitle(QString("Step Downsampling"));
            progress.setInfo(QString("Following the trajectory..."));
            progress.start();
            result = PythonBridge::runStepDownsampling(
                packageDir, xyz, step * scale, [&progress](const std::string &, int done, int total) {
                    progress.update(total > 0 ? 100.0f * done / total : 0.0f);
                    return !progress.isCancelRequested();
                });
        }
        if (result.cancelled)
            return nullptr;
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

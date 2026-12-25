#include "StepDownsampling.h"

#include <ccPointCloud.h>

#include <GenericProgressCallback.h>
#include <ReferenceCloud.h>

#include <cmath>
#include <memory>
#include <new>

namespace StepDownsampling
{
Result select(const ccPointCloud &cloud, double step, CCCoreLib::ReferenceCloud &retained,
              CCCoreLib::GenericProgressCallback *progress)
{
    if (!std::isfinite(step) || step <= 0.0)
        return {Status::InvalidStep};

    const unsigned count = cloud.size();
    if (count == 0)
        return {Status::EmptyCloud};

    // Coordinates are stored as local ones: global = local / scale - shift.
    const double scale = cloud.getGlobalScale();

    CCCoreLib::NormalizedProgress normalized(progress, count);
    if (progress)
    {
        if (progress->textCanBeEdited())
        {
            progress->setMethodTitle("Step Downsampling");
            progress->setInfo("Following the trajectory...");
        }
        progress->update(0);
        progress->start();
    }

    Result result;
    CCVector3d previous;
    double travelled = 0.0; // along the path, since the last retained point
    bool lastRetained = false;

    for (unsigned i = 0; i < count; ++i)
    {
        const CCVector3 *P = cloud.getPoint(i);
        if (!std::isfinite(P->x) || !std::isfinite(P->y) || !std::isfinite(P->z))
        {
            result = {Status::InvalidPoint, i};
            break;
        }

        const CCVector3d current(P->x, P->y, P->z);
        if (i != 0)
            travelled += (current - previous).normd() / scale;
        previous = current;

        lastRetained = (i == 0 || travelled >= step);
        if (lastRetained)
        {
            if (!retained.addPointIndex(i))
            {
                result = {Status::OutOfMemory};
                break;
            }
            travelled = 0.0; // the excess beyond 'step' is discarded
        }

        if (progress && !normalized.oneStep())
        {
            result = {Status::Cancelled};
            break;
        }
    }

    if (result.status == Status::Ok && !lastRetained && !retained.addPointIndex(count - 1))
        result = {Status::OutOfMemory};

    if (progress)
        progress->stop();
    return result;
}

ccPointCloud *createCloud(ccPointCloud &source, double step, QString &error,
                          CCCoreLib::GenericProgressCallback *progress)
{
    error.clear();
    try
    {
        CCCoreLib::ReferenceCloud retained(&source);
        const Result result = select(source, step, retained, progress);
        switch (result.status)
        {
        case Status::Ok:
            break;
        case Status::EmptyCloud:
            error = "The cloud has no points.";
            return nullptr;
        case Status::InvalidStep:
            error = "The step must be a positive number.";
            return nullptr;
        case Status::InvalidPoint:
            error = QString("Point #%1 (counting from 0) has a NaN or infinite coordinate.")
                        .arg(result.invalidIndex);
            return nullptr;
        case Status::OutOfMemory:
            error = "Not enough memory.";
            return nullptr;
        case Status::Cancelled:
            return nullptr;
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

        output->setName(QString("%1.step_%2m").arg(source.getName()).arg(step));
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
}

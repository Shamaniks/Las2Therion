#pragma once

#include <QString>

class ccPointCloud;

namespace CCCoreLib
{
class GenericProgressCallback;
class ReferenceCloud;
}

// Sequential distance stepping along the stored point order (docs/STEP_DOWNSAMPLING.md).
namespace StepDownsampling
{
enum class Status
{
    Ok,
    EmptyCloud,
    InvalidStep,
    InvalidPoint,
    OutOfMemory,
    Cancelled
};

struct Result
{
    Status status = Status::Ok;
    unsigned invalidIndex = 0; // set with InvalidPoint
};

// Appends the retained indices of 'cloud' to 'retained' (empty and associated with 'cloud').
// 'step' is in metres of the global coordinate system. 'retained' is unusable unless Ok.
Result select(const ccPointCloud &cloud, double step, CCCoreLib::ReferenceCloud &retained,
              CCCoreLib::GenericProgressCallback *progress = nullptr);

// Returns a new cloud that the caller owns, or nullptr with 'error' set ('error' stays
// empty when the user cancelled). 'source' is not modified.
ccPointCloud *createCloud(ccPointCloud &source, double step, QString &error,
                          CCCoreLib::GenericProgressCallback *progress = nullptr);
}

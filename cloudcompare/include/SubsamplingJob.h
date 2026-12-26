#pragma once

#include "PythonBridge.h"

#include <QString>

#include <string>

class ccHObject;
class ccPointCloud;

// CloudCompare side of Subsampling. The points to keep are chosen by the las2therion
// backend (voxel_subsampling.py, step_subsampling.py).
//
// Returns a new cloud that the caller owns, or nullptr with 'error' set. An empty
// cloud is refused. 'source' is not modified. 'size' is the voxel edge or the step,
// in global units (metres).
//
// Call on the GUI thread. The backend runs in a worker thread on a copy of the
// coordinates, while events are processed so that the window keeps repainting; user
// input and window closing are ignored until it returns. No progress or cancellation.
// With 'dbRoot', the result is refused if 'source' left that tree in the meantime.
ccPointCloud *createSubsampledCloud(ccPointCloud &source,
                                    PythonBridge::SubsamplingMethod method,
                                    double size,
                                    const std::string &packageDir,
                                    QString &error,
                                    ccHObject *dbRoot = nullptr);

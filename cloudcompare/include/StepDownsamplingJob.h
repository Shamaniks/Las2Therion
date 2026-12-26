#pragma once

#include <QString>

#include <string>

class ccHObject;
class ccPointCloud;

// CloudCompare side of Step Downsampling. The points to keep are chosen by
// las2therion.step_downsample (python/las2therion/step_downsampling.py).
//
// Returns a new cloud that the caller owns, or nullptr with 'error' set. An empty
// cloud is refused. 'source' is not modified. 'cumulative' selects the distance mode.
//
// Call on the GUI thread. The backend runs in a worker thread on a copy of the
// coordinates, while events are processed so that the window keeps repainting; user
// input and window closing are ignored until it returns. No progress or cancellation.
// With 'dbRoot', the result is refused if 'source' left that tree in the meantime.
ccPointCloud *createStepDownsampledCloud(ccPointCloud &source,
                                         double step,
                                         bool cumulative,
                                         const std::string &packageDir,
                                         QString &error,
                                         ccHObject *dbRoot = nullptr);

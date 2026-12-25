#pragma once

#include <QString>

#include <string>

class ccPointCloud;
class QWidget;

// CloudCompare side of Step Downsampling. The points to keep are chosen by
// las2therion.step_downsample (python/las2therion/step_downsampling.py).
//
// Returns a new cloud that the caller owns, or nullptr with 'error' set ('error' stays
// empty when the user cancelled). 'source' is not modified. Call on the GUI thread.
ccPointCloud *createStepDownsampledCloud(ccPointCloud &source,
                                         double step,
                                         const std::string &packageDir,
                                         QWidget *parent,
                                         QString &error);

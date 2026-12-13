#pragma once

#include <QString>

#include <memory>
#include <vector>

class ccMainAppInterface;
class ccPointCloud;
class ccProgressDialog;

namespace CCCoreLib
{
class ReferenceCloud;
}

// Everything that touches CloudCompare point data: GPS Time lookup,
// preprocessing (with the cloud's octree) and extraction to plain arrays.
namespace CloudData
{
enum class Sampling
{
    Spatial, // minimum distance between points
    Octree,  // one point per octree cell
    None
};

struct SamplingSettings
{
    Sampling mode = Sampling::Spatial;
    double minDistance = 0.41; // metres
    int octreeLevel = 7;
};

struct Arrays
{
    std::vector<double> xyz;  // metres, global coordinates
    std::vector<double> time; // GPS Time as CloudCompare returns it
    double timeResolution = 0; // coarsest step of the field's float32 storage
};

// Index of the GPS Time scalar field, or -1.
int gpsTimeField(const ccPointCloud &cloud);

// Returns the points to keep, or nullptr with a message. Uses the cloud's octree,
// computing and attaching one if it has none. Not for Sampling::None.
std::unique_ptr<CCCoreLib::ReferenceCloud> subsample(ccPointCloud &cloud,
                                                     const SamplingSettings &settings,
                                                     ccMainAppInterface &app,
                                                     ccProgressDialog &progress,
                                                     QString &error);

// selection == nullptr extracts every point.
bool extract(const ccPointCloud &cloud,
             const CCCoreLib::ReferenceCloud *selection,
             Arrays &out,
             QString &error);
} // namespace CloudData

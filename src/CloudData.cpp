#include "CloudData.h"

#include <CloudSamplingTools.h>
#include <ReferenceCloud.h>
#include <ScalarField.h>

#include <ccMainAppInterface.h>
#include <ccOctree.h>
#include <ccOctreeProxy.h>
#include <ccPointCloud.h>
#include <ccProgressDialog.h>

#include <algorithm>
#include <cmath>
#include <limits>

int CloudData::gpsTimeField(const ccPointCloud &cloud)
{
    for (unsigned i = 0; i < cloud.getNumberOfScalarFields(); ++i)
    {
        QString name = QString::fromStdString(cloud.getScalarFieldName(static_cast<int>(i))).toLower();
        name.remove(' ').remove('_');
        if (name == "gpstime") // the LAS reader calls it "Gps Time"
            return static_cast<int>(i);
    }
    return -1;
}

std::unique_ptr<CCCoreLib::ReferenceCloud> CloudData::subsample(ccPointCloud &cloud,
                                                                const SamplingSettings &settings,
                                                                ccMainAppInterface &app,
                                                                ccProgressDialog &progress,
                                                                QString &error)
{
    ccOctree::Shared octree = cloud.getOctree();
    if (octree && octree->getNumberOfProjectedPoints() != cloud.size())
        octree.clear(); // stale: computeOctree replaces it

    if (octree)
    {
        app.dispToConsole("[Las2Therion] Reusing the existing octree of " + cloud.getName());
    }
    else
    {
        octree = cloud.computeOctree(&progress);
        if (!octree)
        {
            error = "Could not compute the octree (cancelled or not enough memory).";
            return nullptr;
        }
        if (cloud.getOctreeProxy())
            app.addToDB(cloud.getOctreeProxy());
        app.dispToConsole("[Las2Therion] Computed an octree for " + cloud.getName());
    }

    CCCoreLib::ReferenceCloud *result = nullptr;
    if (settings.mode == Sampling::Spatial)
    {
        // The octree works in local coordinates, which may carry a global scale.
        const auto distance = static_cast<PointCoordinateType>(settings.minDistance * cloud.getGlobalScale());
        result = CCCoreLib::CloudSamplingTools::resampleCloudSpatially(
            &cloud, distance, CCCoreLib::CloudSamplingTools::SFModulationParams(false),
            octree.data(), &progress);
    }
    else
    {
        result = CCCoreLib::CloudSamplingTools::subsampleCloudWithOctreeAtLevel(
            &cloud, static_cast<unsigned char>(settings.octreeLevel),
            CCCoreLib::CloudSamplingTools::NEAREST_POINT_TO_CELL_CENTER, &progress, octree.data());
    }

    if (!result)
        error = "Subsampling failed (cancelled or not enough memory).";
    return std::unique_ptr<CCCoreLib::ReferenceCloud>(result);
}

bool CloudData::extract(const ccPointCloud &cloud,
                        const CCCoreLib::ReferenceCloud *selection,
                        Arrays &out,
                        QString &error)
{
    const int field = gpsTimeField(cloud);
    if (field < 0)
    {
        error = QString("'%1' has no GPS Time scalar field. Load the LAS file again with "
                        "'Gps Time' enabled.").arg(cloud.getName());
        return false;
    }
    const auto sf = cloud.getScalarField(field);

    const unsigned count = selection ? selection->size() : cloud.size();
    out.xyz.resize(3 * static_cast<size_t>(count));
    out.time.resize(count);

    float largestLocal = 0;
    bool anyFinite = false;
    for (unsigned i = 0; i < count; ++i)
    {
        const unsigned index = selection ? selection->getPointGlobalIndex(i) : i;
        const CCVector3d global = cloud.toGlobal3d(*cloud.getPoint(index));
        out.xyz[3 * static_cast<size_t>(i)] = global.x;
        out.xyz[3 * static_cast<size_t>(i) + 1] = global.y;
        out.xyz[3 * static_cast<size_t>(i) + 2] = global.z;

        const double time = sf->getValue(index);
        out.time[i] = time;
        if (std::isfinite(time))
        {
            anyFinite = true;
            largestLocal = std::max(largestLocal, std::abs(sf->getLocalValue(index)));
        }
    }
    if (!anyFinite)
    {
        error = QString("'%1': GPS Time contains no valid values.").arg(cloud.getName());
        return false;
    }
    out.timeResolution = std::nextafter(largestLocal, std::numeric_limits<float>::max()) - largestLocal;
    return true;
}

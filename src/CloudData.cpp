#include "CloudData.h"

#include <ScalarField.h>

#include <ccPointCloud.h>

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

bool CloudData::extract(const ccPointCloud &cloud, Arrays &out, QString &error)
{
    const int field = gpsTimeField(cloud);
    if (field < 0)
    {
        error = QString("'%1' has no GPS Time scalar field. Load the LAS file again with "
                        "'Gps Time' enabled.").arg(cloud.getName());
        return false;
    }
    const auto sf = cloud.getScalarField(field);

    const unsigned count = cloud.size();
    out.xyz.resize(3 * static_cast<size_t>(count));
    out.time.resize(count);

    float largestLocal = 0;
    bool anyFinite = false;
    for (unsigned i = 0; i < count; ++i)
    {
        const CCVector3d global = cloud.toGlobal3d(*cloud.getPoint(i));
        out.xyz[3 * static_cast<size_t>(i)] = global.x;
        out.xyz[3 * static_cast<size_t>(i) + 1] = global.y;
        out.xyz[3 * static_cast<size_t>(i) + 2] = global.z;

        const double time = sf->getValue(i);
        out.time[i] = time;
        if (std::isfinite(time))
        {
            anyFinite = true;
            largestLocal = std::max(largestLocal, std::abs(sf->getLocalValue(i)));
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

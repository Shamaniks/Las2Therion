#pragma once

#include <QString>

#include <vector>

class ccPointCloud;

// Reads a point cloud as CloudCompare holds it: global coordinates and GPS Time.
namespace CloudData
{
struct Arrays
{
    std::vector<double> xyz;  // metres, global coordinates
    std::vector<double> time; // GPS Time as CloudCompare returns it
    double timeResolution = 0; // coarsest step of the field's float32 storage
};

// Index of the GPS Time scalar field, or -1.
int gpsTimeField(const ccPointCloud &cloud);

bool extract(const ccPointCloud &cloud, Arrays &out, QString &error);
} // namespace CloudData

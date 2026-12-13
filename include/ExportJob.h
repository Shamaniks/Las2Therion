#pragma once

#include "CloudData.h"

#include <QString>

class QWidget;

struct ExportSettings
{
    ccPointCloud *cloud = nullptr;
    ccPointCloud *trajectory = nullptr;
    CloudData::SamplingSettings sampling;
    double stepMeters = 5.0;
    QString surveyName;
    QString outputPath;
};

// Folder containing the las2therion Python package.
QString pythonPackageDir();

// Runs the whole export. Call on the GUI thread. Returns true when the file was
// written; otherwise error is empty if the user cancelled.
bool runExportJob(ccMainAppInterface &app,
                  QWidget *parent,
                  const ExportSettings &settings,
                  QString &summary,
                  QString &error);

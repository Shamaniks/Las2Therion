#include "ExportDialog.h"
#include "ExportJob.h"

#include <ccHObject.h>
#include <ccMainAppInterface.h>
#include <ccPointCloud.h>

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace
{
constexpr const char *SettingsGroup = "Las2Therion";

// Distance between the two bounding boxes in global coordinates (0 if they touch).
double boundingBoxGap(ccPointCloud &a, ccPointCloud &b)
{
    const ccBBox boxA = a.getOwnBB(), boxB = b.getOwnBB();
    const CCVector3d minA = a.toGlobal3d(boxA.minCorner()), maxA = a.toGlobal3d(boxA.maxCorner());
    const CCVector3d minB = b.toGlobal3d(boxB.minCorner()), maxB = b.toGlobal3d(boxB.maxCorner());
    double sum = 0;
    for (unsigned d = 0; d < 3; ++d)
    {
        const double gap = std::max({0.0, minA.u[d] - maxB.u[d], minB.u[d] - maxA.u[d]});
        sum += gap * gap;
    }
    return std::sqrt(sum);
}
} // namespace

ExportDialog::ExportDialog(ccMainAppInterface &app, QWidget *parent)
    : QDialog(parent)
    , m_app(app)
{
    setWindowTitle("Las2Therion: export survey");
    setMinimumWidth(520);

    m_cloud = new QComboBox(this);
    m_trajectory = new QComboBox(this);

    m_sampling = new QComboBox(this);
    m_sampling->addItem("Spatial (minimum distance)", static_cast<int>(CloudData::Sampling::Spatial));
    m_sampling->addItem("Octree level", static_cast<int>(CloudData::Sampling::Octree));
    m_sampling->addItem("None", static_cast<int>(CloudData::Sampling::None));

    m_minDistance = new QDoubleSpinBox(this);
    m_minDistance->setDecimals(3);
    m_minDistance->setRange(0.001, 1000.0);
    m_minDistance->setSuffix(" m");

    m_level = new QSpinBox(this);
    m_level->setRange(1, 21);
    m_levelSize = new QLabel(this);
    auto *levelRow = new QHBoxLayout;
    levelRow->addWidget(m_level);
    levelRow->addWidget(m_levelSize, 1);

    m_step = new QDoubleSpinBox(this);
    m_step->setDecimals(2);
    m_step->setRange(0.01, 10000.0);
    m_step->setSuffix(" m");

    m_name = new QLineEdit(this);
    m_path = new QLineEdit(this);
    auto *browse = new QPushButton("Browse...", this);
    auto *pathRow = new QHBoxLayout;
    pathRow->addWidget(m_path, 1);
    pathRow->addWidget(browse);

    auto *form = new QFormLayout;
    form->addRow("Measurement cloud", m_cloud);
    form->addRow("Trajectory", m_trajectory);
    form->addRow("Subsampling", m_sampling);
    form->addRow("Minimum distance", m_minDistance);
    form->addRow("Octree level", levelRow);
    form->addRow("Station step", m_step);
    form->addRow("Survey name", m_name);
    form->addRow("Output file", pathRow);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_execute = buttons->addButton("Execute", QDialogButtonBox::AcceptRole);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_status);
    layout->addWidget(buttons);

    QSettings settings;
    settings.beginGroup(SettingsGroup);
    m_sampling->setCurrentIndex(settings.value("sampling", 0).toInt());
    m_minDistance->setValue(settings.value("minDistance", 0.41).toDouble());
    m_level->setValue(settings.value("octreeLevel", 7).toInt());
    m_step->setValue(settings.value("step", 5.0).toDouble());
    m_name->setText(settings.value("surveyName", "survey").toString());
    m_path->setText(settings.value("outputPath").toString());

    collectClouds();

    connect(browse, &QPushButton::clicked, this, [this] {
        const QString start = m_path->text().isEmpty() ? QDir::home().filePath(m_name->text() + ".th")
                                                       : m_path->text();
        QString path = QFileDialog::getSaveFileName(this, "Therion survey", start, "Therion (*.th)",
                                                    nullptr, QFileDialog::DontConfirmOverwrite);
        if (path.isEmpty())
            return;
        if (!path.endsWith(".th", Qt::CaseInsensitive))
            path += ".th";
        m_path->setText(path);
    });
    for (QComboBox *combo : {m_cloud, m_trajectory, m_sampling})
        connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { validate(); });
    for (QLineEdit *edit : {m_name, m_path})
        connect(edit, &QLineEdit::textChanged, this, [this] { validate(); });
    connect(m_level, qOverload<int>(&QSpinBox::valueChanged), this, [this] { validate(); });
    connect(m_execute, &QPushButton::clicked, this, [this] { execute(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

void ExportDialog::collectClouds()
{
    ccHObject::Container found;
    if (ccHObject *root = m_app.dbRootObject())
        root->filterChildren(found, true, CC_TYPES::POINT_CLOUD);

    std::vector<ccPointCloud *> preferred;
    for (ccHObject *entity : found)
    {
        auto *cloud = dynamic_cast<ccPointCloud *>(entity);
        if (!cloud)
            continue;
        QString label = QString("%1 (%2 points)").arg(cloud->getName()).arg(cloud->size());
        if (CloudData::gpsTimeField(*cloud) < 0)
            label += " - no GPS Time";
        m_clouds.push_back(cloud);
        m_cloud->addItem(label);
        m_trajectory->addItem(label);
        if (cloud->isSelected())
            preferred.push_back(cloud);
    }

    // With two candidates, the larger is the measurement cloud.
    if (preferred.size() != 2)
        preferred = m_clouds;
    m_cloud->setCurrentIndex(-1);
    m_trajectory->setCurrentIndex(-1);
    if (preferred.size() == 2)
    {
        std::sort(preferred.begin(), preferred.end(),
                  [](const ccPointCloud *a, const ccPointCloud *b) { return a->size() > b->size(); });
        const auto indexOf = [this](ccPointCloud *c) {
            return static_cast<int>(std::find(m_clouds.begin(), m_clouds.end(), c) - m_clouds.begin());
        };
        m_cloud->setCurrentIndex(indexOf(preferred[0]));
        m_trajectory->setCurrentIndex(indexOf(preferred[1]));
    }
}

ccPointCloud *ExportDialog::selected(const QComboBox *combo) const
{
    const int index = combo->currentIndex();
    return index >= 0 && index < static_cast<int>(m_clouds.size()) ? m_clouds[static_cast<size_t>(index)]
                                                                   : nullptr;
}

void ExportDialog::validate()
{
    const auto mode = static_cast<CloudData::Sampling>(m_sampling->currentData().toInt());
    m_minDistance->setEnabled(mode == CloudData::Sampling::Spatial);
    m_level->setEnabled(mode == CloudData::Sampling::Octree);

    ccPointCloud *cloud = selected(m_cloud);
    ccPointCloud *track = selected(m_trajectory);

    m_levelSize->clear();
    if (cloud && mode == CloudData::Sampling::Octree)
    {
        const CCVector3 size = cloud->getOwnBB().getDiagVec();
        const double largest = std::max({size.x, size.y, size.z}) / cloud->getGlobalScale();
        m_levelSize->setText(QString("cells of about %1 m").arg(largest / (1 << m_level->value()), 0, 'g', 3));
    }

    static const QRegularExpression name("^[A-Za-z0-9_][A-Za-z0-9_.\\-]*$");
    QString problem;
    if (m_clouds.empty())
        problem = "Load the measurement cloud and the trajectory into CloudCompare first.";
    else if (!cloud)
        problem = "Select the measurement cloud.";
    else if (!track)
        problem = "Select the trajectory.";
    else if (cloud == track)
        problem = "The measurement cloud and the trajectory must be different entities.";
    else if (cloud->size() == 0)
        problem = "The measurement cloud is empty.";
    else if (track->size() < 2)
        problem = "The trajectory needs at least two points.";
    else if (CloudData::gpsTimeField(*cloud) < 0)
        problem = "The measurement cloud has no GPS Time field. Reload the LAS file with 'Gps Time' enabled.";
    else if (CloudData::gpsTimeField(*track) < 0)
        problem = "The trajectory has no GPS Time field. Reload the LAS file with 'Gps Time' enabled.";
    else if (!name.match(m_name->text()).hasMatch())
        problem = "Survey name: Latin letters, digits, '_', '-', '.'; it may not start with '-' or '.'.";
    else if (m_path->text().trimmed().isEmpty())
        problem = "Choose the output file.";
    else if (QFileInfo(m_path->text()).isRelative())
        problem = "Give the full path of the output file.";
    else if (QFileInfo(m_path->text()).isDir())
        problem = "The output path is a folder.";

    m_status->setText(problem.isEmpty() ? "Ready." : problem);
    m_execute->setEnabled(problem.isEmpty());
}

void ExportDialog::execute()
{
    ExportSettings request;
    request.cloud = selected(m_cloud);
    request.trajectory = selected(m_trajectory);
    request.sampling.mode = static_cast<CloudData::Sampling>(m_sampling->currentData().toInt());
    request.sampling.minDistance = m_minDistance->value();
    request.sampling.octreeLevel = m_level->value();
    request.stepMeters = m_step->value();
    request.surveyName = m_name->text();
    request.outputPath = m_path->text();

    const double gap = boundingBoxGap(*request.cloud, *request.trajectory);
    if (gap > 100.0
        && QMessageBox::question(this, "Las2Therion",
                                 QString("The two entities are at least %1 m apart. They may use different "
                                         "coordinate systems. Continue anyway?").arg(gap, 0, 'f', 0))
               != QMessageBox::Yes)
        return;
    if (QFileInfo::exists(request.outputPath)
        && QMessageBox::question(this, "Las2Therion",
                                 QFileInfo(request.outputPath).fileName() + " exists. Replace it?")
               != QMessageBox::Yes)
        return;

    QSettings settings;
    settings.beginGroup(SettingsGroup);
    settings.setValue("sampling", m_sampling->currentIndex());
    settings.setValue("minDistance", m_minDistance->value());
    settings.setValue("octreeLevel", m_level->value());
    settings.setValue("step", m_step->value());
    settings.setValue("surveyName", m_name->text());
    settings.setValue("outputPath", m_path->text());

    m_execute->setEnabled(false);
    m_status->setText("Working...");
    QString summary, error;
    const bool ok = runExportJob(m_app, this, request, summary, error);
    validate();

    if (ok)
    {
        m_status->setText("Saved " + request.outputPath);
        QMessageBox::information(this, "Las2Therion", summary);
    }
    else if (!error.isEmpty())
    {
        m_status->setText("Failed. See the message and the console.");
        QMessageBox box(QMessageBox::Critical, "Las2Therion",
                        error.trimmed().section('\n', -1), QMessageBox::Ok, this);
        if (error.contains('\n'))
            box.setDetailedText(error);
        box.exec();
    }
}

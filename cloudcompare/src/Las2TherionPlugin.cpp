#include "Las2TherionPlugin.h"
#include "ExportDialog.h"
#include "ExportJob.h"
#include "PythonBridge.h"
#include "SetupDialog.h"
#include "StepDownsamplingJob.h"

#include <ccPointCloud.h>

#include <QAction>
#include <QInputDialog>
#include <QMainWindow>
#include <QSettings>

namespace
{
constexpr const char *CumulativeSetting = "Las2Therion/stepDownsamplingCumulative";
}

Las2TherionPlugin::Las2TherionPlugin(QObject *parent)
    : QObject(parent)
    , ccStdPluginInterface(":/CC/plugin/Las2Therion/info.json")
{
}

QList<QAction *> Las2TherionPlugin::getActions()
{
    if (!m_export)
    {
        m_export = new QAction("Las2Therion: export survey...", this);
        m_export->setToolTip("Create a Therion survey from a point cloud and its trajectory");
        connect(m_export, &QAction::triggered, this, &Las2TherionPlugin::openExportDialog);
        m_selfTest = new QAction("Las2Therion: Python self-test", this);
        m_selfTest->setToolTip("Check the connection to Python Runtime");
        connect(m_selfTest, &QAction::triggered, this, &Las2TherionPlugin::runSelfTest);
        m_setup = new QAction("Las2Therion: Setup Python Environment...", this);
        m_setup->setToolTip("Install what Las2Therion needs to run, without using the command line");
        connect(m_setup, &QAction::triggered, this, &Las2TherionPlugin::openSetupDialog);
        m_stepDownsampling = new QAction("Step Downsampling", this);
        m_stepDownsampling->setToolTip("Thin a trajectory by distance travelled, keeping its point order");
        connect(m_stepDownsampling, &QAction::triggered, this, &Las2TherionPlugin::runStepDownsampling);
        m_cumulativeDistance = new QAction("Use cumulative path distance", this);
        m_cumulativeDistance->setToolTip("Step Downsampling: checked measures the distance along the path, "
                                         "unchecked the straight line from the last retained point");
        m_cumulativeDistance->setCheckable(true);
        m_cumulativeDistance->setChecked(QSettings().value(CumulativeSetting, true).toBool());
        connect(m_cumulativeDistance, &QAction::toggled, this, [](bool checked) {
            QSettings().setValue(CumulativeSetting, checked);
        });
    }
    return {m_export, m_stepDownsampling, m_cumulativeDistance, m_selfTest, m_setup};
}

void Las2TherionPlugin::openExportDialog()
{
    if (!m_app)
        return;
    ExportDialog dialog(*m_app, m_app->getMainWindow());
    if (dialog.exec() == ExportDialog::SetupRequested)
        openSetupDialog();
}

void Las2TherionPlugin::runStepDownsampling()
{
    if (!m_app)
        return;

    const auto fail = [this](const QString &message) {
        m_app->dispToConsole("[Step Downsampling] " + message, ccMainAppInterface::ERR_CONSOLE_MESSAGE);
    };

    const ccHObject::Container &selected = m_app->getSelectedEntities();
    if (selected.size() != 1 || !selected.front()->isA(CC_TYPES::POINT_CLOUD))
        return fail("Select exactly one point cloud.");
    ccPointCloud *source = static_cast<ccPointCloud *>(selected.front());
    if (source->size() == 0)
        return fail("The cloud has no points.");

    const bool cumulative = m_cumulativeDistance->isChecked();
    bool accepted = false;
    const double step = QInputDialog::getDouble(
        m_app->getMainWindow(), "Step Downsampling",
        cumulative ? "Step (metres):\n\nDistance travelled along the trajectory, in point order,\n"
                     "between one retained point and the next."
                   : "Step (metres):\n\nStraight-line distance from the last retained point\n"
                     "to the next, following the point order.",
        5.0, 0.001, 1.0e6, 3, &accepted);
    if (!accepted)
        return;

    QString error;
    ccPointCloud *output = createStepDownsampledCloud(
        *source, step, cumulative, pythonPackageDir().toStdString(), error, m_app->dbRootObject());
    if (!output)
        return fail(error);

    // Next to the input, as Edit > Subsample does; addToDB() inserts it under this parent,
    // or at the DB Tree root if it has none. From here on the DB Tree owns the cloud.
    if (ccHObject *parent = source->getParent())
        parent->addChild(output);
    // No dimension check: it could shift coordinates away from those of the input.
    m_app->addToDB(output, false, true, false);

    m_app->dispToConsole(QString("[Step Downsampling] '%1': kept %2 of %3 points (%4 distance).")
                             .arg(output->getName(),
                                  QString::number(output->size()),
                                  QString::number(source->size()),
                                  cumulative ? "path" : "straight-line"));
    m_app->refreshAll();
    m_app->updateUI();
}

// Not modal: CloudCompare stays usable while the setup runs.
void Las2TherionPlugin::openSetupDialog()
{
    if (!m_app)
        return;
    if (!m_setupDialog)
        m_setupDialog = new SetupDialog(pythonPackageDir(), m_app->getMainWindow());
    m_setupDialog->show();
    m_setupDialog->raise();
    m_setupDialog->activateWindow();
    m_setupDialog->refresh();
}

void Las2TherionPlugin::runSelfTest()
{
    if (!m_app)
        return;

    m_app->dispToConsole("[Las2Therion] Python package folder: " + pythonPackageDir());
    const PythonBridge::Report report = PythonBridge::runSelfTest(pythonPackageDir().toStdString());
    for (const std::string &line : report.lines)
        m_app->dispToConsole("[Las2Therion] " + QString::fromStdString(line));

    if (report.ok)
        m_app->dispToConsole("[Las2Therion] Self-test passed");
    else
        m_app->dispToConsole("[Las2Therion] Self-test failed: " + QString::fromStdString(report.error),
                             ccMainAppInterface::ERR_CONSOLE_MESSAGE);
}

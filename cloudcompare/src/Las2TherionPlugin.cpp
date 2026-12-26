#include "Las2TherionPlugin.h"
#include "ExportDialog.h"
#include "ExportJob.h"
#include "PythonBridge.h"
#include "SetupDialog.h"
#include "SubsamplingDialog.h"
#include "SubsamplingJob.h"

#include <ccPointCloud.h>

#include <QAction>
#include <QMainWindow>

Las2TherionPlugin::Las2TherionPlugin(QObject *parent)
    : QObject(parent)
    , ccStdPluginInterface(":/CC/plugin/Las2Therion/info.json")
{
}

QList<QAction *> Las2TherionPlugin::getActions()
{
    if (!m_export)
    {
        m_export = new QAction("Export to Therion survey", this);
        m_export->setToolTip("Create a Therion survey from a point cloud and its trajectory");
        connect(m_export, &QAction::triggered, this, &Las2TherionPlugin::openExportDialog);
        m_subsampling = new QAction("Subsampling", this);
        m_subsampling->setToolTip("Thin a point cloud by voxels, or a trajectory by distance");
        connect(m_subsampling, &QAction::triggered, this, &Las2TherionPlugin::runSubsampling);
        m_setup = new QAction("Setup Python Environment", this);
        m_setup->setToolTip("Install what Las2Therion needs to run, without using the command line");
        connect(m_setup, &QAction::triggered, this, &Las2TherionPlugin::openSetupDialog);
        m_selfTest = new QAction("Python self-test", this);
        m_selfTest->setToolTip("Check the connection to Python Runtime");
        connect(m_selfTest, &QAction::triggered, this, &Las2TherionPlugin::runSelfTest);
    }
    return {m_export, m_subsampling, m_selfTest, m_setup};
}

void Las2TherionPlugin::openExportDialog()
{
    if (!m_app)
        return;
    ExportDialog dialog(*m_app, m_app->getMainWindow());
    if (dialog.exec() == ExportDialog::SetupRequested)
        openSetupDialog();
}

void Las2TherionPlugin::runSubsampling()
{
    if (!m_app)
        return;

    const auto fail = [this](const QString &message) {
        m_app->dispToConsole("[Subsampling] " + message, ccMainAppInterface::ERR_CONSOLE_MESSAGE);
    };

    const ccHObject::Container &selected = m_app->getSelectedEntities();
    if (selected.size() != 1 || !selected.front()->isA(CC_TYPES::POINT_CLOUD))
        return fail("Select exactly one point cloud.");
    ccPointCloud *source = static_cast<ccPointCloud *>(selected.front());
    if (source->size() == 0)
        return fail("The cloud has no points.");

    SubsamplingDialog dialog(m_app->getMainWindow());
    if (dialog.exec() != QDialog::Accepted)
        return;

    QString error;
    ccPointCloud *output = createSubsampledCloud(*source, dialog.method(), dialog.parameter(),
                                                 pythonPackageDir().toStdString(), error,
                                                 m_app->dbRootObject());
    if (!output)
        return fail(error);

    // Next to the input, as Edit > Subsample does; addToDB() inserts it under this parent,
    // or at the DB Tree root if it has none. From here on the DB Tree owns the cloud.
    if (ccHObject *parent = source->getParent())
        parent->addChild(output);
    // Only now that there is a result: untick the input in the DB Tree, as Edit > Subsample does.
    source->setEnabled(false);
    // No dimension check: it could shift coordinates away from those of the input.
    m_app->addToDB(output, false, true, false);

    m_app->dispToConsole(QString("[Subsampling] '%1': kept %2 of %3 points (%4).")
                             .arg(output->getName(),
                                  QString::number(output->size()),
                                  QString::number(source->size()),
                                  dialog.methodName()));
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

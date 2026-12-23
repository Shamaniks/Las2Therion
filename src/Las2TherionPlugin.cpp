#include "Las2TherionPlugin.h"
#include "ExportDialog.h"
#include "ExportJob.h"
#include "PythonBridge.h"
#include "SetupDialog.h"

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
        m_export = new QAction("Las2Therion: export survey...", this);
        m_export->setToolTip("Create a Therion survey from a point cloud and its trajectory");
        connect(m_export, &QAction::triggered, this, &Las2TherionPlugin::openExportDialog);
        m_selfTest = new QAction("Las2Therion: Python self-test", this);
        m_selfTest->setToolTip("Check the connection to Python Runtime");
        connect(m_selfTest, &QAction::triggered, this, &Las2TherionPlugin::runSelfTest);
        m_setup = new QAction("Las2Therion: Setup Python Environment...", this);
        m_setup->setToolTip("Install what Las2Therion needs to run, without using the command line");
        connect(m_setup, &QAction::triggered, this, &Las2TherionPlugin::openSetupDialog);
    }
    return {m_export, m_selfTest, m_setup};
}

void Las2TherionPlugin::openExportDialog()
{
    if (!m_app)
        return;
    ExportDialog dialog(*m_app, m_app->getMainWindow());
    if (dialog.exec() == ExportDialog::SetupRequested)
        openSetupDialog();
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

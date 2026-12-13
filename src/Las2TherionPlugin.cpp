#include "Las2TherionPlugin.h"
#include "PythonBridge.h"

#include <QAction>

Las2TherionPlugin::Las2TherionPlugin(QObject *parent)
    : QObject(parent)
    , ccStdPluginInterface(":/CC/plugin/Las2Therion/info.json")
{
}

QList<QAction *> Las2TherionPlugin::getActions()
{
    if (!m_selfTest)
    {
        m_selfTest = new QAction("Las2Therion: Python self-test", this);
        m_selfTest->setToolTip("Check the connection to Python Runtime");
        connect(m_selfTest, &QAction::triggered, this, &Las2TherionPlugin::runSelfTest);
    }
    return {m_selfTest};
}

void Las2TherionPlugin::runSelfTest()
{
    if (!m_app)
        return;

    QString dir = qEnvironmentVariable("LAS2THERION_PYTHON_DIR");
    if (dir.isEmpty())
        dir = QString::fromUtf8(LAS2THERION_DEFAULT_PYTHON_DIR);

    const PythonBridge::Report report = PythonBridge::runSelfTest(dir.toStdString());

    for (const std::string &line : report.lines)
        m_app->dispToConsole("[Las2Therion] " + QString::fromStdString(line));

    if (report.ok)
        m_app->dispToConsole("[Las2Therion] Self-test passed");
    else
        m_app->dispToConsole("[Las2Therion] Self-test failed: " + QString::fromStdString(report.error),
                             ccMainAppInterface::ERR_CONSOLE_MESSAGE);
}

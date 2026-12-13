#pragma once

#include "ccStdPluginInterface.h"

class Las2TherionPlugin : public QObject, public ccStdPluginInterface
{
    Q_OBJECT
    Q_INTERFACES(ccPluginInterface ccStdPluginInterface)
    Q_PLUGIN_METADATA(IID "cccorp.cloudcompare.plugin.Las2Therion" FILE "../info.json")

public:
    explicit Las2TherionPlugin(QObject *parent = nullptr);

    QList<QAction *> getActions() override;

private:
    void openExportDialog();
    void runSelfTest();

    QAction *m_export = nullptr;
    QAction *m_selfTest = nullptr;
};

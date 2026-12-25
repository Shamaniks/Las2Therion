#pragma once

#include "ccStdPluginInterface.h"

#include <QPointer>

class SetupDialog;

class Las2TherionPlugin : public QObject, public ccStdPluginInterface
{
    Q_OBJECT
    Q_INTERFACES(ccPluginInterface ccStdPluginInterface)
    Q_PLUGIN_METADATA(IID "cccorp.cloudcompare.plugin.Las2Therion" FILE "../../info.json")

public:
    explicit Las2TherionPlugin(QObject *parent = nullptr);

    QList<QAction *> getActions() override;

private:
    void openExportDialog();
    void runSelfTest();
    void openSetupDialog();
    void runStepDownsampling();

    QAction *m_export = nullptr;
    QAction *m_selfTest = nullptr;
    QAction *m_setup = nullptr;
    QAction *m_stepDownsampling = nullptr;
    QAction *m_cumulativeDistance = nullptr; // checkable: Step Downsampling's distance mode
    QPointer<SetupDialog> m_setupDialog; // owned by the main window
};

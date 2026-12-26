#include "Las2TherionPlugin.h"
#include "ExportDialog.h"
#include "ExportJob.h"
#include "PythonBridge.h"
#include "SetupDialog.h"
#include "StepDownsamplingJob.h"

#include <ccPointCloud.h>

#include <QAction>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMainWindow>
#include <QSettings>
#include <QVBoxLayout>

namespace
{
constexpr const char *CumulativeSetting = "Las2Therion/stepDownsamplingCumulative";

// Asks for the step and the distance mode. The mode is remembered when the user accepts.
bool askStepSettings(QWidget *parent, double &step, bool &cumulative)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Step Downsampling");

    auto *label = new QLabel(&dialog);
    auto *stepBox = new QDoubleSpinBox(&dialog);
    stepBox->setDecimals(3);
    stepBox->setRange(0.001, 1.0e6);
    stepBox->setValue(5.0);
    auto *cumulativeBox = new QCheckBox("Use cumulative path distance", &dialog);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);

    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(label);
    layout->addWidget(stepBox);
    layout->addWidget(cumulativeBox);
    layout->addWidget(buttons);

    const auto describe = [label](bool path) {
        label->setText(path ? "Step (metres):\n\nDistance travelled along the trajectory, in point order,\n"
                              "between one retained point and the next."
                            : "Step (metres):\n\nStraight-line distance from the last retained point\n"
                              "to the next, following the point order.");
    };
    QObject::connect(cumulativeBox, &QCheckBox::toggled, &dialog, describe);
    cumulativeBox->setChecked(QSettings().value(CumulativeSetting, true).toBool());
    describe(cumulativeBox->isChecked()); // no signal if the value is the initial one
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    stepBox->setFocus();
    stepBox->selectAll();

    if (dialog.exec() != QDialog::Accepted)
        return false;
    step = stepBox->value();
    cumulative = cumulativeBox->isChecked();
    QSettings().setValue(CumulativeSetting, cumulative);
    return true;
}
} // namespace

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
    }
    return {m_export, m_stepDownsampling, m_selfTest, m_setup};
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

    double step = 0.0;
    bool cumulative = true;
    if (!askStepSettings(m_app->getMainWindow(), step, cumulative))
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

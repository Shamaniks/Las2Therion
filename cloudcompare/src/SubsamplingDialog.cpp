#include "SubsamplingDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QSettings>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace
{
constexpr const char *MethodSetting = "Las2Therion/subsamplingMethod";
}

SubsamplingDialog::SubsamplingDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Subsampling");

    m_methods = new QComboBox(this);
    m_methods->setObjectName("method");
    m_pages = new QStackedWidget(this);

    // In the order of PythonBridge::SubsamplingMethod.
    addMethod("Voxel", "Voxel size (metres):", 0.1,
              "Keep one randomly chosen point of the cloud in each occupied cubic voxel.");
    addMethod("Cumulative Step", "Step (metres):", 5.0,
              "Measure the step along the trajectory, following its point order, "
              "between retained points.");
    addMethod("Direct Step", "Step (metres):", 5.0,
              "Measure the straight-line distance from the last retained point to "
              "the next, following point order.");

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *form = new QFormLayout;
    form->addRow("Method:", m_methods);
    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_pages);
    layout->addWidget(buttons);

    connect(m_methods, qOverload<int>(&QComboBox::currentIndexChanged),
            m_pages, &QStackedWidget::setCurrentIndex);
    const int saved = QSettings().value(MethodSetting, 0).toInt();
    m_methods->setCurrentIndex(saved >= 0 && saved < m_methods->count() ? saved : 0);
}

void SubsamplingDialog::addMethod(const QString &name, const QString &label, double value,
                                  const QString &description)
{
    auto *page = new QWidget(m_pages);
    auto *box = new QDoubleSpinBox(page);
    box->setDecimals(3);
    box->setRange(0.001, 1.0e6);
    box->setValue(value);
    auto *text = new QLabel(description, page);
    text->setWordWrap(true);

    auto *form = new QFormLayout(page);
    form->setContentsMargins(0, 0, 0, 0);
    form->addRow(label, box);
    form->addRow(text);

    m_pages->addWidget(page);
    m_methods->addItem(name);
}

PythonBridge::SubsamplingMethod SubsamplingDialog::method() const
{
    return static_cast<PythonBridge::SubsamplingMethod>(m_methods->currentIndex());
}

QString SubsamplingDialog::methodName() const
{
    return m_methods->currentText();
}

double SubsamplingDialog::parameter() const
{
    return m_pages->currentWidget()->findChild<QDoubleSpinBox *>()->value();
}

void SubsamplingDialog::accept()
{
    QSettings().setValue(MethodSetting, m_methods->currentIndex());
    QDialog::accept();
}

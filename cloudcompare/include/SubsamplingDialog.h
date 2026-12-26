#pragma once

#include "PythonBridge.h"

#include <QDialog>

class QComboBox;
class QDoubleSpinBox;
class QStackedWidget;

// Asks for the subsampling method and its parameter. Each method has its own page,
// so switching between methods keeps what was entered for the others. The method is
// remembered between sessions when the user accepts.
class SubsamplingDialog : public QDialog
{
public:
    explicit SubsamplingDialog(QWidget *parent = nullptr);

    PythonBridge::SubsamplingMethod method() const;
    QString methodName() const;
    double parameter() const; // voxel edge or step of the selected method, metres

    void accept() override;

private:
    void addMethod(const QString &name, const QString &label, double value, const QString &description);

    QComboBox *m_methods = nullptr;
    QStackedWidget *m_pages = nullptr;
};

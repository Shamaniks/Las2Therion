#pragma once

#include <QDialog>

#include <vector>

class ccMainAppInterface;
class ccPointCloud;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

class ExportDialog : public QDialog
{
public:
    ExportDialog(ccMainAppInterface &app, QWidget *parent);

private:
    void collectClouds();
    void validate();
    void execute();
    ccPointCloud *selected(const QComboBox *combo) const;

    ccMainAppInterface &m_app;
    std::vector<ccPointCloud *> m_clouds; // valid while this modal dialog is open

    QComboBox *m_cloud = nullptr;
    QComboBox *m_trajectory = nullptr;
    QComboBox *m_sampling = nullptr;
    QDoubleSpinBox *m_minDistance = nullptr;
    QSpinBox *m_level = nullptr;
    QLabel *m_levelSize = nullptr;
    QDoubleSpinBox *m_step = nullptr;
    QLineEdit *m_name = nullptr;
    QLineEdit *m_path = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_execute = nullptr;
};

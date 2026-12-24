#pragma once

#include <QDialog>

#include <vector>

class ccMainAppInterface;
class ccPointCloud;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

class ExportDialog : public QDialog
{
public:
    // exec() result when the user asks for the environment setup window.
    static constexpr int SetupRequested = 2;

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
    QLineEdit *m_name = nullptr;
    QLineEdit *m_path = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_execute = nullptr;
};

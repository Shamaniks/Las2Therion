#pragma once

#include <QByteArray>
#include <QDialog>
#include <QElapsedTimer>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <memory>

class ProcessTree;
class QLabel;
class QMessageBox;
class QPlainTextEdit;
class QProcess;
class QProgressBar;
class QPushButton;
class QTimer;

// Shows the state of the Las2Therion Python environment and sets it up by running
// setup_env.ps1 in a separate process. The processes never outlive the dialog:
// closing it (or the host window) during a run cancels the run first. Uses Qt
// only; Python Runtime is not involved.
class SetupDialog : public QDialog
{
public:
    // scriptDir holds setup_env.ps1. powerShell and extraArguments exist for tests.
    SetupDialog(const QString &scriptDir,
                QWidget *parent,
                const QString &powerShell = defaultPowerShell(),
                const QStringList &extraArguments = {});
    ~SetupDialog() override;

    // Rereads the state unless a run is in progress.
    void refresh();
    // Close button, Escape and the window's close button all come here.
    void reject() override;
    bool isBusy() const { return m_state != State::Idle; }

    // Empty on everything but Windows: the dialog then only shows manual instructions.
    static QString defaultPowerShell();

    // For tests.
    void setProcessTree(std::unique_ptr<ProcessTree> tree);
    void setStopTimeout(int milliseconds) { m_stopTimeout = milliseconds; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    enum class Mode
    {
        Check,
        Setup
    };
    enum class State
    {
        Idle,
        Running,
        Stopping // until the whole process tree is confirmed gone
    };

    void start(Mode mode, bool installPython = false);
    void onStarted();
    void readOutput(bool atEnd = false);
    void handleLine(const QString &line);
    void askCancel(bool closeAfter);
    void cancel(bool closeAfter);
    void beginStop();
    void requestStop();
    void pollStop();
    void completeStop();
    void showResult();
    void askConsent();
    void dismiss(QPointer<QMessageBox> &box);
    void updateCancelText();
    void updateButtons();
    bool pythonMayBeInstalling() const;
    QWidget *manualInstructions(const QString &requirements);

    const QString m_script;
    const QString m_powerShell;
    const QStringList m_extraArguments;

    std::unique_ptr<ProcessTree> m_tree;
    QProcess *m_process = nullptr;
    QTimer *m_poll = nullptr;
    QElapsedTimer m_stopClock;
    int m_stopTimeout = 15000;
    QByteArray m_buffer; // output not yet ending in a newline

    // The current run
    State m_state = State::Idle;
    Mode m_mode = Mode::Check;
    QString m_stage;
    QString m_error;  // reported by the script
    QString m_notice; // reported by the script
    QString m_failure; // problem with the process itself
    QString m_stopProblem;
    int m_exitCode = -1;
    bool m_crashed = false;
    bool m_attached = false;       // the process tree is tracked
    bool m_mayInstall = false;     // started with consent to install Python
    bool m_installReached = false; // the installer may have been started
    bool m_cancelled = false;
    bool m_closeRequested = false;

    QPointer<QWidget> m_host; // main window
    bool m_closeHost = false;
    QPointer<QMessageBox> m_cancelBox;
    QPointer<QMessageBox> m_consentBox;
    bool m_cancelBoxCloses = false;

    QLabel *m_python = nullptr;
    QLabel *m_environment = nullptr;
    QLabel *m_dependencies = nullptr;
    QLabel *m_location = nullptr;
    QLabel *m_status = nullptr;
    QProgressBar *m_bar = nullptr;
    QPlainTextEdit *m_details = nullptr;
    QPushButton *m_setup = nullptr;
    QPushButton *m_cancel = nullptr;
};

#include "SetupDialog.h"
#include "ProcessTree.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#ifndef Q_OS_WIN
#include <unistd.h>
#endif

SetupDialog::SetupDialog(const QString &scriptDir,
                         QWidget *parent,
                         const QString &powerShell,
                         const QStringList &extraArguments)
    : QDialog(parent)
    , m_script(QDir(scriptDir).filePath("setup_env.ps1"))
    , m_powerShell(powerShell)
    , m_extraArguments(extraArguments)
    , m_tree(std::make_unique<ProcessTree>())
{
    setWindowTitle("Las2Therion: Python environment");
    setMinimumWidth(560);

    const auto value = [this] {
        auto *label = new QLabel("unknown", this);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        return label;
    };
    m_python = value();
    m_environment = value();
    m_dependencies = value();
    m_location = value();

    auto *form = new QFormLayout;
    form->addRow("Python 3.13:", m_python);
    form->addRow("Environment:", m_environment);
    form->addRow("Dependencies:", m_dependencies);
    form->addRow("Environment location:", m_location);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_bar = new QProgressBar(this);

    auto *note = new QLabel("This environment is not used by CloudCompare's Python plugin yet. "
                            "Export still runs with the environment selected in that plugin.",
                            this);
    note->setWordWrap(true);

    m_details = new QPlainTextEdit(this);
    m_details->setReadOnly(true);
    m_details->setMaximumBlockCount(2000);
    m_details->setMinimumHeight(180);
    m_details->hide();

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    m_setup = buttons->addButton("Setup Python Environment", QDialogButtonBox::ActionRole);
    m_cancel = buttons->addButton("Cancel setup", QDialogButtonBox::ActionRole);
    auto *details = buttons->addButton("Details", QDialogButtonBox::HelpRole);
    details->setCheckable(true);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_status);
    layout->addWidget(m_bar);
    layout->addWidget(note);
    layout->addWidget(m_details, 1);
    layout->addWidget(buttons);

    connect(m_setup, &QPushButton::clicked, this, [this] { start(Mode::Setup); });
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        if (m_state == State::Running)
            askCancel(false);
        else if (m_state == State::Stopping)
            requestStop(); // try again
    });
    connect(details, &QPushButton::toggled, this, [this](bool on) {
        m_details->setVisible(on);
        adjustSize();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, [this] { reject(); });

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
#ifndef Q_OS_WIN
    m_process->setChildProcessModifier([] { setpgid(0, 0); }); // see ProcessTree
#endif
    connect(m_process, &QProcess::started, this, [this] { onStarted(); });
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] { readOutput(); });
    connect(m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        readOutput(true);
        m_exitCode = code;
        m_crashed = status != QProcess::NormalExit;
        if (m_state == State::Running)
            beginStop(); // nothing it started may stay behind
        else
            pollStop();
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::Crashed)
            return; // finished() follows
        if (error == QProcess::FailedToStart) // no finished() in this case
        {
            m_failure = "Windows PowerShell could not be started. " + m_process->errorString();
            completeStop();
            return;
        }
        m_failure = "Communication with the setup process failed. " + m_process->errorString();
        if (m_state == State::Running)
            beginStop();
    });

    m_poll = new QTimer(this);
    m_poll->setInterval(100);
    connect(m_poll, &QTimer::timeout, this, [this] { pollStop(); });

    if (parent)
    {
        m_host = parent->window();
        m_host->installEventFilter(this);
    }
    updateButtons();

    if (m_powerShell.isEmpty()) // every platform but Windows, see defaultPowerShell()
    {
        for (QWidget *widget : std::initializer_list<QWidget *>{m_python, m_environment, m_dependencies,
                                                                 m_location, m_status, m_bar, m_setup,
                                                                 m_cancel, details})
            widget->hide();
        for (int row = 0; row < form->rowCount(); ++row)
            form->labelForField(form->itemAt(row, QFormLayout::FieldRole)->widget())->hide();
        layout->insertWidget(0, manualInstructions(QDir(scriptDir).filePath("requirements.txt")));
    }
}

// Shown instead of the automatic setup. Text only: nothing is run or created.
QWidget *SetupDialog::manualInstructions(const QString &requirements)
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    auto *text = new QLabel(
        "Automatic setup is available on Windows only. On this system, set up Python manually:\n\n"
        "1. Install Python 3.13 with your distribution's package manager or another suitable method.\n"
        "2. Create a virtual environment.\n"
        "3. Install the dependencies from requirements.txt.\n\n"
        "Some distributions package the venv module separately. For building the plugin from source, "
        "see README.md and BUILDING.md in the project repository.",
        page);
    text->setWordWrap(true);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);

    QString quoted = requirements;
    quoted.replace("'", "'\\''"); // for a POSIX shell
    auto *commands = new QPlainTextEdit(page);
    commands->setObjectName("manualCommands");
    commands->setReadOnly(true);
    commands->setLineWrapMode(QPlainTextEdit::NoWrap);
    commands->setFixedHeight(commands->fontMetrics().lineSpacing() * 6);
    commands->setPlainText("python3.13 -m venv ~/.local/share/Las2Therion/.venv\n"
                           "~/.local/share/Las2Therion/.venv/bin/python -m pip install --upgrade pip\n"
                           "~/.local/share/Las2Therion/.venv/bin/python -m pip install -r '"
                           + quoted + "'");

    auto *copy = new QPushButton("Copy commands", page);
    copy->setAutoDefault(false);
    connect(copy, &QPushButton::clicked, this,
            [commands] { QApplication::clipboard()->setText(commands->toPlainText() + "\n"); });

    layout->addWidget(text);
    layout->addWidget(commands);
    layout->addWidget(copy, 0, Qt::AlignLeft);
    return page;
}

// Reached with a running setup only if the host is destroyed without being closed.
// Nothing can be asked then: kill the tree. Destroying QProcess reaps it.
SetupDialog::~SetupDialog()
{
    m_process->disconnect(this);
    std::string ignored; // closing the job handle is the fallback
    if (m_attached)
        m_tree->terminate(ignored);
    if (m_process->state() != QProcess::NotRunning)
        m_process->kill();
}

void SetupDialog::setProcessTree(std::unique_ptr<ProcessTree> tree)
{
    if (!isBusy())
        m_tree = std::move(tree);
}

QString SetupDialog::defaultPowerShell()
{
#ifdef Q_OS_WIN
    // Full path: PATH must not decide what gets executed.
    return qEnvironmentVariable("SystemRoot", "C:\\Windows") + "\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";
#else
    return {};
#endif
}

void SetupDialog::refresh()
{
    if (!m_powerShell.isEmpty() && !isBusy() && !m_consentBox)
        start(Mode::Check);
}

void SetupDialog::start(Mode mode, bool installPython)
{
    if (isBusy() || m_powerShell.isEmpty())
        return;
    if (!QFileInfo::exists(m_script))
    {
        m_status->setText("The plugin installation is incomplete. Missing: " + QDir::toNativeSeparators(m_script));
        m_setup->setEnabled(false);
        return;
    }

    m_mode = mode;
    m_state = State::Running;
    m_stage.clear();
    m_error.clear();
    m_notice.clear();
    m_failure.clear();
    m_stopProblem.clear();
    m_buffer.clear();
    m_exitCode = -1;
    m_crashed = m_attached = m_installReached = m_cancelled = m_closeRequested = m_closeHost = false;
    m_mayInstall = installPython;
    m_details->clear();
    m_bar->setRange(0, 0);
    m_status->setText(mode == Mode::Check ? "Checking the environment..." : "Starting setup...");
    updateButtons();

    QStringList arguments{"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File",
                          QDir::toNativeSeparators(m_script), "-Machine"};
    if (mode == Mode::Check)
        arguments << "-Check";
    if (installPython)
        arguments << "-Yes";
    arguments << m_extraArguments;
    m_process->start(m_powerShell, arguments);
}

// The script does nothing until it reads "go", so every process it will ever start
// is born inside the tree.
void SetupDialog::onStarted()
{
    if (m_state != State::Running)
    {
        m_process->kill();
        return;
    }
    std::string error;
    m_attached = m_tree->attach(m_process->processId(), error);
    if (!m_attached)
    {
        m_failure = "Setup could not take control of its processes: " + QString::fromStdString(error);
        beginStop();
        return;
    }
    m_process->write("go\n");
    m_process->closeWriteChannel();
}

void SetupDialog::readOutput(bool atEnd)
{
    m_buffer += m_process->readAllStandardOutput();
    int end;
    while ((end = m_buffer.indexOf('\n')) >= 0)
    {
        handleLine(QString::fromUtf8(m_buffer.left(end)).trimmed());
        m_buffer.remove(0, end + 1);
    }
    if (atEnd && !m_buffer.isEmpty())
    {
        handleLine(QString::fromUtf8(m_buffer).trimmed());
        m_buffer.clear();
    }
}

// Lines "##L2T|key|value[|text]" drive the window; everything else is diagnostics.
void SetupDialog::handleLine(const QString &line)
{
    if (!line.startsWith("##L2T|"))
    {
        m_details->appendPlainText(line);
        return;
    }
    const QString key = line.section('|', 1, 1);
    const QString value = line.section('|', 2, 2);
    const QString rest = line.section('|', 3);

    if (key == "python")
        m_python->setText(value == "found" ? QString("detected (%1)").arg(rest) : QString("not found"));
    else if (key == "env")
        m_environment->setText(value == "created"   ? "created"
                               : value == "damaged" ? "damaged (setup will recreate it)"
                                                    : "not created");
    else if (key == "deps")
        m_dependencies->setText(value == "installed" ? "installed" : "not installed");
    else if (key == "path")
        m_location->setText(QDir::toNativeSeparators(line.section('|', 2)));
    else if (key == "stage")
    {
        m_stage = value;
        if (value == "install_python")
            m_installReached = true;
        m_details->appendPlainText("== " + rest);
        if (m_state != State::Running)
            return;
        if (m_mode == Mode::Setup)
            m_status->setText(rest);
        m_bar->setRange(0, value == "download" ? 100 : 0); // 0..0 is Qt's "busy" bar
        updateCancelText();
    }
    else if (key == "progress")
        m_bar->setValue(value.toInt());
    else if (key == "notice")
        m_notice = line.section('|', 2);
    else if (key == "error")
        m_error = line.section('|', 2);
}

bool SetupDialog::pythonMayBeInstalling() const
{
    return m_mayInstall && m_stage != "venv" && m_stage != "deps" && m_stage != "verify" && m_stage != "done";
}

void SetupDialog::updateCancelText()
{
    if (!m_cancelBox)
        return;
    QString text = "The setup is still running. Cancelling stops all of its processes.";
    if (m_stage == "install_python")
        text += "\n\nPython is being installed right now. Stopping it can leave Python incomplete. The next "
                "setup will detect this and try to repair it.";
    else if (pythonMayBeInstalling())
        text += "\n\nIf the Python installation has started by the time you answer, Python can be left "
                "incomplete. The next setup will try to repair it.";
    m_cancelBox->setInformativeText(text);
}

// Asynchronous: the setup keeps running until the user answers.
void SetupDialog::askCancel(bool closeAfter)
{
    if (m_cancelBox)
    {
        m_cancelBoxCloses = m_cancelBoxCloses || closeAfter;
        m_cancelBox->raise();
        return;
    }
    m_cancelBoxCloses = closeAfter;
    m_cancelBox = new QMessageBox(QMessageBox::Warning, "Las2Therion",
                                  closeAfter ? "Cancel the setup and close?" : "Cancel the setup?",
                                  QMessageBox::Yes | QMessageBox::No, this);
    m_cancelBox->setDefaultButton(QMessageBox::No);
    m_cancelBox->setAttribute(Qt::WA_DeleteOnClose);
    updateCancelText();
    connect(m_cancelBox.data(), &QMessageBox::finished, this, [this](int answer) {
        m_cancelBox.clear();
        if (answer == QMessageBox::Yes)
            cancel(m_cancelBoxCloses);
        else
            m_closeHost = false;
    });
    m_cancelBox->open();
}

void SetupDialog::cancel(bool closeAfter)
{
    if (m_state != State::Running)
        return;
    m_cancelled = true;
    m_closeRequested = m_closeRequested || closeAfter;
    beginStop();
}

void SetupDialog::reject()
{
    switch (m_state)
    {
    case State::Idle:
        dismiss(m_consentBox);
        QDialog::reject();
        return;
    case State::Running:
        if (m_mode == Mode::Check) // changes nothing: no question needed
            cancel(true);
        else
            askCancel(true);
        return;
    case State::Stopping:
        m_closeRequested = true; // closes once everything has stopped
        requestStop();
        return;
    }
}

// Closing the host would destroy the dialog, so the same rules apply to it.
bool SetupDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_host || event->type() != QEvent::Close || !isBusy())
        return QDialog::eventFilter(watched, event);
    event->ignore();
    m_closeHost = true;
    show();
    reject();
    return true;
}

void SetupDialog::beginStop()
{
    m_state = State::Stopping;
    m_stopClock.start();
    dismiss(m_cancelBox);
    m_bar->setRange(0, 0);
    if (m_cancelled)
        m_status->setText("Stopping the setup...");
    requestStop();
    updateButtons();
    if (m_state == State::Stopping)
    {
        m_poll->start();
        pollStop();
    }
}

void SetupDialog::requestStop()
{
    const bool alive = m_process->state() != QProcess::NotRunning || (m_attached && m_tree->processCount() != 0);
    std::string error;
    if (!m_attached)
        m_process->kill(); // it has not been told to start anything
    else if (!m_tree->terminate(error))
    {
        m_stopProblem = QString::fromStdString(error);
        m_details->appendPlainText(m_stopProblem);
    }
    if (alive)
        m_stopClock.restart();
}

void SetupDialog::pollStop()
{
    if (m_state != State::Stopping)
        return;
    const bool processesGone = m_process->state() == QProcess::NotRunning
                               && (!m_attached || m_tree->processCount() == 0);
    if (!processesGone)
    {
        if (m_stopClock.elapsed() >= m_stopTimeout) // stay here, keep checking and say so
            m_status->setText("Cancellation failed: setup processes are still running. " + m_stopProblem
                              + "\nPress Cancel setup to try again, or end them in Task Manager.");
        return;
    }
    // Stopping the installer can leave Windows Installer finishing a step. Its lock is
    // system-wide and does not say whose work it is, so the wait for it is limited.
    const bool serviceBusy =
        m_cancelled && m_installReached && m_stage == "install_python" && m_tree->installerServiceBusy();
    if (!serviceBusy)
    {
        completeStop();
        return;
    }
    if (m_stopClock.elapsed() < m_stopTimeout)
    {
        m_status->setText("Setup processes have stopped. Waiting a moment for Windows Installer...");
        return;
    }
    const bool closing = m_closeRequested;
    m_closeRequested = m_closeHost = false; // the user has to see this first
    completeStop();
    m_status->setText(
        QString("Setup stopped, but Windows Installer is still busy. It may be finishing a step of the Python "
                "installation, or installing something unrelated. Python may be incomplete; the next setup checks "
                "it and repairs it. Retry once other installations have finished.")
        + (closing ? QString("\nClose again to close this window.") : QString()));
}

void SetupDialog::completeStop()
{
    m_poll->stop();
    m_state = State::Idle;
    m_attached = false;
    dismiss(m_cancelBox);
    updateButtons();
    showResult();
    if (m_closeRequested)
    {
        QDialog::reject();
        if (m_closeHost && m_host)
            QTimer::singleShot(0, m_host.data(), &QWidget::close);
    }
}

void SetupDialog::showResult()
{
    const bool exited = !m_crashed && m_failure.isEmpty();
    if (m_cancelled && m_stage != "done")
    {
        m_status->setText(m_installReached && pythonMayBeInstalling()
                              ? "Setup cancelled. The Python installation may be incomplete; the next setup will "
                                "check it and repair it."
                              : "Setup cancelled. Press Setup Python Environment to continue.");
    }
    else if (m_stage == "done" || (exited && m_exitCode == 0))
    {
        m_status->setText("Ready. The Python environment is set up.");
    }
    else if (exited && m_exitCode == 2 && m_mode == Mode::Check)
    {
        m_status->setText((m_notice.isEmpty() ? QString() : m_notice + " ")
                          + "Not ready. Press Setup Python Environment.");
    }
    else if (exited && m_exitCode == 3)
    {
        if (!m_closeRequested)
            askConsent();
    }
    else
    {
        // No message from the script means it did not run, e.g. blocked by company policy.
        const QString reason = !m_error.isEmpty()     ? m_error
                               : !m_failure.isEmpty() ? m_failure
                                                      : QString("The setup script stopped unexpectedly. See Details.");
        m_status->setText("Setup failed: " + reason
                          + "\nPress Setup Python Environment to retry; completed steps are kept.");
    }
}

void SetupDialog::askConsent()
{
    // Not QMessageBox::question(): it puts the box on the stack and runs a nested
    // event loop, which crashes if this dialog is destroyed meanwhile.
    dismiss(m_consentBox);
    m_consentBox = new QMessageBox(
        QMessageBox::Question, "Las2Therion",
        (m_notice.isEmpty() ? QString() : m_notice + "\n\n")
            + "Python 3.13 was not found.\n\nDownload it from python.org (about 29 MB) and install it for your "
              "user account only? No administrator rights are needed.\n\nInstalling means accepting the Python "
              "license: https://docs.python.org/3.13/license.html",
        QMessageBox::Yes | QMessageBox::No, this);
    m_consentBox->setAttribute(Qt::WA_DeleteOnClose);
    m_status->setText("Waiting for your answer...");
    connect(m_consentBox.data(), &QMessageBox::finished, this, [this](int answer) {
        m_consentBox.clear();
        if (answer == QMessageBox::Yes)
            start(Mode::Setup, true);
        else
            m_status->setText("Not ready. Python 3.13 was not installed.");
    });
    m_consentBox->open();
}

void SetupDialog::dismiss(QPointer<QMessageBox> &box)
{
    if (!box)
        return;
    box->disconnect(this);
    box->hide();
    box->deleteLater();
    box.clear();
}

void SetupDialog::updateButtons()
{
    const bool busy = isBusy();
    m_setup->setEnabled(!busy);
    m_cancel->setVisible(busy && m_mode == Mode::Setup);
    m_bar->setVisible(busy);
}

// ProcessTree (include/ProcessTree.h)

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace
{
std::string lastError(const char *what)
{
    return std::string(what) + " failed (Windows error " + std::to_string(GetLastError()) + ")";
}
} // namespace

ProcessTree::~ProcessTree()
{
    if (m_job)
        CloseHandle(m_job); // KILL_ON_JOB_CLOSE
}

bool ProcessTree::attach(long long processId, std::string &error)
{
    if (m_job)
        CloseHandle(m_job);
    m_job = CreateJobObjectW(nullptr, nullptr);
    if (!m_job)
    {
        error = lastError("CreateJobObject");
        return false;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    HANDLE process = nullptr;
    bool ok = SetInformationJobObject(m_job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
    if (!ok)
        error = lastError("SetInformationJobObject");
    if (ok)
    {
        process = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(processId));
        ok = process != nullptr;
        if (!ok)
            error = lastError("OpenProcess");
    }
    if (ok)
    {
        ok = AssignProcessToJobObject(m_job, process);
        if (!ok)
            error = lastError("AssignProcessToJobObject");
    }
    if (process)
        CloseHandle(process);
    if (!ok)
    {
        CloseHandle(m_job);
        m_job = nullptr;
    }
    return ok;
}

bool ProcessTree::terminate(std::string &error)
{
    if (m_job && !TerminateJobObject(m_job, 1))
    {
        error = lastError("TerminateJobObject");
        return false;
    }
    return true;
}

int ProcessTree::processCount() const
{
    if (!m_job)
        return 0;
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info{};
    if (!QueryInformationJobObject(m_job, JobObjectBasicAccountingInformation, &info, sizeof(info), nullptr))
        return -1;
    return static_cast<int>(info.ActiveProcesses);
}

bool ProcessTree::installerServiceBusy() const
{
    // Held by Windows Installer while it executes an installation.
    HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, L"Global\\_MSIExecute");
    if (!mutex)
        return GetLastError() != ERROR_FILE_NOT_FOUND; // unreadable counts as busy
    const DWORD state = WaitForSingleObject(mutex, 0);
    if (state == WAIT_OBJECT_0 || state == WAIT_ABANDONED)
        ReleaseMutex(mutex);
    CloseHandle(mutex);
    return state == WAIT_TIMEOUT || state == WAIT_FAILED;
}

#else
#include <cerrno>
#include <csignal>
#include <cstring>

ProcessTree::~ProcessTree()
{
    std::string ignored;
    ProcessTree::terminate(ignored);
}

bool ProcessTree::attach(long long processId, std::string &error)
{
    if (processId <= 1)
    {
        error = "No process to attach to";
        return false;
    }
    m_group = processId;
    return true;
}

bool ProcessTree::terminate(std::string &error)
{
    if (m_group && processCount() != 0 && kill(static_cast<pid_t>(-m_group), SIGKILL) != 0 && errno != ESRCH)
    {
        error = std::string("kill failed: ") + std::strerror(errno);
        return false;
    }
    return true;
}

int ProcessTree::processCount() const
{
    if (!m_group)
        return 0;
    if (kill(static_cast<pid_t>(-m_group), 0) == 0)
        return 1;
    return errno == ESRCH ? 0 : -1;
}

bool ProcessTree::installerServiceBusy() const
{
    return false;
}
#endif

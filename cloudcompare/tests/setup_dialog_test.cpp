// Lifecycle tests of SetupDialog with a stand-in setup script that starts a child and
// a grandchild and then stalls in a given stage. Not part of the plugin build.
//   setup_dialog_test <powershell or pwsh> <empty work folder>
// Build (Linux): g++ -std=c++17 -fPIC -Icloudcompare/include
//   cloudcompare/tests/setup_dialog_test.cpp
//   cloudcompare/src/SetupDialog.cpp $(pkg-config --cflags --libs Qt6Widgets)
#include "ProcessTree.h"
#include "SetupDialog.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <cstdio>
#include <functional>
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <csignal>
#endif

static int failures = 0;
static QString shell, work;

static void check(bool ok, const QString &name)
{
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", qPrintable(name));
    std::fflush(stdout);
    failures += ok ? 0 : 1;
}
static bool waitFor(const std::function<bool()> &done, int ms = 30000)
{
    QElapsedTimer t;
    t.start();
    while (!done() && t.elapsed() < ms)
        QApplication::processEvents(QEventLoop::AllEvents, 20);
    return done();
}
static void write(const QString &path, const QByteArray &text)
{
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(text);
}
static bool alive(qint64 pid)
{
#ifdef Q_OS_WIN
    HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, DWORD(pid));
    if (!p)
        return false;
    const bool running = WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
    CloseHandle(p);
    return running;
#else
    return kill(pid_t(pid), 0) == 0;
#endif
}
static QList<qint64> pids(const QString &root)
{
    QList<qint64> result;
    for (const char *name : {"script", "child", "grandchild"})
    {
        QFile f(root + "/" + QString(name) + ".pid");
        if (f.open(QIODevice::ReadOnly))
            if (const qint64 pid = f.readAll().trimmed().toLongLong())
                result << pid;
    }
    return result;
}
static bool anyAlive(const QString &root)
{
    for (qint64 pid : pids(root))
        if (alive(pid))
            return true;
    return false;
}

struct FailingTree : ProcessTree
{
    bool *fail;
    explicit FailingTree(bool *f) : fail(f) {}
    bool terminate(std::string &error) override
    {
        if (!*fail)
            return ProcessTree::terminate(error);
        error = "simulated failure";
        return false;
    }
};

struct BusyInstallerTree : ProcessTree
{
    bool installerServiceBusy() const override { return true; } // an unrelated MSI
};

// A dialog whose run has reached `stage`, with all three processes up.
struct Run
{
    QString root;
    QWidget host;
    SetupDialog *dialog;
    Run(const QString &name, const QString &stage, bool withHost = false)
    {
        root = work + "/" + name;
        QDir().mkpath(root);
        write(root + "/stage", stage.toUtf8());
        host.show();
        dialog = new SetupDialog(work + "/pkg", withHost ? &host : nullptr, shell, {"-Root", root});
        dialog->show();
        for (auto *b : dialog->findChildren<QPushButton *>())
            if (b->text() == "Setup Python Environment")
                b->click();
        check(waitFor([this] { return pids(root).size() == 3 && text().contains("In stage"); }),
              name + ": processes started");
    }
    ~Run() { delete dialog; }
    QString text() const
    {
        QString all;
        for (auto *l : dialog->findChildren<QLabel *>())
            all += l->text() + "\n";
        return all;
    }
    QMessageBox *box() const
    {
        for (auto *b : dialog->findChildren<QMessageBox *>())
            if (b->isVisible())
                return b;
        return nullptr;
    }
    void answer(QMessageBox::StandardButton which) const
    {
        if (box())
            box()->button(which)->click();
    }
    void cancelButton() const
    {
        for (auto *b : dialog->findChildren<QPushButton *>())
            if (b->text() == "Cancel setup")
                b->click();
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    shell = argv[1];
    work = QDir(argv[2]).absolutePath();
    QDir().mkpath(work + "/pkg");
    write(work + "/pkg/setup_env.ps1", R"(param([switch]$Check, [switch]$Yes, [switch]$Machine, [string]$Root)
if ([Console]::In.ReadLine() -ne 'go') { exit 1 }
$out = [Console]::Out
Set-Content "$Root/script.pid" $PID
$start = @{ FilePath = (Get-Process -Id $PID).Path; PassThru = $true; NoNewWindow = $true }
$child = Start-Process @start -ArgumentList "-NoProfile -File `"$PSScriptRoot/child.ps1`" `"$Root`""
Set-Content "$Root/child.pid" $child.Id
while (-not (Test-Path "$Root/grandchild.pid")) { Start-Sleep -Milliseconds 100 }
foreach ($stage in (Get-Content "$Root/stage") -split ' ') { $out.WriteLine("##L2T|stage|$stage|In stage $stage") }
Start-Sleep -Seconds 120
)");
    write(work + "/pkg/child.ps1", R"(param($Root)
$start = @{ FilePath = (Get-Process -Id $PID).Path; PassThru = $true; NoNewWindow = $true }
$grandchild = Start-Process @start -ArgumentList '-NoProfile -Command Start-Sleep 120'
Set-Content "$Root/grandchild.pid" $grandchild.Id
Start-Sleep 120
)");

    for (const QString &stage : QStringList{"download", "install_python", "venv", "deps"})
    {
        Run run("close-" + stage, stage);
        run.dialog->close(); // the window's close button
        check(run.box() && run.dialog->isVisible() && anyAlive(run.root), stage + ": close asks and keeps running");
        const bool warned = run.box() && run.box()->informativeText().contains("Python is being installed");
        check(warned == (stage == "install_python"), stage + ": recovery warning only while installing");
        run.answer(QMessageBox::Yes);
        check(waitFor([&] { return !run.dialog->isVisible(); }), stage + ": dialog closes");
        check(!anyAlive(run.root), stage + ": nothing left running when it has closed");
        check(!run.dialog->isBusy(), stage + ": idle");
    }
    {
        Run run("decline", "deps");
        run.dialog->reject(); // Escape / Close button
        run.answer(QMessageBox::No);
        check(run.dialog->isVisible() && run.dialog->isBusy() && anyAlive(run.root), "declined: keeps running");
        run.cancelButton();
        check(run.box() != nullptr, "Cancel setup asks too");
        run.answer(QMessageBox::Yes);
        check(waitFor([&] { return !run.dialog->isBusy(); }) && !anyAlive(run.root), "Cancel setup stops everything");
        check(run.dialog->isVisible() && run.text().contains("Setup cancelled"), "Cancel setup keeps the dialog open");
    }
    {
        bool fail = true;
        const QString root = work + "/stuck";
        Run run("stuck", "deps");
        // The tree can only be replaced while idle, so stop this run and start another.
        run.cancelButton();
        run.answer(QMessageBox::Yes);
        waitFor([&] { return !run.dialog->isBusy(); });
        QFile::remove(root + "/script.pid");
        QFile::remove(root + "/child.pid");
        QFile::remove(root + "/grandchild.pid");
        run.dialog->setProcessTree(std::make_unique<FailingTree>(&fail));
        run.dialog->setStopTimeout(500);
        for (auto *b : run.dialog->findChildren<QPushButton *>())
            if (b->text() == "Setup Python Environment")
                b->click();
        waitFor([&] { return pids(root).size() == 3 && run.text().contains("In stage"); });
        run.dialog->close();
        run.answer(QMessageBox::Yes);
        check(waitFor([&] { return run.text().contains("Cancellation failed"); }, 5000), "failed stop is reported");
        check(run.dialog->isVisible() && run.dialog->isBusy() && anyAlive(root), "failed stop keeps the dialog open");
        run.dialog->close();
        check(run.dialog->isVisible(), "closing again does not hide a running setup");
        fail = false;
        run.cancelButton(); // retry
        check(waitFor([&] { return !run.dialog->isVisible(); }) && !anyAlive(root), "retry stops, then closes");
    }
    {
        Run run("host", "deps", true);
        check(!run.host.close(), "main window close is held back");
        run.answer(QMessageBox::No);
        check(run.host.isVisible() && anyAlive(run.root), "main window: declined");
        run.host.close();
        run.answer(QMessageBox::Yes);
        check(waitFor([&] { return !run.host.isVisible(); }) && !anyAlive(run.root),
              "main window closes after the processes stopped");
        run.dialog = nullptr; // owned by host
    }
    {
        Run run("destroyed", "install_python");
        delete run.dialog;
        run.dialog = nullptr;
        check(waitFor([&] { return !anyAlive(run.root); }, 5000), "destroyed dialog leaves nothing running");
    }
    for (const QString &stages : QStringList{"install_python", "install_python deps"})
    {
        const bool installing = stages == "install_python";
        const QString name = installing ? "msi-busy" : "msi-busy-later";
        const QString root = work + "/" + name;
        Run run(name, "deps"); // the tree can only be replaced while idle
        run.cancelButton();
        run.answer(QMessageBox::Yes);
        waitFor([&] { return !run.dialog->isBusy(); });
        for (const QString &file : QStringList{"script.pid", "child.pid", "grandchild.pid"})
            QFile::remove(root + "/" + file);
        write(root + "/stage", stages.toUtf8());
        run.dialog->setProcessTree(std::make_unique<BusyInstallerTree>());
        run.dialog->setStopTimeout(1500);
        for (auto *b : run.dialog->findChildren<QPushButton *>())
            if (b->text() == "Setup Python Environment")
                b->click();
        waitFor([&] { return pids(root).size() == 3 && run.text().contains("In stage " + stages.section(' ', -1)); });
        run.dialog->close();
        run.answer(QMessageBox::Yes);
        if (!installing)
        {
            check(waitFor([&] { return !run.dialog->isVisible(); }, 8000) && !run.text().contains("still busy"),
                  "after the Python stage: no MSI wait");
            continue;
        }
        QElapsedTimer t;
        t.start();
        // Closing again and again must not restart the clock.
        while (run.dialog->isBusy() && t.elapsed() < 6000)
        {
            waitFor([] { return false; }, 200);
            if (run.dialog->isBusy())
                run.dialog->close();
        }
        check(!run.dialog->isBusy() && t.elapsed() < 4000, "busy MSI: wait is bounded");
        check(run.dialog->isVisible() && run.text().contains("still busy") && !anyAlive(root),
              "busy MSI: processes stopped, user is told");
        run.dialog->close();
        check(!run.dialog->isVisible(), "busy MSI: closing again closes");
    }
    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}

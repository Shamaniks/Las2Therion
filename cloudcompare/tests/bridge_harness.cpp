// Imitates the Runtime's interpreter setup to exercise PythonBridge without CloudCompare.
// usage: harness <venv python> <package dir>
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "PythonBridge.h"
#include <cstdio>
#include <thread>

static void show(const char *label, const std::string &dir)
{
    const auto r = PythonBridge::runSelfTest(dir);
    std::printf("\n== %s: %s\n", label, r.ok ? "OK" : "FAILED");
    for (const auto &l : r.lines) std::printf("  %s\n", l.c_str());
    if (!r.ok) std::printf("  error: %s\n", r.error.c_str());
}

int main(int, char **argv)
{
    show("before initialization", argv[2]);

    PyConfig config;
    PyConfig_InitPythonConfig(&config);
    config.isolated = 1;
    PyConfig_SetBytesString(&config, &config.executable, argv[1]);
    if (PyStatus_Exception(Py_InitializeFromConfig(&config))) return 1;

    show("bad package folder", "/nonexistent"); // first, before the package is imported
    show("main thread holding the GIL", argv[2]);
    show("second run", argv[2]);

    PyThreadState *saved = PyEval_SaveThread(); // Runtime does this while loading its plugins
    show("main thread not holding the GIL", argv[2]);
    std::thread([&] { show("worker thread", argv[2]); }).join();
    PyEval_RestoreThread(saved);

    show("after the Runtime re-acquires", argv[2]);
    return Py_FinalizeEx();
}

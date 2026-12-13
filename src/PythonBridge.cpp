// Python.h comes first and no Qt header is included here: Qt's "slots" macro breaks it.
#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include "PythonBridge.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace
{
// Path of the shared library that provides the Python symbols we are calling.
std::string loadedPythonLibrary()
{
#ifdef _WIN32
    HMODULE module = nullptr;
    wchar_t wide[MAX_PATH] = {};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                               | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&Py_IsInitialized), &module)
        && GetModuleFileNameW(module, wide, MAX_PATH))
    {
        char utf8[4 * MAX_PATH] = {};
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof(utf8), nullptr, nullptr);
        return utf8;
    }
#else
    Dl_info info{};
    if (dladdr(reinterpret_cast<void *>(&Py_IsInitialized), &info) && info.dli_fname)
        return info.dli_fname;
#endif
    return "unknown";
}

// Owns one reference. Must only live while the GIL is held.
struct Ref
{
    PyObject *p;
    explicit Ref(PyObject *object) : p(object) {}
    ~Ref() { Py_XDECREF(p); }
    Ref(const Ref &) = delete;
    Ref &operator=(const Ref &) = delete;
};

struct Gil
{
    PyGILState_STATE state = PyGILState_Ensure();
    ~Gil() { PyGILState_Release(state); }
};

std::string text(PyObject *object)
{
    Ref str(object ? PyObject_Str(object) : nullptr);
    const char *utf8 = str.p ? PyUnicode_AsUTF8(str.p) : nullptr;
    if (!utf8)
    {
        PyErr_Clear();
        return "<unprintable>";
    }
    return utf8;
}

// Takes the pending exception and formats it with its traceback.
// PyErr_Print is avoided: on SystemExit it would close CloudCompare.
std::string takeError()
{
    PyObject *type = nullptr, *value = nullptr, *trace = nullptr;
    PyErr_Fetch(&type, &value, &trace);
    PyErr_NormalizeException(&type, &value, &trace);
    Ref t(type), v(value), tb(trace);

    Ref module(PyImport_ImportModule("traceback"));
    Ref parts(module.p ? PyObject_CallMethod(module.p, "format_exception", "OOO",
                                             t.p ? t.p : Py_None,
                                             v.p ? v.p : Py_None,
                                             tb.p ? tb.p : Py_None)
                       : nullptr);
    Ref empty(PyUnicode_FromString(""));
    Ref joined(parts.p && empty.p ? PyUnicode_Join(empty.p, parts.p) : nullptr);
    PyErr_Clear();
    return joined.p ? text(joined.p) : text(v.p);
}

bool addToSysPath(const std::string &dir)
{
    PyObject *path = PySys_GetObject("path"); // borrowed
    Ref entry(PyUnicode_DecodeUTF8(dir.data(), static_cast<Py_ssize_t>(dir.size()), nullptr));
    if (!path || !entry.p)
        return false;
    const int present = PySequence_Contains(path, entry.p);
    return present == 1 || (present == 0 && PyList_Append(path, entry.p) == 0);
}
} // namespace

PythonBridge::Report PythonBridge::runSelfTest(const std::string &packageDir)
{
    Report report;
    const std::string runtimeVersion = Py_GetVersion();
    report.lines.push_back("Python library in use: " + loadedPythonLibrary());
    report.lines.push_back(std::string("Plugin compiled against Python ") + PY_VERSION);

    if (!Py_IsInitialized())
    {
        report.error = "Python is not initialized. Check that Python Runtime is installed and loaded.";
        return report;
    }
    const std::string compiled =
        std::to_string(PY_MAJOR_VERSION) + "." + std::to_string(PY_MINOR_VERSION) + ".";
    if (runtimeVersion.compare(0, compiled.size(), compiled) != 0)
    {
        report.error = "Python version mismatch. Loaded interpreter: " + runtimeVersion;
        return report;
    }

    const bool heldOnEntry = PyGILState_Check() == 1;
    report.lines.push_back(std::string("GIL held by the calling thread on entry: ")
                           + (heldOnEntry ? "yes" : "no"));
    {
        Gil gil;
        report.lines.push_back(std::string("GIL held after PyGILState_Ensure: ")
                               + (PyGILState_Check() == 1 ? "yes" : "no"));

        if (!addToSysPath(packageDir))
        {
            report.error = takeError();
        }
        else
        {
            Ref module(PyImport_ImportModule("las2therion.selftest"));
            Ref result(module.p ? PyObject_CallMethod(module.p, "run", nullptr) : nullptr);
            if (!result.p)
                report.error = takeError();
            else
            {
                report.lines.push_back(text(result.p));
                report.ok = true;
            }
        }
    } // every Ref above is destroyed before the GIL is released

    report.lines.push_back(std::string("GIL state restored: ")
                           + ((PyGILState_Check() == 1) == heldOnEntry ? "yes" : "no"));
    return report;
}

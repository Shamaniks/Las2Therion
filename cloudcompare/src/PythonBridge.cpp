// Python.h comes first and no Qt header is included here: Qt's "slots" macro breaks it.
#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include "PythonBridge.h"

#include <cstring>
#include <memory>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace
{
// Path of the shared library that contains `address`, or "unknown".
std::string libraryContaining(const void *address)
{
#ifdef _WIN32
    HMODULE module = nullptr;
    wchar_t wide[MAX_PATH] = {};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                               | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(address), &module)
        && GetModuleFileNameW(module, wide, MAX_PATH))
    {
        char utf8[4 * MAX_PATH] = {};
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof(utf8), nullptr, nullptr);
        return utf8;
    }
#else
    Dl_info info{};
    if (dladdr(const_cast<void *>(address), &info) && info.dli_fname)
        return info.dli_fname;
#endif
    return "unknown";
}

// Path of the shared library that provides the Python symbols we are calling.
std::string loadedPythonLibrary()
{
    return libraryContaining(reinterpret_cast<const void *>(&Py_IsInitialized));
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

// str() of the pending exception, without a traceback.
std::string takeMessage()
{
    PyObject *type = nullptr, *value = nullptr, *trace = nullptr;
    PyErr_Fetch(&type, &value, &trace);
    PyErr_NormalizeException(&type, &value, &trace);
    Ref t(type), v(value), tb(trace);
    return text(v.p);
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
// Returns a new reference, or nullptr with a Python exception set.
PyObject *importModule(const std::string &packageDir, const char *name)
{
    return addToSysPath(packageDir) ? PyImport_ImportModule(name) : nullptr;
}

// Appends the str() result of module.function() to the report.
bool callForText(const std::string &packageDir, const char *function, PythonBridge::Report &report)
{
    Ref module(importModule(packageDir, "las2therion_cloudcompare.selftest"));
    Ref result(module.p ? PyObject_CallMethod(module.p, function, nullptr) : nullptr);
    if (!result.p)
    {
        report.error = takeError();
        return false;
    }
    report.lines.push_back(text(result.p));
    return true;
}

using Progress = std::function<bool(const std::string &, int, int)>;
constexpr const char *ProgressCapsule = "las2therion.progress";

PyObject *callProgress(PyObject *self, PyObject *args)
{
    const char *stage = nullptr;
    int done = 0, total = 0;
    if (!PyArg_ParseTuple(args, "sii", &stage, &done, &total))
        return nullptr;
    auto *progress = static_cast<Progress *>(PyCapsule_GetPointer(self, ProgressCapsule));
    if (!progress)
        return nullptr;
    return PyBool_FromLong(!*progress || (*progress)(stage, done, total) ? 1 : 0);
}

PyMethodDef ProgressMethod = {"progress", callProgress, METH_VARARGS, nullptr};

PyObject *view(const std::vector<double> &values)
{
    return PyMemoryView_FromMemory(
        reinterpret_cast<char *>(const_cast<double *>(values.data())),
        static_cast<Py_ssize_t>(values.size() * sizeof(double)), PyBUF_READ);
}
} // namespace

std::string PythonBridge::pluginDirectory()
{
    const std::string path = libraryContaining(reinterpret_cast<const void *>(&PythonBridge::pluginDirectory));
    const size_t slash = path.find_last_of("/\\");
    return path == "unknown" || slash == std::string::npos ? std::string() : path.substr(0, slash);
}

bool PythonBridge::interpreterReady(std::string &error)
{
    if (!Py_IsInitialized())
    {
        error = "Python is not initialized. Check that Python Runtime is installed and loaded.";
        return false;
    }
    const std::string compiled =
        std::to_string(PY_MAJOR_VERSION) + "." + std::to_string(PY_MINOR_VERSION) + ".";
    const std::string loaded = Py_GetVersion();
    if (loaded.compare(0, compiled.size(), compiled) != 0)
    {
        error = "Python version mismatch. Loaded interpreter: " + loaded;
        return false;
    }
    return true;
}

bool PythonBridge::callerHoldsGil()
{
    return Py_IsInitialized() && PyGILState_Check() == 1;
}

PythonBridge::GilYield::GilYield() : m_state(PyEval_SaveThread()) {}

PythonBridge::GilYield::~GilYield()
{
    PyEval_RestoreThread(static_cast<PyThreadState *>(m_state));
}

PythonBridge::Report PythonBridge::runSelfTest(const std::string &packageDir)
{
    Report report;
    report.lines.push_back("Python library in use: " + loadedPythonLibrary());
    report.lines.push_back(std::string("Plugin compiled against Python ") + PY_VERSION);
    if (!interpreterReady(report.error))
        return report;

    const bool heldOnEntry = PyGILState_Check() == 1;
    report.lines.push_back(std::string("GIL held by the calling thread on entry: ")
                           + (heldOnEntry ? "yes" : "no"));
    {
        Gil gil;
        report.ok = callForText(packageDir, "run", report)
                    && callForText(packageDir, "check_environment", report);
    } // every Ref is destroyed before the GIL is released
    report.lines.push_back(std::string("GIL state restored: ")
                           + ((PyGILState_Check() == 1) == heldOnEntry ? "yes" : "no"));
    return report;
}

PythonBridge::Report PythonBridge::checkEnvironment(const std::string &packageDir)
{
    Report report;
    if (!interpreterReady(report.error))
        return report;

    Gil gil;
    if (callForText(packageDir, "check_environment", report))
    {
        Ref bridge(importModule(packageDir, "las2therion_cloudcompare.bridge"));
        if (bridge.p)
            report.ok = true;
        else
            report.error = takeError();
    }
    return report;
}

PythonBridge::ExportResult PythonBridge::runExport(const ExportRequest &request)
{
    ExportResult result;
    if (!interpreterReady(result.error))
        return result;

    Gil gil;
    Ref bridge(importModule(request.packageDir, "las2therion_cloudcompare.bridge"));
    Ref api(bridge.p ? PyImport_ImportModule("las2therion.api") : nullptr);
    Ref cancelled(api.p ? PyObject_GetAttrString(api.p, "Cancelled") : nullptr);
    Ref inputError(cancelled.p ? PyObject_GetAttrString(api.p, "Las2TherionError") : nullptr);
    Progress progress = request.progress;
    Ref capsule(inputError.p ? PyCapsule_New(&progress, ProgressCapsule, nullptr) : nullptr);
    Ref callback(capsule.p ? PyCFunction_New(&ProgressMethod, capsule.p) : nullptr);
    Ref cloudXyz(callback.p ? view(*request.cloudXyz) : nullptr);
    Ref cloudTime(cloudXyz.p ? view(*request.cloudTime) : nullptr);
    Ref trackXyz(cloudTime.p ? view(*request.trackXyz) : nullptr);
    Ref trackTime(trackXyz.p ? view(*request.trackTime) : nullptr);
    Ref stats(trackTime.p
                  ? PyObject_CallMethod(bridge.p, "run", "OOOOssO",
                                        cloudXyz.p, cloudTime.p, trackXyz.p, trackTime.p,
                                        request.surveyName.c_str(),
                                        request.outputPath.c_str(), callback.p)
                  : nullptr);
    if (stats.p)
    {
        result.statsJson = text(stats.p);
        result.ok = true;
    }
    else if (cancelled.p && PyErr_ExceptionMatches(cancelled.p))
    {
        PyErr_Clear();
        result.cancelled = true;
    }
    else if ((inputError.p && PyErr_ExceptionMatches(inputError.p)) || PyErr_ExceptionMatches(PyExc_OSError))
    {
        result.error = takeMessage();
    }
    else
    {
        result.error = takeError();
    }
    return result;
}

PythonBridge::SubsamplingResult PythonBridge::runSubsampling(const std::string &packageDir,
                                                             const std::vector<double> &xyz,
                                                             SubsamplingMethod method,
                                                             double size)
{
    SubsamplingResult result;
    if (!interpreterReady(result.error))
        return result;

    Gil gil;
    Ref bridge(importModule(packageDir, "las2therion_cloudcompare.bridge"));
    Ref api(bridge.p ? PyImport_ImportModule("las2therion.api") : nullptr);
    Ref inputError(api.p ? PyObject_GetAttrString(api.p, "Las2TherionError") : nullptr);
    Ref points(inputError.p ? view(xyz) : nullptr);
    const char *name = method == SubsamplingMethod::Voxel            ? "voxel"
                       : method == SubsamplingMethod::CumulativeStep ? "cumulative_step"
                                                                     : "direct_step";
    Ref bytes(points.p ? PyObject_CallMethod(bridge.p, "subsample", "Osd", points.p, name, size)
                       : nullptr);
    char *data = nullptr;
    Py_ssize_t length = 0;
    if (bytes.p && PyBytes_AsStringAndSize(bytes.p, &data, &length) == 0)
    {
        if (length < 0 || static_cast<size_t>(length) % sizeof(unsigned) != 0)
        {
            result.error = "The backend returned a malformed index buffer.";
            return result;
        }
        result.indices.resize(static_cast<size_t>(length) / sizeof(unsigned));
        if (!result.indices.empty())
            std::memcpy(result.indices.data(), data, static_cast<size_t>(length));
    }
    else if (inputError.p && PyErr_ExceptionMatches(inputError.p))
    {
        result.error = takeMessage();
    }
    else
    {
        result.error = takeError();
    }
    return result;
}

#pragma once

#include <functional>
#include <string>
#include <vector>

// Calls into the interpreter that Python Runtime has already started.
// This code never initializes or finalizes Python, and uses no Qt.
namespace PythonBridge
{
struct Report
{
    bool ok = false;
    std::vector<std::string> lines; // diagnostics, in order
    std::string error;              // message or Python traceback when !ok
};

// Arrays are borrowed for the duration of runExport() and passed without copying.
struct ExportRequest
{
    std::string packageDir; // UTF-8, folder containing las2therion/
    const std::vector<double> *cloudXyz = nullptr;  // x, y, z per point, metres
    const std::vector<double> *cloudTime = nullptr; // GPS Time, nanoseconds
    const std::vector<double> *trackXyz = nullptr;
    const std::vector<double> *trackTime = nullptr;
    std::string surveyName;
    std::string outputPath; // UTF-8
    // Called on the calling thread with the GIL held. total == 0: not measurable.
    // Return false to cancel.
    std::function<bool(const std::string &stage, int done, int total)> progress;
};

struct ExportResult
{
    bool ok = false;
    bool cancelled = false;
    std::string statsJson;
    std::string error;
};

// Folder of the shared library that contains this code (UTF-8), or empty.
std::string pluginDirectory();

// Is there an interpreter of the version this plugin was compiled for?
bool interpreterReady(std::string &error);
// Runtime keeps the GIL on the GUI thread; false means it is busy elsewhere.
bool callerHoldsGil();

Report runSelfTest(const std::string &packageDir);
// Imports the package and its dependencies. Call on the GUI thread first.
Report checkEnvironment(const std::string &packageDir);
// May be called from a worker thread while a GilYield is active.
ExportResult runExport(const ExportRequest &request);

enum class SubsamplingMethod
{
    Voxel,
    CumulativeStep,
    DirectStep
};

struct SubsamplingResult
{
    std::vector<unsigned> indices; // kept points, when error is empty
    std::string error;
};

// Calls las2therion.voxel_subsample or step_subsample on the calling thread. 'xyz'
// holds x, y, z per point; 'size' is the voxel edge or the step, in the same unit. It
// cannot report progress or be cancelled. May be called from a worker thread while a
// GilYield is active.
SubsamplingResult runSubsampling(const std::string &packageDir,
                                 const std::vector<double> &xyz,
                                 SubsamplingMethod method,
                                 double size);

// Releases the GIL held by the current thread for the lifetime of the object.
class GilYield
{
public:
    GilYield();
    ~GilYield();
    GilYield(const GilYield &) = delete;
    GilYield &operator=(const GilYield &) = delete;

private:
    void *m_state;
};
} // namespace PythonBridge

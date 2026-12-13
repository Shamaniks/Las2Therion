#pragma once

#include <string>
#include <vector>

// Calls into the interpreter that Python Runtime has already started.
// This code never initializes or finalizes Python.
namespace PythonBridge
{
struct Report
{
    bool ok = false;
    std::vector<std::string> lines; // diagnostics, in order
    std::string error;              // message or Python traceback when !ok
};

// packageDir: UTF-8 path of the folder containing las2therion/.
Report runSelfTest(const std::string &packageDir);
} // namespace PythonBridge

#pragma once

#include <string>

// A process and everything it starts, so that all of it can be stopped and the
// result checked. Windows: a job object, which also kills the processes if the
// host dies. Elsewhere (tests): a process group. Uses no Qt.
class ProcessTree
{
public:
    ProcessTree() = default;
    virtual ~ProcessTree(); // kills what is left
    ProcessTree(const ProcessTree &) = delete;
    ProcessTree &operator=(const ProcessTree &) = delete;

    // Call before the process starts children. Outside Windows the process must
    // already lead its own process group.
    virtual bool attach(long long processId, std::string &error);
    // Does not block. The processes may need a moment to disappear.
    virtual bool terminate(std::string &error);
    // Processes still alive (outside Windows: 0 or 1), or -1 if unknown.
    virtual int processCount() const;
    // Is Windows Installer executing? Its work happens in a service that is not
    // part of the tree. This also reports installations started by others.
    virtual bool installerServiceBusy() const;

private:
#ifdef _WIN32
    void *m_job = nullptr;
#else
    long long m_group = 0;
#endif
};

// Whether a debugger holds this process, on macOS: the flag the system keeps of the process. Another
// system of its family is asked by OKRUN_DEBUGGER alone.
#if !defined(_WIN32) && !defined(__linux__)
#if defined(__APPLE__)
#include <sys/types.h>
#include <sys/sysctl.h>
#include <unistd.h>
#endif
#include "../runner.h"

namespace okrun {

bool native_traced() {
#if defined(__APPLE__)
    int name[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid() };
    kinfo_proc process{};
    size_t size = sizeof process;
    return sysctl(name, 4, &process, &size, nullptr, 0) == 0 && (process.kp_proc.p_flag & P_TRACED) != 0;
#else
    return false;
#endif
}

}  // namespace okrun
#endif

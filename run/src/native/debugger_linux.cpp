// Whether a debugger holds this process, on Linux: the task that traces it, which the system's status
// of the process names.
#if defined(__linux__)
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../runner.h"

namespace okrun {

bool native_traced() {
    char status[4096];
    const int file = open("/proc/self/status", O_RDONLY | O_CLOEXEC);
    if (file < 0) return false;
    const auto n = read(file, status, sizeof status - 1);
    close(file);
    if (n <= 0) return false;
    status[n] = 0;
    const char* tracer = strstr(status, "\nTracerPid:");
    return tracer && atoi(tracer + 11) != 0;
}

}  // namespace okrun
#endif

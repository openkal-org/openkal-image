// Whether a debugger holds this process, on Windows, which says so.
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../runner.h"

namespace okrun {

bool native_traced() { return IsDebuggerPresent() != 0; }

}  // namespace okrun
#endif

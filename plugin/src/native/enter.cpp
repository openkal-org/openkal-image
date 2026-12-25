// A call into an image from a program of this system is made in the image's floating-point state, and marks the
// thread as one the images are told the end of (docs/native.md).
module;
#include <okrun.h>

module openkal.plugin;

import std;

namespace openkal::plugin::detail {

Entered::Entered() : state(okrun_call_enter()) {}
Entered::~Entered() { okrun_call_leave(state); }

std::span<const std::string_view> programs() noexcept {
    static constexpr std::string_view names[] = { "okplug", "okplug.exe" };
    return names;
}

}  // namespace openkal::plugin::detail

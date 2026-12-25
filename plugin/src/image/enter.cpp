// A call from one image into another of the process needs nothing around it.
module openkal.plugin;

import std;

namespace openkal::plugin::detail {

Entered::Entered() = default;
Entered::~Entered() = default;

std::span<const std::string_view> programs() noexcept {
    static constexpr std::string_view names[] = { "okplug.oke", "okplug" };
    return names;
}

}  // namespace openkal::plugin::detail

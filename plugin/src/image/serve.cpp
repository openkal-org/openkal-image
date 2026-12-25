// The plugin's side of the message form (docs/plugin.md, "What an image states"): a call with no `self' opens a side
// of the plugin's for one host, and every later call of that host is answered by it, until the host ends it.
module;
#include <openidl.h>

module openkal.plugin;

import std;

namespace openkal::plugin::detail {
namespace {

struct Served {
    std::shared_ptr<openidl::Side> side;
};

}  // namespace

int open_side(std::uint32_t object, std::uint32_t function, const void* arguments, std::uint64_t size,
              const void** answer, std::uint64_t* answer_size, std::span<const std::string_view> blocks,
              void (*serve)(openidl::Side&)) noexcept {
    // The answer lies here until this thread calls again. It has no destructor: a thread-local object that is still
    // to be destroyed holds its image for as long as the thread lives.
    thread_local std::array<char, sizeof(std::uint64_t)> answered;
    *answer = nullptr;
    *answer_size = 0;
    try {
        if (object != 0 || function != 1) return openidl_failure;
        openidl::Reader in{ arguments, size };
        const auto self = in.get<std::uint64_t>();
        const auto call = in.get<std::uint64_t>();
        const auto counts = in.get<std::vector<std::uint32_t>>();
        in.finish();
        std::unique_ptr<Served> served(new Served{ openidl::Side::create() });
        serve(*served->side);
        served->side->peer({ reinterpret_cast<void*>(static_cast<std::uintptr_t>(self)),
                             reinterpret_cast<openidl_call*>(static_cast<std::uintptr_t>(call)) });
        if (!counts.empty()) served->side->agree(counts, blocks);
        openidl::Writer out;
        out.number<std::uint64_t>(reinterpret_cast<std::uintptr_t>(served.get()));
        std::ranges::copy(out.bytes(), answered.begin());
        served.release();
        *answer = answered.data();
        *answer_size = answered.size();
        return openidl_result;
    } catch (...) {
        return openidl_failure;  // no bytes: nothing could be stated
    }
}

int call_side(void* self, std::uint32_t object, std::uint32_t function, const void* arguments, std::uint64_t size,
              const void** answer, std::uint64_t* answer_size) noexcept {
    Served* const served = static_cast<Served*>(self);
    const openidl_side offered = served->side->offered();
    const int kind = offered.call(offered.self, object, function, arguments, size, answer, answer_size);
    if (object == 0 && function == 0 && kind == openidl_result) {
        delete served;  // the host will not use this side again
        *answer = nullptr;
        *answer_size = 0;
    }
    return kind;
}

}  // namespace openkal::plugin::detail

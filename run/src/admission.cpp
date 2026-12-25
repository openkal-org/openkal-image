// WHAT AN IMAGE REQUIRES, AGAINST WHAT THIS RUNNER HAS (SPEC 12.4, 12.5), for
// both runners: refused before any of the image runs, since the loader reports
// at load what a linker reports at link.
#include <openkal.h>
#include <okld.h>
#include "runner.h"
#include "version.inc"

namespace okrun {

namespace {

struct sentence {
    char* out; unsigned long long cap; unsigned long long at = 0;
    sentence(char* o, unsigned long long c) : out(o), cap(c) { if (cap) out[0] = 0; }
    sentence& operator<<(const char* s) { while (s && *s && at + 1 < cap) out[at++] = *s++; if (cap) out[at] = 0; return *this; }
    // An exact match for `0u', which would else convert to a pointer as well.
    sentence& operator<<(unsigned v) { return *this << static_cast<unsigned long long>(v); }
    sentence& operator<<(unsigned long long v) {
        char d[24]; int n = 0;
        do { d[n++] = static_cast<char>('0' + v % 10); v /= 10; } while (v);
        while (n && at + 1 < cap) out[at++] = d[--n];
        if (cap) out[at] = 0;
        return *this;
    }
};

bool begins(const char* name, const char* prefix) {
    for (; *prefix; ++name, ++prefix) if (*name != *prefix) return false;
    return true;
}

// The first name an image requires that this runner does not have: one a later
// version declared, of the specification (`kal_', its prefix; clause 9) or of
// the loader (`oki_', oki.h).
struct newer { const char* name = nullptr; bool loader = false; };
void look(const char* name, void* ctx) {
    auto& found = *static_cast<newer*>(ctx);
    if (found.name) return;
    const bool loader = begins(name, "oki_");
    if (loader ? operation(name) != nullptr : !begins(name, "kal_") || ledger_holds(name)) return;
    found = { name, loader };
}

// An interface by its position; 20 is 11's (clause 12.5).
const char* interface_name(int bit) {
    static const char* const names[] = {
        "openkal.abort", "openkal.stream", "openkal.memory", "openkal.env", "openkal.time",
        "openkal.random", "openkal.fs", "openkal.process", "openkal.task", "openkal.exec",
        "openkal.terminal", "openkal.conn", "openkal.datagram", "openkal.space", "openkal.timeout",
        "openkal.map", "openkal.region", "openkal.prof", "openkal.debug", "openkal.secret",
        "openkal.conn", "openkal.event",
    };
    return bit < static_cast<int>(sizeof names / sizeof names[0]) ? names[bit]
                                                                  : "an interface this runner does not know";
}

}  // namespace

bool admit_requirements(const void* bytes, unsigned long long size, const char* name, const okld_info& info,
                        char* why, unsigned long long cap) {
    // A NAME NEWER THAN THIS RUNNER (clause 12.5): the version the image needs,
    // which its note of type 6 states, and how a runner of it is obtained.
    newer found;
    okld_required_imports(bytes, size, &look, &found);
    if (found.name) {
        sentence s(why, cap);
        if (found.loader) {
            s << name << " needs a later okrun than this one, " << kRunnerVersion << " (" << found.name
              << ")\n       update it: xlings install okrun";
            return false;
        }
        const kal_u64 stated = KAL_VERSION_MAKE(info.required_major, info.required_minor, info.required_patch);
        s << name << " needs ";
        if (stated > KAL_VERSION) {
            s << "openkal " << info.required_major << "." << info.required_minor;
            if (info.required_patch) s << "." << info.required_patch;
        } else {
            s << "a later openkal";
        }
        s << " (" << found.name << "); this okrun has " << KAL_VERSION_MAJOR << "." << KAL_VERSION_MINOR << "."
          << KAL_VERSION_PATCH << "\n       update it: xlings install okrun";
        return false;
    }
    // The loader's own interfaces are provided whatever the implementation
    // provides (SPEC 12.3, 0.2); the implementation's are those it answers and
    // this runner binds (0.6).
    unsigned long long missing = info.interfaces & ~own_interfaces();
    if (missing & KAL_IFACE_CONN) missing &= ~(1ull << 20);
    if (!missing) return true;
    sentence s(why, cap);
    s << name << " requires";
    for (int bit = 0; bit < 64; ++bit) if (missing & (1ull << bit)) s << " " << interface_name(bit);
    s << ", which this system's openkal does not provide";
    return false;
}

}  // namespace okrun

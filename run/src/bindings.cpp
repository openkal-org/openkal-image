// The names an image imports, bound to this process's openkal implementation,
// each presented in the image's convention (SPEC 12.3). Generated from the
// specification's surface (surface.inc), so that no name can be missed.
#include <openkal.h>
#include <oki.h>
#include <okrun.h>
#include "later.inc"
#include "image_abi.h"
#include "runner.h"
// The names 0.27 replaced, each onto its successor (0.9.0).
#include "superseded.h"

namespace okrun {

namespace {

// AN OPERATION A PATCH ADDED (build.mcpp's `later', 0.7.7): declared weak, it
// is the implementation's where the implementation defines it, and refused as
// the patch admits where an implementation of an earlier patch does not.
template <auto F> struct later;
template <class... A, int (*F)(A...)>
struct later<F> {
    static int call(A... a) { return F ? F(a...) : kal_err_not_supported; }
};
// The same of one that answers a length, whose errors are negated.
template <auto F> struct later_length;
template <class... A, kal_intptr (*F)(A...)>
struct later_length<F> {
    static kal_intptr call(A... a) { return F ? F(a...) : -static_cast<kal_intptr>(kal_err_not_supported); }
};

// THE SAME, COUNTED (okprof `calls', 0.2): each call's duration is added to
// the name's count by its position. Bound instead of `present' only when a
// measurement asked for calls, so an image that is not measured pays nothing.
template <class T> struct returns_nothing { static constexpr bool value = false; };
template <> struct returns_nothing<void> { static constexpr bool value = true; };
template <auto F, unsigned long I> struct counted;
template <class R, class... A, R (*F)(A...), unsigned long I>
struct counted<F, I> {
    OKRUN_IMAGE_ABI static R call(A... a) {
        const kal_u64 t0 = kal_time_monotonic();
        if constexpr (returns_nothing<R>::value) {
            F(a...);
            record_call(I, kal_time_monotonic() - t0);
        } else {
            R r = F(a...);
            record_call(I, kal_time_monotonic() - t0);
            return r;
        }
    }
};

// A CALL THAT WAITS (build.mcpp's `waits', 0.7): its name is on the calling
// task's line while it waits, where the runner watches the requests to end
// (src/waits.cpp), and counted as well where a measurement asked for calls.
template <auto F, unsigned long I, bool Counted> struct waited;
template <class R, class... A, R (*F)(A...), unsigned long I, bool Counted>
struct waited<F, I, Counted> {
    OKRUN_IMAGE_ABI static R call(A... a) {
        const kal_u64 t0 = Counted ? kal_time_monotonic() : 0;
        task_line* line = wait_begin(I);
        if constexpr (returns_nothing<R>::value) {
            F(a...);
            wait_end(line);
            if constexpr (Counted) record_call(I, kal_time_monotonic() - t0);
        } else {
            R r = F(a...);
            wait_end(line);
            if constexpr (Counted) record_call(I, kal_time_monotonic() - t0);
            return r;
        }
    }
};

// A function the image passes to be entered as a new context: it is the
// image's, so it is entered in the image's convention through a box.
using image_entry = void (OKRUN_IMAGE_ABI*)(void*);
struct box { image_entry fn; void* arg; oki_image* of; };

// The context is the image's from its start, in the convention's
// floating-point state (SPEC 12.2), and has a line of its own until it ends
// (0.7): returning from its entry is the only way a context ends.
//
// IT HOLDS THE IMAGE ITS ENTRY IS OF UNTIL IT HAS RETURNED FROM IT (0.10). The
// image cannot see to that itself: whatever it does last, it does in code that
// leaves with it. Where nothing else holds it, it ends with the next image that is
// opened or closed, and not here: a run-time waits there for the contexts it started,
// and no context waits for itself.
//
// Before that, the run-time of another image the context called is told that it ends
// (oki.h, `oki_at_end'): it keeps what it made for the context until then.
void enter_image(void* p) {
    const box b = *static_cast<box*>(p);
    kal_free(p, sizeof(box), alignof(box));
    task_line* line = task_begin();
    okrun_fp_enter();
    b.fn(b.arg);
    task_ends(b.of);
    task_end(line);
    let_go_here(b.of);
}

#if OKRUN_HAS_TASK
template <class Start>
int start_task(image_entry fn, void* arg, Start&& start) {
    auto* b = static_cast<box*>(kal_alloc(sizeof(box), alignof(box)));
    if (!b) return kal_err_no_memory;
    *b = { fn, arg, oki_containing(reinterpret_cast<const void*>(fn)) };
    oki_hold(b->of);
    const int rc = start(&enter_image, b);
    if (rc == kal_ok) return rc;
    oki_close(b->of);
    kal_free(b, sizeof(box), alignof(box));
    return rc;
}

OKRUN_IMAGE_ABI int callback_kal_task_start(image_entry fn, void* arg, struct kal_task* out) {
    return start_task(fn, arg, [&](void (*entry)(void*), void* b) { return kal_task_start(entry, b, out); });
}

OKRUN_IMAGE_ABI int callback_kal_task_start_sized(image_entry fn, void* arg, kal_uintptr size, struct kal_task* out) {
    return start_task(fn, arg, [&](void (*entry)(void*), void* b) { return kal_task_start_sized(entry, b, size, out); });
}

// A FUNCTION OF THE IMAGE'S IN ANOTHER CONTEXT (0.10.13, openkal 0.27.12, clause 7.32). Where the image's convention is the system's it is
// handed on as it is. Where they are two it is entered through a place, which holds what the implementation's one word cannot: the function
// and what it is given. The place is free again before the function runs, which may leave without returning.
//
// What is asked of a context that ends first is never run, and its place stays taken. Such a place is found when there is no other: the
// implementation says of its context that there is none.
struct interruption {
    kal_uintptr of;    // the context it is for; 0 free, kBeingWritten while it is written
    image_entry fn;
    void*       arg;
};
constexpr kal_uintptr kBeingWritten = ~static_cast<kal_uintptr>(0);
constexpr int         kInterruptions = 64;    // as many as an implementation keeps
interruption g_interruptions[kInterruptions];

void interrupt_with_image(void* p) {
    auto& place = *static_cast<interruption*>(p);
    const image_entry fn = place.fn;
    void* const arg = place.arg;
    __atomic_store_n(&place.of, kal_uintptr{0}, __ATOMIC_RELEASE);
    const unsigned long long state = okrun_fp_enter();
    fn(arg);
    okrun_fp_leave(state);
}
void nothing(void*) {}

constexpr auto implementation_interrupts = &later<&::kal_task_interrupt>::call;

interruption* place_to_write() {
    for (auto& place : g_interruptions) {
        kal_uintptr free = 0;
        if (__atomic_compare_exchange_n(&place.of, &free, kBeingWritten, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return &place;
    }
    for (auto& place : g_interruptions) {
        kal_uintptr of = __atomic_load_n(&place.of, __ATOMIC_ACQUIRE);
        if (of == 0 || of == kBeingWritten || implementation_interrupts(of, &nothing, nullptr) != kal_err_invalid) continue;
        if (__atomic_compare_exchange_n(&place.of, &of, kBeingWritten, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return &place;
    }
    return nullptr;
}

template <class Entry>
int interrupt_task(kal_uintptr task, Entry fn, void* arg) {
    if constexpr (__is_same(Entry, void (*)(void*))) {
        return implementation_interrupts(task, fn, arg);
    } else {
        if (!fn) return implementation_interrupts(task, nullptr, arg);
        interruption* const place = place_to_write();
        if (!place) return kal_err_again;
        place->fn  = fn;
        place->arg = arg;
        __atomic_store_n(&place->of, task, __ATOMIC_RELEASE);
        const int rc = implementation_interrupts(task, &interrupt_with_image, place);
        if (rc != kal_ok) __atomic_store_n(&place->of, kal_uintptr{0}, __ATOMIC_RELEASE);
        return rc;
    }
}

OKRUN_IMAGE_ABI int callback_kal_task_interrupt(kal_uintptr task, image_entry fn, void* arg) { return interrupt_task(task, fn, arg); }
#endif  // OKRUN_HAS_TASK

// The image's own arguments and name (SPEC 12.3), answered by the runner.
kal_intptr give(const char* v, kal_uintptr n, char* out, kal_uintptr cap) {
    if (out && cap) for (kal_uintptr i = 0; i < n && i < cap; ++i) out[i] = v[i];
    return static_cast<kal_intptr>(n);
}
kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s && s[n]) ++n; return n; }

// A library loaded into a program of this system (okrun_open_library) was
// started by nothing this runner entered: its arguments and its name are the
// program's.
OKRUN_IMAGE_ABI kal_uintptr own_kal_env_arg_count(void) {
    if (!state().started) return kal_env_arg_count();
    return static_cast<kal_uintptr>(state().argc);
}
OKRUN_IMAGE_ABI kal_intptr own_kal_env_arg(kal_uintptr i, char* out, kal_uintptr cap) {
    if (!state().started) return kal_env_arg(i, out, cap);
    if (i >= static_cast<kal_uintptr>(state().argc)) return -kal_err_not_found;
    const char* a = state().argv[i];
    return give(a, length(a), out, cap);
}
OKRUN_IMAGE_ABI kal_intptr own_kal_env_image(char* out, kal_uintptr cap) {
    if (state().carried || !state().started) return kal_env_image(out, cap);
    return state().name ? give(state().name, length(state().name), out, cap) : -kal_err_not_found;
}
// The program that runs the image: the runner's own image, as the process's
// implementation names it (SPEC 12.3) --- which with the image's name starts
// the same program again; or the loader the runner was told of, through which
// it starts images as well (docs/names.md: the one beside a copy). Where the
// environment starts images itself there is none to name.
OKRUN_IMAGE_ABI kal_intptr own_kal_env_loader(char* out, kal_uintptr cap) {
    if (state().starts_images) return -kal_err_not_found;
    return state().loader ? give(state().loader, length(state().loader), out, cap) : kal_env_image(out, cap);
}

// THE LOADER'S OWN INTERFACES (SPEC 12.3, 0.2): openkal.prof and openkal.debug
// are answered here, and the word of interfaces states them beside the
// implementation's. The program's end is where a measurement writes what it
// measured, so `kal_exit' and `kal_abort' pass through here first. An image
// that ends the program ends it with its own tasks alone (0.7.1,
// src/waits.cpp); an abort ends it at once.
OKRUN_IMAGE_ABI kal_u64 own_kal_interfaces(void) { return own_interfaces(); }
OKRUN_IMAGE_ABI void own_kal_exit(int status) {
    profile_phase("exit");
    stop_watching();
    profile_finish();
    kal_exit(status);
}
OKRUN_IMAGE_ABI void own_kal_abort(const char* msg, kal_uintptr len) {
    profile_finish();
    kal_abort(msg, len);
}
#if OKRUN_HAS_PROCESS
// THE IMAGE TAKES THE REQUESTS TO END OVER (0.7). The runner took them where it
// entered the image (src/waits.cpp); from the image's first call they are the
// image's to act on, as they would have been had no runner taken them, and a
// request still writes the call each task waits in, before the image's word
// counts it.
OKRUN_IMAGE_ABI const kal_u32* own_kal_process_stop_requested(void) { return requests_taken(); }
// A START OF A PROGRAM (0.7.1): an image file is entered by a loader rather
// than handed to the system, which runs a file's bytes as its own program's
// (src/full/run.cpp, `start_program').
OKRUN_IMAGE_ABI int own_kal_process_spawn(const struct kal_spawn* how, const char* path, kal_uintptr path_len,
                                          const char** argv, const kal_uintptr* argv_lens, kal_uintptr argc,
                                          const char** envp, const kal_uintptr* envp_lens, kal_uintptr envc,
                                          const struct kal_spawn_streams* streams, struct kal_process* out) {
    return start_program(how, path, path_len, argv, argv_lens, argc, envp, envp_lens, envc, streams, out);
}
#endif
OKRUN_IMAGE_ABI int own_kal_prof_active(void) { return profile_active() ? 1 : 0; }
OKRUN_IMAGE_ABI int own_kal_prof_counter(const char* name, kal_uintptr len, const volatile kal_u64* cell) {
    return profile_counter(name, len, cell);
}
OKRUN_IMAGE_ABI void own_kal_prof_mark(const char* name, kal_uintptr len, int begin) {
    profile_mark(name, len, begin);
}
// AN ADDRESS NAMED: an image's from the symbol table of its file, which this
// runner read; any other --- the runner's own, the implementation's --- by the
// implementation (openkal 0.23).
OKRUN_IMAGE_ABI kal_intptr own_kal_debug_symbolize(kal_uintptr address, char* out, kal_uintptr cap,
                                                   kal_uintptr* start) {
    const kal_intptr n = symbolize(address, out, cap, start);
    return n >= 0 ? n : impl_debug_symbolize(address, out, cap, start);
}
// WHAT ENDS THE PROGRAM FOR A FAULT, AND WHAT SAMPLES AND TOUCHES, IS THE
// IMPLEMENTATION'S (openkal 0.23, SPEC 12.3): a fault, a timer and a page's
// first execution are the environment's to see, and this runner forwards. A
// measurement of this runner's own that samples or records touches holds them,
// and the program asking is told kal_err_again.
// AN INTERFACE'S PROPERTIES (openkal 0.27, one enquiry for every interface): the implementation's,
// for an interface this runner provides --- the loader's own two included --- and none for one it
// does not, or for a word that is not one position.
OKRUN_IMAGE_ABI kal_uintptr own_kal_props(kal_u64 iface) {
    if (iface == KAL_IFACE_PROF) return impl_prof_props();
    if (iface == KAL_IFACE_DEBUG) return impl_debug_props();
    if (iface == KAL_IFACE_SPACE) return space_props();
    if (iface == 0 || (iface & (iface - 1)) != 0 || (own_interfaces() & iface) == 0) return 0;
    return kal_props(iface);
}
OKRUN_IMAGE_ABI int own_kal_prof_sample_begin(kal_u32 per_second) {
    if (profile_samples()) return kal_err_again;
    return impl_prof_sample_begin(per_second);
}
OKRUN_IMAGE_ABI kal_intptr own_kal_prof_sample_take(kal_prof_sample* out, kal_uintptr count) {
    if (profile_samples()) return 0;
    return impl_prof_sample_take(out, count);
}
OKRUN_IMAGE_ABI int own_kal_prof_sample_end(void) {
    if (profile_samples()) return kal_err_invalid;
    return impl_prof_sample_end();
}
OKRUN_IMAGE_ABI int own_kal_prof_touch_begin(const void* at, kal_uintptr size) {
    if (profile_touches()) return kal_err_again;
    return impl_prof_touch_begin(at, size);
}
OKRUN_IMAGE_ABI kal_intptr own_kal_prof_touch_take(kal_uintptr* out, kal_uintptr count) {
    if (profile_touches()) return 0;
    return impl_prof_touch_take(out, count);
}
OKRUN_IMAGE_ABI int own_kal_prof_touch_end(void) {
    if (profile_touches()) return kal_err_invalid;
    return impl_prof_touch_end();
}

#define OKRUN_BIND(n, i)     { #n, reinterpret_cast<void*>(&in_convention<&::n>::call) },
#define OKRUN_OWN(n, i)      { #n, reinterpret_cast<void*>(&own_##n) },
#define OKRUN_CALLBACK(n, i) { #n, reinterpret_cast<void*>(&callback_##n) },
#define OKRUN_WAIT(n, i)     { #n, reinterpret_cast<void*>(&waited<&::n, i, false>::call) },
#define OKRUN_LATER(n, i)    { #n, reinterpret_cast<void*>(&in_convention<&later<&::n>::call>::call) },
#define OKRUN_LATER_LENGTH(n, i) { #n, reinterpret_cast<void*>(&in_convention<&later_length<&::n>::call>::call) },
// A name of an interface the implementation does not provide: listed, so that
// every name keeps its position, and bound to nothing.
#define OKRUN_ABSENT(n, i)   { #n, nullptr },
// A replaced name, bound to its adapter (superseded.h), presented and, where
// the call waits, recorded as any other.
#define OKRUN_ADAPT(n, i)      { #n, reinterpret_cast<void*>(&in_convention<&superseded::n>::call) },
#define OKRUN_ADAPT_WAIT(n, i) { #n, reinterpret_cast<void*>(&waited<&superseded::n, i, false>::call) },

// At namespace scope, so that it is made once at start and no guard is asked
// of a C++ run-time this library may be linked without.
const binding g_table[] = {
#include "surface.inc"
};

#undef OKRUN_BIND
#undef OKRUN_WAIT
#undef OKRUN_LATER
#undef OKRUN_LATER_LENGTH
#undef OKRUN_ADAPT
#undef OKRUN_ADAPT_WAIT
#define OKRUN_ADAPT(n, i)      { #n, reinterpret_cast<void*>(&counted<&superseded::n, i>::call) },
#define OKRUN_ADAPT_WAIT(n, i) { #n, reinterpret_cast<void*>(&waited<&superseded::n, i, true>::call) },
#define OKRUN_BIND(n, i)     { #n, reinterpret_cast<void*>(&counted<&::n, i>::call) },
#define OKRUN_WAIT(n, i)     { #n, reinterpret_cast<void*>(&waited<&::n, i, true>::call) },
#define OKRUN_LATER(n, i)    { #n, reinterpret_cast<void*>(&counted<&later<&::n>::call, i>::call) },
#define OKRUN_LATER_LENGTH(n, i) { #n, reinterpret_cast<void*>(&counted<&later_length<&::n>::call, i>::call) },
const binding g_counted[] = {
#include "surface.inc"
};
static_assert(sizeof g_table / sizeof g_table[0] <= kProfiledNames, "the call counts hold every name");

// openkal.space. A started context begins at an address in a copy of the
// space, not by a call, so the entry is passed as it is: the systems that
// provide the interface share the image's convention.
//
// Where the image took the requests to end over, the copy has to take them anew
// before the image goes on in it (src/waits.cpp, 0.10.11); what the entry is
// passed by lies on the caller's stack, which the copy has.
#if OKRUN_HAS_SPACE
struct copy_entry {
    void (*entry)(void*);
    void* arg;
};
void enter_copy(void* p) {
    const copy_entry e = *static_cast<copy_entry*>(p);
    watch_a_copy();
    e.entry(e.arg);
}
OKRUN_IMAGE_ABI int own_kal_space_start(void (*entry)(void*), void* arg, void* stack_top, struct kal_process* out) {
    if (!entry || !the_image_has_the_requests()) return kal_space_start(entry, arg, stack_top, out);
    copy_entry e{ entry, arg };
    return kal_space_start(&enter_copy, &e, stack_top, out);
}
#endif
#undef OKRUN_BIND
#undef OKRUN_OWN
#undef OKRUN_CALLBACK
#undef OKRUN_WAIT
#undef OKRUN_LATER
#define OKRUN_BIND(n, i)     { #n, reinterpret_cast<void*>(&in_convention<&::n>::call) },
#define OKRUN_OWN(n, i)      { #n, reinterpret_cast<void*>(&own_##n) },
#define OKRUN_CALLBACK(n, i) OKRUN_BIND(n, i)
#define OKRUN_WAIT(n, i)     OKRUN_BIND(n, i)
#define OKRUN_LATER(n, i)    OKRUN_BIND(n, i)
const binding g_space[] = {
#include "surface_space.inc"
};

}  // namespace

// WHAT THIS RUNNER PROVIDES (SPEC 12.3): the implementation's answer where this
// runner binds the interface, and the loader's own interfaces. An
// implementation that answers more than its manifest states is not trusted
// with a name the runner never bound.
// Position 20 (openkal.channel, 0.26.3 and 0.26.4) is equivalent to 11
// (clause 12.5): an image built then requires it, and asks for it.
kal_u64 own_interfaces() {
    const kal_u64 own = (kal_interfaces() & OKRUN_COMPILED_INTERFACES) | KAL_IFACE_PROF | KAL_IFACE_DEBUG;
    return own | ((own & KAL_IFACE_CONN) ? kal_u64{1} << 20 : 0);
}

kal_uintptr interface_props(kal_u64 iface) { return own_kal_props(iface); }

const binding* bindings(unsigned long& count) {
    count = sizeof g_table / sizeof g_table[0];
    return profile_calls() ? g_counted : g_table;
}

const binding* space_bindings(unsigned long& count) {
    count = sizeof g_space / sizeof g_space[0];
    return g_space;
}

#if OKRUN_HAS_SPACE
kal_uintptr space_props() { return kal_props(KAL_IFACE_SPACE); }
#else
kal_uintptr space_props() { return 0; }
#endif

}  // namespace okrun

// --- the names a runner binds, and a call's floating-point state: both runners' (0.6.3) ----

using namespace okrun;

extern "C" const char* const* okrun_names(unsigned long* count) {
    static const char* names[512];
    static unsigned long n = 0;
    if (n == 0) {
        unsigned long k = 0;
        const binding* t = bindings(k);
        for (unsigned long i = 0; i < k && n < 512; ++i) names[n++] = t[i].name;
        t = space_bindings(k);
        for (unsigned long i = 0; t && i < k && n < 512; ++i) names[n++] = t[i].name;
    }
    if (count) *count = n;
    return names;
}

// THE LEDGER (openkal clause 12.5), as build.mcpp read it.
extern "C" const okrun_name* okrun_ledger(unsigned long* count) {
    static const okrun_name ledger[] = {
#include "ledger.inc"
    };
    if (count) *count = sizeof ledger / sizeof ledger[0];
    return ledger;
}

// A NAME'S SLOT, from a hash under which no two of the surface's names share
// one (build.mcpp, 0.4): one name compared, where every name was.
#include "surface_hash.inc"

namespace {
// The binding of a name of the ledger's, bound or not; null for a name it does not hold.
const binding* find(const char* name) {
    unsigned h = 2166136261u ^ kResolveSeed;
    for (const char* c = name; *c; ++c) { h ^= static_cast<unsigned char>(*c); h *= 16777619u; }
    h ^= h >> 16;   // the high bits folded in, as build.mcpp folds them (0.7.6)
    const unsigned short slot = kResolveSlot[h % kResolveSlots];
    if (slot == 0) return nullptr;
    unsigned long n = 0;
    const unsigned long i = slot - 1u;
    const binding* t = i < kResolveMain ? bindings(n) : space_bindings(n);
    const unsigned long k = i < kResolveMain ? i : i - kResolveMain;
    if (!t || k >= n || !same(t[k].name, name)) return nullptr;
    return &t[k];
}
}  // namespace

namespace okrun {
bool ledger_holds(const char* name) { return find(name) != nullptr; }
}

extern "C" void* okrun_resolve(const char* name) {
    if (!name) return nullptr;
    if (name[0] == 'o') return operation(name);   // the loader's own (oki.h, src/images.cpp)
    const binding* b = name[0] == 'k' ? find(name) : nullptr;
    return b ? b->address : nullptr;
}

extern "C" unsigned long long okrun_call_enter(void) {
    if constexpr (kNative) native_call();
    return okrun_fp_enter();
}
extern "C" void okrun_call_leave(unsigned long long state) { okrun_fp_leave(state); }

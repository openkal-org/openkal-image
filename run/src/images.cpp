// THE IMAGES OF THE PROCESS, AS IT USES THEM (oki.h, 0.10). The table is the
// loader's (openkal-ld); what is here is a runner's: that one task at a time
// opens, starts or ends an image, that an image's functions are entered in its
// own convention, and the same operations offered to the images by name.
// Opening one asks where it is to be found, which is each runner's own answer
// (`open_image', full/run.cpp and core/run.cpp).
#include <openkal.h>
#include <okld.h>
#include <oki.h>
#include <oki_names.h>
#include <okrun.h>
#include "image_abi.h"
#include "runner.h"

namespace okrun {

namespace {

okld_module* module_of(oki_image* image) { return reinterpret_cast<okld_module*>(image); }
oki_image* image_of(okld_module* m) { return reinterpret_cast<oki_image*>(m); }
okld_module* or_program(oki_image* image) { return image ? module_of(image) : okld_program(); }

#if OKRUN_HAS_TASK
// Zero: no task's; one: a task's; two: a task's, and another waits for it.
kal_u32     g_taken = 0;
kal_uintptr g_task = 0;
unsigned    g_depth = 0;
#endif

// WHICH IMAGES ASKED TO BE TOLD OF A TASK'S END (`oki_at_end'): zero, none of them; else the one that did;
// one, more than one. A run-time ends what it keeps for the tasks it started itself, so a task only an
// image other than its own can have asked about is told of.
kal_uintptr g_asked = 0;
constexpr kal_uintptr kSeveral = 1;

void asked_of_tasks(okld_module* m) {
    const auto me = reinterpret_cast<kal_uintptr>(m);
    kal_uintptr none = 0;
    if (!__atomic_compare_exchange_n(&g_asked, &none, me, false, __ATOMIC_RELEASE, __ATOMIC_ACQUIRE) && none != me)
        __atomic_store_n(&g_asked, kSeveral, __ATOMIC_RELEASE);
}

}  // namespace

// AN INITIALISER OPENS WHAT IT NEEDS AND A FINALISER CLOSES WHAT IT OPENED, so
// the task that has it may take it again.
exclusive::exclusive() {
#if OKRUN_HAS_TASK
    const kal_uintptr me = kal_task_current();
    if (__atomic_load_n(&g_taken, __ATOMIC_ACQUIRE) != 0 && __atomic_load_n(&g_task, __ATOMIC_ACQUIRE) == me) { ++g_depth; return; }
    kal_u32 free = 0;
    if (!__atomic_compare_exchange_n(&g_taken, &free, 1u, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
        while (__atomic_exchange_n(&g_taken, 2u, __ATOMIC_ACQUIRE) != 0) kal_task_wait(&g_taken, 2u, 0);
    __atomic_store_n(&g_task, me, __ATOMIC_RELEASE);
    g_depth = 1;
#endif
}

exclusive::~exclusive() {
#if OKRUN_HAS_TASK
    if (--g_depth != 0) return;
    __atomic_store_n(&g_task, kal_uintptr{ 0 }, __ATOMIC_RELEASE);
    kal_uintptr woken = 0;
    if (__atomic_exchange_n(&g_taken, 0u, __ATOMIC_RELEASE) == 2) kal_task_wake(&g_taken, 1, &woken);
#endif
}

int announcing(const okrun_options* options) {
    if (options && options->debugger) return options->debugger;
    char stated[2];
    const kal_intptr n = kal_env_var("OKRUN_DEBUGGER", 14, stated, sizeof stated);
    if (n == 1) return stated[0] != '0';
    if constexpr (kNative) return native_traced() ? 2 : 0;
    return 0;
}

// An initialiser or finaliser, in the image's floating-point state and then the
// caller's again: a library's are called on a task of the program that opens it.
void call_image(void* fn, void*) {
    const unsigned long long state = okrun_fp_enter();
    reinterpret_cast<void (OKRUN_IMAGE_ABI*)()>(fn)();
    okrun_fp_leave(state);
}

// Each is held while it is told: what it destroys may have been the last to hold it.
void tell_ends(ended what) {
    okld_u64 before = ~0ull;
    while (okld_module* m = okld_hold_told(&before)) {
        const oki_ends* ends = okld_ends(m);
        if (void (*fn)() = !ends ? nullptr : what == ended::task ? ends->task : ends->program)
            call_image(reinterpret_cast<void*>(fn), nullptr);
        oki_close(image_of(m));
    }
}

void task_ends(oki_image* own) {
    const kal_uintptr asked = __atomic_load_n(&g_asked, __ATOMIC_ACQUIRE);
    if (asked && asked != reinterpret_cast<kal_uintptr>(own)) tell_ends(ended::task);
}

void let_go_here(oki_image* image) {
    if (image && !okld_let_go(module_of(image))) okld_let_go_later(module_of(image));
}

void end_images() {
    const exclusive only;
    tell_ends(ended::program);
    okld_finalise_all(&call_image, nullptr);
}

okld_module* opened(okld_module* m, unsigned flags) {
    if (flags & OKI_GLOBAL) okld_offer(m);
    if (!(flags & OKI_STOPPED)) okld_initialise(m, &call_image, nullptr);
    return m;
}

namespace {

// The images whose last holder went where they could not end (`let_go_here').
void end_what_is_left() {
    const exclusive only;
    okld_release_later(&call_image, nullptr);
}

int open_as(const char* name, const void* bytes, kal_uintptr size, unsigned flags, oki_image** out,
            char* why, kal_uintptr cap) {
    constexpr unsigned known = OKI_STOPPED | OKI_GLOBAL | OKI_HELD;
    if (cap) why[0] = 0;
    okld_module* m = nullptr;
    end_what_is_left();
    if (!name || (flags & ~known)) say(why, cap, name ? "a flag this loader does not know" : "an image is opened by a name");
    else m = open_image(name, bytes, size, nullptr, flags, why, cap);
    if (m) *out = image_of(m);
    return m ? 0 : -1;
}

}  // namespace
}  // namespace okrun

using namespace okrun;

// --- as a program of this system calls them -----------------------------------------

extern "C" int oki_open(const char* name, unsigned flags, oki_image** out, char* why, kal_uintptr cap) {
    return open_as(name, nullptr, 0, flags, out, why, cap);
}
extern "C" int oki_open_bytes(const void* bytes, kal_uintptr size, const char* name, unsigned flags, oki_image** out,
                              char* why, kal_uintptr cap) {
    return open_as(name, bytes, size, flags, out, why, cap);
}
extern "C" void oki_start(oki_image* image) {
    const exclusive only;
    okld_initialise(module_of(image), &call_image, nullptr);
}
extern "C" void oki_hold(oki_image* image) { if (image) okld_hold(module_of(image)); }
extern "C" void oki_close(oki_image* image) {
    if (!image) return;
    // Windows tells of a thread's end while no other thread can begin or end, and whoever has the
    // images may be waiting for one that does.
    if constexpr (kNative) if (native_may_not_wait()) { let_go_here(image); return; }
    // One holder of several goes without waiting for whoever opens or ends one.
    if (okld_let_go(module_of(image))) return;
    const exclusive only;
    okld_release(module_of(image), &call_image, nullptr);
    okld_release_later(&call_image, nullptr);
}
extern "C" void oki_at_end(const oki_ends* ends) {
    okld_module* m = okld_containing(ends);
    if (!m) return;
    okld_at_end(m, ends);
    if (ends && ends->task) asked_of_tasks(m);
}
extern "C" void oki_exit(int status) {
    // A program of this system ends itself, and its images with it (native.cpp).
    if constexpr (kNative) if (!state().started) native_exit(status);
    end_images();
    stop_watching();
    profile_finish();
    kal_exit(status);
}
extern "C" void* oki_symbol(oki_image* image, const char* name) {
    okld_module* m = or_program(image);
    return m && name ? okld_symbol(m, name) : nullptr;
}
extern "C" void* oki_find(oki_image* image, const char* name) { return name ? okld_find(module_of(image), name) : nullptr; }
extern "C" oki_image* oki_needed(oki_image* image, kal_uintptr index) {
    okld_module* m = or_program(image);
    return m ? image_of(okld_needed(m, index)) : nullptr;
}
extern "C" oki_image* oki_containing(const void* address) { return image_of(okld_containing(address)); }
extern "C" const char* oki_name(oki_image* image) {
    okld_module* m = or_program(image);
    return m ? okld_name(m) : nullptr;
}
extern "C" void* oki_base(oki_image* image) {
    okld_module* m = or_program(image);
    return m ? okld_base(m) : nullptr;
}
extern "C" int oki_each(int (*each)(const oki_entry*, void*), void* ctx) { return okld_each(each, ctx); }

// The names a program of this system called a library's before (okrun.h).
extern "C" void* okrun_symbol(okrun_library* lib, const char* name) {
    return lib && name ? okld_symbol(reinterpret_cast<okld_module*>(lib), name) : nullptr;
}
extern "C" void* okrun_find(okrun_library* lib, const char* name) {
    return lib && name ? okld_find(reinterpret_cast<okld_module*>(lib), name) : nullptr;
}
extern "C" int okrun_in_image(const void* address) { return okld_containing(address) != nullptr; }
extern "C" void okrun_close(okrun_library* lib) { oki_close(reinterpret_cast<oki_image*>(lib)); }

// --- as an image calls them -----------------------------------------------------------

namespace okrun {
namespace {

// Each in the image's convention; a function the image gives is entered in it too.
template <auto F> struct offered : in_convention<F> {};

using image_each = int (OKRUN_IMAGE_ABI*)(const oki_entry*, void*);
struct each_of { image_each each; void* ctx; };
template <> struct offered<&::oki_each> {
    OKRUN_IMAGE_ABI static int call(image_each each, void* ctx) {
        each_of of{ each, ctx };
        return ::oki_each([](const oki_entry* e, void* c) { auto* of = static_cast<each_of*>(c); return of->each(e, of->ctx); }, &of);
    }
};

// WHO CLOSES THE IMAGE IT RUNS IN IS RETURNED TO: a C++ run-time that is the image's own and has released the
// last exception of it, a plugin that has done what it was opened for. It ends with the next one opened or closed.
template <> struct offered<&::oki_close> {
    OKRUN_IMAGE_ABI static void call(oki_image* image) {
        if (image && ::oki_containing(__builtin_return_address(0)) == image) let_go_here(image);
        else ::oki_close(image);
    }
};

const binding g_operations[] = {
#define NAME(n) { #n, reinterpret_cast<void*>(&offered<&::n>::call) },
    OKI_NAMES(NAME)
#undef NAME
};

}  // namespace

const binding* operations(unsigned long& count) {
    count = sizeof g_operations / sizeof g_operations[0];
    return g_operations;
}

void* operation(const char* name) {
    for (const binding& b : g_operations) if (same(b.name, name)) return b.address;
    return nullptr;
}

}  // namespace okrun

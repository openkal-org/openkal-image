// The images of the process: who holds each, how it ends, how they are walked.
#include <okld.h>
#include <oki.h>
#include "module.h"

using namespace okld;

namespace {

okld_module* g_first = nullptr;      // in the order they came
okld_module* g_program = nullptr;
elf::u64     g_arrived = 0, g_left = 0;
elf::u64     g_order = 0;            // the images started so far
// AN IMAGE THAT LEAVES WHILE THE TABLE IS WALKED IS TAKEN DOWN WHEN THE WALK
// ENDS. A walk calls its caller for each image --- an unwinder reads the tables
// of each --- so it cannot hold the lock, and the image it was given may leave
// meanwhile. No one waits for anyone, so a walk may itself close the last hold.
int          g_walks = 0;
okld_module* g_gone = nullptr;
volatile int g_lock = 0;

const char* last_part(const char* s) {
    const char* p = s;
    for (; *s; ++s) if (*s == '/' || *s == '\\') p = s + 1;
    return p;
}

bool answers_to(const okld_module* m, const char* name) {
    return m->soname ? equal(m->soname, name) : m->name && equal(last_part(m->name), last_part(name));
}

void take_down(okld_module* m) {
    if (m->host->leaves) m->host->leaves(m, m->host->ctx);
    withdraw(m);
    discard(m);
}

void leave_table(okld_module* m) {
    lock();
    for (okld_module** p = &g_first; *p; p = &(*p)->next)
        if (*p == m) { __atomic_store_n(p, m->next, __ATOMIC_RELEASE); ++g_left; break; }
    if (g_program == m) g_program = nullptr;
    unlock();
}

// Out of memory, now or by the last walk that may be looking at it.
void leave_memory(okld_module* m) {
    lock();
    const bool walked = g_walks != 0;
    if (walked) { m->gone = g_gone; g_gone = m; }
    unlock();
    if (!walked) take_down(m);
}

struct walk {
    walk() { lock(); ++g_walks; unlock(); }
    walk(const walk&) = delete;
    walk& operator=(const walk&) = delete;
    ~walk() {
        lock();
        okld_module* gone = --g_walks == 0 ? g_gone : nullptr;
        if (gone) g_gone = nullptr;
        unlock();
        while (gone) { okld_module* m = gone; gone = m->gone; take_down(m); }
    }
};
okld_module* first() { return __atomic_load_n(&g_first, __ATOMIC_ACQUIRE); }
okld_module* after(okld_module* m) { return __atomic_load_n(&m->next, __ATOMIC_ACQUIRE); }

void run_init(okld_module* m, enter call, void* ctx) {
    // Once, whoever asks: the program's own run while its tasks open images.
    if (__atomic_exchange_n(&m->initialised, true, __ATOMIC_ACQ_REL)) return;
    for (okld_size k = 1; k <= m->needed_count; ++k) run_init(m->scope[k], call, ctx);
    for (okld_size k = 0; k < m->bound_count; ++k) run_init(m->bound[k], call, ctx);
    m->order = __atomic_add_fetch(&g_order, 1, __ATOMIC_ACQ_REL);
    if (m->init) call(m->base + m->init, ctx);
    const auto* arr = reinterpret_cast<void* const*>(m->base + m->init_array);
    for (elf::u64 k = 0; m->init_array && k < m->init_arraysz / sizeof(void*); ++k)
        if (arr[k] && arr[k] != reinterpret_cast<void*>(~0ull)) call(arr[k], ctx);
}

// The finalisers of one image; those of what it needs are theirs.
void run_fini(okld_module* m, enter call, void* ctx) {
    if (!m->initialised || __atomic_exchange_n(&m->finalised, true, __ATOMIC_ACQ_REL)) return;
    const auto* arr = reinterpret_cast<void* const*>(m->base + m->fini_array);
    for (elf::u64 k = m->fini_array ? m->fini_arraysz / sizeof(void*) : 0; k > 0; --k)
        if (arr[k - 1] && arr[k - 1] != reinterpret_cast<void*>(~0ull)) call(arr[k - 1], ctx);
    if (m->fini) call(m->base + m->fini, ctx);
}

void* find_in(const okld_module* m, const char* name) {
    for (okld_size k = 0; k < m->scope_count; ++k)
        if (void* p = lookup(m->scope[k], name)) return p;
    return nullptr;
}

// One that is ending, or has, is no longer there to be held (under the lock).
bool there(const okld_module* m) { return !m->ending && !m->finalised; }

template <class F>
okld_module* hold_first(F&& is) {
    lock();
    okld_module* m = g_first;
    while (m && (!there(m) || !is(m))) m = m->next;
    if (m) __atomic_add_fetch(&m->references, 1, __ATOMIC_ACQ_REL);
    unlock();
    return m;
}

}  // namespace

namespace okld {

void lock() { while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) {} }
void unlock() { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); }

void enter_table(okld_module* m) {
    lock();
    okld_module** last = &g_first;
    while (*last) last = &(*last)->next;
    __atomic_store_n(last, m, __ATOMIC_RELEASE);
    ++g_arrived;
    unlock();
}

okld_module* hold_named(const char* name) {
    return hold_first([&](const okld_module* m) { return answers_to(m, name); });
}
okld_module* hold_content(const content& c) {
    return hold_first([&](const okld_module* m) { return m->contains == c; });
}

void* find_offered(const char* name, okld_module** of) {
    if (g_program) if (void* p = find_in(g_program, name)) return p;
    const walk w;
    for (okld_module* m = first(); m; m = after(m)) {
        void* const p = m->global ? find_in(m, name) : nullptr;
        if (!p) continue;
        lock();
        const bool offers = there(m);
        if (offers && of) { __atomic_add_fetch(&m->references, 1, __ATOMIC_ACQ_REL); *of = m; }
        unlock();
        if (offers) return p;
    }
    return nullptr;
}

}  // namespace okld

extern "C" void okld_set_program(okld_module* m) { g_program = m; }
extern "C" okld_module* okld_program(void) { return g_program; }
extern "C" void okld_offer(okld_module* m) { m->global = true; }

extern "C" okld_module* okld_hold_named(const char* name) { return name ? hold_named(name) : nullptr; }
extern "C" okld_module* okld_hold_content(const void* bytes, okld_size n) {
    view v;
    char why[8];
    return open(bytes, n, v, why, sizeof why) ? hold_content(content_of(v)) : nullptr;
}
extern "C" int okld_is(const okld_module* m, const void* bytes, okld_size n) {
    view v;
    char why[8];
    return open(bytes, n, v, why, sizeof why) && (!m->contains.known() || m->contains == content_of(v));
}

extern "C" void okld_initialise(okld_module* m, enter call, void* ctx) { run_init(m, call, ctx); }

extern "C" void okld_finalise(okld_module* m, enter call, void* ctx) {
    if (__atomic_load_n(&m->references, __ATOMIC_ACQUIRE) > 1 || m->finalised || !m->initialised) return;
    run_fini(m, call, ctx);
    for (okld_size k = m->bound_count; k > 0; --k) okld_finalise(m->bound[k - 1], call, ctx);
    for (okld_size k = m->needed_count; k > 0; --k) okld_finalise(m->scope[k], call, ctx);
}

extern "C" void okld_finalise_all(enter call, void* ctx) {
    for (;;) {
        // Held while its finalisers run, whoever else closes it.
        lock();
        okld_module* last = nullptr;
        for (okld_module* m = g_first; m; m = m->next)
            if (m->initialised && !m->finalised && (!last || m->order > last->order)) last = m;
        if (last) __atomic_add_fetch(&last->references, 1, __ATOMIC_ACQ_REL);
        unlock();
        if (!last) return;
        run_fini(last, call, ctx);
        okld_release(last, call, ctx);
    }
}

extern "C" void okld_hold(okld_module* m) { __atomic_add_fetch(&m->references, 1, __ATOMIC_ACQ_REL); }

extern "C" int okld_let_go(okld_module* m) {
    int held = __atomic_load_n(&m->references, __ATOMIC_ACQUIRE);
    while (held > 1)
        if (__atomic_compare_exchange_n(&m->references, &held, held - 1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 1;
    return 0;
}

// THE LAST HOLDER GOES AND THE IMAGE IS ENDING IN ONE STEP, as another task may
// be looking for an image to hold. What a finaliser of an image takes and lets go
// again is not its end a second time: whoever is ending it goes on.
static bool begins_to_end(okld_module* m) {
    lock();
    const bool last = __atomic_sub_fetch(&m->references, 1, __ATOMIC_ACQ_REL) == 0 && !m->ending;
    if (last) m->ending = true;
    unlock();
    return last;
}

// SOMETHING ITS FINALISERS LEFT RUNNING STILL HOLDS IT --- a task they started, an
// exception they kept: its code stays, and it leaves with that.
static bool is_kept(okld_module* m) {
    lock();
    const bool kept = __atomic_load_n(&m->references, __ATOMIC_ACQUIRE) > 0;
    if (kept) m->ending = false;
    unlock();
    return kept;
}

extern "C" void okld_release(okld_module* m, enter call, void* ctx) {
    if (!m || !begins_to_end(m)) return;
    if (call) run_fini(m, call, ctx);
    if (is_kept(m)) return;
    leave_table(m);
    for (okld_size k = m->bound_count; k > 0; --k) okld_release(m->bound[k - 1], call, ctx);
    for (okld_size k = m->needed_count; k > 0; --k) okld_release(m->scope[k], call, ctx);
    leave_memory(m);
}

extern "C" void okld_unload(okld_module* m) { okld_release(m, nullptr, nullptr); }

extern "C" void okld_let_go_later(okld_module* m) { __atomic_store_n(&m->later, true, __ATOMIC_RELEASE); }

extern "C" void okld_release_later(enter call, void* ctx) {
    for (;;) {
        lock();
        okld_module* m = g_first;
        while (m && !m->later) m = m->next;
        if (m) m->later = false;
        unlock();
        if (!m) return;
        okld_release(m, call, ctx);
    }
}

// --- who asked to be told -------------------------------------------------------------

extern "C" void okld_at_end(okld_module* m, const oki_ends* ends) { __atomic_store_n(&m->ends, ends, __ATOMIC_RELEASE); }
extern "C" const oki_ends* okld_ends(okld_module* m) { return __atomic_load_n(&m->ends, __ATOMIC_ACQUIRE); }

extern "C" okld_module* okld_hold_told(okld_u64* before) {
    lock();
    okld_module* last = nullptr;
    for (okld_module* m = g_first; m; m = m->next)
        if (m->ends && !m->ending && !m->finalised && m->order < *before && (!last || m->order > last->order)) last = m;
    if (last) {
        __atomic_add_fetch(&last->references, 1, __ATOMIC_ACQ_REL);
        *before = last->order;
    }
    unlock();
    return last;
}

// --- walking ------------------------------------------------------------------------

extern "C" int okld_each(int (*each)(const oki_entry*, void*), void* ctx) {
    const walk w;
    lock();
    const elf::u64 arrived = g_arrived, left = g_left;
    okld_module* const program = g_program;
    unlock();
    auto one = [&](okld_module* m) {
        const oki_entry e{ sizeof e, reinterpret_cast<oki_image*>(m), m->base, m->phdr, m->phnum,
                           m == program ? OKI_IS_PROGRAM : 0u, m->name, arrived, left };
        return each(&e, ctx);
    };
    if (program) if (const int r = one(program)) return r;
    for (okld_module* m = first(); m; m = after(m))
        if (m != program) if (const int r = one(m)) return r;
    return 0;
}

extern "C" int okld_iterate(int (*each)(void*, const void*, okld_u32, const char*, void*), void* ctx) {
    const walk w;
    for (okld_module* m = first(); m; m = after(m))
        if (const int r = each(m->base, m->phdr, m->phnum, m->name, ctx)) return r;
    return 0;
}

extern "C" okld_module* okld_containing(const void* address) {
    const auto* a = static_cast<const unsigned char*>(address);
    lock();
    okld_module* m = g_first;
    while (m && !(a >= m->base && a < m->base + m->span)) m = m->next;
    unlock();
    return m;
}

/* A run-time, as the loader sees one (oki.h): a record of each task that called it, made at the
 * first call and released when it is told that the task ends; something registered to run at the end;
 * and what was written, kept until its own end as a C library's stream keeps it. */
#include "image.h"

struct record { struct record* next; kal_uintptr task; };
enum { RECORD = 4096 };             /* touched whole, so that one that stays is seen */
static struct record* g_records;
static int g_here, g_ended;
static char g_kept[1024];
static kal_uintptr g_length;

static int g_lock;
static void lock(void) { while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) kal_task_yield(); }
static void unlock(void) { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); }

EXPORT int rt_here(void) {
    const kal_uintptr me = kal_task_current();
    lock();
    struct record* r = g_records;
    while (r && r->task != me) r = r->next;
    if (!r && (r = kal_alloc(RECORD, 16))) {
        for (int i = 0; i < RECORD; ++i) ((volatile char*)r)[i] = 1;
        r->task = me;
        r->next = g_records;
        g_records = r;
        ++g_here;
    }
    unlock();
    return r ? 0 : -1;
}
EXPORT int rt_records(void) { return __atomic_load_n(&g_here, __ATOMIC_ACQUIRE); }
EXPORT int rt_ended(void) { return __atomic_load_n(&g_ended, __ATOMIC_ACQUIRE); }

EXPORT void rt_keep(const char* s) {
    lock();
    while (*s && g_length < sizeof g_kept) g_kept[g_length++] = *s++;
    unlock();
}

/* A task that never called is no error: there is nothing of it here. */
EXPORT void okrt_thread_end(void) {
    const kal_uintptr me = kal_task_current();
    lock();
    struct record** at = &g_records;
    while (*at && (*at)->task != me) at = &(*at)->next;
    struct record* r = *at;
    if (r) { *at = r->next; --g_here; ++g_ended; }
    unlock();
    if (r) kal_free(r, RECORD, 16);
}
EXPORT void okrt_end(void) {
    static int once;
    if (g_length && !__atomic_exchange_n(&once, 1, __ATOMIC_ACQ_REL)) line("what was registered runs");
}

__attribute__((destructor)) static void ends(void) {
    if (g_length) kal_stream_write(kal_stdout(), g_kept, g_length);
    line("the run-time ends");
}

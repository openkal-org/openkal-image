/* An image with a run-time of its own: it keeps a thing for each task that uses it, which holds the image
 * until the task ends, as a C++ run-time keeps a thread-local object. The end of a task it did not start is
 * one it cannot see, so it asks to be told (oki.h, `oki_at_end'). One task at a time is enough here. */
#include "oktest.h"

static kal_uintptr g_task;
static int g_kept;

static struct oki_image* itself(void) { return oki_containing((const void*)&g_kept); }

static void task_ends(void) {
    if (!g_kept || g_task != kal_task_current()) return;
    g_kept = 0;
    line("own: what it kept for the task ended");
    oki_close(itself());
}

static const struct oki_ends ends = { sizeof ends, task_ends, 0 };

EXPORT int own_use(void) {
    if (!g_kept) {
        g_task = kal_task_current();
        g_kept = 1;
        oki_hold(itself());
    }
    return 5;
}

__attribute__((constructor)) static void begin(void) { oki_at_end(&ends); }
__attribute__((destructor)) static void end(void) { line("own: ended"); }

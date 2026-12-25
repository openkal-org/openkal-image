/* Opens the image its first argument names and calls the function its second
 * names; started again and again, it is how a check asks what one opening does.
 *
 *   opens <image> <function> [end | twice | often | left | task]
 *
 * `end' ends every image before the program ends itself, `twice' opens it a
 * second time under another holder, `often' opens and closes it a thousand
 * times and writes what the process grew by, `left' asks whether it is there
 * still, for a function that closed the image it is in, `task' calls the
 * function on a task of its own, lets the image go and asks the same. */
#include "oktest.h"
#include <openkal/abort.h>
#include <openkal/process.h>
#include <openkal/task.h>

EXPORT int whoami(void) { return 1; }
EXPORT int app_service(int n) { return n + 100; }

static char image[1024], function[256], how[64];
static int argument(int i, char* out, kal_uintptr cap) {
    const kal_intptr n = kal_env_arg(i, out, cap - 1);
    out[n > 0 && n < (kal_intptr)cap ? n : 0] = 0;
    return n > 0;
}
static void number(const char* before, long long v) {
    char text[64];
    int n = 0;
    put(before);
    if (v < 0) { text[n++] = '-'; v = -v; }
    char digits[24];
    int d = 0;
    do { digits[d++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (d) text[n++] = digits[--d];
    text[n] = 0;
    line(text);
}

/* What the program holds in memory, where the system says. */
static long long held(void) {
    struct kal_process self;
    struct kal_program_info info = { .self_size = sizeof info };
    if (kal_process_self(&self) != kal_ok) return 0;
    const int e = kal_process_info(self, KAL_PINFO_MEMORY, &info);
    kal_close((struct kal_handle){ KAL_KIND_PROCESS, self.h });
    return e == kal_ok && (info.present & KAL_PINFO_MEMORY) ? (long long)info.memory_bytes : 0;
}

/* What the function answered on the task. */
static int answered;
static void call_it(void* f) { answered = ((int (*)(void))f)(); }

EXPORT int ok_main(void) {
    if (!argument(1, image, sizeof image) || !argument(2, function, sizeof function)) { line("opens <image> <function> [end | twice | often | left | task]"); return 2; }
    argument(3, how, sizeof how);
    struct oki_image *m = 0, *again = 0;
    char why[512];
    if (oki_open(image, 0, &m, why, sizeof why) != 0) { line(why); return 1; }
    int (*f)(void) = (int (*)(void))oki_symbol(m, function);
    if (!f) { line("it has no such function"); return 1; }
    if (same(how, "task")) {
        struct kal_task task;
        if (kal_task_start(&call_it, (void*)f, &task) != kal_ok) { line("no task was started"); return 1; }
        kal_task_join(task);
        number("answers ", answered);
        oki_close(m);
        line(oki_open(image, OKI_HELD, &again, why, sizeof why) != 0 ? "and is gone" : "AND IS THERE");
        return 0;
    }
    number("answers ", f());
    if (same(how, "twice")) {
        if (oki_open(image, 0, &again, why, sizeof why) != 0) { line(why); return 1; }
        line(again == m ? "the same image" : "another image");
        oki_close(again);
        number("still answers ", f());
    }
    if (same(how, "often")) {
        /* The first rounds take what the environment keeps for the next. */
        long long before = 0;
        for (int i = 0; i < 1100; ++i) {
            if (i == 100) before = held();
            oki_close(m);
            if (oki_open(image, 0, &m, why, sizeof why) != 0) { line(why); return 1; }
        }
        const long long grew = (held() - before) / 1024;
        line(grew < 256 ? "a thousand openings kept nothing" : "a thousand openings kept memory");
        if (grew >= 256) number("KiB ", grew);
    }
    if (same(how, "left"))
        line(oki_open(image, OKI_HELD, &again, why, sizeof why) != 0 ? "and is gone" : "AND IS THERE");
    if (same(how, "end")) {
        line("ending");
        oki_exit(4);
        line("THE PROGRAM GOES ON");
    }
    return 0;
}

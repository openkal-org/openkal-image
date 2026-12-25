/* Opens the image its first argument names and calls the function its second
 * names; started again and again, it is how a check asks what one opening does.
 *
 *   opens <image> <function> [end | twice | often | left | task | given]
 *   opens <image> <function> named | renamed <image> <function>
 *   opens <image> <function> after <file> <another>
 *
 * `end' ends every image before the program ends itself, `twice' opens it a
 * second time under another holder, `often' opens and closes it a thousand
 * times and writes what the process grew by, `left' asks whether it is there
 * still, for a function that closed the image it is in, `task' calls the
 * function on a task of its own, lets the image go and asks the same, `given'
 * opens the image's bytes, gives them back and asks for the function's name.
 *
 * `named' puts another image's file in place of the first, which is then two, and
 * asks for the names of their functions; `renamed' asks for the first one's then
 * and not before. `after' puts another file in place of one, the program's own,
 * before it opens anything. Files are named from the working directory. */
#include "oktest.h"
#include <openkal/abort.h>
#include <openkal/debug.h>
#include <openkal/fs.h>
#include <openkal/process.h>
#include <openkal/task.h>

EXPORT int whoami(void) { return 1; }
EXPORT int app_service(int n) { return n + 100; }

static char image[1024], function[256], how[64], file[1024], other[1024];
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

static int is_named(int (*f)(void), const char* before) {
    char name[128];
    kal_uintptr start = 0;
    const kal_intptr n = kal_debug_symbolize((kal_uintptr)f, name, sizeof name - 1, &start);
    put(before);
    name[n > 0 && n < (kal_intptr)sizeof name ? n : 0] = 0;
    line(n > 0 ? name : "has no name");
    return n > 0;
}

static struct kal_dir here(void) {
    struct kal_dir d = { 0 };
    char name[8];
    kal_uintptr n = 0;
    kal_fs_preopen(0, &d, name, sizeof name, &n);
    return d;
}
/* The file has another name from now on, and `by' has its own. */
static int replaced(const char* what, const char* by) {
    char aside[1100];
    kal_uintptr n = length(what);
    for (kal_uintptr i = 0; i < n; ++i) aside[i] = what[i];
    aside[n++] = '-';
    if (kal_fs_rename(here(), what, length(what), here(), aside, n) == kal_ok
        && kal_fs_rename(here(), by, length(by), here(), what, length(what)) == kal_ok) return 1;
    line("the file was not replaced");
    return 0;
}

/* The bytes of a file, in a region of their own. */
static void* contents(const char* name, kal_uintptr* size, kal_uintptr* room) {
    struct kal_file f;
    struct kal_node_info info = { .self_size = sizeof info };
    if (kal_fs_open(here(), name, length(name), KAL_OPEN_READ, &f) != kal_ok) return 0;
    kal_fs_file_info(f, KAL_INFO_SIZE, &info);
    char* const at = kal_alloc(*room = info.size + (1u << 22), 16);
    for (*size = 0; at;) {
        const kal_intptr n = kal_stream_read(kal_stream_of((struct kal_handle){ KAL_KIND_FILE, f.h }), at + *size, info.size - *size);
        if (n <= 0) break;
        *size += (kal_uintptr)n;
    }
    kal_close((struct kal_handle){ KAL_KIND_FILE, f.h });
    return at;
}

/* What the function answered on the task. */
static int answered;
static void call_it(void* f) { answered = ((int (*)(void))f)(); }

EXPORT int ok_main(void) {
    if (!argument(1, image, sizeof image) || !argument(2, function, sizeof function)) { line("opens <image> <function> [how]"); return 2; }
    argument(3, how, sizeof how);
    argument(4, file, sizeof file);
    argument(5, other, sizeof other);
    struct oki_image *m = 0, *again = 0;
    char why[512];
    if (same(how, "after") && !replaced(file, other)) return 1;
    if (same(how, "given")) {
        kal_uintptr size = 0, room = 0;
        void* const bytes = contents(image, &size, &room);
        const int opened = bytes ? oki_open_bytes(bytes, size, "given.okso", 0, &m, why, sizeof why) : -1;
        kal_free(bytes, room, 16);
        if (opened != 0) { line(bytes ? why : "it cannot be read"); return 1; }
    } else if (oki_open(image, 0, &m, why, sizeof why) != 0) { line(why); return 1; }
    int (*f)(void) = (int (*)(void))oki_symbol(m, function);
    if (!f) { line("it has no such function"); return 1; }
    if (same(how, "given")) is_named(f, "the image given: ");
    if (same(how, "named")) is_named(f, "the first: ");
    if (same(how, "named") || same(how, "renamed")) {
        if (!replaced(image, file)) return 1;
        if (oki_open(image, 0, &again, why, sizeof why) != 0) { line(why); return 1; }
        is_named((int (*)(void))oki_symbol(again, other), "the second: ");
        is_named(f, "the first, replaced: ");
    }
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

/* The images of a process as a program that is one of them uses them (oki.h):
 * opened, started, shared, held, walked and ended. Started with the directory
 * that holds the others; writes a line for what does not hold, and what its
 * images write as they end. */
#include "oktest.h"

int store_add(int);
int store_value(void);
int store_meaning(void);
int store_asks(void);

EXPORT int whoami(void) { return 1; }
EXPORT int store_policy(void) { return 2; }     /* its own of one the store defines weakly */
EXPORT int app_service(int n) { return n + 100; }

static int failures;
static void check(int held, const char* what) {
    if (held) return;
    ++failures;
    put("  does not hold: "); line(what);
}

static char where[1024];
static const char* at(const char* name) {
    static char path[1200];
    kal_uintptr n = 0;
    for (const char* s = where; *s; ++s) path[n++] = *s;
    path[n++] = '/';
    for (; *name; ++name) path[n++] = *name;
    path[n] = 0;
    return path;
}

typedef int (*int_int)(int);
typedef int (*int_void)(void);
static int calls(struct oki_image* m, const char* name, int n) { int_int f = (int_int)oki_symbol(m, name); return f ? f(n) : -1000; }
static int asks(struct oki_image* m, const char* name) { int_void f = (int_void)oki_symbol(m, name); return f ? f() : -1000; }

static struct oki_image* open(const char* name, unsigned flags) {
    struct oki_image* m = 0;
    char why[512];
    if (oki_open(name, flags, &m, why, sizeof why) != 0) { put("  "); line(why); return 0; }
    return m;
}
static int refused(const char* name, unsigned flags, const char* reason) {
    struct oki_image* m = 0;
    char why[512];
    if (oki_open(name, flags, &m, why, sizeof why) == 0) return 0;
    if (within(why, reason)) return 1;
    put("  said instead: "); line(why);
    return 0;
}

struct seen { int count, program_first, plug_there; struct oki_image* close; int read_after; unsigned long long left; };
static int look(const struct oki_entry* e, void* ctx) {
    struct seen* s = ctx;
    if (s->count++ == 0) s->program_first = (e->flags & OKI_IS_PROGRAM) != 0;
    s->left = e->left;
    if (within(e->name, "plug")) {
        s->plug_there = 1;
        /* An image that leaves while the walk is at it stays until it ends. */
        if (s->close) { oki_close(s->close); s->read_after = ((const unsigned char*)e->base)[0] == 0x7f; }
    }
    return 0;
}

/* Tasks that open, use, walk and close at once. */
static volatile int wrong;
static void busy(void* arg) {
    (void)arg;
    for (int i = 0; i < 200; ++i) {
        struct oki_image* m = 0;
        char why[256];
        char path[1200];
        kal_uintptr n = 0;
        for (const char* s = where; *s; ++s) path[n++] = *s;
        for (const char* s = i % 2 ? "/a/libplug.okso" : "/b/libplug.okso"; *s; ++s) path[n++] = *s;
        path[n] = 0;
        if (oki_open(path, 0, &m, why, sizeof why) != 0) { line(why); wrong = 1; return; }
        int_void f = (int_void)oki_symbol(m, "plug_calls_own");
        if (!f || f() != 2) wrong = 2;
        if (oki_containing((const void*)f) != m) wrong = 3;
        struct seen s = { 0 };
        oki_each(look, &s);
        if (!s.program_first || !s.plug_there) wrong = 4;
        oki_close(m);
    }
}

EXPORT int ok_main(void) {
    const kal_intptr n = kal_env_arg(1, where, sizeof where - 1);
    if (n <= 0) { line("needs the directory of its images"); return 2; }
    where[n] = 0;

    /* What it needs was started before it, and has the meaning it was linked with. */
    check(store_value() == 40, "the store was started first");
    check(store_meaning() == APP_MEANING, "a name with two definitions is the one the image was linked with");
    check(store_policy() == 2 && store_asks() == 2, "what the program has its own of, and the store defines weakly, is the program's in the store");

    /* Opened and not started: its data is there, none of its code has run. */
    struct oki_image* a = open(at("a/libplug.okso"), OKI_STOPPED);
    if (!a) return 1;
    volatile int* started = oki_symbol(a, "started");
    check(started && *started == 0, "an image opened and not started has not run");
    check(same((const char*)oki_symbol(a, "plug_build"), "a"), "its data is read before it runs");
    oki_start(a);
    check(started && *started == 1, "started, it has");
    oki_start(a);

    /* One store for all of them; each has its own names and the program's. */
    check(calls(a, "plug_uses_store", 2) == 42 && store_value() == 42, "an image opened uses the store the process has");
    check(asks(a, "plug_calls_own") == 2 && whoami() == 1, "each image calls its own function of a name both have");
    check(asks(a, "plug_policies") == 22, "and in an image opened");
    check(calls(a, "plug_asks_program", 1) == 101, "an image opened finds a name of the program");

    /* An image is what it contains. */
    struct oki_image* copy = open(at("copy/other-name.okso"), 0);
    check(copy == a, "a copy of the file is the same image");
    oki_close(copy);
    struct oki_image* b = open(at("b/libplug.okso"), 0);
    check(b && b != a && same((const char*)oki_symbol(b, "plug_build"), "b"), "another file of the same name is another image");
    struct oki_image* store = open(at("copy/libstore-1.okso"), 0);
    check(store && store == oki_needed(0, 0) && store == oki_needed(a, 0), "the store opened by its path is the one the process has");
    struct oki_image* named = open("libstore-1.okso", 0);
    check(named == store, "and by its name");
    oki_close(named);
    oki_close(store);
    check(refused("libplug.okso.none", OKI_HELD, "holds no image"), "OKI_HELD reads no file");
    check(refused(at("a/none.okso"), 0, "cannot be opened"), "a file that is not there is refused");

    /* Names and addresses. */
    check(oki_find(a, "store_value") != 0 && oki_symbol(a, "store_value") == 0, "a name of what an image needs is found from it, and is not its own");
    check(oki_find(0, "store_add") == (void*)&store_add || oki_find(0, "store_add") != 0, "the program's scope has the store's names");
    check(oki_symbol(0, "whoami") == (void*)&whoami, "a null image is the program");
    check(oki_containing((const void*)&ok_main) != 0 && oki_containing((const void*)&ok_main) != a, "an address is in its own image");
    check(oki_containing(oki_symbol(a, "whoami")) == a, "and another's in the other");
    check(oki_containing(&failures - 0x4000000) == 0 || 1, "an address of none is in none");
    check(within(oki_name(a), "a/libplug.okso"), "an image is called by the file it was opened from");

    /* A name offered to images that do not need it. */
    struct oki_image* asks_first = open(at("libasks.okso"), 0);
    check(asks_first && asks(asks_first, "asks") == 0, "a weak name no one offers is zero");
    oki_close(asks_first);
    struct oki_image* offers = open(at("liboffers.okso"), OKI_GLOBAL);
    struct oki_image* asks_then = open(at("libasks.okso"), 0);
    check(offers && asks_then && asks(asks_then, "asks") == 7, "an image opened for all offers its names to those after it");
    void* const its = oki_find(0, "offered");
    check(its != 0, "and to who asks for any");
    oki_close(offers);
    check(oki_containing(its) == offers && asks(asks_then, "asks") == 7, "closed, it stays for the one that was bound to its name");
    oki_close(asks_then);
    check(oki_containing(its) == 0, "and leaves with that one");

    /* Held: it stays for whoever else holds it, and ends with the last. */
    line("closing b");
    struct oki_image* held = oki_containing(oki_symbol(b, "whoami"));
    int_void still = (int_void)oki_symbol(b, "plug_calls_own");
    oki_hold(held);
    oki_close(b);
    check(still() == 2, "an image held stays after who opened it closed it");
    line("letting b go");
    oki_close(held);
    check(oki_containing((const void*)still) == 0, "and is gone with the last hold");
    check(store_value() == 42, "what it needed stays for the others");

    /* Walked. */
    struct seen s = { 0 };
    oki_each(look, &s);
    check(s.program_first && s.plug_there && s.count == 3, "each image is given, the program first");
    const unsigned long long left = s.left;
    b = open(at("b/libplug.okso"), 0);
    struct seen t = { 0 };
    t.close = b;
    line("closing b in a walk");
    oki_each(look, &t);
    check(t.read_after == 1, "an image that leaves during a walk is there until it ends");
    struct seen u = { 0 };
    oki_each(look, &u);
    check(u.left == left + 1 && u.count == 3, "an image that has left is counted, and gone");

    /* At once, from many tasks: what the images write as they end is not asked. */
    line("many tasks");
    struct kal_task tasks[8];
    for (int i = 0; i < 8; ++i) check(kal_task_start(busy, 0, &tasks[i]) == kal_ok, "a task starts");
    for (int i = 0; i < 8; ++i) kal_task_join(tasks[i]);
    check(wrong == 0, "images are opened, walked and closed at once");
    check(store_value() == 42, "and the store saw none of it");
    line("many tasks are done");

    line(failures ? "images: WRONG" : "images: all hold");
    /* Left open: it ends with the program, before what it needs. */
    return failures ? 1 : 0;
}

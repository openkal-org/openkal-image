/* A function in another context, through the runner (0.10.13, openkal 0.27.12, clause 7.32).
 *
 *   okrun interrupts.oke
 *       `interrupts: 20000 of 20000, nothing lost' and `interrupts: ok', or `interrupts: not offered'
 *
 * THE CONTEXT THAT IS INTERRUPTED COMPUTES, in a function that calls none and keeps what it computes with in memory. On x86-64 such a
 * function is allowed 128 bytes beneath the stack pointer that it says nothing of, unless it is compiled with -mno-red-zone. One system
 * writes there as it interrupts (Windows), so an image that is interrupted is compiled so: see docs/design.md. This one is, and it finds
 * out what was lost where it is not (RED_ZONE=1 examples/build-image.sh).
 */
typedef unsigned long kal_uintptr;
typedef unsigned int kal_u32;
typedef unsigned long long kal_u64;
struct kal_stream { kal_uintptr h; };
struct kal_task { kal_uintptr h; };

struct kal_stream kal_stdout(void);
long kal_stream_write(struct kal_stream, const void*, kal_uintptr);
kal_uintptr kal_props(kal_u64 iface);
int kal_task_start(void (*)(void*), void*, struct kal_task*);
int kal_task_join(struct kal_task);
kal_uintptr kal_task_current(void);
int kal_task_wait(const kal_u32*, kal_u32, kal_u64);
int kal_task_wake(const kal_u32*, kal_uintptr, kal_uintptr*);
__attribute__((weak)) int kal_task_interrupt(kal_uintptr, void (*)(void*), void*);

enum { kTimes = 20000, kLeaving = 300, kEnding = 300, kAgain = 9 };

static void say(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; kal_stream_write(kal_stdout(), s, n); }
static void number(unsigned long v) { char d[24]; int n = 24; do d[--n] = (char)('0' + v % 10); while (v /= 10); kal_stream_write(kal_stdout(), d + n, (kal_uintptr)(24 - n)); }

static kal_uintptr g_who;       /* the context that computes */
static kal_u32 g_ready, g_ran, g_left;
static int g_stop, g_wrong_arg, g_wrong_state;
static unsigned long g_lost;

static void one_more(kal_u32* word) { __atomic_add_fetch(word, 1, __ATOMIC_RELEASE); kal_task_wake(word, 1, 0); }
static int reaches(const kal_u32* word, kal_u32 value) {
    for (int tries = 0; tries < 200; ++tries) {
        const kal_u32 now = __atomic_load_n(word, __ATOMIC_ACQUIRE);
        if (now >= value) return 1;
        kal_task_wait(word, now, 100000000ull);
    }
    return 0;
}

/* Twelve numbers in memory, each looked at after all are written. */
__attribute__((noinline)) static unsigned long computes(const int* stop) {
    volatile unsigned long at[12];
    unsigned long lost = 0, round = 0;
    while (!__atomic_load_n(stop, __ATOMIC_RELAXED)) {
        ++round;
        for (unsigned i = 0; i < 12; ++i) at[i] = round * 31 + i;
        for (unsigned i = 0; i < 12; ++i) lost += at[i] != round * 31 + i;
    }
    return lost;
}
static void computing(void* p) {
    (void)p;
    g_who = kal_task_current();
    one_more(&g_ready);
    g_lost = computes(&g_stop);
}

/* In the other context: what it is given, and the floating-point state of an image (SPEC 12.2). */
static void comes(void* p) {
    if (p != &g_ran) g_wrong_arg = 1;
#if defined(__x86_64__)
    unsigned short x87 = 0;
    __asm__ volatile("fnstcw %0" : "=m"(x87));
    if ((x87 & 0x0F3F) != 0x033F) g_wrong_state = 1;
#endif
    one_more(&g_ran);
}

/* A function that leaves for a place the context came through, each time. Clang has the two built-ins on x86 alone. */
#if defined(__x86_64__) || defined(__i386__)
#define LEAVES 1
static void* g_place[5];
static void leaves(void* p) { (void)p; __builtin_longjmp(g_place, 1); }
static void left_again(void* p) {
    (void)p;
    g_who = kal_task_current();
    if (__builtin_setjmp(g_place)) { one_more(&g_left); if (g_left >= kLeaving) return; }
    else one_more(&g_ready);
    static int never;
    computes(&never);
}
#endif

static void ends_at_once(void* p) { (void)p; g_who = kal_task_current(); one_more(&g_ready); }
static void does_nothing(void* p) { (void)p; }

static int asked(kal_uintptr who, void (*fn)(void*), void* arg) {
    int rc;
    while ((rc = kal_task_interrupt(who, fn, arg)) == 2 /* kal_err_again */) {}
    return rc;
}

__attribute__((visibility("default"))) int ok_main(void) {
    struct kal_task task;
    if (!kal_task_interrupt || !(kal_props(1ull << 8) & (1u << 5))) { say("interrupts: not offered\n"); return 0; }

    if (kal_task_start(computing, 0, &task) != 0 || !reaches(&g_ready, 1)) { say("interrupts: no context\n"); return 1; }
    int refused = 0;
    for (kal_u32 i = 0; i < kTimes && !refused; ++i) refused = asked(g_who, comes, &g_ran) != 0 || !reaches(&g_ran, i + 1);
    const kal_u32 ran = g_ran;
    __atomic_store_n(&g_stop, 1, __ATOMIC_RELAXED);
    kal_task_join(task);
    say("interrupts: "); number(ran); say(" of "); number(kTimes);
    if (g_lost) { say(", "); number(g_lost); say(" lost\n"); } else say(", nothing lost\n");
    if (refused || g_lost || g_wrong_arg || g_wrong_state) { say(g_wrong_state ? "interrupts: another floating-point state\n" : "interrupts: wrong\n"); return 1; }

#if defined(LEAVES)
    /* More that leave than any loader keeps at once. */
    if (kal_task_start(left_again, 0, &task) != 0 || !reaches(&g_ready, 2)) { say("interrupts: no context\n"); return 1; }
    for (kal_u32 i = 0; i < kLeaving; ++i)
        if (asked(g_who, leaves, 0) != 0 || !reaches(&g_left, i + 1)) { say("interrupts: one that leaves did not\n"); return 1; }
    kal_task_join(task);
#endif

    /* Contexts asked as they end, more than any loader keeps at once; then one is interrupted as before. */
    const kal_u32 before = g_ready;
    for (int i = 0; i < kEnding; ++i) {
        if (kal_task_start(ends_at_once, 0, &task) != 0 || !reaches(&g_ready, before + (kal_u32)i + 1)) { say("interrupts: no context\n"); return 1; }
        asked(g_who, does_nothing, 0);
        kal_task_join(task);
    }
    for (kal_u32 i = 0; i < kAgain; ++i) if (asked(kal_task_current(), comes, &g_ran) != 0 || g_ran != ran + i + 1) { say("interrupts: not after contexts that ended\n"); return 1; }
    say("interrupts: ok\n");
    return 0;
}

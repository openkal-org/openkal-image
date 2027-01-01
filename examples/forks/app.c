/* An image that starts a context in a copy of its own address space
 * (openkal.space, the call a library composes `fork' from), whose context
 * ends the copy with kal_exit (0.7.2, openkal-image#44). The copy holds the
 * runner's memory but not the runner's task that waits for the requests to
 * end; under 0.7.1 its kal_exit waited for that task to return, and the copy
 * never ended.
 *
 *   okrun forks.oke
 *       writes `forks: 7' when the copy ends with the status its context gave
 *
 * And what a request to end does to a copy (0.10.11): the runner takes the
 * program's requests over, and the copy is another program.
 *
 *   okrun forks.oke asked
 *       copies that compute are asked to end, half of them as soon as they are
 *       there; writes `forks: 20 of 20 ended as asked'. Then the image takes
 *       the requests over itself, and a copy that waits upon the word the image
 *       was given is told: `forks: told 5'
 */
#include <openkal/abort.h>
#include <openkal/env.h>
#include <openkal/process.h>
#include <openkal/space.h>
#include <openkal/stream.h>
#include <openkal/task.h>
#include <openkal/time.h>

static kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }
static void say(const char* s) { kal_stream_write(kal_stdout(), s, length(s)); }
static void number(int v) {
    char d[16]; int n = 0;
    unsigned u = v < 0 ? (unsigned)-v : (unsigned)v;
    do { d[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) say("-");
    char out[16]; int k = 0;
    while (n) out[k++] = d[--n];
    out[k] = 0;
    say(out);
}

/* The copy's stack: the caller's to provide (openkal/space.h), aligned as a
 * call's is on every architecture an image is built for. */
static unsigned char stack[64 * 1024] __attribute__((aligned(16)));

/* Where the copy's context begins. Nothing lies beneath it, so it ends the copy
 * rather than returning. */
static void copy(void* arg) {
    (void)arg;
    kal_exit(7);
}

static void computes(void* arg) {
    (void)arg;
    const kal_u64 until = kal_time_monotonic() + 20000000000ull;
    while (kal_time_monotonic() < until) { }
    kal_exit(3);
}

static const kal_u32* g_requests;
static void listens(void* arg) {
    (void)arg;
    for (int i = 0; i < 100 && __atomic_load_n(g_requests, __ATOMIC_ACQUIRE) == 0; ++i) kal_time_sleep(100000000ull);
    kal_exit(__atomic_load_n(g_requests, __ATOMIC_ACQUIRE) ? 5 : 4);
}

static int asked(void) {
    int ended = 0, status = 0, terminated = 0;
    struct kal_process p;
    for (int i = 0; i < 20; ++i) {
        if (kal_space_start(&computes, 0, stack + sizeof stack, &p) != kal_ok) return 2;
        if (i & 1) kal_time_sleep(20000000ull);
        kal_process_terminate(p);
        if (kal_process_wait(p, &status, &terminated) != kal_ok) return 3;
        if (!terminated) break;
        ++ended;
    }
    say("forks: "); number(ended); say(" of 20 ended as asked\n");
    g_requests = kal_process_stop_requested();
    if (!g_requests) return 4;
    if (kal_space_start(&listens, 0, stack + sizeof stack, &p) != kal_ok) return 2;
    kal_time_sleep(300000000ull);
    kal_process_terminate(p);
    if (kal_process_wait(p, &status, &terminated) != kal_ok) return 3;
    say("forks: told "); number(terminated ? -1 : status); say("\n");
    return 0;
}

int ok_main(void) {
    if (kal_env_arg_count() > 1) return asked();
    struct kal_process p;
    const int rc = kal_space_start(&copy, 0, stack + sizeof stack, &p);
    if (rc != kal_ok) {
        say("forks: not started ");
        number(rc);
        say("\n");
        return 2;
    }
    int status = 0, terminated = 0;
    if (kal_process_wait(p, &status, &terminated) != kal_ok) {
        say("forks: not waited for\n");
        return 3;
    }
    say("forks: ");
    number(terminated ? -1 : status);
    say("\n");
    return 0;
}

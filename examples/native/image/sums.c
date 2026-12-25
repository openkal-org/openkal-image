/* A library published as an image, which a program of this system calls: what it does, it does
 * through its run-time and through openkal. */
#include "image.h"
#include <openkal/fs.h>
#include <openkal/time.h>
#include <oki.h>

int rt_here(void);
int rt_records(void);
int rt_ended(void);
void rt_keep(const char* s);

/* The sum of the first n numbers; -1 where the run-time has no record for the task. */
EXPORT long long sums_work(long long n) {
    if (rt_here() != 0) return -1;
    volatile double sum = 0;
    for (long long i = 1; i <= n; ++i) sum += (double)i;
    return (long long)sum;
}
EXPORT int sums_records(void) { return rt_records(); }
EXPORT int sums_ended(void) { return rt_ended(); }
EXPORT void sums_write(const char* s) { rt_keep(s); }

EXPORT int sums_write_to(kal_uintptr stream) {
    const struct kal_stream to = { stream };
    return (int)kal_stream_write(to, "x", 1);
}
EXPORT int sums_finds(const char* name) {
    struct kal_dir first; char at[1100]; kal_uintptr n = 0; struct kal_file f;
    if (kal_fs_preopen(0, &first, at, sizeof at, &n) != kal_ok) return -1;
    if (kal_fs_open(first, name, length(name), KAL_OPEN_READ, &f) != kal_ok) return 0;
    kal_close((struct kal_handle){ KAL_KIND_FILE, f.h });
    return 1;
}
EXPORT int sums_variable(const char* name, char* out, kal_uintptr cap) { return (int)kal_env_var(name, length(name), out, cap); }

/* What a C library's exit asks for. */
EXPORT void sums_exit(int status) { oki_exit(status); }

/* A task of the image's own, in which the program's function is called. */
static void enters(void* p) { rt_here(); ((void (*)(void))p)(); okrt_thread_end(); }
EXPORT int sums_on_a_task(void (*of_the_program)(void)) {
    struct kal_task t;
    if (kal_task_start(enters, (void*)of_the_program, &t) != kal_ok) return -1;
    return kal_task_join(t) == kal_ok ? 0 : -1;
}

/* A task that runs on after the call that started it: in the end it uses the
 * image's own data, and says that it did. */
static void lingers(void* done) {
    kal_time_sleep(50000000);
    const long long sum = sums_work(100);
    okrt_thread_end();
    __atomic_store_n((long long*)done, sum, __ATOMIC_RELEASE);
}
EXPORT int sums_linger(long long* done) {
    struct kal_task t;
    return kal_task_start(lingers, done, &t) == kal_ok ? 0 : -1;
}

__attribute__((destructor)) static void ends(void) { line(sums_work(4) == 10 ? "the library ends" : "the library ends WITHOUT ITS RUN-TIME"); }

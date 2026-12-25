#define ROWS_BUILDS
#include "rows.h"
#include <stdlib.h>
#include <string.h>

long (rows_add)(long a, long b) { return a + b; }
rows_count rows_length(const wchar_t* text) { return wcslen(text); }
struct rows_total rows_sum(const long* values, int n) {
    struct rows_total t = { 0, 0, L'=' };
    for (int i = 0; i < n; ++i) { t.sum += values[i]; ++t.count; }
    return t;
}
void rows_double(unsigned long* value) { *value *= 2; }
long long rows_long_long(long long value) { return value + 1; }
long double rows_exact(int value) { return value / 3.0L; }
bool rows_even(int value) { return value % 2 == 0; }
signed char rows_opposite(signed char value) { return (signed char)-value; }

int rows_vformat(char* out, size_t size, const char* format, va_list list) { return vsnprintf(out, size, format, list); }
int rows_format(char* out, size_t size, const char* format, ...) {
    va_list list;
    va_start(list, format);
    const int n = vsnprintf(out, size, format, list);
    va_end(list);
    return n;
}
int rows_say(char* out, const char* format, ...) {
    va_list list;
    va_start(list, format);
    const int n = vsnprintf(out, 256, format, list);
    va_end(list);
    return n;
}

const char rows_version[] = "2.1 \"rows\"";
const int rows_limit = -12;
const double rows_ratio = 0.375;
const char* const rows_author = "the image";
int rows_level = 3;
long rows_table[3] = { 1, 2, 3 };

int rows_set(int option, ...) {
    va_list list;
    va_start(list, option);
    int answer = 0;
    if (option == ROWS_SET_LEVEL) rows_level = va_arg(list, int);
    if (option == ROWS_GET_LEVEL) *va_arg(list, int*) = rows_level;
    if (option == ROWS_SET_SINK) {
        int (*sink)(void*, int) = va_arg(list, int (*)(void*, int));
        void* context = va_arg(list, void*);
        answer = sink(context, rows_level);
    }
    va_end(list);
    return answer;
}
int rows_any(int n, ...) { return n; }

long rows_each(const long* values, int n, rows_visit visit, void* context) {
    long sum = 0;
    for (int i = 0; i < n; ++i) sum += visit == ROWS_ADDS ? values[i] : visit ? visit((signed char)-(i + 1), values[i], context) : 0;
    return sum;
}
static void (*g_done)(void*);
static void* g_context;
int rows_keep(void (*done)(void*), void* context) { g_done = done; g_context = context; return done != 0; }
void rows_let_go(void) { if (g_done) g_done(g_context); g_done = 0; }

static void* plain_allocate(void* context, size_t size) { (void)context; return malloc(size); }
static void plain_release(void* context, void* memory) { (void)context; free(memory); }
char* rows_copy(struct rows_allocator* a, const char* text) {
    if (!a->allocate) { a->allocate = plain_allocate; a->release = plain_release; }
    char* out = a->allocate(a->context, strlen(text) + 1);
    return out ? strcpy(out, text) : 0;
}
void rows_drop(struct rows_allocator* a, char* text) { a->release(a->context, text); }

static struct rows_hooks* g_hooks;
void rows_watch(struct rows_hooks* hooks) { g_hooks = hooks; if (g_hooks) g_hooks->changed(g_hooks->context, rows_level); }

int rows_find(const char* name) {
    if (!strcmp(name, "there")) return 0;
    errno = !strcmp(name, "full") ? ENOSPC : ENOENT;
    return -1;
}
int* rows_errno(void) { return &errno; }
off_t rows_offset(off_t from) { return from + 4096; }
time_t rows_later(time_t from, int seconds) { return from + seconds; }
int rows_weekday(const struct tm* day) { return day->tm_wday; }
int rows_read(int fd, void* into, int size) { (void)fd; (void)into; return size; }
int rows_channel(int fd_count) { return fd_count; }
int rows_print(FILE* to) { return fputs("rows\n", to); }

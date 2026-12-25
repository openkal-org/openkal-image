/* What the two images share. Freestanding: they are of no C library. */
#pragma once
#include <openkal/types.h>
#include <openkal/env.h>
#include <openkal/memory.h>
#include <openkal/stream.h>
#include <openkal/task.h>

#define EXPORT __attribute__((visibility("default")))

int  rt_here(void);
void rt_task_ends(void);

static inline kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }
static inline void line(const char* s) {
    char text[256];
    kal_uintptr n = 0;
    for (; s[n] && n + 1 < sizeof text; ++n) text[n] = s[n];
    text[n++] = '\n';
    kal_stream_write(kal_stdout(), text, n);
}

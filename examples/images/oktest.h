/* What the images of this example share: writing a line, and counting what did
 * not hold. Freestanding: these images are of no C library. */
#pragma once
#include <openkal/types.h>
#include <openkal/stream.h>
#include <openkal/memory.h>
#include <openkal/env.h>
#include <openkal/task.h>
#include <oki.h>

#define EXPORT __attribute__((visibility("default")))

static inline kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }
static inline void put(const char* s) { kal_stream_write(kal_stdout(), s, length(s)); }
static inline void line(const char* s) {
    char text[256];
    kal_uintptr n = 0;
    for (; s[n] && n + 1 < sizeof text; ++n) text[n] = s[n];
    text[n++] = '\n';
    kal_stream_write(kal_stdout(), text, n);
}
static inline int same(const char* a, const char* b) {
    for (;; ++a, ++b) { if (*a != *b) return 0; if (!*a) return 1; }
}
static inline int within(const char* s, const char* part) {
    for (; *s; ++s) { const char *a = s, *b = part; while (*b && *a == *b) { ++a; ++b; } if (!*b) return 1; }
    return 0;
}

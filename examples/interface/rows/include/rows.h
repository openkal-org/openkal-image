/* One declaration, or a few, for each rule of docs/interface.md. The library is an image; a program of
 * Linux, macOS or Windows uses it by the interface openkal-interface makes of this header. */
#ifndef ROWS_H
#define ROWS_H

#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <time.h>
#include <wchar.h>

#ifdef ROWS_BUILDS
#define ROWS_API __attribute__((visibility("default")))
#else
#define ROWS_API extern
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The branches the image was built with, whatever the program's compiler would choose. */
#if defined(_WIN32) || defined(__APPLE__)
ROWS_API int rows_of_one_system(void);
#else
#define ROWS_SYSTEMS 1
#endif

/* --- widths: `long' has 64 bits, `wchar_t' 32 ----------------------------------------- */
typedef unsigned long rows_count;
struct rows_total { long sum; rows_count count; wchar_t mark; };
ROWS_API long              rows_add(long a, long int b);
#define rows_add(a, b) ((rows_add)((a), (b)))
ROWS_API rows_count        rows_length(const wchar_t* text);
ROWS_API struct rows_total rows_sum(const long* values, int n);
ROWS_API void              rows_double(unsigned long* value);
ROWS_API long long         rows_long_long(long long value);
ROWS_API long double       rows_exact(int value);                      /* not where its form is another */
/* A result narrower than a register. */
ROWS_API bool              rows_even(int value);
ROWS_API signed char       rows_opposite(signed char value);

/* --- `...' -------------------------------------------------------------------------------- */
ROWS_API int rows_format(char* out, size_t size, const char* format, ...);
ROWS_API int rows_vformat(char* out, size_t size, const char* format, va_list list);
ROWS_API int rows_say(char* out, const char* format, ...);             /* a format, and no form with a list */
ROWS_API int rows_set(int option, ...);                                /* words, as the package states */
ROWS_API int rows_any(int n, ...);                                     /* nothing says what follows */
enum { ROWS_SET_LEVEL = 1, ROWS_SET_SINK = 2, ROWS_GET_LEVEL = 3 };

/* --- variables ------------------------------------------------------------------------------ */
ROWS_API const char        rows_version[];
ROWS_API const int         rows_limit;
ROWS_API const double      rows_ratio;
ROWS_API const char* const rows_author;
ROWS_API int               rows_level;
ROWS_API long              rows_table[3];

/* --- functions of the program ----------------------------------------------------------------- */
typedef long (*rows_visit)(signed char kind, long value, void* context);
#define ROWS_NOTHING ((rows_visit)0)
#define ROWS_ADDS    ((rows_visit)-1)                                  /* a value with a meaning, no function */
ROWS_API long rows_each(const long* values, int n, rows_visit visit, void* context);
ROWS_API int  rows_keep(void (*done)(void*), void* context);           /* called by rows_let_go */
ROWS_API void rows_let_go(void);
/* A structure of functions the library calls only in calls that are given it, as the package states. */
struct rows_allocator {
    void* (*allocate)(void* context, size_t size);
    void  (*release)(void* context, void* memory);
    void* context;
};
ROWS_API char* rows_copy(struct rows_allocator* a, const char* text);
ROWS_API void  rows_drop(struct rows_allocator* a, char* text);
/* And one it keeps. */
struct rows_hooks { int (*changed)(void* context, int level); void* context; };
ROWS_API void rows_watch(struct rows_hooks* hooks);

/* --- what belongs to one side's C library -------------------------------------------------------- */
ROWS_API int       rows_find(const char* name);                        /* -1, and errno */
ROWS_API int*      rows_errno(void);                                   /* where the image's is, which the package states */
ROWS_API off_t     rows_offset(off_t from);
ROWS_API time_t    rows_later(time_t from, int seconds);
ROWS_API int       rows_weekday(const struct tm* day);
ROWS_API int       rows_read(int fd, void* into, int size);
ROWS_API int       rows_channel(int fd_count);                         /* a number, as the package states */
ROWS_API int       rows_print(FILE* to);

/* --- declared, and not there ------------------------------------------------------------------------ */
ROWS_API int rows_of_another_configuration(void);
ROWS_API int rows_forgotten(void);

#ifdef __cplusplus
}
#endif
#endif

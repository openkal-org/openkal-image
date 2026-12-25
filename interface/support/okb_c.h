/* What the program's side of a C interface is written on (openkal-interface, docs/interface.md):
 * the image of the library, opened by the first call of a function of it, and what a call
 * between the two sides needs.
 *
 * The source that includes this states OKB_IMAGE, the image's file, and OKB_PACKAGE, whose
 * it is; and, where the library's C library keeps an error number, OKB_ERRNO, the function
 * that says where, with a function `okb_errno_of' from its numbers to this system's. */
#ifndef OPENKAL_BIND_C_H
#define OPENKAL_BIND_C_H

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <okrun.h>

/* THE CONVENTION. An image's functions are of the System V convention on x86-64, whatever the
 * system's, and of the procedure call standard on AArch64. OKB_CONVERTS: this system's is
 * another. OKB_WIDENS: a function of this system expects an argument narrower than 32 bits to
 * be widened by its caller, which an image does not do. */
#if defined(_WIN32) && defined(__x86_64__)
#define OKB_CALL __attribute__((sysv_abi))
#define OKB_CONVERTS 1
#else
#define OKB_CALL
#define OKB_CONVERTS 0
#endif
#if defined(__APPLE__) && defined(__aarch64__)
#define OKB_WIDENS 1
#else
#define OKB_WIDENS 0
#endif

__attribute__((noreturn, unused)) static void okb_stop(const char* what, const char* why) {
    fprintf(stderr, "%s: %s%s%s\n", OKB_PACKAGE, what, why ? ": " : "", why ? why : "");
    abort();
}

__attribute__((unused)) static struct okrun_library* okb_library(void) {
    static struct okrun_library* kept;
    struct okrun_library* library = __atomic_load_n(&kept, __ATOMIC_ACQUIRE);
    if (library) return library;
    char why[512];
    struct okrun_options options;
    memset(&options, 0, sizeof options);
    struct okrun_library* opened = okrun_open_library(OKB_IMAGE, &options, why, sizeof why);
    if (!opened) okb_stop(OKB_IMAGE, why);
    if (__atomic_compare_exchange_n(&kept, &library, opened, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return opened;
    okrun_close(opened);      /* another thread was first */
    return library;
}

/* The address of a name of the image, kept where the caller says. */
__attribute__((unused)) static void* okb_at(void** kept, const char* name) {
    void* at = __atomic_load_n(kept, __ATOMIC_ACQUIRE);
    if (at) return at;
    at = okrun_symbol(okb_library(), name);
    if (!at) okb_stop(name, "the image does not export it");
    __atomic_store_n(kept, at, __ATOMIC_RELEASE);
    return at;
}

/* AROUND A CALL: the image's floating-point state (SPEC 12.2), and the error number. What the
 * library left in its own is the program's after the call; a call that left none leaves the
 * program's as it was. */
struct okb_state { unsigned long long state; int own; };

#ifdef OKB_ERRNO
static int okb_errno_of(int number);
__attribute__((unused)) static int* okb_image_errno(void) {
    static __thread int* at;
    if (!at) {
        static void* kept;
        void* where = __atomic_load_n(&kept, __ATOMIC_ACQUIRE);
        if (!where) {
            where = okrun_find(okb_library(), OKB_ERRNO);
            if (!where) okb_stop(OKB_ERRNO, "the image's C library does not export it");
            __atomic_store_n(&kept, where, __ATOMIC_RELEASE);
        }
        at = ((int* (OKB_CALL*)(void))where)();
    }
    return at;
}
#endif

__attribute__((unused)) static struct okb_state okb_enter(void) {
    struct okb_state s;
    s.own = errno;
    s.state = okrun_call_enter();
#ifdef OKB_ERRNO
    *okb_image_errno() = 0;
#endif
    return s;
}
__attribute__((unused)) static void okb_leave(struct okb_state s) {
#ifdef OKB_ERRNO
    const int number = *okb_image_errno();
    okrun_call_leave(s.state);
    errno = number ? okb_errno_of(number) : s.own;
#else
    okrun_call_leave(s.state);
    errno = s.own;
#endif
}

/* A FUNCTION OF THE PROGRAM GIVEN TO THE LIBRARY is reached through an entry of the image's
 * convention where the two differ. What is no address of a function --- null, and the small
 * numbers of either sign a library gives a meaning of its own --- and a function of an image
 * stay as they are. */
__attribute__((unused)) static int okb_stays(uintptr_t function) {
    return function + 4096u < 8192u || okrun_in_image((const void*)function);
}

/* The entry of a pool that stands for `function': one it has already, or a free one. */
__attribute__((unused)) static uintptr_t okb_entry_for(uintptr_t function, uintptr_t* slots, const uintptr_t* entries, int count, const char* type) {
    if (okb_stays(function)) return function;
    for (int i = 0; i < count; ++i) {
        uintptr_t held = __atomic_load_n(&slots[i], __ATOMIC_ACQUIRE);
        if (held == 0 && __atomic_compare_exchange_n(&slots[i], &held, function, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return entries[i];
        if (held == function) return entries[i];
    }
    okb_stop("more different functions than there are entries for were given to the library as", type);
}

/* A WORD OF `...' WHOSE KIND NOTHING SAYS (sqlite3_config): an integer or an address. The
 * address of code is a function of the program, which the image calls in its own convention;
 * it is given an entry that passes six words on, more than the function takes being nothing
 * to it. */
#if OKB_CONVERTS
struct okb_region { void* base; void* whole; uint32_t first, partition; size_t size; uint32_t state, protection, kind; };
size_t okb_region_of(const void* address, struct okb_region* region, size_t size) __asm__("VirtualQuery");
static uintptr_t okb_word_slots[16];
#define OKB_WORD_ENTRY(k)                                                                                       \
    static OKB_CALL uintptr_t okb_word_entry_##k(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d, uintptr_t e, uintptr_t f) { \
        return ((uintptr_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t))okb_word_slots[k])(a, b, c, d, e, f); \
    }
OKB_WORD_ENTRY(0) OKB_WORD_ENTRY(1) OKB_WORD_ENTRY(2) OKB_WORD_ENTRY(3) OKB_WORD_ENTRY(4) OKB_WORD_ENTRY(5) OKB_WORD_ENTRY(6) OKB_WORD_ENTRY(7)
OKB_WORD_ENTRY(8) OKB_WORD_ENTRY(9) OKB_WORD_ENTRY(10) OKB_WORD_ENTRY(11) OKB_WORD_ENTRY(12) OKB_WORD_ENTRY(13) OKB_WORD_ENTRY(14) OKB_WORD_ENTRY(15)
__attribute__((unused)) static uintptr_t okb_word(uintptr_t word) {
#define OKB_WORD_ADDRESS(k) (uintptr_t)okb_word_entry_##k
    static const uintptr_t entries[16] = {
        OKB_WORD_ADDRESS(0), OKB_WORD_ADDRESS(1), OKB_WORD_ADDRESS(2), OKB_WORD_ADDRESS(3), OKB_WORD_ADDRESS(4), OKB_WORD_ADDRESS(5),
        OKB_WORD_ADDRESS(6), OKB_WORD_ADDRESS(7), OKB_WORD_ADDRESS(8), OKB_WORD_ADDRESS(9), OKB_WORD_ADDRESS(10), OKB_WORD_ADDRESS(11),
        OKB_WORD_ADDRESS(12), OKB_WORD_ADDRESS(13), OKB_WORD_ADDRESS(14), OKB_WORD_ADDRESS(15),
    };
    struct okb_region region;
    if (okb_stays(word) || !okb_region_of((const void*)word, &region, sizeof region)) return word;
    if (region.state != 0x1000 || !(region.protection & 0xf0)) return word;      /* not committed, or not code */
    return okb_entry_for(word, okb_word_slots, entries, 16, "a word");
}
#else
#define okb_word(word) (word)
#endif

/* What one conversion of a format says of the arguments that follow: how many widths and
 * precisions stand before its value (`*'), and of the value, by the letter that ends it, its
 * length. `q', `z' and `t' are lengths where an integer's letter follows, and letters of their
 * own elsewhere: SQLite's `%q' and `%z' are texts. `%%' takes nothing. */
struct okb_conversion { int widths, longs, sized, wide; char letter; };
__attribute__((unused)) static const char* okb_next(const char* at, struct okb_conversion* c) {
    memset(c, 0, sizeof *c);
    while (*at) {
        if (*at++ != '%') continue;
        for (; *at && strchr("-+ #0123456789.'!,*hlLqjzt", *at); ++at) {
            if (strchr("qzt", *at) && !(at[1] && strchr("diouxX", at[1]))) break;
            c->widths += *at == '*';
            c->longs += *at == 'l' ? 1 : *at == 'q' || *at == 'j' ? 2 : 0;
            c->sized |= *at == 'z' || *at == 't';
            c->wide |= *at == 'L';
        }
        c->letter = *at;
        return *at ? at + 1 : at;
    }
    return at;
}
static inline int okb_signed(char letter) { return letter && strchr("dicr", letter) != 0; }

/* A LIST OF ARGUMENTS (va_list) is the image's own on Linux, and on macOS on x86-64. On the
 * other systems it is the address of the arguments, one in eight bytes, which an image's list
 * can state as the part that lies in memory. On Windows a `long' has 32 bits: those that the
 * format names are given the 64 the image reads. */
#if defined(_WIN32) || (defined(__APPLE__) && defined(__aarch64__))
#if defined(__x86_64__)
typedef struct { unsigned gp, fp; const void* stack; const void* saved; } okb_list_held;
typedef okb_list_held* okb_list;
#define OKB_LIST_OF(at) { 48u, 176u, (at), 0 }
#define OKB_PASSED(held) (&(held))
#else
typedef struct { const void* stack; const void* general; const void* vector; int general_left, vector_left; } okb_list_held;
typedef okb_list_held okb_list;
#define OKB_LIST_OF(at) { (at), 0, 0, 0, 0 }
#define OKB_PASSED(held) (held)
#endif
struct okb_slots { int64_t at[64]; };
__attribute__((unused)) static const void* okb_arguments(const char* format, va_list list, struct okb_slots* held) {
    const void* given;
    memcpy(&given, &list, sizeof given);
#if defined(_WIN32)
    if (!format) return given;
    const int64_t* from = (const int64_t*)given;
    struct okb_conversion c;
    int n = 0;
    for (const char* at = okb_next(format, &c); c.letter; at = okb_next(at, &c)) {
        if (c.letter == '%') continue;
        if (n + c.widths >= 64) okb_stop("more than sixty-four arguments were given to a format", 0);
        for (; c.widths > 0; --c.widths, ++n) held->at[n] = from[n];
        const int is_long = c.longs == 1 && strchr("diouxX", c.letter);
        held->at[n] = !is_long ? from[n] : okb_signed(c.letter) ? (int64_t)(int32_t)from[n] : (int64_t)(uint32_t)from[n];
        ++n;
    }
    return held->at;
#else
    (void)format;
    (void)held;
    return given;
#endif
}
#define OKB_WITH_LIST(name, format, list) \
    struct okb_slots name##_slots;        \
    okb_list_held name##_held = OKB_LIST_OF(okb_arguments((format), (list), &name##_slots))
#define OKB_LIST(name, list) OKB_PASSED(name##_held)
#else
typedef va_list okb_list;
#define OKB_WITH_LIST(name, format, list) (void)(format)
#define OKB_LIST(name, list) (list)
#endif

/* WHAT FOLLOWS A FORMAT, taken from the program's own list by what the format says of each and
 * laid where an image's function looks for it: the integers and addresses in the registers left
 * for them, the floating-point numbers in theirs, the rest in memory in the order given. */
#if defined(__x86_64__)
#define OKB_REGISTERS 6
#else
#define OKB_REGISTERS 8
#endif
struct okb_spread { int64_t whole[8]; double floating[8]; int64_t stack[16]; int in_whole, in_floating, in_stack, of_whole, of_floating; };
__attribute__((unused)) static void okb_lay(struct okb_spread* s, int64_t value) {
    if (s->in_whole < s->of_whole) s->whole[s->in_whole++] = value;
    else if (s->in_stack < 16) s->stack[s->in_stack++] = value;
    else okb_stop("more arguments were given to a format than are passed on", 0);
}
__attribute__((unused)) static void okb_lay_floating(struct okb_spread* s, double value) {
    int64_t bits;
    memcpy(&bits, &value, sizeof bits);
    if (s->in_floating < s->of_floating) s->floating[s->in_floating++] = value;
    else if (s->in_stack < 16) s->stack[s->in_stack++] = bits;
    else okb_stop("more arguments were given to a format than are passed on", 0);
}
__attribute__((unused)) static void okb_spread_out(const char* format, va_list list, struct okb_spread* s, int whole, int floating) {
    memset(s, 0, sizeof *s);
    s->of_whole = whole;
    s->of_floating = floating;
    struct okb_conversion c;
    for (const char* at = okb_next(format ? format : "", &c); c.letter; at = okb_next(at, &c)) {
        if (c.letter == '%') continue;
        for (; c.widths > 0; --c.widths) okb_lay(s, va_arg(list, int));
        if (strchr("aAeEfFgG", c.letter)) { okb_lay_floating(s, c.wide ? (double)va_arg(list, long double) : va_arg(list, double)); continue; }
        if (!strchr("dicrouxX", c.letter)) { okb_lay(s, (int64_t)(intptr_t)va_arg(list, void*)); continue; }
        const int is_signed = okb_signed(c.letter);
        if (c.sized) okb_lay(s, (int64_t)va_arg(list, size_t));
        else if (c.longs > 1) okb_lay(s, va_arg(list, long long));
        else if (c.longs) okb_lay(s, is_signed ? (int64_t)va_arg(list, long) : (int64_t)va_arg(list, unsigned long));
        else okb_lay(s, is_signed ? (int64_t)va_arg(list, int) : (int64_t)va_arg(list, unsigned int));
    }
}

#endif

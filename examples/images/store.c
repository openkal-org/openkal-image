/* A library that every other image here uses, as images use a run-time: it has
 * state of its own, versions, and an end one can see.
 *
 *   STORE=1   the first version: store_add, store_value, store_policy, store_meaning
 *   STORE=2   the next: store_twice is new, and store_meaning means something
 *             else to what is linked with it --- what was linked with the first
 *             keeps the first's meaning */
#include "oktest.h"

static int value;
EXPORT int store_add(int n) { return value += n; }
EXPORT int store_value(void) { return value; }
/* A program may have its own of this one, and then it is what the store calls. */
EXPORT __attribute__((weak)) int store_policy(void) { return 1; }
EXPORT int store_asks(void) { return store_policy(); }

#if STORE == 1
EXPORT int store_meaning(void) { return 1; }
#else
EXPORT int store_twice(void) { return value * 2; }
EXPORT int meaning_first(void) { return 1; }
EXPORT int meaning_next(void) { return 2; }
__asm__(".symver meaning_first, store_meaning@STORE_1.0");
__asm__(".symver meaning_next, store_meaning@@STORE_1.1");
#endif

__attribute__((constructor)) static void begin(void) { value = 40; }
__attribute__((destructor)) static void end(void) { value = -1; line("store: ended"); }

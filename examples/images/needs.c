/* Two images that need each other: neither can be started first. */
#include "oktest.h"
#if defined(FIRST)
int second(void);
EXPORT int first(void) { return second(); }
#else
int first(void);
EXPORT int second(void) { return first(); }
#endif

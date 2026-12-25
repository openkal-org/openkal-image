/* Two images that do not need each other: one offers a name, the other uses it. */
#include "oktest.h"
#if defined(OFFERS)
EXPORT int offered(void) { return 7; }
#else
int offered(void) __attribute__((weak));
EXPORT int asks(void) { return offered ? offered() : 0; }
#endif

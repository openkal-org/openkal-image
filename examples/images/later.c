/* An image of a later loader: it requires an operation none here has. */
#include "oktest.h"
int oki_nothing_yet(void);
EXPORT int ok_main(void) { line("RAN"); return oki_nothing_yet(); }

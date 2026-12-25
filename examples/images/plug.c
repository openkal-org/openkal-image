/* An image that is opened: it needs the store, uses a name of the program, and
 * has a name the program has too. PLUG tells two builds of it apart. */
#include "oktest.h"

int store_add(int);
int store_value(void);
int store_policy(void);
int store_asks(void);
int app_service(int);

EXPORT volatile int started;              /* data, readable before it is started */
EXPORT const char plug_build[] = PLUG;
EXPORT int whoami(void) { return 2; }     /* the program's is 1 */
EXPORT int plug_calls_own(void) { return whoami(); }
EXPORT int plug_uses_store(int n) { return store_add(n); }
EXPORT int plug_asks_program(int n) { return app_service(n); }
EXPORT int plug_policies(void) { return store_policy() * 10 + store_asks(); }
/* Lets go of what holds this image, and goes on in it. */
EXPORT int plug_closes_itself(void) {
    oki_close(oki_containing((const void*)&started));
    line("plug " PLUG ": returned to");
    return 3;
}

__attribute__((constructor)) static void begin(void) { started = 1; }
__attribute__((destructor)) static void end(void) {
    line(store_value() >= 0 ? "plug " PLUG ": ended, the store is there" : "plug " PLUG ": ended AFTER THE STORE");
}

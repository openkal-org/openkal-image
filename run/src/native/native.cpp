// A PROGRAM OF THIS SYSTEM THAT USES IMAGES (okrun.h, the feature `native'): what its process
// does for them and its system does not --- it has a thread's end to tell, and its own exit to
// end them in. Nothing here is the process's: how it treats a signal, its directory and its
// variables are the program's, which the implementation keeps to where the program says so
// (openkal_process_lent, openkal clause 10.2).
#include <okrun.h>
#include <openkal/abort.h>
#include <stdlib.h>
#include "../image_abi.h"
#include "../runner.h"
#include "native.h"

namespace okrun {

namespace {

// Zero: nothing is arranged; one: the program's exit ends the images; two: it is on its way.
int g_state = 0;

// AMONG WHAT THE PROGRAM DOES AS IT ENDS. An object of the program's made after the first image
// was opened is destroyed before this runs and may use the images until then, as it may a
// library of the system.
void program_ends() {
    __atomic_store_n(&g_state, 2, __ATOMIC_RELEASE);
    end_images();
}

}  // namespace

bool native_ready(char* why, unsigned long long cap) {
    if (__atomic_load_n(&g_state, __ATOMIC_ACQUIRE) != 0) return true;
    if (!threads_begin() || atexit(&program_ends) != 0) {
        say(why, cap, "this program has no room left to learn of the end of its threads or of its own");
        return false;
    }
    __atomic_store_n(&g_state, 1, __ATOMIC_RELEASE);
    return true;
}

void native_call() { thread_mark(); }

// Images that have ended with the program hear of no thread any more.
void thread_ends() {
    if (__atomic_load_n(&g_state, __ATOMIC_ACQUIRE) == 1) tell_ends(ended::task);
}

bool native_may_not_wait() { return threads_end_under_a_lock(); }

void native_exit(int status) {
    if (__atomic_exchange_n(&g_state, 2, __ATOMIC_ACQ_REL) != 2) exit(status);
}

const okrun_image* native_image(const char* name) {
    for (unsigned long i = 0; i < okrun_program_images.count; ++i)
        if (same(okrun_program_images.images[i].name, name)) return &okrun_program_images.images[i];
    return nullptr;
}

}  // namespace okrun

// A PROGRAM OF THIS SYSTEM THAT USES IMAGES (okrun.h, the feature `native'): what its process
// does for them and its system does not --- it has a thread's end to tell, and its own exit to
// end them in. Nothing here is the process's: how it treats a signal, its directory and its
// variables are the program's, which the implementation keeps to where the program says so
// (openkal_process_lent, openkal clause 10.2).
#include <okrun.h>
#include <openkal/abort.h>
#include <openkal/process.h>
#include <stdlib.h>
#include <string.h>
#include "../image_abi.h"
#include "../runner.h"
#include "native.h"

#if defined(MCPP_FEATURE_CARRIED)
// A PROGRAM mcpp COMPOSED (the feature `carried'; mcpp SPEC-014 §6.1) defines neither of the two names
// of okrun.h: its images lie in one block that mcpp links, whose names and bytes are at offsets from
// its start. All of it is little-endian.
extern "C" const unsigned char mcpp_carried_files[];
#elif defined(MCPP_FEATURE_OPENED)
// A PROGRAM THAT CARRIES NO IMAGE (the feature `opened'): a host of plugins, which defines neither
// name either.
extern "C" const okrun_carried okrun_program_images = { nullptr, 0 };
#endif

// openkal is in such a program for its images alone. A program that is itself written above openkal
// defines `openkal_process_own', which stands over this (openkal, clause 10.2).
#if defined(MCPP_FEATURE_CARRIED) || defined(MCPP_FEATURE_OPENED)
extern "C" const int openkal_process_lent = 1;
#endif

namespace okrun {

namespace {

#if defined(MCPP_FEATURE_CARRIED)
struct carried_block { unsigned format, count; };
struct carried_file { unsigned long long name, bytes, size; };   // the first two from the block's start

carried_block block() {
    carried_block b;
    memcpy(&b, mcpp_carried_files, sizeof b);
    return b;
}
#endif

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
#if defined(MCPP_FEATURE_CARRIED)
    if (block().format != 1) {
        say(why, cap, "the images in this program lie in a form that this openkal-run does not read; it is older than the mcpp that built it");
        return false;
    }
#endif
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

const void* native_image(const char* name, unsigned long long& size) {
#if defined(MCPP_FEATURE_CARRIED)
    for (unsigned i = 0, count = block().count; i < count; ++i) {
        carried_file f;
        memcpy(&f, mcpp_carried_files + sizeof(carried_block) + i * sizeof f, sizeof f);
        if (!same(reinterpret_cast<const char*>(mcpp_carried_files) + f.name, name)) continue;
        size = f.size;
        return mcpp_carried_files + f.bytes;
    }
#else
    for (unsigned long i = 0; i < okrun_program_images.count; ++i)
        if (const auto& image = okrun_program_images.images[i]; same(image.name, name)) {
            size = image.size;
            return image.bytes;
        }
#endif
    return nullptr;
}

}  // namespace okrun

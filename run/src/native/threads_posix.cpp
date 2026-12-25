// The threads of a POSIX system: a key of the thread's own, whose destructor runs as it ends.
//
// A destructor that runs after this one and calls an image marks the thread again, and the
// system then runs this one again (POSIX, `pthread_key_create').
#if !defined(_WIN32)
#include <pthread.h>
#include "native.h"

namespace okrun {

namespace {
pthread_key_t g_key;
}

bool threads_begin() { return pthread_key_create(&g_key, [](void*) { thread_ends(); }) == 0; }
void thread_mark() { if (pthread_getspecific(g_key) == nullptr) pthread_setspecific(g_key, &g_key); }
bool threads_end_under_a_lock() { return false; }

}  // namespace okrun
#endif

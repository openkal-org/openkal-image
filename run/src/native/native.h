// What a system says of the threads of a program (threads_*.cpp).
#pragma once

namespace okrun {

// Once, before a thread is marked; false where the system has no room for the mark.
bool threads_begin();
// Marks the calling thread, once until it ends; `thread_ends' runs on it then, after the
// destructors of the program's own thread-local objects where the system orders the two.
void thread_mark();
void thread_ends();      // native.cpp
// Whether the calling thread is in `thread_ends' and the system lets no other
// begin or end until it returns.
bool threads_end_under_a_lock();

}  // namespace okrun

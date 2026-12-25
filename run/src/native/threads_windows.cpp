// The threads of Windows: a slot of the thread's own, and a function the system's loader calls as
// each ends.
//
// THE LAST OF THE PROGRAM'S. The loader calls the functions between .CRT$XLA and .CRT$XLZ in
// their order, and the run-time's own, which destroy the program's thread-local objects, are at
// XLB to XLD: such an object may use an image as it is destroyed. A callback of a fiber-local
// slot would be called before all of them.
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "native.h"

namespace okrun {

namespace {

DWORD g_slot = TLS_OUT_OF_INDEXES;
// The thread that ends now. One at a time does: the system calls this under the lock of its loader,
// which every thread takes as it begins and ends.
DWORD g_ending = 0;

void NTAPI on_thread(void*, DWORD reason, void*) {
    if (reason != DLL_THREAD_DETACH || g_slot == TLS_OUT_OF_INDEXES || TlsGetValue(g_slot) == nullptr) return;
    TlsSetValue(g_slot, nullptr);
    __atomic_store_n(&g_ending, GetCurrentThreadId(), __ATOMIC_RELEASE);
    thread_ends();
    __atomic_store_n(&g_ending, DWORD{ 0 }, __ATOMIC_RELEASE);
}

}  // namespace

bool threads_end_under_a_lock() { return __atomic_load_n(&g_ending, __ATOMIC_ACQUIRE) == GetCurrentThreadId(); }

bool threads_begin() { return g_slot != TLS_OUT_OF_INDEXES || (g_slot = TlsAlloc()) != TLS_OUT_OF_INDEXES; }
void thread_mark() { if (TlsGetValue(g_slot) == nullptr) TlsSetValue(g_slot, &g_slot); }

}  // namespace okrun

// The table the loader reads is the C run-time's (`_tls_used'), which the linker of the MSVC ABI
// takes only where it is asked for.
#if defined(_MSC_VER)
#pragma comment(linker, "/INCLUDE:_tls_used")
#pragma section(".CRT$XLY", long, read)
extern "C" __declspec(allocate(".CRT$XLY")) const PIMAGE_TLS_CALLBACK okrun_on_thread;
extern "C" __declspec(allocate(".CRT$XLY")) const PIMAGE_TLS_CALLBACK okrun_on_thread = &okrun::on_thread;
#else
extern "C" [[gnu::section(".CRT$XLY"), gnu::used]] const PIMAGE_TLS_CALLBACK okrun_on_thread = &okrun::on_thread;
#endif
#endif

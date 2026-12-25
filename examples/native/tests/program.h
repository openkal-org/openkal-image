// A program of this system, composed as an engine composes one that uses images: the two facts
// of the link (okrun.h), the functions of the library as a binding of it defines them, and this
// program once more as a child, with what it wrote.
#pragma once
#include <okrun.h>
#include <openkal/process.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#if !defined(_WIN32)
#include <sys/wait.h>
#endif

// --- what whoever composes the program defines --------------------------------------------
namespace carried {
inline constexpr unsigned char kRunTime[] = {
#embed "../images/libruntime.okso"
};
// An image may begin at any address of the program: this one begins at an odd one.
alignas(16) inline constexpr unsigned char kSums[] = { 0,
#embed "../images/libsums.okso"
};
inline constexpr okrun_image kImages[] = { { "libruntime.okso", kRunTime, sizeof kRunTime }, { "libsums.okso", kSums + 1, sizeof kSums - 1 } };
}  // namespace carried
extern "C" const okrun_carried okrun_program_images = { carried::kImages, 2 };
extern "C" const int openkal_process_lent = 1;

// --- what a binding of the library defines --------------------------------------------------
#if defined(_WIN32) && defined(__x86_64__)
#define IMAGE_ABI __attribute__((sysv_abi))
#else
#define IMAGE_ABI
#endif

inline okrun_library* sums() {
    static okrun_library* opened = nullptr;
    okrun_library* now = __atomic_load_n(&opened, __ATOMIC_ACQUIRE);
    if (now) return now;
    char why[512];
    okrun_library* const mine = okrun_open_library("libsums.okso", nullptr, why, sizeof why);
    if (!mine) { std::fprintf(stderr, "%s\n", why); std::abort(); }
    if (__atomic_compare_exchange_n(&opened, &now, mine, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return mine;
    okrun_close(mine);
    return now;
}

template <class R, class... A>
R image_call(const char* name, A... a) {
    void* const at = okrun_symbol(sums(), name);
    const struct entered { unsigned long long state = okrun_call_enter(); ~entered() { okrun_call_leave(state); } } in;
    return reinterpret_cast<R (IMAGE_ABI*)(A...)>(at)(a...);
}
inline long long sums_work(long long n) { return image_call<long long>("sums_work", n); }
inline int sums_records() { return image_call<int>("sums_records"); }
inline int sums_ended() { return image_call<int>("sums_ended"); }
inline void sums_write(const char* s) { image_call<void>("sums_write", s); }
inline void sums_exit(int status) { image_call<void>("sums_exit", status); }

// --- this program as a child -----------------------------------------------------------------
// A named value of this program and of what it starts; an empty one is none.
inline void set_value(const char* name, const std::string& value) {
#if defined(_WIN32)
    _putenv_s(name, value.c_str());
#else
    if (value.empty()) ::unsetenv(name); else ::setenv(name, value.c_str(), 1);
#endif
}
struct ended { int status; std::string said; };
inline ended run(const std::vector<std::string>& command) {
    std::string line;
    for (auto const& word : command) line += (line.empty() ? "\"" : " \"") + word + "\"";
#if defined(_WIN32)
    std::FILE* p = _popen(("\"" + line + "\"").c_str(), "rb");     // the command processor takes the outer quotes off
#else
    std::FILE* p = popen(line.c_str(), "r");
#endif
    if (!p) return { -1, "not started" };
    ended e{ -1, {} };
    char b[512];
    for (std::size_t n; (n = std::fread(b, 1, sizeof b, p)) > 0; )
        for (std::size_t i = 0; i < n; ++i) if (b[i] != '\r') e.said += b[i];
#if defined(_WIN32)
    e.status = _pclose(p);
#else
    const int s = pclose(p);
    e.status = WIFEXITED(s) ? WEXITSTATUS(s) : 128 + WTERMSIG(s);
#endif
    return e;
}

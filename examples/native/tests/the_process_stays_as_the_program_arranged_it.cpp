// A program of this system opens images and calls them, and its process stays its own
// (docs/native.md, openkal clause 10.2): `openkal_process_lent' in program.h states it.
//
//   1. how signals and faults are treated, the directory and the named values are the same
//      after the images were opened, used and closed as before main;
//   2. an image that writes where nobody reads any more has an error, and the program goes on;
//   3. an image finds a name where the program works now, and a named value as it is now.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <openkal/stream.h>
#include <openkal/types.h>
#include "program.h"
#if defined(_WIN32)
#include <windows.h>
#else
#include <csignal>
#include <fcntl.h>
#include <unistd.h>
extern char** environ;
#endif
import mcpplibs.mtest;
using namespace mcpplibs::mtest;
namespace fs = std::filesystem;

namespace {

// What an implementation of openkal arranges in a process of its own, as this one has it.
struct arranged {
    std::vector<void*> treatments;
    std::string directory;
    std::vector<std::string> values;
    bool operator==(const arranged&) const = default;
};
#if defined(_WIN32)
std::vector<void*> treatments() {
    const auto filter = SetUnhandledExceptionFilter(nullptr);
    SetUnhandledExceptionFilter(filter);
    return { reinterpret_cast<void*>(filter), reinterpret_cast<void*>(static_cast<std::uintptr_t>(GetErrorMode())) };
}
std::vector<std::string> values() {
    std::vector<std::string> all;
    char* const block = GetEnvironmentStringsA();
    for (const char* v = block; *v; v += std::strlen(v) + 1) all.push_back(v);
    FreeEnvironmentStringsA(block);
    return all;
}
void set(const char* name, const char* value) { _putenv_s(name, value ? value : ""); }
#else
std::vector<void*> treatments() {
    std::vector<void*> all;
    for (const int s : { SIGPIPE, SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT, SIGTERM, SIGINT, SIGHUP, SIGQUIT, SIGPROF, SIGCHLD }) {
        struct sigaction t{};
        ::sigaction(s, nullptr, &t);
        all.push_back(reinterpret_cast<void*>(t.sa_handler));
    }
    stack_t alternate{};
    ::sigaltstack(nullptr, &alternate);
    all.push_back((alternate.ss_flags & SS_DISABLE) ? nullptr : alternate.ss_sp);
    return all;
}
std::vector<std::string> values() {
    std::vector<std::string> all;
    for (char** v = environ; *v; ++v) all.push_back(*v);
    return all;
}
void set(const char* name, const char* value) { if (value) ::setenv(name, value, 1); else ::unsetenv(name); }
// Before any initialiser of openkal's (its first is of priority 101).
void* g_at_start[2];
[[gnu::constructor(100)]] void starts() {
    struct sigaction t{};
    ::sigaction(SIGPIPE, nullptr, &t); g_at_start[0] = reinterpret_cast<void*>(t.sa_handler);
    ::sigaction(SIGSEGV, nullptr, &t); g_at_start[1] = reinterpret_cast<void*>(t.sa_handler);
}
#endif
arranged now() { return { treatments(), fs::current_path().string(), values() }; }

std::string variable(const char* name) {
    char v[64];
    const int n = image_call<int>("sums_variable", name, static_cast<char*>(v), static_cast<std::size_t>(sizeof v));
    return n < 0 ? "<none>" : std::string(v, static_cast<std::size_t>(n));
}

}  // namespace

UTest stays{"what_the_program_arranged_stays", [] {
    const arranged before = now();
    char why[512];
    okrun_library* const held = okrun_open_library("libsums.okso", nullptr, why, sizeof why);
    expect(held != nullptr) << why;
    expect(eq(sums_work(100), 5050ll)) << "a call";
    expect(now() == before) << "while the images are there";
    okrun_close(held);
    expect(now() == before) << "after they were closed";
#if !defined(_WIN32)
    expect(before.treatments[0] == g_at_start[0] && before.treatments[1] == g_at_start[1]) << "and as this program was started with";
#endif
}};

UTest unread{"a_write_nobody_reads_is_an_error", [] {
#if defined(_WIN32)
    HANDLE read = nullptr, write = nullptr;
    expect(CreatePipe(&read, &write, nullptr, 0) != 0) << "a pipe";
    CloseHandle(read);
    const int r = image_call<int>("sums_write_to", reinterpret_cast<std::uintptr_t>(write));
    CloseHandle(write);
#else
    struct sigaction ends{}, was{};
    ends.sa_handler = SIG_DFL;                      // one such signal would end this program
    ::sigaction(SIGPIPE, &ends, &was);
    int p[2];
    expect(::pipe(p) == 0) << "a pipe";
    ::close(p[0]);
    const int r = image_call<int>("sums_write_to", static_cast<std::uintptr_t>(p[1]));
    ::close(p[1]);
    ::sigaction(SIGPIPE, &was, nullptr);
#endif
    expect(r < 0) << "the image has the error" << r;
}};

UTest of_now{"a_name_and_a_value_are_those_of_now", [] {
    const fs::path before = fs::current_path(), at = fs::canonical(fs::temp_directory_path()) / ("okrun-native-" + std::to_string(std::rand()));
    for (const char* d : { "one", "two" }) { fs::create_directories(at / d); std::ofstream(at / d / d) << d; }
    fs::current_path(at / "one");
    const bool in_one = image_call<int>("sums_finds", "one") == 1 && image_call<int>("sums_finds", "two") == 0;
    fs::current_path(at / "two");
    const bool in_two = image_call<int>("sums_finds", "two") == 1 && image_call<int>("sums_finds", "one") == 0;
    fs::current_path(before);
    fs::remove_all(at);
    expect(in_one) << "in the first directory";
    expect(in_two) << "and, once the program works there, in the second";
    set("OKRUN_NATIVE", "one");
    expect(eq(variable("OKRUN_NATIVE"), std::string("one"))) << "set by the program";
    set("OKRUN_NATIVE", "two");
    expect(eq(variable("OKRUN_NATIVE"), std::string("two"))) << "and set again";
    set("OKRUN_NATIVE", nullptr);
    expect(eq(variable("OKRUN_NATIVE"), std::string("<none>"))) << "and taken away";
}};

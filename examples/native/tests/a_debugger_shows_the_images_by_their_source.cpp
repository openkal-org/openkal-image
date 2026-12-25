// This program under a debugger (docs/debugging.md): it stops in a function of an image, which the debugger shows by
// its source line and its variables, though the program states nothing of it: its images are announced because a
// debugger holds it. One of the two images holds what a debugger reads. Of the other `okld debug-split' has kept
// it apart, and OKRUN_DEBUG_PATH names the directory; without it the program runs, and that image is not shown.
//
// DEBUGGER is the debugger's program, which CI states for each system. Where it is not stated, gdb is taken where it
// is found, and where it is not nothing is tested here.
#include <filesystem>
#include <fstream>
#include "program.h"
import mcpplibs.mtest;
using namespace mcpplibs::mtest;
namespace fs = std::filesystem;

namespace {

std::string debugger() {
    if (const char* stated = std::getenv("DEBUGGER"); stated && *stated) return stated;
    return run({ "gdb", "--version" }).status == 0 ? "gdb" : "";
}

// The program's child under the debugger, stopped at a function of an image, named with its source file since the
// program's own function that calls it has the same name, and then let go on. What the debugger is told lies in a
// file: the gdb.exe of a MinGW distribution is a launcher that takes a command of two words apart.
ended stopped_at(const std::string& by, const std::string& source, const std::string& function) {
    const bool lldb = fs::path(by).stem().string().starts_with("lldb");
    const std::string told = "target/debugger-commands";
    {
        std::ofstream out(told);
        if (lldb) out << "settings set plugin.jit-loader.gdb.enable on\nbreakpoint set --file " << source << " --name " << function
                      << "\nrun\nthread backtrace\nframe variable\nbreakpoint delete --force\ncontinue\n";
        else out << "set pagination off\nset breakpoint pending on\nbreak " << source << ":" << function
                 << "\nrun\nbacktrace\ninfo args\ndelete\ncontinue\n";
    }
    std::vector<std::string> line = lldb ? std::vector<std::string>{ by, "--no-lldbinit", "--batch", "--source", told, "--" }
                                         : std::vector<std::string>{ by, "--nx", "--quiet", "--batch", "-x", told, "--args" };
    for (const auto& word : child_command("sums")) line.push_back(word);
    return run(line);
}

bool states(const ended& e, std::initializer_list<const char*> all) {
    for (const char* one : all) if (!e.said.contains(one)) return false;
    return true;
}
// GDB's words and LLDB's.
bool stopped(const ended& e) { return e.said.contains("Breakpoint 1, ") || e.said.contains("stop reason = breakpoint"); }

// The stack goes on from the image into this program: the function that called it. mcpp links a program of MSVC's ABI
// without the file a debugger reads its symbols from, and there the program's frames are addresses.
#if defined(_MSC_VER)
constexpr const char* kCaller = "frame #2: ";
#else
constexpr const char* kCaller = "program.h:";
#endif

}  // namespace

child sums_of_four{"sums", [](std::vector<std::string>) { return sums_work(4) == 10 ? 0 : 1; }};

UTest by_source{"a_debugger_stops_in_an_image_at_its_source", [] {
    const std::string by = debugger();
    if (by.empty()) { std::puts("  no debugger is here, and nothing was tested"); return; }
    set_value("OKRUN_DEBUG_PATH", (fs::current_path() / "images" / "debug").string());
    const ended library = stopped_at(by, "sums.c", "sums_work");
    expect(stopped(library) && states(library, { "sums.c:", "n = 4", kCaller, "the library ends\n" })) << "an image that holds what a debugger reads:\n" << library.said;
    const ended runtime = stopped_at(by, "runtime.c", "rt_here");
    expect(stopped(runtime) && states(runtime, { "runtime.c:", "sums.c:", kCaller, "the library ends\n" })) << "one whose debug file lies apart:\n" << runtime.said;
    set_value("OKRUN_DEBUG_PATH", "");
    const ended apart = stopped_at(by, "sums.c", "sums_work");
    expect(stopped(apart) && states(apart, { "n = 4", "the library ends\n" })) << "without the directory of the debug files:\n" << apart.said;
    expect(!stopped(stopped_at(by, "runtime.c", "rt_here"))) << "the image whose debug file is not found is not shown";
}};

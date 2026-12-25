// This program under a debugger (docs/debugging.md): it stops in a function of an image, which the debugger shows by
// its source line and its variables, though the program states nothing of it: its images are announced because a
// debugger holds it. One of the two images holds what a debugger reads. Of the other `okld debug-split' has kept
// it apart, and OKRUN_DEBUG_PATH names the directory; without it the program runs, and that image is not shown.
//
// DEBUGGER is the debugger's program, which CI states for each system. Where it is not stated, gdb is taken where it
// is found, and where it is not nothing is tested here.
#include <filesystem>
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
// program's own function that calls it has the same name, and then let go on.
ended stopped_at(const std::string& by, const std::string& source, const std::string& function) {
    const bool lldb = fs::path(by).stem().string().starts_with("lldb");
    std::vector<std::string> line = { by };
    const auto say = [&](std::initializer_list<const char*> words) { line.insert(line.end(), words.begin(), words.end()); };
    const std::string at = lldb ? "breakpoint set --file " + source + " --name " + function : "break " + source + ":" + function;
    if (lldb) say({ "--no-lldbinit", "--batch", "-o", "settings set plugin.jit-loader.gdb.enable on", "-o" });
    else say({ "--nx", "--quiet", "--batch", "-ex", "set pagination off", "-ex", "set breakpoint pending on", "-ex" });
    line.push_back(at);
    if (lldb) say({ "-o", "run", "-o", "thread backtrace", "-o", "frame variable", "-o", "breakpoint delete --force", "-o", "continue", "--" });
    else say({ "-ex", "run", "-ex", "backtrace", "-ex", "info args", "-ex", "delete", "-ex", "continue", "--args" });
    for (const auto& word : child_command("sums")) line.push_back(word);
    return run(line);
}

bool states(const ended& e, std::initializer_list<const char*> all) {
    for (const char* one : all) if (!e.said.contains(one)) return false;
    return true;
}

}  // namespace

child sums_of_four{"sums", [](std::vector<std::string>) { return sums_work(4) == 10 ? 0 : 1; }};

UTest by_source{"a_debugger_stops_in_an_image_at_its_source", [] {
    const std::string by = debugger();
    if (by.empty()) { std::puts("  no debugger is here, and nothing was tested"); return; }
    set_value("OKRUN_DEBUG_PATH", (fs::current_path() / "images" / "debug").string());
    const ended library = stopped_at(by, "sums.c", "sums_work");
    expect(states(library, { "sums.c:", "n = 4", "program.h:", "the library ends\n" })) << "an image that holds what a debugger reads:\n" << library.said;
    const ended runtime = stopped_at(by, "runtime.c", "rt_here");
    expect(states(runtime, { "runtime.c:", "sums.c:", "program.h:", "the library ends\n" })) << "one whose debug file lies apart:\n" << runtime.said;
    set_value("OKRUN_DEBUG_PATH", "");
    const ended apart = stopped_at(by, "sums.c", "sums_work");
    expect(states(apart, { "n = 4", "the library ends\n" })) << "without the directory of the debug files:\n" << apart.said;
    expect(!stopped_at(by, "runtime.c", "rt_here").said.contains("program.h:")) << "the image whose debug file is not found is not shown";
}};

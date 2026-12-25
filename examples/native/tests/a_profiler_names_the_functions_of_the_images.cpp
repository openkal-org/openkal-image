// The profiler of Linux and the images of a program (docs/debugging.md): with OKRUN_PROF=perfmap the runner writes
// the map from which `perf' takes the names of functions that lie in no file it knows. One of the two images keeps
// its own names; those of the other are read from the file `okld debug-split' wrote.
//
// PERF is the profiler's program, which CI states. Where it is not stated the map alone is read; another system has
// no such map.
#if defined(__linux__)
#include <filesystem>
#include <fstream>
#include <iterator>
#include <unistd.h>
#endif
#include "program.h"
import mcpplibs.mtest;
using namespace mcpplibs::mtest;

child busy{"busy", [](std::vector<std::string>) {
#if defined(__linux__)
    std::printf("%d\n", static_cast<int>(::getpid()));
    std::fflush(stdout);
#endif
    return sums_work(200'000'000) > 0 ? 0 : 1;
}};

UTest named{"the_functions_of_the_images_have_their_names", [] {
#if defined(__linux__)
    namespace fs = std::filesystem;
    set_value("OKRUN_PROF", "perfmap");
    set_value("OKRUN_DEBUG_PATH", (fs::current_path() / "images" / "debug").string());
    const ended e = run(child_command("busy"));
    const fs::path map = "/tmp/perf-" + e.said.substr(0, e.said.find('\n')) + ".map";
    std::ifstream in(map);
    const std::string lines{ std::istreambuf_iterator<char>(in), {} };
    fs::remove(map);
    expect(lines.contains(" sums_work\n") && lines.contains(" lingers\n")) << "an image that keeps its names:\n" << lines;
    expect(lines.contains(" rt_here\n") && lines.contains(" starts\n")) << "one whose names are kept apart, those of its own functions among them:\n" << lines;
    if (const char* perf = std::getenv("PERF"); perf && *perf) {
        const fs::path data = fs::temp_directory_path() / ("okrun-perf-" + std::to_string(::getpid()));
        std::vector<std::string> record = { perf, "record", "--quiet", "--event", "cpu-clock", "--output", data.string(), "--" };
        for (const auto& word : child_command("busy")) record.push_back(word);
        const ended recorded = run(record);
        const ended report = run({ perf, "report", "--input", data.string(), "--stdio", "--percent-limit", "20" });
        fs::remove(data);
        fs::remove("/tmp/perf-" + recorded.said.substr(0, recorded.said.find('\n')) + ".map");
        expect(eq(recorded.status, 0)) << recorded.said;
        expect(report.said.contains("sums_work")) << "where the time went:\n" << report.said;
    }
    set_value("OKRUN_PROF", "");
#endif
}};

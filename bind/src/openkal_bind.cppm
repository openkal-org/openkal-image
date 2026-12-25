// mcpp.mcpplibs.openkal_bind --- a library published as an ok image (`.okso')
// and a C header, called from a program of any system (part 2 design §8).
//
// The library's own build.mcpp calls `bind':
//
//     import mcpp;
//     import mcpp.mcpplibs.openkal_bind;
//     int main() {
//         return mcpp::mcpplibs::openkal_bind::bind({
//             .header = "include/mathlib.h",
//             .image  = "lib/{arch}/libmathlib.okso",
//         });
//     }
//
// On an openkal target the image is linked as it is and placed beside the
// program. On every other target the header is read with clang and a C source is
// made that defines each of its functions under its own name: the first call
// opens the image through libokrun, and every call is made in the image's
// convention --- System V on x86-64, whatever the system's. The image is placed
// beside the program. A consumer depends on the library and includes its header
// as it would any other. What reads and writes is `openkal-interface'
// (docs/interface.md), the program that makes the interface of a whole package.
//
// THE HEADER STAYS AS IT IS WRITTEN, so what would have to be changed in it is
// refused, naming each declaration: a `long' or a `wchar_t', whose width is
// another on Windows; a variable; and what no interface can have. The library's
// author learns it on any system, not on the one it fails on.
//
// What is not checked, and is the library's to keep: memory is released by the
// side that allocated it (an interface creates and destroys in pairs), and no
// exception crosses.

module;
#include <cstdio>
#include <cstdlib>

export module mcpp.mcpplibs.openkal_bind;

import std;
import mcpp;

export namespace mcpp::mcpplibs::openkal_bind {

struct library {
    // The C header that states the interface, relative to the package root.
    std::string header;
    // The image, relative to the package root; `{arch}' is the target's
    // architecture (`x86_64', `aarch64').
    std::string image;
    // Directories the header's own `#include' lines are found in, relative
    // to the package root. The header's own directory is always one.
    std::vector<std::string> include_dirs = {};
    // The clang that reads the header (the build program's choice). Empty:
    // OPENKAL_BIND_CLANG, then the toolchain's C compiler when it is clang,
    // then the declared payload `xim:llvm'.
    std::string clang = {};
};

// 0 when the binding is configured (or a payload is being installed, after
// which the program runs again); 1 when the boundary is refused, with the
// reason reported. A build program returns it from `main'.
int bind(const library& lib);

}  // namespace mcpp::mcpplibs::openkal_bind

module :private;

import openkal.interface.c;
import openkal.interface.image;
import openkal.interface.reader;
import openkal.interface.result;
import openkal.interface.run;

namespace mcpp::mcpplibs::openkal_bind::detail {

namespace fs = std::filesystem;

bool windows_host() { return std::string_view(mcpp::host()).find("windows") != std::string_view::npos; }

bool is_clang(const fs::path& p) {
    const auto n = p.filename().string();
    return n.find("clang") != std::string::npos;
}

// Where the clang comes from (SPEC-007 R6.5): the build program's choice, the
// variable, the toolchain's own, the declared payload. Empty and pending while
// the payload is being installed.
struct found { std::string program; bool pending = false; };

found find_clang(const library& lib) {
    if (!lib.clang.empty()) {
        mcpp::decision("tool:mcpp.mcpplibs.openkal_bind:clang", "choice", lib.clang.c_str());
        return { lib.clang };
    }
    if (const char* e = std::getenv("OPENKAL_BIND_CLANG"); e && *e) {
        mcpp::decision("tool:mcpp.mcpplibs.openkal_bind:clang", "env", e);
        return { e };
    }
    for (const char* role : { "cc", "cxx" }) {
        const std::string t = mcpp::tool(role);
        if (!t.empty() && is_clang(t)) {
            // The C driver beside a clang++ is the same compiler.
            fs::path c = t;
            if (std::string(role) == "cxx") {
                auto n = c.filename().string();
                if (auto at = n.find("clang++"); at != std::string::npos) n.replace(at, 7, "clang");
                c = c.parent_path() / n;
            }
            mcpp::decision("tool:mcpp.mcpplibs.openkal_bind:clang", "choice", c.generic_string().c_str());
            return { c.generic_string() };
        }
    }
    const char* dir = mcpp::xpkg_request("xim", "llvm");
    if (mcpp::xpkg_pending()) return { {}, true };
    if (dir && *dir) {
        const fs::path c = fs::path(dir) / "bin" / (windows_host() ? "clang.exe" : "clang");
        mcpp::decision("tool:mcpp.mcpplibs.openkal_bind:clang", "payload", c.generic_string().c_str(), "", 0, "xim:llvm");
        return { c.generic_string() };
    }
    return {};
}

// A refusal: the build program's error output, and its exit status.
void refuse(const std::string& what, const std::string& hint) {
    std::fprintf(stderr, "error: %s\n", what.c_str());
    if (!hint.empty()) std::fprintf(stderr, "       help: %s\n", hint.c_str());
    std::fflush(stderr);
}

std::string arch_of(std::string_view triple) {
    if (triple.starts_with("x86_64") || triple.starts_with("amd64")) return "x86_64";
    if (triple.starts_with("aarch64") || triple.starts_with("arm64")) return "aarch64";
    return {};
}

std::string replace_all(std::string s, std::string_view from, std::string_view to) {
    for (std::size_t at = 0; (at = s.find(from, at)) != std::string::npos; at += to.size()) s.replace(at, from.size(), to);
    return s;
}

}  // namespace mcpp::mcpplibs::openkal_bind::detail

namespace mcpp::mcpplibs::openkal_bind {

int bind(const library& lib) {
    using namespace detail;
    const fs::path root = mcpp::manifest_dir();
    const std::string os = mcpp::target_os();
    std::string arch = mcpp::target_arch();
    if (arch.empty()) arch = arch_of(mcpp::target());
    const std::string image_rel = replace_all(lib.image, "{arch}", arch);
    const fs::path image = (root / image_rel).lexically_normal();
    const fs::path header = (root / lib.header).lexically_normal();
    const std::string label = std::format("{}", mcpp::package_name());
    mcpp::rerun_if_changed(image.generic_string().c_str());
    mcpp::rerun_if_changed(header.generic_string().c_str());
    mcpp::rerun_if_env_changed("OPENKAL_BIND_CLANG");

    std::error_code ec;
    if (!fs::is_regular_file(image, ec)) {
        refuse(std::format("{}: the image {} is not there", label, image.generic_string()),
               std::format("build the library's image for {} (`mcpp build --target {}-openkal'), or name it with `image'", arch, arch));
        return 1;
    }

    // An openkal program links the image as it is, and finds it beside itself.
    if (os == "openkal") {
        mcpp::link_flag(image.generic_string().c_str());
        mcpp::deploy(image_rel.c_str(), ".");
        return 0;
    }
    if (arch != "x86_64" && arch != "aarch64") {
        refuse(std::format("{}: an image has no convention on {}", label, mcpp::target()), "bind on an x86-64 or AArch64 target");
        return 1;
    }
    auto stem = fs::path(mcpp::tool("cc")).stem().string();
    for (auto& c : stem) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (os == "windows" && stem == "cl") {
        refuse(std::format("{}: MSVC's compiler cannot call the System V convention an x86-64 image uses", label),
               "build with the llvm toolchain (`mcpp toolchain default llvm@23.1.3'), whose clang converts the call");
        return 1;
    }

    // THE HEADER, READ AS THE IMAGE READS IT: C17 for the image's own target,
    // with the compiler's freestanding headers only.
    const found clang = find_clang(lib);
    if (clang.pending) return 0;
    if (clang.program.empty()) {
        refuse(std::format("{}: no clang to read {} with", label, lib.header),
               "name one (`.clang' in build.mcpp, or OPENKAL_BIND_CLANG), or build with the llvm toolchain");
        return 1;
    }
    const fs::path out = mcpp::out_dir();
    okb::question asked;
    asked.include_dirs.push_back(header.parent_path());
    for (const auto& d : lib.include_dirs) asked.include_dirs.push_back((root / d).lexically_normal());
    asked.headers.push_back(header.filename().generic_string());
    asked.standard = "c17";
    asked.scratch = out / "openkal-bind";
    asked.compile = okb::through_files(clang.program, { "--no-default-config", "-ffreestanding", "-nostdlibinc", std::format("--target={}-unknown-none-elf", arch) }, asked.scratch);
    const auto held = okb::image_of(image);
    if (!held) { refuse(std::format("{}: {}", label, held.error()), ""); return 1; }
    const std::vector<okb::image> images{ *held };
    const std::vector<std::set<std::string>> native;
    const okb::settings stated;
    okb::c_question question{ label, "openkal_bind", &asked, &images, &native, &stated, true };
    const auto made = okb::c_interface(question);
    if (!made) {
        refuse(std::format("{}: {} is not a C interface clang reads:\n{}", label, lib.header, made.error()),
               "the boundary is C (C17) with the freestanding headers: <stdint.h>, <stddef.h>, <stdbool.h>");
        return 1;
    }
    if (!made->missing.empty()) {
        std::string what = std::format("{}: the boundary of {} does not hold:", label, lib.header);
        for (const auto& m : made->missing) what += std::format("\n  - `{}' ({}): {}", m.name, m.at, m.why);
        refuse(what, "the interface between a program and an image is C, of fixed widths (openkal-image docs/bind.md)");
        return 1;
    }
    for (const auto& f : made->files) {
        const auto file = out / f.name;
        fs::create_directories(file.parent_path());
        if (okb::text_of(file) != f.text) std::ofstream(file, std::ios::binary | std::ios::trunc) << f.text;
    }
    mcpp::include_dir(header.parent_path().generic_string().c_str());
    for (const auto& source : made->sources) mcpp::generated((out / source).generic_string().c_str());
    mcpp::deploy(image_rel.c_str(), ".");
    return 0;
}

}  // namespace mcpp::mcpplibs::openkal_bind

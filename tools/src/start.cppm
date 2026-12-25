// Starting a program across openkal: how a name is found, what environment it is
// given, and a run whose three streams are files. For okprof and `okld abi'.
module;
// Headers, not `import std', for the reason abi.cppm states.
#include <cstdio>
#include <filesystem>
#include <format>
#include <optional>
#include <random>
#include <ranges>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
#include <openkal.h>

export module openkal.tools.start;

export {

// A name as openkal names things: the supplied directory that is the longest
// prefix of it, and the rest. A name without a separator is looked for on PATH.
bool locate(const std::string& path, kal_dir& dir, std::string& rest);
std::optional<std::string> on_path(const std::string& name);

// This program's environment, a `NAME=value' each, but for the variable `without'.
std::vector<std::string> environment_without(std::string_view without);

// What a program wrote, and whether it ended with zero of its own accord; or why
// it was not run.
struct captured {
    bool ran = false, ok = false;
    std::string out, err, why;
};

// Runs `command' with `input' as its input. Its three streams are files of a
// directory of their own in the system's directory for temporary files, which is
// removed however this returns.
captured run_captured(const std::vector<std::string>& command, std::string_view input);

// A file as a whole, read and written through <cstdio>: a stream of the standard
// library in a module of this package would be linked into okrun as well, with
// its initialisers, since each program holds the objects of them all.
std::optional<std::string> contents_of(const std::filesystem::path& file);
bool write_contents(const std::filesystem::path& file, std::string_view text);

}  // export

module :private;

bool locate(const std::string& path, kal_dir& dir, std::string& rest) {
    auto separator = [](char c) { return c == '/' || c == '\\'; };
    const bool absolute = !path.empty() && (separator(path[0]) || (path.size() > 1 && path[1] == ':'));
    if (!absolute) {
        char name[8]; kal_uintptr len = 0;
        if (kal_fs_preopen(0, &dir, name, sizeof name, &len) != kal_ok) return false;
        rest = path;
        return true;
    }
    std::size_t best = 0; bool found = false;
    for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
        kal_dir d{}; char name[1024]; kal_uintptr len = 0;
        if (kal_fs_preopen(i, &d, name, sizeof name, &len) != kal_ok || len == 0 || len >= sizeof name) continue;
        const std::string_view n(name, len);
        if (!path.starts_with(n)) continue;
        if (!separator(n.back()) && path.size() > len && !separator(path[len])) continue;
        if (found && len <= best) continue;
        best = len; found = true; dir = d;
    }
    if (!found) return false;
    rest = path.substr(best);
    while (!rest.empty() && separator(rest.front())) rest.erase(0, 1);
    return true;
}

std::optional<std::string> on_path(const std::string& name) {
    if (name.find('/') != std::string::npos || name.find('\\') != std::string::npos) return name;
    char list[8192];
    const kal_intptr n = kal_env_var("PATH", 4, list, sizeof list - 1);
    if (n <= 0 || n >= static_cast<kal_intptr>(sizeof list)) return std::nullopt;
    char system[16];
    const kal_intptr sn = kal_env_system(system, sizeof system);
    const bool windows = sn == 7 && std::string_view(system, 7) == "windows";
    const char sep = windows ? ';' : ':';
    for (auto part : std::views::split(std::string_view(list, static_cast<std::size_t>(n)), sep)) {
        std::string dirName(part.begin(), part.end());
        if (dirName.empty()) continue;
        for (const char* ext : {"", ".exe"}) {
            if (!windows && *ext) continue;
            const std::string candidate = dirName + "/" + name + ext;
            kal_dir d{}; std::string rest;
            if (!locate(candidate, d, rest)) continue;
            kal_node_info info{};
            info.self_size = sizeof info;
            if (kal_fs_info(d, rest.c_str(), rest.size(), 0, KAL_INFO_KIND, &info) == kal_ok && info.kind == kal_node_file)
                return candidate;
        }
    }
    return std::nullopt;
}

std::vector<std::string> environment_without(std::string_view without) {
    std::vector<std::string> env;
    for (kal_uintptr i = 0; i < kal_env_var_count(); ++i) {
        // var_at enumerates names; var obtains the value, including an empty one.
        char name[16384], value[16384];
        const kal_intptr n = kal_env_var_at(i, name, sizeof name);
        if (n <= 0 || n >= static_cast<kal_intptr>(sizeof name)) continue;
        const std::string key(name, static_cast<std::size_t>(n));
        if (key == without) continue;
        const kal_intptr v = kal_env_var(name, static_cast<kal_uintptr>(n), value, sizeof value);
        if (v < 0 || v >= static_cast<kal_intptr>(sizeof value)) continue;
        env.push_back(key + "=" + std::string(value, static_cast<std::size_t>(v)));
    }
    return env;
}

captured run_captured(const std::vector<std::string>& command, std::string_view input) {
    namespace fs = std::filesystem;
    captured done;
    const auto refused = [&](std::string why) { done.why = std::move(why); return done; };

    std::string program = command.front();
    if (program.find('/') != std::string::npos || program.find('\\') != std::string::npos)
        program = fs::absolute(program).lexically_normal().generic_string();
    const auto found = on_path(program);
    kal_dir base{}; std::string rest;
    if (!found || !locate(*found, base, rest)) return refused("it is not found");

    struct scratch {
        fs::path at;
        ~scratch() { std::error_code ec; if (!at.empty()) fs::remove_all(at, ec); }
    } own;
    std::error_code ec;
    const auto temporary = fs::temp_directory_path(ec);
    std::random_device random;
    for (int tries = 0; !ec && own.at.empty() && tries < 8; ++tries) {
        const auto name = temporary / std::format("okld-{:08x}{:08x}", random(), random());
        if (fs::create_directory(name, ec) && !ec) own.at = name;
    }
    if (own.at.empty()) return refused("no directory for temporary files can be made");
    if (!write_contents(own.at / "in", input)) return refused("its input cannot be written");

    struct file {
        kal_file f{}; bool open = false;
        ~file() { if (open) kal_close(kal_handle{ KAL_KIND_FILE, f.h }); }
        kal_stream stream() const { return kal_stream_of(kal_handle{ KAL_KIND_FILE, f.h }); }
    } in, out, err;
    const auto opened = [&](file& into, const char* name, kal_uintptr how) {
        kal_dir dir{}; std::string leaf;
        if (!locate((own.at / name).generic_string(), dir, leaf)) return false;
        into.open = kal_fs_open(dir, leaf.c_str(), leaf.size(), how, &into.f) == kal_ok;
        return into.open;
    };
    const kal_uintptr to_write = KAL_OPEN_WRITE | KAL_OPEN_CREATE | KAL_OPEN_EXCLUSIVE;
    if (!opened(in, "in", KAL_OPEN_READ) || !opened(out, "out", to_write) || !opened(err, "err", to_write))
        return refused("its streams cannot be opened");

    const auto env = environment_without({});
    std::vector<const char*> argv, envp;
    std::vector<kal_uintptr> argl, envl;
    for (const auto& a : command) { argv.push_back(a.c_str()); argl.push_back(a.size()); }
    for (const auto& e : env) { envp.push_back(e.c_str()); envl.push_back(e.size()); }
    kal_dir work{};
    {
        char name[8]; kal_uintptr len = 0;
        kal_fs_preopen(0, &work, name, sizeof name, &len);
    }
    const kal_spawn how{ base, work, nullptr, nullptr, 0, 0 };
    const kal_spawn_streams streams{ in.stream(), out.stream(), err.stream() };
    kal_process child{};
    const int e = kal_process_spawn(&how, rest.c_str(), rest.size(), argv.data(), argl.data(), argv.size(),
                                    envp.data(), envl.data(), envp.size(), &streams, &child);
    if (e != kal_ok) return refused(std::format("it could not be started (openkal {})", e));
    int status = 0, terminated = 0;
    const int ended = kal_process_wait(child, &status, &terminated);
    kal_close(kal_handle{ KAL_KIND_PROCESS, child.h });
    if (ended != kal_ok) return refused(std::format("its end could not be waited for (openkal {})", ended));
    done.ran = true;
    done.ok = !terminated && status == 0;
    done.out = contents_of(own.at / "out").value_or("");
    done.err = contents_of(own.at / "err").value_or("");
    return done;
}

std::optional<std::string> contents_of(const std::filesystem::path& file) {
    std::FILE* from = std::fopen(file.string().c_str(), "rb");
    if (!from) return std::nullopt;
    std::string out;
    char block[65536];
    for (std::size_t n; (n = std::fread(block, 1, sizeof block, from)) > 0;) out.append(block, n);
    const bool whole = !std::ferror(from);
    std::fclose(from);
    return whole ? std::optional<std::string>(std::move(out)) : std::nullopt;
}

bool write_contents(const std::filesystem::path& file, std::string_view text) {
    std::FILE* to = std::fopen(file.string().c_str(), "wb");
    if (!to) return false;
    const bool written = std::fwrite(text.data(), 1, text.size(), to) == text.size();
    return std::fclose(to) == 0 && written;
}

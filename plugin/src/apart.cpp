// A plugin in a program of its own (docs/plugin.md, "Where a plugin runs"): `okplug', which lies beside the host, is
// started by openkal alone --- the directories it is given, its limits, its end with the host's --- places the file,
// says what it states, and starts it where the host finds it fits. Its end, however it comes, is `openidl::Ended'.
module;
#include <openkal/conn.h>
#include <openkal/env.h>
#include <openkal/fs.h>
#include <openkal/process.h>
#include <openkal/stream.h>
#include <openkal/timeout.h>
#include <openkal/version.h>
#include "optional.h"
#include <oki_beside.h>

module openkal.plugin;

import std;

#include "wire.h"

namespace openkal::plugin::detail {

std::filesystem::path this_program() {
    char name[4096];
    const kal_intptr n = kal_env_image(name, sizeof name);
    if (n <= 0 || n > static_cast<kal_intptr>(sizeof name))
        throw std::runtime_error("openkal.plugin: this system does not name the program, beside which okplug lies");
    return std::filesystem::absolute(std::filesystem::path(std::u8string(name, name + n))).lexically_normal();
}

std::string value_of(const std::string& name) {
    const kal_intptr n = kal_env_var(name.data(), name.size(), nullptr, 0);
    if (n <= 0) return {};
    std::string value(static_cast<std::size_t>(n), '\0');
    if (kal_env_var(name.data(), name.size(), value.data(), value.size()) != n) return {};
    return value;
}

namespace {

namespace wire = openkal_plugin_wire;
using std::chrono::steady_clock;

// ---------------------------------------------------------------- what the system can hold a program to

void refuse_unheld(const options& how, const std::string& file) {
    const auto refuse = [&](std::string_view what) {
        throw std::runtime_error(std::format("{}: {}", file, what));
    };
    // An image may run where no program is started for it (src/optional.h).
    if (!OPENKAL_PLUGIN_BOUND(kal_process_spawn) || !OPENKAL_PLUGIN_BOUND(kal_conn_pair)
        || !OPENKAL_PLUGIN_BOUND(kal_fs_preopen))
        refuse("this system starts no program of its own for a plugin; open it `here'");
    const kal_uintptr held = kal_props(KAL_IFACE_PROCESS);
    if (how.where == confined) {
        if (!(held & KAL_PROCESS_PROP_CONFINE))
            refuse("`confined' asks that the plugin use the directories it is given and no others, and this system "
                   "does not hold a program to that; open it `apart'");
        if (!(held & KAL_PROCESS_PROP_NO_NETWORK))
            refuse("`confined' asks that the plugin use no network, and this system does not keep a program off it; "
                   "open it `apart'");
    }
    const bool limits = (held & KAL_PROCESS_PROP_JOB)
                     && (held & (KAL_PROCESS_PROP_JOB_LIMIT_HARD | KAL_PROCESS_PROP_JOB_LIMIT_SUPERVISED));
    if (how.memory != 0 && !limits) refuse("this system holds no program to a limit of memory (`memory')");
    if (how.processor.count() != 0 && !(limits && (held & KAL_PROCESS_PROP_JOB_CPU)))
        refuse("this system holds no program to a limit of processor time (`processor')");
}

// ---------------------------------------------------------------- names

std::string generic(const std::filesystem::path& path) {
    const auto utf8 = path.generic_u8string();
    std::string name(utf8.begin(), utf8.end());
    while (name.size() > 1 && name.back() == '/') name.pop_back();
    return name;
}

std::filesystem::path whole_name(const std::filesystem::path& path) {
    return std::filesystem::absolute(path).lexically_normal();
}

struct Directory {
    kal_dir dir{};
    Directory() = default;
    explicit Directory(kal_dir held) : dir(held) {}
    Directory(Directory&& from) noexcept : dir(std::exchange(from.dir, kal_dir{})) {}
    Directory& operator=(Directory&& from) noexcept {
        std::swap(dir, from.dir);
        return *this;
    }
    ~Directory() {
        if (dir.h != 0) kal_close(kal_handle{ KAL_KIND_DIR, dir.h });
    }
};

// The directory at the absolute name `name', opened beneath the directory of this program's that holds it.
std::optional<Directory> opened(const std::string& name) {
    kal_dir base{};
    std::size_t held = 0;
    bool found = false;
    for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
        kal_dir dir{};
        char raw[4096];
        kal_uintptr length = 0;
        if (kal_fs_preopen(i, &dir, raw, sizeof raw, &length) != kal_ok || length >= sizeof raw) continue;
        std::string prefix(raw, length);
        std::ranges::replace(prefix, '\\', '/');
        while (!prefix.empty() && prefix.back() == '/') prefix.pop_back();   // a root's name is then empty
        const bool beneath = name.starts_with(prefix) && (name.size() == prefix.size() || name[prefix.size()] == '/');
        if (!beneath || (found && prefix.size() < held)) continue;
        base = dir;
        held = prefix.size();
        found = true;
    }
    if (!found) return std::nullopt;
    std::string_view rest = std::string_view(name).substr(held);
    while (!rest.empty() && rest.front() == '/') rest.remove_prefix(1);
    if (rest.empty()) rest = ".";
    Directory out;
    if (kal_fs_open_dir(base, rest.data(), rest.size(), &out.dir) != kal_ok) return std::nullopt;
    return out;
}

// What the program is given: directories at their names, the first the plugin's own.
class Grants {
public:
    // A directory asked for twice is given once, to be written where either asks that.
    void ask(const std::filesystem::path& directory, bool writable, bool required) {
        const std::string name = generic(directory);
        for (Asked& asked : asked_)
            if (asked.name == name) {
                asked.writable |= writable;
                asked.required |= required;
                return;
            }
        asked_.push_back({ name, writable, required });
    }

    // The directory of an image, and what the image needs behind a link there, as an installed run-time lies
    // (oki_beside.h).
    void ask_image(const std::filesystem::path& directory) {
        ask(directory, false, true);
        const std::optional<Directory> whole = opened(generic(directory));
        for (const char* below : oki_beside::places) {
            const std::optional<Directory> there = opened(generic(directory / below));
            if (whole && there && oki_beside::given(whole->dir, below, there->dir)) ask(directory / below, false, false);
        }
    }

    // Opens what was asked for; one that need not be there is left out where it is not.
    std::vector<kal_preopen> open() {
        std::vector<kal_preopen> out;
        for (const Asked& asked : asked_) {
            std::optional<Directory> whole = opened(asked.name);
            if (!whole) {
                if (asked.required)
                    throw std::invalid_argument(std::format("openkal.plugin: {} is not a directory to be given", asked.name));
                continue;
            }
            if (!asked.writable) *whole = to_be_read(*whole, asked.name);
            out.push_back({ whole->dir, asked.name.c_str(), asked.name.size() });
            directories_.push_back(std::move(*whole));
        }
        return out;
    }

private:
    struct Asked {
        std::string name;
        bool writable = false, required = false;
    };
    // A directory that cannot be given to be read is not given to be written instead.
    static Directory to_be_read(const Directory& whole, const std::string& name) {
        kal_dir_rights rights{};
        rights.self_size = sizeof rights;
        rights.flags = KAL_DIR_READ_ONLY;
        Directory less;
        if (const int status = kal_fs_dir_attenuate(whole.dir, &rights, &less.dir); status != kal_ok)
            throw std::runtime_error(
                std::format("openkal.plugin: {} cannot be given to be read only (openkal status {})", name, status));
        return less;
    }
    std::vector<Asked> asked_;
    std::vector<Directory> directories_;
};

// The directories of OKRUN_PATH, where a run-time of images lies (docs/images.md).
std::vector<std::filesystem::path> run_time_directories() {
    char system[16];
    const kal_intptr n = kal_env_system(system, sizeof system);
    const char separator = n == 7 && std::string_view(system, 7) == "windows" ? ';' : ':';
    std::vector<std::filesystem::path> out;
    for (const auto part : std::views::split(value_of("OKRUN_PATH"), separator))
        if (const std::string_view name(part.begin(), part.end()); !name.empty())
            out.push_back(whole_name(std::filesystem::path(std::u8string(name.begin(), name.end()))));
    return out;
}

// The named values the program starts with: the host's, and of a confined one those the loader reads alone, for a
// value may hold what a plugin that is not trusted shall not have.
std::vector<std::string> environment(bool all) {
    std::vector<std::string> out;
    for (kal_uintptr i = 0; i < kal_env_var_count(); ++i) {
        char name[1024];
        const kal_intptr n = kal_env_var_at(i, name, sizeof name);
        if (n <= 0 || n >= static_cast<kal_intptr>(sizeof name)) continue;
        const std::string key(name, static_cast<std::size_t>(n));
        if (all || key.starts_with("OKRUN_")) out.push_back(key + "=" + value_of(key));
    }
    return out;
}

std::string time_of(std::chrono::nanoseconds time) {
    if (time < std::chrono::seconds(1))
        return std::format("{} ms", std::chrono::duration_cast<std::chrono::milliseconds>(time).count());
    return std::format("{} s", std::chrono::duration<double>(time).count());
}

// ---------------------------------------------------------------- the host's side

struct Connection {
    kal_conn near{}, far{};
    Connection() {
        if (kal_conn_pair(wire::shape, &near, &far) != kal_ok)
            throw std::runtime_error("openkal.plugin: this system gives no connection to another program");
    }
    ~Connection() {
        if (near.h != 0) wire::close(near);
        if (far.h != 0) wire::close(far);
    }
    void close_far() noexcept {
        wire::close(far);
        far = {};
    }
};

class Apart final : public Link {
public:
    Apart(std::uint64_t control, kal_process process, kal_job job, const options& how, std::string file)
        : Link(control), process_(process), job_(job), memory_(how.memory), processor_(how.processor), call_(how.call),
          file_(std::move(file)) {
        if (call_.count() != 0) watch_ = std::thread([this] { watch(); });
    }

    // Closes what this side made, asks the program to end and ends it where it does not within 5 s.
    ~Apart() override {
        {
            const std::lock_guard lock(watch_mutex_);
            stopping_ = true;
            watched_.notify_all();
        }
        if (watch_.joinable()) watch_.join();
        hang_up();
        wire::send(control(), wire::quit, 0, 0, {});
        collect(std::chrono::seconds(5));
        if (job_.h != 0) {
            kal_process_job_terminate(job_);   // what the plugin started
            kal_close(kal_handle{ KAL_KIND_JOB, job_.h });
        }
        if (listening_.joinable()) listening_.join();
        join(std::nullopt);
        wire::close(control());
        kal_close(kal_handle{ KAL_KIND_PROCESS, process_.h });
    }

    [[nodiscard]] kal_conn control() const noexcept { return { static_cast<kal_uintptr>(control_) }; }

    // Serves the connections the plugin makes, from another thread of the host's.
    void listen() {
        listening_ = std::thread([this] { run(); });
    }

    // What the program says of the file, before it starts it. It says so on the connection of this link, whose other
    // end `sent' is, once it has said on `boot' that it has that end.
    wire::Message first_word(kal_conn boot, Connection& sent) {
        const bool watched = entered();
        const std::optional<wire::Message> has = wire::receive(boot);
        sent.close_far();
        std::optional<wire::Message> message;
        if (has && has->kind == wire::taken) message = wire::receive(control());
        if (watched) left();
        if (!message) throw openidl::Ended(why_gone());
        wire::close_all(message->handles);
        return std::move(*message);
    }

protected:
    std::string lost() override {
        collect(std::chrono::seconds(5));
        const std::string head = file_ + ": ";
        if (timed_out_)
            return head + std::format("a call took longer than {}; the plugin's program was ended", time_of(call_));
        if (terminated_ == KAL_TERMINATED_LIMIT) {
            if (memory_ != 0 && processor_.count() != 0)
                return head + "the plugin's program used more memory or processor time than it was given";
            if (memory_ != 0) return head + std::format("the plugin's program used more than its {} bytes", memory_);
            return head + std::format("the plugin's program used more than its {} of processor time", time_of(processor_));
        }
        if (terminated_ != 0) return head + "the plugin's program crashed";
        return head + std::format("the plugin's program ended with status {}", status_);
    }

    bool entered() noexcept override {
        if (call_.count() == 0) return false;
        const std::lock_guard lock(watch_mutex_);
        const bool outermost = deadlines_.emplace(std::this_thread::get_id(), steady_clock::now() + call_).second;
        watched_.notify_all();
        return outermost;
    }
    void left() noexcept override {
        const std::lock_guard lock(watch_mutex_);
        deadlines_.erase(std::this_thread::get_id());
    }

private:
    void watch() noexcept {
        std::unique_lock lock(watch_mutex_);
        while (!stopping_) {
            if (deadlines_.empty()) {
                watched_.wait(lock);
                continue;
            }
            const auto first = std::ranges::min_element(deadlines_, {}, [](const auto& entry) { return entry.second; })->second;
            if (steady_clock::now() < first) {
                watched_.wait_until(lock, first);
                continue;
            }
            timed_out_ = true;
            end();
            return;
        }
    }

    void end() noexcept {
        if (job_.h != 0) kal_process_job_terminate(job_);
        else kal_process_terminate(process_);
    }

    void collect(std::chrono::nanoseconds limit) noexcept {
        const std::lock_guard lock(collect_mutex_);
        if (collected_) return;
        int status = 0, terminated = 0;
        if (kal_timeout_wait_process(process_, static_cast<kal_u64>(limit.count()), &status, &terminated) != kal_ok) {
            end();
            kal_process_wait(process_, &status, &terminated);
        }
        status_ = status;
        terminated_ = terminated;
        collected_ = true;
    }

    kal_process process_;
    kal_job job_;
    const std::size_t memory_;
    const std::chrono::nanoseconds processor_, call_;
    const std::string file_;
    std::thread listening_, watch_;
    std::mutex watch_mutex_;
    std::condition_variable watched_;
    std::map<std::thread::id, steady_clock::time_point> deadlines_;
    bool stopping_ = false;
    std::atomic<bool> timed_out_ = false;
    std::mutex collect_mutex_;
    bool collected_ = false;
    int status_ = 0, terminated_ = 0;
};

// ---------------------------------------------------------------- starting it

struct Program {
    Directory directory;
    std::string name;
};

Program program_beside(const std::filesystem::path& host) {
    const std::filesystem::path directory = host.parent_path();
    for (const std::string_view name : programs()) {
        std::error_code unknown;
        if (!std::filesystem::exists(directory / name, unknown)) continue;
        if (std::optional<Directory> opened_at = opened(generic(directory)))
            return { std::move(*opened_at), std::string(name) };
    }
    // A host in an okb, where its other programs are: started as `okplug', it enters that one (docs/okb.md, 5).
    if (host.extension() == ".okb")
        if (std::optional<Directory> opened_at = opened(generic(directory)))
            return { std::move(*opened_at), host.filename().string() };
    throw std::runtime_error(std::format("openkal.plugin: {} is not beside the program, in {}; a program that opens a "
                                         "plugin apart has it there", programs().front(), generic(directory)));
}

// The file, apart: a name with no separator is a file beside the host.
std::filesystem::path plugin_file(const std::filesystem::path& file, const std::filesystem::path& host) {
    const std::filesystem::path at = file.has_parent_path() ? whole_name(file) : host.parent_path() / file;
    std::error_code unknown;
    if (!std::filesystem::is_regular_file(at, unknown))
        throw std::runtime_error(std::format("{}: there is no such file", shown(at)));
    return at;
}

kal_process started(const Program& program, Grants& grants, const options& how, const Connection& boot,
                    kal_job& job) {
    const std::vector<kal_preopen> given = grants.open();
    kal_uintptr flags = 0;
    const kal_uintptr held = kal_props(KAL_IFACE_PROCESS);
    if (held & KAL_PROCESS_PROP_BOUND_LIFETIME) flags |= KAL_SPAWN_BOUND_LIFETIME;
    if (how.where == confined) flags |= KAL_SPAWN_CONFINE | KAL_SPAWN_NO_NETWORK;
    const kal_spawn what{ program.directory.dir, given.front().dir, (held & KAL_PROCESS_PROP_JOB) ? &job : nullptr,
                          given.data(), given.size(), flags };

    const char* words[] = { "okplug", "--serve" };
    const kal_uintptr word_lengths[] = { 6, 7 };
    const std::vector<std::string> values = environment(how.where != confined);
    std::vector<const char*> value_words;
    std::vector<kal_uintptr> value_lengths;
    for (const std::string& value : values) {
        value_words.push_back(value.c_str());
        value_lengths.push_back(value.size());
    }
    // Its standard input is the connection the host speaks to it on first, which the host closes once it has
    // listened; what it prints goes to the host's standard error.
    const kal_spawn_streams streams{ kal_stream_of(kal_handle{ KAL_KIND_CONN, boot.far.h }), kal_stderr(), kal_stderr() };

    kal_process process{};
    const int e = kal_process_spawn(&what, program.name.data(), program.name.size(), words, word_lengths, 2,
                                    value_words.data(), value_lengths.data(), value_words.size(), &streams, &process);
    if (e != kal_ok) throw std::runtime_error(std::format("openkal.plugin: {} does not start (openkal error {})", program.name, e));
    return process;
}

void limit(kal_job job, const options& how, kal_process process) {
    const auto place = [&](kal_uintptr kind, kal_u64 value) {
        if (value == 0 || kal_process_job_limit(job, kind, value) == kal_ok) return;
        kal_process_job_terminate(job);
        int status = 0, terminated = 0;
        kal_process_wait(process, &status, &terminated);
        kal_close(kal_handle{ KAL_KIND_PROCESS, process.h });
        kal_close(kal_handle{ KAL_KIND_JOB, job.h });
        throw std::runtime_error(std::format("openkal.plugin: this system holds no program to a limit of {}",
                                             kind == KAL_JOB_LIMIT_MEMORY ? "memory" : "processor time"));
    };
    place(KAL_JOB_LIMIT_MEMORY, how.memory);
    place(KAL_JOB_LIMIT_PROCESSOR, static_cast<kal_u64>(how.processor.count()));
}

// What the program states of the file, and the one of the interface among it.
std::uint32_t chosen(const wire::Message& message, const std::string& file, const Wanted& wanted,
                     openidl::Agreement& agreement) {
    if (message.kind == wire::refused) {
        if (message.object != 0) throw mismatch(message.bytes);
        throw std::runtime_error(message.bytes);
    }
    if (message.kind != wire::stated) throw openidl::Ended(file + ": okplug does not speak as this program does");
    openidl::Reader in{ message.bytes };
    std::string others;
    const auto count = in.number<std::uint32_t>();
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto name = in.get<std::string>();
        const auto description = in.get<std::string>();
        if (name == wanted.name) {
            agreement = agreed(file, wanted, description.c_str());
            return i;
        }
        others += (others.empty() ? "" : ", ") + name;
    }
    throw mismatch(provides_no(file, wanted.name, others));
}

}  // namespace

Found find_apart(const std::filesystem::path& file, const options& how, const Wanted& wanted) {
    refuse_unheld(how, shown(file));
    const std::filesystem::path host = this_program();
    const std::filesystem::path plugin = plugin_file(file, host);
    const std::string name = shown(file);
    const Program program = program_beside(host);

    Grants grants;
    grants.ask_image(plugin.parent_path());
    grants.ask_image(host.parent_path());
    for (const auto& directory : run_time_directories()) grants.ask(directory, false, false);
    for (const auto& directory : how.read) grants.ask(whole_name(directory), false, true);
    for (const auto& directory : how.write) grants.ask(whole_name(directory), true, true);

    Connection boot, control;
    kal_job job{};
    const kal_process process = started(program, grants, how, boot, job);
    limit(job, how, process);
    boot.close_far();

    const std::shared_ptr<Apart> apart(new Apart(control.near.h, process, job, how, name));
    control.near = {};
    const kal_handle carried{ KAL_KIND_CONN, control.far.h };
    if (!wire::send(boot.near, wire::boot, 0, 0, generic(plugin), { &carried, 1 }))
        throw openidl::Ended(name + ": the plugin's program ended before it listened");
    Found found;
    const std::uint32_t index = chosen(apart->first_word(boot.near, control), name, wanted, found.agreement);
    openidl::Writer start;
    start.number(index);
    start.put(found.agreement.theirs);
    wire::send(apart->control(), wire::start, 0, 0, start.bytes());
    apart->listen();
    found.apart = apart;
    return found;
}

}  // namespace openkal::plugin::detail

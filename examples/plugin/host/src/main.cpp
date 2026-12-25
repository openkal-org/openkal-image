// plugin-host <directory> [here|apart|confined|abandon]: opens the plugins that build.sh laid there for this machine's
// architecture, in the place named (`here' unless stated), and says what holds (docs/plugin.md). What it writes to
// standard output is the same for every host of one kind; a measurement goes to standard error. `abandon' ends the
// program while a plugin of its is in a call, which no plugin's program may outlive.
#include <cstdio>
#include <cstdlib>

import std;
import acme.defect;
import acme.filter;
import openkal.plugin;

namespace plugin = openkal::plugin;

namespace {

// Each line is flushed: a plugin writes to the same output through a buffer of its own.
template <class... A> void say(std::format_string<A...> format, A&&... arguments) {
    std::println(stdout, format, std::forward<A>(arguments)...);
    std::fflush(stdout);
}

// What the plugin says is said here, and the plugin is asked back while it says it.
struct Console final : acme::Log {
    const std::thread::id caller = std::this_thread::get_id();
    const acme::Filter* back = nullptr;
    void line(const std::string& text) override {
        say("  log: {} (on {}; asked back: {})", text,
            std::this_thread::get_id() == caller ? "the calling thread" : "another thread", back ? back->add(2, 2) : 0);
    }
};

std::filesystem::path directory;
plugin::place where = plugin::here;

std::filesystem::path file(const char* variant) { return directory / (std::string(variant) + ".okso"); }

template <class I> std::shared_ptr<I> open(const std::filesystem::path& at) { return plugin::open<I>(at, where); }

// A refusal names the file; the directory is left out, which differs between hosts.
std::string without_directory(std::string text) {
    const auto whole = (directory / "x").u8string();
    const std::string prefix(whole.begin(), whole.end() - 1);
    if (const auto at = text.find(prefix); at != std::string::npos) text.erase(at, prefix.size());
    return text;
}

std::string numbers(std::span<const std::byte> bytes) {
    std::string out;
    for (const std::byte byte : bytes) out += std::format(" {}", std::to_integer<int>(byte));
    return out;
}

// What a later form of the interface adds, asked where this program is built against it.
template <class F, class I> void newer(const F& filter, const I& image) {
    if constexpr (requires { filter.radius(); image.channels; })
        say("radius: {}, channels: {}", filter.radius(), image.channels);
}

void use(acme::Filter& filter) {
    Console console;
    console.back = &filter;
    const acme::Image in{ 4, 1, { 10, 20, 30, 40 } };
    const acme::Image out = filter.apply(in, 0.5, console);
    std::string pixels;
    for (const auto pixel : out.pixels) pixels += std::format(" {}", pixel);
    say("applied: {}x{}{}", out.width, out.height, pixels);
    say("add: {}", filter.add(2, 3));
    newer(filter, out);
    try {
        filter.apply(in, -1, console);
        say("a negative strength was taken");
    } catch (const std::invalid_argument& error) {
        say("invalid_argument: {}", error.what());
    }
    // The failure of the plugin's own type: itself where the two share a run-time, else a Failed with its name.
    try {
        filter.apply(in, 2, console);
        say("a strength of two was taken");
    } catch (const acme::Busy& error) {
        say("Busy: {}", error.what());
    } catch (const openidl::Failed& error) {
        say("Failed: {}: {}", error.type(), error.what());
    }
}

void open_and_use() {
    auto filter = open<acme::Filter>(file("v1"));
    say("name: {}", filter->name());
    use(*filter);
    std::jthread([&] { use(*filter); }).join();

    auto store = open<acme::Store>(file("v1"));
    plugin::buffer memory = store->make(4);
    store->invert(memory);
    say("buffer:{}, made {}", numbers(memory.bytes()), store->made());

    // The same file again is the same image, which counts on.
    say("again: {}", open<acme::Filter>(file("v1"))->name());

    // A failure of the plugin's own type, kept: where it is the plugin's object, and not a copy of this program's
    // made from a message, it holds the image.
    std::exception_ptr failure;
    try {
        Console console;
        filter->apply({ 4, 1, { 10, 20, 30, 40 } }, 2, console);
    } catch (...) {
        failure = std::current_exception();
    }

    // Whatever came from the plugin holds its image; the last to go ends it.
    filter.reset();
    store.reset();
    say("held by a buffer:{}", numbers(memory.bytes()));
    memory = {};
    say("held by a failure");
    failure = nullptr;
    say("let go");
}

// A plugin belongs to the program and not to the thread that opened it: opened on a thread that has ended, it serves.
void outlives() {
    std::shared_ptr<acme::Filter> filter;
    std::thread([&] {
        filter = open<acme::Filter>(file("v1"));
        filter->add(1, 1);
    }).join();
    // A system that ended a plugin's program with the thread that started it would have by now.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    say("after its thread: {}", filter->add(3, 4));
}

// A file replaced is another image beside the first.
void replace() {
    const auto swapped = directory / "swapped.okso";
    // A file is moved aside and not written over: a system that holds a file while an image of it is loaded (Windows)
    // lets it be renamed, and nothing be put over it.
    auto put = [&, replaced = 0](const char* variant) mutable {
        const auto made = directory / "swapped.new";
        std::filesystem::copy_file(file(variant), made, std::filesystem::copy_options::overwrite_existing);
        if (std::filesystem::exists(swapped))
            std::filesystem::rename(swapped, directory / std::format("swapped.{}", ++replaced));
        std::filesystem::rename(made, swapped);
    };
    put("v1");
    auto first = open<acme::Filter>(swapped);
    say("first: {}", first->name());
    put("grown");
    auto second = open<acme::Filter>(swapped);
    say("second: {}", second->name());
    use(*second);  // a plugin of the grown interface, through this program's form of it
    say("first still: {}", first->name());
}

void refused() {
    for (const char* variant : { "parameter", "order", "field", "result" }) {
        try {
            open<acme::Filter>(file(variant));
            say("{}: opened", variant);
        } catch (const plugin::mismatch& error) {
            say("{}", without_directory(error.what()));
        }
    }
}

void measure() {
    const auto filter = open<acme::Filter>(file("v1"));
    const int calls = where == plugin::here ? 100000 : 20000;
    long long sum = 0;
    auto from = std::chrono::steady_clock::now();
    for (int i = 0; i < calls; ++i) sum += filter->add(i, 1);
    const std::chrono::duration<double, std::nano> took = std::chrono::steady_clock::now() - from;
    std::println(stderr, "one call of add: {:.0f} ns (sum {})", took.count() / calls, sum);
    if (where == plugin::here) return;
    constexpr int opens = 20;
    from = std::chrono::steady_clock::now();
    for (int i = 0; i < opens; ++i) open<acme::Filter>(file("v1"))->add(i, 1);
    const std::chrono::duration<double, std::milli> opening = std::chrono::steady_clock::now() - from;
    std::println(stderr, "opening, one call and closing: {:.1f} ms", opening.count() / opens);
    std::println(stderr, "private memory of a plugin's program: {} KiB",
                 open<acme::Defect>(file("v1"))->private_memory() / 1024);
}

// The plugin ends, however it does: the caller has `openidl::Ended', which says how, as every later call on its
// objects does; opened again, it is a new one.
void ends() {
    const auto one = [](const char* how, const plugin::options& options, const auto& does) {
        const auto defect = plugin::open<acme::Defect>(file("v1"), options);
        for (const char* when : { how, "and after" }) {
            try {
                if (std::string_view(when) == how) does(*defect);
                else defect->private_memory();
                say("{}: returned", when);
            } catch (const openidl::Ended& ended) {
                say("{}: {}", when, without_directory(ended.what()));
            }
        }
    };
    // Wine does not end a program whose image faults on a thread other than the first (test.sh says why).
    const bool crashes = std::getenv("PLUGIN_UNDER_WINE") == nullptr;
    if (crashes) one("a crash", { .where = where }, [](acme::Defect& d) { d.crash(); });
    one("an exit", { .where = where }, [](acme::Defect& d) { d.leave(3); });
    try {
        one("memory", { .where = where, .memory = 256u << 20 }, [](acme::Defect& d) { d.allocate(); });
    } catch (const std::runtime_error& error) {
        say("memory: {}", without_directory(error.what()));
    }
    one("a call without end", { .where = where, .call = std::chrono::seconds(10) }, [](acme::Defect& d) { d.spin(); });
    say("opened again: {}", open<acme::Filter>(file("v1"))->name());

    // A buffer the host has stays with it where the program that made it has ended.
    const auto store = open<acme::Store>(file("v1"));
    plugin::buffer memory = store->make(4);
    try {
        const auto defect = open<acme::Defect>(file("v1"));
        if (crashes) defect->crash();
        else defect->leave(3);
    } catch (const openidl::Ended&) {
    }
    store->invert(memory);
    say("a buffer after a crash:{}", numbers(memory.bytes()));
}

// What a plugin that is confined may do: what it was given, and no more.
void confinement() {
    const auto outside = directory.parent_path();
    const auto given = outside / "given", made = outside / "made";
    for (const auto& made_here : { given, made }) std::filesystem::create_directories(made_here);
    for (const auto& secret : { outside / "secret.txt", given / "told.txt" }) std::ofstream(secret) << "a secret\n";
    const plugin::options options{ .where = where, .read = { given }, .write = { made } };
    const auto defect = plugin::open<acme::Defect>(file("v1"), options);
    const auto name = [](const std::filesystem::path& path) {
        const auto utf8 = std::filesystem::absolute(path).generic_u8string();
        return std::string(utf8.begin(), utf8.end());
    };
    say("reading outside: {}", defect->read(name(outside / "secret.txt")));
    say("reading what was given: {}", defect->read(name(given / "told.txt")));
    say("writing beside the plugin: {}", defect->write(name(directory / "written.txt")));
    say("writing where it may: {}", defect->write(name(made / "written.txt")));
    say("the network: {}", defect->network());
}

// Ends while two plugins are open and one is in a call that does not return: their programs end with this one.
[[noreturn]] void abandon() {
    where = plugin::apart;
    const auto filter = open<acme::Filter>(file("v1"));
    const auto defect = open<acme::Defect>(file("v1"));
    say("open: {}", filter->name());
    std::thread([&] { defect->spin(); }).detach();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    say("ending");
    std::_Exit(0);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view place = argc == 3 ? argv[2] : "here";
    if ((argc != 2 && argc != 3) || (place != "here" && place != "apart" && place != "confined" && place != "abandon")) {
        std::println(stderr, "usage: plugin-host <directory of the plugins> [here|apart|confined|abandon]");
        return 2;
    }
    directory = std::filesystem::absolute(argv[1]);
    where = place == "apart" ? plugin::apart : place == "confined" ? plugin::confined : plugin::here;
    try {
        if (place == "abandon") abandon();
        if (where == plugin::confined) {
            try {
                open<acme::Filter>(file("v1"));
            } catch (const std::runtime_error& error) {
                say("confined: {}", without_directory(error.what()));
                say("done");
                return 0;
            }
        }
        open_and_use();
        outlives();
        replace();
        refused();
        if (where != plugin::here) ends();
        if (where == plugin::confined) confinement();
        measure();
        say("done");
        return 0;
    } catch (const std::exception& error) {
        say("error: {}", error.what());
        return 1;
    }
}

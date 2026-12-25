// plugin-host <directory>: opens the plugins that build.sh laid there for this machine's architecture, and says what
// holds (docs/plugin.md). What it writes to standard output is the same for every host of one kind; a measurement goes
// to standard error.
#include <cstdio>

import std;
import acme.filter;
import openkal.plugin;

namespace plugin = openkal::plugin;

namespace {

// Each line is flushed: a plugin writes to the same output through a buffer of its own.
template <class... A> void say(std::format_string<A...> format, A&&... arguments) {
    std::println(stdout, format, std::forward<A>(arguments)...);
    std::fflush(stdout);
}

struct Console final : acme::Log {
    const std::thread::id caller = std::this_thread::get_id();
    void line(const std::string& text) override {
        say("  log: {} (on {})", text, std::this_thread::get_id() == caller ? "the calling thread" : "another thread");
    }
};

std::filesystem::path directory;

std::filesystem::path file(const char* variant) { return directory / (std::string(variant) + ".okso"); }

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
    auto filter = plugin::open<acme::Filter>(file("v1"));
    say("name: {}", filter->name());
    use(*filter);
    std::jthread([&] { use(*filter); }).join();

    auto store = plugin::open<acme::Store>(file("v1"));
    plugin::buffer memory = store->make(4);
    store->invert(memory);
    say("buffer:{}, made {}", numbers(memory.bytes()), store->made());

    // The same file again is the same image, which counts on.
    say("again: {}", plugin::open<acme::Filter>(file("v1"))->name());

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

// A file replaced is another image beside the first.
void replace() {
    const auto swapped = directory / "swapped.okso";
    const auto put = [&](const char* variant) {
        const auto made = directory / "swapped.new";
        std::filesystem::copy_file(file(variant), made, std::filesystem::copy_options::overwrite_existing);
        std::filesystem::rename(made, swapped);
    };
    put("v1");
    auto first = plugin::open<acme::Filter>(swapped);
    say("first: {}", first->name());
    put("grown");
    auto second = plugin::open<acme::Filter>(swapped);
    say("second: {}", second->name());
    use(*second);  // a plugin of the grown interface, through this program's form of it
    say("first still: {}", first->name());
}

void refused() {
    for (const char* variant : { "parameter", "order", "field", "result" }) {
        try {
            plugin::open<acme::Filter>(file(variant));
            say("{}: opened", variant);
        } catch (const plugin::mismatch& error) {
            say("{}", without_directory(error.what()));
        }
    }
}

void measure() {
    const auto filter = plugin::open<acme::Filter>(file("v1"));
    constexpr int calls = 100000;
    long long sum = 0;
    const auto from = std::chrono::steady_clock::now();
    for (int i = 0; i < calls; ++i) sum += filter->add(i, 1);
    const std::chrono::duration<double, std::nano> took = std::chrono::steady_clock::now() - from;
    std::println(stderr, "one call of add: {:.0f} ns (sum {})", took.count() / calls, sum);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::println(stderr, "usage: plugin-host <directory of the plugins>");
        return 2;
    }
    directory = argv[1];
    try {
        open_and_use();
        replace();
        refused();
        measure();
        say("done");
        return 0;
    } catch (const std::exception& error) {
        say("error: {}", error.what());
        return 1;
    }
}

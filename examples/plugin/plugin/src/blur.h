// What the plugin does, for the form of the interface it is built against. Included after <cstdio> and
// `import acme.filter;'.

// Says when the image starts and when it ends.
struct Announce {
    const char* variant;
    explicit Announce(const char* variant) : variant(variant) { say("started"); }
    ~Announce() { say("ended"); }
    void say(const char* what) const {
        std::printf("plugin: %s %s\n", what, variant);
        std::fflush(stdout);
    }
};

// The types of a parameter and of a result are what two of the variants change, and version 2 those of `add'.
template <class Strength, class Sum, class Term = int> struct Blur : acme::Filter {
    static inline int made = 0;
    const int number = ++made;

    std::string name() const override { return "blur #" + std::to_string(number); }

    acme::Image apply(const acme::Image& in, Strength strength, acme::Log& log) override {
        if (strength < 0) throw std::invalid_argument("a strength is not negative");
        if (strength > 1) throw acme::Busy("a strength above one is too much");
        log.line("applying");
        std::jthread([&] { log.line("applying, said by a thread of the plugin's"); }).join();
        acme::Image out = in;
        for (std::size_t i = 1; i < out.pixels.size(); ++i)
            out.pixels[i] = static_cast<std::uint8_t>(in.pixels[i] + (in.pixels[i - 1] - in.pixels[i]) * strength);
        return out;
    }

    Sum add(Term first, Term second) const override { return first + second; }
};

struct Memory : acme::Store {
    std::uint64_t count = 0;

    openidl::Buffer make(std::uint64_t size) override {
        ++count;
        openidl::Buffer memory(size);
        for (std::size_t i = 0; i < memory.size(); ++i) memory.data()[i] = static_cast<std::byte>(i + 1);
        return memory;
    }
    void invert(openidl::Buffer memory) override {
        for (std::byte& byte : memory.bytes()) byte = ~byte;
    }
    std::uint64_t made() const override { return count; }
};

// Version 2 of the interface of examples/plugin: `add' takes and answers wider integers, which is no addition
// (openidl SPEC.md, clause 7). `compat/' answers for the plugins of version 1.
export module acme.filter.current;
import std;
import openidl;

export namespace acme {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
};

// A failure of a type of the interface's: a host that shares the run-time with the plugin catches it as itself.
struct Busy : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// What a plugin is given to say something with.
struct Log {
    virtual ~Log() = default;
    virtual void line(const std::string& text) = 0;
};

struct Filter {
    virtual ~Filter() = default;
    virtual std::string name() const = 0;
    virtual Image apply(const Image& in, double strength, Log& log) = 0;
    virtual std::int64_t add(std::int64_t first, std::int64_t second) const = 0;
};

// Memory both sides see: a description that has it takes the message form.
struct Store {
    virtual ~Store() = default;
    virtual openidl::Buffer make(std::uint64_t size) = 0;
    virtual void invert(openidl::Buffer memory) = 0;
    virtual std::uint64_t made() const = 0;
};

}  // namespace acme

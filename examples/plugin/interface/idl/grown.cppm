// The interface of examples/plugin, grown at its end: a field and a function added, which a program and a plugin of the first form accept.
export module acme.filter;
import std;
import openidl;

export namespace acme {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
    int channels = 1;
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
    virtual int add(int first, int second) const = 0;
    virtual int radius() const { return 1; }
};

// Memory both sides see: a description that has it takes the message form.
struct Store {
    virtual ~Store() = default;
    virtual openidl::Buffer make(std::uint64_t size) = 0;
    virtual void invert(openidl::Buffer memory) = 0;
    virtual std::uint64_t made() const = 0;
};

}  // namespace acme

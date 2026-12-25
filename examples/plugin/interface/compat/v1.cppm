// The declarations of version 1 of the interface, as they were released, in a namespace of their own: the host
// of version 2 reads the plugins of version 1 by them. Their description states the names they were released with.
export module acme.filter.v1;
import std;
import openidl;

export namespace acme::v1 {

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
    virtual int add(int first, int second) const = 0;
};

}  // namespace acme::v1

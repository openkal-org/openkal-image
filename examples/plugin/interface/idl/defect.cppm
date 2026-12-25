// What a defective plugin does, for the tests of one that runs in a program of its own (docs/plugin.md).
export module acme.defect;
import std;
import openidl;

export namespace acme {

struct Defect {
    virtual ~Defect() = default;
    virtual void crash() = 0;
    virtual void allocate() = 0;                    // without end
    virtual void spin() = 0;                        // never returns
    virtual void leave(std::int32_t status) = 0;    // exit
    // What a plugin that is confined is refused: "refused", or what was done.
    virtual std::string read(const std::string& file) = 0;
    virtual std::string write(const std::string& file) = 0;
    virtual std::string network() = 0;
    virtual std::uint64_t private_memory() const = 0;   // bytes, where the system says; else 0
};

// What goes on after every object of the plugin's is gone, and keeps the image it is code of. `told' is memory the two
// see: its first byte is set by the host when the thread may end, its second by the plugin when it has.
struct Lasting {
    virtual ~Lasting() = default;
    virtual void thread(openidl::Buffer told) = 0;   // a thread of the plugin's own
    virtual void local(openidl::Buffer told) = 0;    // an object of the calling thread's, destroyed as that thread ends
};

}  // namespace acme

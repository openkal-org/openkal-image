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

}  // namespace acme

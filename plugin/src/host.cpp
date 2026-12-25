// Opening a plugin in the host's process: the image is placed and not started, its statement read and compared, and
// only an image that fits is started. A refused image leaves nothing behind.
module;
#include <stdlib.h>
#include <oki.h>
#include <openkal_plugin.h>

module openkal.plugin;

import std;

namespace openkal::plugin::detail {
namespace {

std::shared_ptr<oki_image> placed(const std::string& name) {
    oki_image* image = nullptr;
    char why[1024] = {};
    if (oki_open(name.c_str(), OKI_STOPPED, &image, why, sizeof why) != 0) throw std::runtime_error(why);
    return { image, [](oki_image* held) { oki_close(held); } };
}

// The statement of the interface `name' among those the image states, or a refusal that says what it does state.
const openkal_plugin_provided* statement_of(const struct openkal_plugin& stated, const std::string& file,
                                            std::string_view name) {
    std::string others;
    const char* at = reinterpret_cast<const char*>(stated.first);
    const char* const end = reinterpret_cast<const char*>(stated.end);
    while (at < end) {
        const auto* provided = reinterpret_cast<const openkal_plugin_provided*>(at);
        if (provided->size < sizeof(openkal_plugin_provided)) break;
        if (name == provided->name) return provided;
        others += (others.empty() ? "" : ", ") + std::string(provided->name);
        at += provided->size;
    }
    throw mismatch(provides_no(file, name, others));
}

// A buffer the plugin makes holds code of the plugin's image, which nothing holds for it in a direct call: an
// interface with a buffer takes the message form, whose host side holds the image for every buffer.
bool direct_form(const struct openkal_plugin& stated, const openkal_plugin_provided& provided, const Wanted& wanted,
                 const openidl::Agreement& agreement) {
    return stated.runtime == reinterpret_cast<const void*>(&::malloc) && agreement.mine.empty()
        && std::ranges::equal(std::span(provided.layout, provided.layout_count), wanted.layout)
        && !std::string_view(wanted.description).contains("openidl::Buffer");
}

// The host's side of the message form. It holds the image, and ends the plugin's side when the last thing that came
// from the plugin --- an object, a buffer --- is gone.
class Host final : public openidl::Side {
public:
    explicit Host(std::shared_ptr<oki_image> image) : image_(std::move(image)) {}
    ~Host() override {
        if (connected) end();
    }
    bool connected = false;

protected:
    int transfer(std::uint32_t object, std::uint32_t function, const openidl::Writer& arguments, std::string& answer) override {
        const Entered in;
        return Side::transfer(object, function, arguments, answer);
    }

private:
    std::shared_ptr<oki_image> image_;
};

}  // namespace

std::string shown(const std::filesystem::path& file) {
    const auto utf8 = file.u8string();
    return { utf8.begin(), utf8.end() };
}

std::string provides_no(const std::string& file, std::string_view name, const std::string& others) {
    return std::format("{} provides no {}; it provides {}", file, name, others.empty() ? "nothing" : others);
}

openidl::Agreement agreed(const std::string& file, const Wanted& wanted, const char* description) {
    auto compared = openidl::compare(wanted.description, description);
    if (compared) return std::move(*compared);
    const openidl::Difference& difference = compared.error();
    throw mismatch(std::format("{} was built for another form of this interface\n  {}\n    this program   {}\n"
                               "    the plugin     {}",
                               file, difference.block.empty() ? std::string(wanted.name) : difference.block,
                               difference.mine.empty() ? "has none" : difference.mine,
                               difference.theirs.empty() ? "has none" : difference.theirs));
}

namespace {

// A file placed and not started, and its statement of `wanted', compared.
Found examined(const std::string& name, const Wanted& wanted) {
    Found found;
    found.image = placed(name);
    const auto* stated = static_cast<const struct openkal_plugin*>(oki_symbol(found.image.get(), "openkal_plugin"));
    if (!stated) throw mismatch(std::format("{} is not a plugin: it states no interface", name));
    if (stated->format != 1 || stated->size < sizeof(struct openkal_plugin))
        throw mismatch(std::format("{} states its interfaces in a form this program does not read", name));
    found.statement = statement_of(*stated, name, wanted.name);
    found.agreement = agreed(name, wanted, found.statement->description);
    found.direct = direct_form(*stated, *found.statement, wanted, found.agreement);
    return found;
}

// What a directory holds, by name; nothing where it is not there.
std::vector<std::filesystem::path> entries(const std::filesystem::path& directory, std::vector<std::string>* refused) {
    std::error_code error;
    std::vector<std::filesystem::path> out;
    for (std::filesystem::directory_iterator at(directory, error), end; !error && at != end; at.increment(error))
        out.push_back(at->path());
    if (error && error != std::errc::no_such_file_or_directory && refused)
        refused->push_back(std::format("{} cannot be read: {}", shown(directory), error.message()));
    std::ranges::sort(out);
    return out;
}

}  // namespace

Found find(const std::filesystem::path& file, const options& how, const Wanted& wanted) {
    if (!how.read.empty() || !how.write.empty() || how.memory != 0 || how.processor.count() != 0 || how.call.count() != 0)
        throw std::invalid_argument("openkal.plugin: a plugin `here' has what the host has: `read', `write', `memory', "
                                    "`processor' and `call' hold a plugin that runs apart");
    Found found = examined(shown(file), wanted);
    oki_start(found.image.get());
    return found;
}

std::vector<installed> list_installed(std::span<const Wanted> forms, std::vector<std::string>* refused) {
    std::string interface(forms.front().name);
    for (auto at = interface.find("::"); at != std::string::npos; at = interface.find("::", at)) interface.replace(at, 2, ".");
    std::vector<std::filesystem::path> places{ this_program().parent_path() / "plugins" / interface };
    // Made whole: on Windows the loader finds no file by a rooted name without its drive.
    if (const std::string lib = value_of("XLINGS_SUBOS_LIB"); !lib.empty())
        places.push_back(std::filesystem::absolute(std::filesystem::path(std::u8string(lib.begin(), lib.end())))
                         / "openkal" / "plugins" / interface);

    std::vector<installed> found;
    const auto look = [&](const std::filesystem::path& file, const std::filesystem::path& name) {
        if (file.extension() != ".okso" && file.extension() != ".okb") return;
        std::string why;
        for (const Wanted& wanted : forms) {
            try {
                examined(shown(file), wanted);
                found.push_back({ file, shown(name) });
                return;
            } catch (const std::exception& error) {
                if (why.empty()) why = error.what();   // of the program's own form
            }
        }
        if (refused) refused->push_back(std::move(why));
    };
    const auto look_in = [&](const std::filesystem::path& package) {
        for (const auto& file : entries(package, refused)) look(file, package.filename());
    };
    for (const auto& place : places)
        for (const auto& entry : entries(place, refused)) {
            std::error_code error;
            if (std::filesystem::is_directory(entry, error)) look_in(entry);
            else look(entry, entry.stem());
        }
    return found;
}

std::shared_ptr<openidl::Side> connect(const Found& found) {
    // Not `std::make_shared': on MinGW with GCC 16.2 a unit that imports `std' defines its function-local tag
    // without COMDAT, and two such definitions do not link.
    const std::shared_ptr<Host> host(new Host(found.image));
    const openidl_side offered = host->offered();
    openidl::Writer arguments;
    arguments.number<std::uint64_t>(reinterpret_cast<std::uintptr_t>(offered.self));
    arguments.number<std::uint64_t>(reinterpret_cast<std::uintptr_t>(offered.call));
    arguments.put(found.agreement.theirs);
    const void* answer = nullptr;
    std::uint64_t answer_size = 0;
    int kind = openidl_failure;
    {
        const Entered in;
        kind = found.statement->call(nullptr, 0, 1, arguments.bytes().data(), arguments.bytes().size(), &answer,
                                     &answer_size);
    }
    if (kind != openidl_result) throw std::bad_alloc();
    openidl::Reader in{ answer, answer_size };
    const auto self = in.get<std::uint64_t>();
    in.finish();
    host->peer({ reinterpret_cast<void*>(static_cast<std::uintptr_t>(self)), found.statement->call });
    host->connected = true;
    return host;
}

}  // namespace openkal::plugin::detail

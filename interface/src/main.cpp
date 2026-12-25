// openkal-interface <request>: the interface by which a program of Linux, macOS or
// Windows uses a library published as an image (docs/interface.md). `mcpp pack'
// runs it for the platform and gives it the package as it was staged; the two
// files between them are mcpp's SPEC-014 §6.1.
import std;
import nlohmann.json;
import openkal.interface;

#define OKB_WORDS(x) #x
#define OKB_TEXT(x) OKB_WORDS(x)

namespace {

namespace fs = std::filesystem;
constexpr std::string_view version = OKB_TEXT(OPENKAL_INTERFACE_VERSION);
using json = nlohmann::ordered_json;

struct refused { std::string why; };

std::vector<std::string> strings(const json& j, const char* key) {
    std::vector<std::string> out;
    if (const auto v = j.find(key); v != j.end() && v->is_array()) for (const auto& s : *v) if (s.is_string()) out.push_back(s.get<std::string>());
    return out;
}

okb::settings stated(const json& s) {
    okb::settings out;
    out.numbers = strings(s, "numbers");
    out.lent = strings(s, "lent");
    out.absent = strings(s, "absent");
    out.closed = strings(s, "closed");
    out.thrown = strings(s, "thrown");
    out.error_number = s.value("errno", "");
    if (const auto w = s.find("words"); w != s.end()) for (auto n = w->begin(); n != w->end(); ++n) out.words.emplace(n.key(), n.value().get<int>());
    if (const auto p = s.find("provided"); p != s.end()) for (auto n = p->begin(); n != p->end(); ++n) out.provided.emplace(n.key(), strings(*p, n.key().c_str()));
    return out;
}

// The directory of this run's own files, which is removed however it ends.
struct scratch {
    fs::path at;
    scratch() {
        std::random_device random;
        at = fs::temp_directory_path() / std::format("openkal-interface-{:08x}{:08x}", random(), random());
        fs::create_directories(at);
    }
    ~scratch() { std::error_code ec; fs::remove_all(at, ec); }
};

void put(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << text;
    if (!out.flush()) throw refused{ std::format("{} cannot be written", file.generic_string()) };
}

struct leg { std::string arch; okb::question asked; std::vector<okb::image> images; };

// What a library built for a system offers, by the names in its file: enough to tell a
// function it never had. A file of one that is not read says nothing.
std::set<std::string> names_in(const fs::path& file) {
    std::set<std::string> out;
    const auto bytes = okb::text_of(file);
    for (std::size_t i = 0; i < bytes.size();) {
        const auto from = i;
        while (i < bytes.size() && (std::isalnum(static_cast<unsigned char>(bytes[i])) || bytes[i] == '_')) ++i;
        if (i > from + 2) out.insert(bytes.substr(from, i - from));
        ++i;
    }
    return out;
}

// One file from what each leg has: the same text for all, or each its own part.
std::string merged(const std::vector<leg>& legs, const std::vector<std::string>& texts) {
    if (std::ranges::all_of(texts, [&](const auto& t) { return t == texts.front(); })) return texts.front();
    std::string out;
    for (std::size_t i = 0; i < legs.size(); ++i)
        out += std::format("#{} defined(__{}__){}\n{}\n", i ? "elif" : "if", legs[i].arch, legs[i].arch == "x86_64" ? " || defined(_M_X64)" : " || defined(_M_ARM64)", texts[i]);
    return out + "#endif\n";
}

// THE NAME OF WHAT IS MADE FOR A LIBRARY is its file's, which has the package's namespace and is no other library's:
// `compat_sqlite3' of `libcompat_sqlite3.okso'.
std::string name_of(const fs::path& image) {
    auto name = image.stem().string();
    if (name.starts_with("lib")) name.erase(0, 3);
    for (auto& c : name) if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    return name;
}

// Whether the interface is of C++: a C compiler does not read its headers, or finds none of the
// functions they declare in the image by its own name.
bool is_cxx(const leg& l) {
    const auto as_c = okb::read(l.asked);
    if (!as_c) return true;
    bool any = false;
    const auto offered = [&](const std::vector<okb::node>& nodes) {
        return std::ranges::any_of(nodes, [&](const auto& n) {
            const bool named = n.at.header >= 0 && (n.is("FunctionDecl") || n.is("VarDecl"));
            any |= named;
            return named && std::ranges::any_of(l.images, [&](const auto& i) { return i.offers.contains(n.name); });
        });
    };
    return !offered(as_c->declarations) && any;
}

// THE HEADERS OF THE INTERFACE, where the package does not state them, are those a program can include: that
// compile, one after the other. One that does not is for another system, or a part of the header that includes it.
struct left { std::string header, why; };
std::vector<left> leave_out(std::vector<leg>& legs, const std::string& standard) {
    auto asked = legs.front().asked;
    if (!okb::refused_header(asked)) return {};             // a C compiler takes them all
    asked.cxx = true;
    asked.standard = standard;
    std::vector<left> out;
    while (!asked.headers.empty()) {
        const auto no = okb::refused_header(asked);
        if (!no) break;
        out.push_back({ asked.headers[no->header], no->why });
        asked.headers.erase(asked.headers.begin() + static_cast<std::ptrdiff_t>(no->header));
    }
    for (auto& l : legs) l.asked.headers = asked.headers;
    return out;
}

int run(const fs::path& request_file) {
    const auto request = json::parse(okb::text_of(request_file));
    if (request.value("kind", "") != "mcpp.interface-request") throw refused{ std::format("{} is no request for an interface", request_file.generic_string()) };
    if (request.value("version", 0) != 1) throw refused{ std::format("the request is of version {}, and this openkal-interface reads version 1", request.value("version", 0)) };
    const fs::path root = request.at("root").get<std::string>(), out = request.at("out").get<std::string>();
    const fs::path source_root = request.value("source_root", "");
    const auto package = request.at("package").at("name").get<std::string>();
    const auto own = request.contains("settings") ? stated(request["settings"]) : okb::settings{};
    auto headers = request.contains("settings") ? strings(request["settings"], "headers") : std::vector<std::string>{};
    const bool stated_headers = !headers.empty();
    if (!stated_headers) headers = strings(request, "headers");
    std::vector<okb::unit> units;
    std::vector<fs::path> beside;
    if (const auto modules = request.find("modules"); modules != request.end())
        for (const auto& m : *modules) {
            const auto file = root / m.at("source").get<std::string>();
            auto one = okb::unit_of(okb::text_of(file));
            if (!one) throw refused{ std::format("{}: {}", file.generic_string(), one.error()) };
            units.push_back(std::move(*one));
            if (!std::ranges::contains(beside, file.parent_path())) beside.push_back(file.parent_path());
        }
    if (const auto done = okb::in_order(units); !done) throw refused{ std::format("{}: {}", package, done.error()) };
    if (headers.empty() && units.empty()) throw refused{ std::format("{} has neither a header nor a module", package) };

    scratch own_files;
    std::vector<leg> legs;
    std::string stem;                                              // of the files that are made
    for (const auto& l : request.at("legs")) {
        const auto arch = l.at("arch").get<std::string>();
        if (arch != "x86_64" && arch != "aarch64") continue;       // no program of a system uses another's images here
        leg one;
        one.arch = arch;
        const auto place = own_files.at / arch;
        one.asked.scratch = place;
        one.asked.headers = headers;
        one.asked.units = units;
        one.asked.beside = beside;
        one.asked.defines = strings(request, "defines");
        one.asked.standard = "gnu17";
        for (const auto& d : strings(request, "include_dirs")) one.asked.include_dirs.push_back((root / d).lexically_normal());
        one.asked.compile = okb::through_files(l.at("compiler").get<std::string>(), strings(l, "words"), place);
        const auto file = root / l.at("image").get<std::string>();
        auto image = okb::image_of(file);
        if (!image) throw refused{ image.error() };
        if (legs.empty()) stem = name_of(file);
        one.images.push_back(std::move(*image));
        legs.push_back(std::move(one));
    }
    if (legs.empty()) throw refused{ std::format("{} has no image of an architecture that a program of a system runs on", package) };
    const auto left_out = stated_headers || headers.empty() ? std::vector<left>{} : leave_out(legs, request.value("standard", "c++23"));
    if (legs.front().asked.headers.empty() && units.empty()) throw refused{ std::format("{}: no header compiles; the first, {}: {}", package, left_out.front().header, left_out.front().why) };
    std::vector<std::set<std::string>> native;
    for (const auto& file : strings(request, "native")) native.push_back(names_in(root / file));

    const bool cxx = !units.empty() || is_cxx(legs.front());
    std::vector<okb::product> made;
    for (auto& l : legs) {
        std::expected<okb::product, std::string> one;
        if (cxx) {
            l.asked.cxx = true;
            l.asked.standard = request.value("standard", "c++23");
            one = okb::cxx_interface({ package, stem, &l.asked, &l.images, &own });
        } else one = okb::c_interface({ package, stem, &l.asked, &l.images, &native, &own, false });
        if (!one) throw refused{ std::format("{} ({}): {}", package, l.arch, one.error()) };
        made.push_back(std::move(*one));
    }

    const auto lay = [&](std::vector<okb::written_file> okb::product::* all, const fs::path& under) {
        for (const auto& f : made.front().*all) {
            std::vector<std::string> texts;
            for (const auto& p : made) {
                const auto same = std::ranges::find_if(p.*all, [&](const auto& w) { return w.name == f.name; });
                texts.push_back(same == (p.*all).end() ? std::string() : same->text);
            }
            put(under / f.name, merged(legs, texts));
        }
    };
    lay(&okb::product::files, out);
    lay(&okb::product::library, out / "library");
    for (const auto& [file, names] : own.provided) put(out / "src" / fs::path(file).filename(), okb::text_of(source_root / file));

    json result = { { "kind", "mcpp.interface-result" }, { "version", 1 }, { "include_dirs", { "." } }, { "sources", made.front().sources }, { "modules", made.front().modules },
                    { "carrier", { { "name", "openkal-run" }, { "version", std::format("^{}", version) }, { "features", { "carried" } } } },
                    { "systems", { "linux", "macos", "windows" } },
                    // Written with the GNU extensions of C and C++ (support/okb_c.h), which cl.exe has none of.
                    { "compilers", { "gcc", "clang" } } };
    // Nothing of the library is private to its side of the interface.
    if (cxx) result["library"] = { { "name", stem + "-c" }, { "sources", { std::format("library/{}.cpp", stem) } }, { "cxxflags", { "-fno-access-control", "-fvisibility=hidden" } } };
    auto& missing = result["missing"] = json::array();
    std::set<std::string> told;
    for (const auto& p : made)
        for (const auto& a : p.missing) {
            json entry = { { "name", a.name }, { "at", a.at }, { "why", a.why } };
            if (!a.systems.empty()) entry["systems"] = a.systems;
            if (told.insert(entry.dump()).second) missing.push_back(std::move(entry));
        }
    for (const auto& l : left_out) result["left_out"].push_back({ { "header", l.header }, { "why", l.why } });
    put(request.at("result").get<std::string>(), result.dump(2) + "\n");
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--version") { std::println("openkal-interface {}", version); return 0; }
    if (argc != 2) { std::println(std::cerr, "usage: openkal-interface <request.json>"); return 2; }
    try {
        return run(argv[1]);
    } catch (const refused& r) {
        std::println(std::cerr, "openkal-interface: {}", r.why);
    } catch (const std::exception& e) {
        std::println(std::cerr, "openkal-interface: {}: {}", argv[1], e.what());
    }
    return 1;
}

// okld --- the ok format's tool on a build machine.
//
//   okld check <image> [--with <image it needs>]...
//                                  the convention (SPEC 12.2, 12.4); one line per violation
//   okld note <image>              the interfaces the image's imports require, written into
//                                  its requirements note, and the openkal version that
//                                  declares every name it imports other than weakly, into
//                                  its version note (SPEC 12.5); states the earliest okrun
//                                  of it (runners.toml)
//   okld place <image> [--base <hex>]
//                                  each writable segment computed for one base and
//                                  appended, and the placement note filled (SPEC 12.4,
//                                  type 3): a loader that places the image there
//                                  applies no relative relocation
//   okld touch <image> <report or directory>...
//                                  the pages the image's start executed first, as runs
//                                  of its file's 64 KiB blocks in that order, written
//                                  into its touch note (SPEC 12.4, type 4) from the
//                                  reports `okrun --prof=touch' writes; a loader reads
//                                  them in with their part. Before `okld sign'.
//   okld debug-split <image> [-o <directory>]
//                                  the image without what only a debugger reads (the
//                                  sections outside its segments; those within keep
//                                  their table, which a linker reads a library by), and
//                                  the whole of it as <directory>/.build-id/xx/rest.debug,
//                                  named by the image's build-id as debuginfod names one
//                                  (okgdb.py and oklldb.py look there). Before `okld note'.
//   okld sign <image> <seed-file>  the signature note filled (Ed25519); prints the key
//   okld keygen <seed-file>        a new seed, written; prints its public key
//   okld inspect <image>           what the image is, what a runner of it has to be, and, of a plugin, a line
//                                  `provides      <interface>' for each it states
//   okld note-source               the assembly that lays down the five notes, for the link
//   okld bundle <out.okb> [--name <n>] [--version <v>] [--entry <image>] [--sign <seed-file>] <image>...
//                                  an okb (docs/okb.md): the images, by architecture, and
//                                  okb.json; with --sign, each image and okb.json signed
//                                  (--compress: each image stored compressed, DEFLATE, which a
//                                  runner expands once into its cache: an okb kept small, 0.4)
//   okld bundle check <file.okb> [--require-signature] [--trust <hex>]...
//                                  every member stored or an image compressed, every stored
//                                  image aligned, every digest, signature and image of the
//                                  okb; one line per violation
//
//   okld abi list|check|update|exports
//                                  the ledger of an interface that outlives a build
//                                  (docs/abi.md; abi.inc)
//
// It does not link: an image is linked by an ordinary linker (`ld.lld -shared').
#include <zlib.h>
import std;
import openkal.ld;
import openkal.run;
import okld.abi;

namespace {

const std::set<std::string>& surface() {
    static const std::set<std::string> names = [] {
        // The specification's surface, as libokrun binds it (generated from
        // SURFACE.txt by openkal-run's build.mcpp).
        std::set<std::string> s;
        unsigned long n = 0;
        const char* const* names = okrun_names(&n);
        for (unsigned long i = 0; i < n; ++i) s.insert(names[i]);
        return s;
    }();
    return names;
}

std::optional<std::vector<unsigned char>> read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return std::vector<unsigned char>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

bool write_file(const std::string& path, const std::vector<unsigned char>& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(out);
}

std::string hex(const unsigned char* p, std::size_t n) {
    std::string s;
    for (std::size_t i = 0; i < n; ++i) s += std::format("{:02x}", p[i]);
    return s;
}

std::string interfaces(okld_u64 bits) {
    static const char* const names[] = { "abort", "stream", "memory", "env", "time", "random", "fs", "process",
                                         "task", "exec", "terminal", "conn", "datagram", "space", "timeout",
                                         "map", "region", "prof", "debug", "secret", "channel", "event" };
    std::string s;
    for (int b = 0; b < static_cast<int>(sizeof names / sizeof names[0]); ++b) if (bits & (1ull << b)) { if (!s.empty()) s += ' '; s += "openkal."; s += names[b]; }
    return s.empty() ? "none" : s;
}

// --- what an image needs of a runner (SPEC 12.5) -------------------------------

#include "runners.inc"

// The names an image imports other than weakly, against the ledger this tool was
// built with (openkal's IMAGE-SURFACE.txt, through libokrun): the interfaces
// they belong to, and the latest of the versions that first declared each.
struct needs {
    okld_u64 interfaces = 0;
    release openkal{ 0, 0, 0 };
    std::string by;         // a name first declared by `openkal'
    std::string replaced;   // a replaced name among them, or empty
    std::string unknown;    // a name the ledger does not hold, or empty
    release loader{ 0, 0, 0 };   // the okrun that first had every operation of the loader among them (oki.h)
    std::string loader_by;       // one first in it, or empty
};

const std::map<std::string_view, const okrun_name*>& ledger() {
    static const auto names = [] {
        std::map<std::string_view, const okrun_name*> m;
        unsigned long n = 0;
        const okrun_name* rows = okrun_ledger(&n);
        for (unsigned long i = 0; i < n; ++i) m.emplace(rows[i].name, &rows[i]);
        return m;
    }();
    return names;
}

needs needs_of(const std::vector<unsigned char>& image) {
    needs out;
    okld_required_imports(image.data(), image.size(), [](const char* name, void* c) {
        auto& n = *static_cast<needs*>(c);
        if (std::string_view(name).starts_with("oki_")) {
            const auto* own = std::ranges::find(kLoaderNames, std::string_view(name), [](const loader_name& l) { return std::string_view(l.name); });
            if (own == std::end(kLoaderNames)) { if (n.unknown.empty()) n.unknown = name; }
            else if (own->okrun > n.loader) { n.loader = own->okrun; n.loader_by = name; }
            return;
        }
        const auto it = ledger().find(name);
        if (it == ledger().end()) {
            n.interfaces |= okld_interface_of(name);
            // `kal_' is the specification's prefix (clause 9).
            if (std::string_view(name).starts_with("kal_") && n.unknown.empty()) n.unknown = name;
            return;
        }
        const okrun_name& e = *it->second;
        if (e.position >= 0) n.interfaces |= okld_u64{1} << e.position;
        const release since{ e.major, e.minor, e.patch };
        if (since > n.openkal) { n.openkal = since; n.by = name; }
        if (e.successor && n.replaced.empty()) n.replaced = name;
    }, &out);
    return out;
}

std::string text(const release& v) { return std::format("{}.{}.{}", v.major, v.minor, v.patch); }

// The earliest okrun of an image with those needs; none where no release this
// tool knows has them.
std::optional<release> runner_for(const needs& n) {
    for (const auto& r : kRunners) {
        if (r.openkal < n.openkal) continue;
        return std::max({ r.okrun, n.loader, n.replaced.empty() ? release{ 0, 0, 0 } : kAdaptingRunner });
    }
    return std::nullopt;
}

// The version nodes an image offers, or those it needs of others (docs/abi.md, "The
// nodes"), each library's in the order of its versions.
std::string nodes_of(const std::vector<unsigned char>& image, bool offered) {
    struct order {
        static std::tuple<std::string_view, unsigned long, unsigned long> of(std::string_view node) {
            const auto at = node.rfind('_');
            unsigned long major = 0, minor = 0;
            if (at != std::string_view::npos) {
                const auto [end, error] = std::from_chars(node.data() + at + 1, node.data() + node.size(), major);
                if (error == std::errc{} && end != node.data() + node.size()) std::from_chars(end + 1, node.data() + node.size(), minor);
            }
            return { node.substr(0, at), major, minor };
        }
        bool operator()(std::string_view a, std::string_view b) const {
            return std::tuple(of(a), a) < std::tuple(of(b), b);
        }
    };
    struct { std::set<std::string, order> nodes; bool offered; } of{ {}, offered };
    okld_why why{};
    okld_dynamic_symbols(image.data(), image.size(), [](const okld_symbol_entry* s, void* c) {
        auto& o = *static_cast<decltype(of)*>(c);
        if (s->version && (s->defined != 0) == o.offered) o.nodes.insert(s->version);
    }, &of, &why);
    std::string out;
    for (const auto& node : of.nodes) out += (out.empty() ? "" : " ") + node;
    return out;
}

// The bytes of an image at an address it states, where the file holds them: a PT_LOAD segment's. The image is a
// stranger's, so every number is held to the file.
const unsigned char* at_address(const std::vector<unsigned char>& image, okld_u64 address, okld_u64 length) {
    const auto read = [&](okld_u64 offset, int bytes) {
        okld_u64 value = 0;
        if (offset + static_cast<okld_u64>(bytes) <= image.size())
            for (int i = 0; i < bytes; ++i) value |= okld_u64{ image[offset + i] } << (8 * i);
        return value;
    };
    const okld_u64 headers = read(32, 8), size = read(54, 2), count = read(56, 2);   // e_phoff, e_phentsize, e_phnum
    for (okld_u64 i = 0; i < count; ++i) {
        const okld_u64 header = headers + i * size;
        if (read(header, 4) != 1) continue;   // PT_LOAD
        const okld_u64 offset = read(header + 8, 8), vaddr = read(header + 16, 8), filesz = read(header + 32, 8);
        if (address < vaddr || address - vaddr > filesz || length > filesz - (address - vaddr)) continue;
        if (offset > image.size() || filesz > image.size() - offset) return nullptr;
        return image.data() + offset + (address - vaddr);
    }
    return nullptr;
}

// THE INTERFACES A PLUGIN PROVIDES (openkal.plugin's openkal_plugin.h), read from the file without loading it: the
// object the image exports and the statements it points to, whose pointers are what its relocations make them.
std::vector<std::string> provided_by(const std::vector<unsigned char>& image) {
    struct Symbols {
        std::map<std::string_view, okld_u64> values;
        okld_u64 plugin = 0;
    } symbols;
    okld_why why{};
    if (okld_dynamic_symbols(image.data(), image.size(), [](const okld_symbol_entry* s, void* c) {
            auto& found = *static_cast<Symbols*>(c);
            if (!s->defined) return;
            found.values.emplace(s->name, s->value);
            if (std::string_view(s->name) == "openkal_plugin") found.plugin = s->value;
        }, &symbols, &why) < 0 || symbols.plugin == 0)
        return {};
    struct Pointers {
        const Symbols* symbols;
        std::map<okld_u64, okld_u64> targets;
    } pointers{ &symbols, {} };
    if (okld_relocations(image.data(), image.size(), [](const okld_relocation_entry* r, void* c) {
            auto& found = *static_cast<Pointers*>(c);
            okld_u64 target = r->addend;
            if (r->symbol && *r->symbol) {
                const auto value = found.symbols->values.find(r->symbol);
                if (value == found.symbols->values.end()) return;
                target += value->second;
            }
            found.targets[r->address] = target;
        }, &pointers, &why) < 0)
        return {};
    const auto word = [&](okld_u64 address) -> okld_u32 {
        const unsigned char* at = at_address(image, address, 4);
        return at ? static_cast<okld_u32>(at[0] | at[1] << 8 | at[2] << 16 | static_cast<okld_u32>(at[3]) << 24) : 0;
    };
    // struct openkal_plugin { uint32 size, format; first; end; runtime }; format 1.
    if (word(symbols.plugin) < 32 || word(symbols.plugin + 4) != 1) return {};
    const okld_u64 first = pointers.targets[symbols.plugin + 8], end = pointers.targets[symbols.plugin + 16];
    std::vector<std::string> out;
    // A statement: its size, the layout's count, then name, description, layout, make, call.
    for (okld_u64 at = first; at < end && out.size() < 4096;) {
        const okld_u32 size = word(at);
        if (size < 48 || size > end - at) break;
        const okld_u64 name = pointers.targets[at + 8];
        std::string text;
        for (okld_u64 i = 0; i < 1024; ++i) {
            const unsigned char* c = at_address(image, name + i, 1);
            if (!c || *c == 0) break;
            text.push_back(*c >= 0x20 && *c != 0x7f ? static_cast<char>(*c) : '?');
        }
        if (!text.empty()) out.push_back(std::move(text));
        at += size;
    }
    return out;
}

// What made the version what it is: the name of the specification, and the
// loader's where the image asks for one.
std::string reasons(const needs& n) {
    return n.by + (n.loader_by.empty() ? "" : (n.by.empty() ? "" : ", ") + n.loader_by);
}

// The names the images given with `--with' export.
std::set<std::string> g_elsewhere;

// Which of them such an image gives under a version node, with the node and the
// image's file, and which one of them gives under none.
std::map<std::string, std::pair<std::string, std::string>> g_versioned;
std::set<std::string> g_bare;

bool given_by(const std::string& file, const std::vector<unsigned char>& image) {
    okld_exports(image.data(), image.size(), [](const char* n, void*) { g_elsewhere.insert(n); }, nullptr);
    okld_why why{};
    const std::string name = std::filesystem::path(file).filename().string();
    const int read = okld_dynamic_symbols(image.data(), image.size(), [](const okld_symbol_entry* s, void* c) {
        if (!s->defined || s->hidden) return;
        if (!s->version) g_bare.insert(s->name);
        else g_versioned.try_emplace(s->name, s->version, *static_cast<const std::string*>(c));
    }, const_cast<std::string*>(&name), &why);
    if (read < 0) std::println(std::cerr, "okld: {}: {}", file, why.text);
    return read >= 0;
}

// The names an image imports without a version that an image it needs gives
// under one: its link could not read the versions there, and a loader binds the
// name to whatever the other image offers by default at the time.
int unversioned(const std::vector<unsigned char>& image) {
    int found = 0;
    okld_why why{};
    if (okld_dynamic_symbols(image.data(), image.size(), [](const okld_symbol_entry* s, void* c) {
            if (s->defined || s->version || surface().contains(s->name) || g_bare.contains(s->name)) return;
            const auto it = g_versioned.find(s->name);
            if (it == g_versioned.end()) return;
            std::println(std::cerr, "okld: imports '{}' of {} without its version ({}): the library was linked where its versions could not be read",
                         s->name, it->second.second, it->second.first);
            ++*static_cast<int*>(c);
        }, &found, &why) < 0) {
        std::println(std::cerr, "okld: {}", why.text);
        ++found;
    }
    return found;
}

int check(const std::vector<unsigned char>& image) {
    int failures = okld_check(image.data(), image.size(),
        [](const char* n, void*) { return surface().contains(n) ? 1 : 0; },
        [](const char* n, void*) { return g_elsewhere.contains(n) ? 1 : 0; },
        [](const char* s, void*) { std::println(std::cerr, "okld: {}", s); }, nullptr);
    failures += okld_check_placement(image.data(), image.size(),
        [](const char* s, void*) { std::println(std::cerr, "okld: {}", s); }, nullptr);
    if (!g_versioned.empty()) failures += unversioned(image);
    return failures == 0 ? 0 : 1;
}

// --- okb (docs/okb.md) ---------------------------------------------------------

std::string json_string(std::string_view v) {
    std::string out = "\"";
    for (char c : v) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) out += std::format("\\u{:04x}", static_cast<unsigned>(c));
                else out += c;
        }
    }
    return out + "\"";
}

// --- JSON, as mcpp writes `mcpp-package.json_value' (mcpp SPEC-014 §4.5) ------------

struct json_value {
    enum kind_t { null, boolean, number, string, array, object } kind = null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<json_value> items;
    std::map<std::string, json_value> fields;
    const json_value* get(std::string_view k) const {
        auto it = fields.find(std::string(k));
        return it == fields.end() ? nullptr : &it->second;
    }
    std::string str(std::string_view k) const {
        const json_value* v = get(k);
        return v && v->kind == string ? v->s : std::string();
    }
};

struct json_reader {
    std::string_view t;
    std::size_t at = 0;
    void ws() { while (at < t.size() && std::isspace(static_cast<unsigned char>(t[at]))) ++at; }
    bool text(std::string& out) {
        if (at >= t.size() || t[at] != '"') return false;
        ++at;
        while (at < t.size() && t[at] != '"') {
            char c = t[at++];
            if (c == '\\' && at < t.size()) {
                const char e = t[at++];
                switch (e) {
                    case 'n': c = '\n'; break; case 't': c = '\t'; break; case 'r': c = '\r'; break;
                    case 'b': c = '\b'; break; case 'f': c = '\f'; break;
                    case 'u': {
                        if (at + 4 > t.size()) return false;
                        const unsigned v = static_cast<unsigned>(std::stoul(std::string(t.substr(at, 4)), nullptr, 16));
                        at += 4;
                        if (v < 0x80) { out += static_cast<char>(v); continue; }
                        if (v < 0x800) { out += static_cast<char>(0xc0 | (v >> 6)); out += static_cast<char>(0x80 | (v & 0x3f)); continue; }
                        out += static_cast<char>(0xe0 | (v >> 12)); out += static_cast<char>(0x80 | ((v >> 6) & 0x3f));
                        out += static_cast<char>(0x80 | (v & 0x3f));
                        continue;
                    }
                    default: c = e;
                }
            }
            out += c;
        }
        if (at >= t.size()) return false;
        ++at;
        return true;
    }
    bool value(json_value& v, int depth = 0) {
        ws();
        if (at >= t.size() || depth > 64) return false;
        const char c = t[at];
        if (c == '{') {
            v.kind = json_value::object; ++at; ws();
            if (at < t.size() && t[at] == '}') { ++at; return true; }
            for (;;) {
                ws();
                std::string k;
                if (!text(k)) return false;
                ws();
                if (at >= t.size() || t[at] != ':') return false;
                ++at;
                if (!value(v.fields[k], depth + 1)) return false;
                ws();
                if (at < t.size() && t[at] == ',') { ++at; continue; }
                if (at < t.size() && t[at] == '}') { ++at; return true; }
                return false;
            }
        }
        if (c == '[') {
            v.kind = json_value::array; ++at; ws();
            if (at < t.size() && t[at] == ']') { ++at; return true; }
            for (;;) {
                v.items.emplace_back();
                if (!value(v.items.back(), depth + 1)) return false;
                ws();
                if (at < t.size() && t[at] == ',') { ++at; continue; }
                if (at < t.size() && t[at] == ']') { ++at; return true; }
                return false;
            }
        }
        if (c == '"') { v.kind = json_value::string; return text(v.s); }
        if (t.substr(at, 4) == "true") { v.kind = json_value::boolean; v.b = true; at += 4; return true; }
        if (t.substr(at, 5) == "false") { v.kind = json_value::boolean; at += 5; return true; }
        if (t.substr(at, 4) == "null") { at += 4; return true; }
        const std::size_t from = at;
        while (at < t.size() && (std::isdigit(static_cast<unsigned char>(t[at])) || std::string_view("+-.eE").contains(t[at]))) ++at;
        if (at == from) return false;
        v.kind = json_value::number;
        std::from_chars(t.data() + from, t.data() + at, v.n);
        return true;
    }
};

std::string base_name(const std::string& path) {
    const auto at = path.find_last_of("/\\");
    return at == std::string::npos ? path : path.substr(at + 1);
}

int bundle(const std::vector<std::string>& args) {
    // okld bundle <out.okb> [--name <n>] [--version <v>] [--entry <image>] [--sign <seed-file>] <image>...
    // okld bundle <out.okb> --package <staged-tree> [--sign <seed-file>]
    const char* usage = "usage: okld bundle <out.okb> [--name <n>] [--version <v>] [--entry <image>] [--sign <seed-file>] [--compress] <image>...\n"
                        "       okld bundle <out.okb> --package <staged-tree> [--sign <seed-file>] [--compress]";
    if (args.size() < 3) { std::println(std::cerr, "{}", usage); return 2; }
    const std::string out = args[1];
    std::string name, version, entry, seed_file, package;
    bool compress = false;
    std::vector<std::string> paths;
    std::map<std::string, std::string> expected_arch;    // path -> the architecture its place names
    std::map<std::string, std::string> stated_digest;    // path -> the sha256 mcpp-package.json states
    std::map<std::string, std::string> arch_entry;       // architecture -> its entry's file name
    for (std::size_t i = 2; i < args.size(); ++i) {
        const auto& a = args[i];
        auto value = [&](std::string& into) {
            if (i + 1 >= args.size()) { std::println(std::cerr, "okld: {} needs a value", a); return false; }
            into = args[++i];
            return true;
        };
        if (a == "--name") { if (!value(name)) return 2; }
        else if (a == "--version") { if (!value(version)) return 2; }
        else if (a == "--entry") { if (!value(entry)) return 2; }
        else if (a == "--sign") { if (!value(seed_file)) return 2; }
        else if (a == "--package") { if (!value(package)) return 2; }
        else if (a == "--compress") compress = true;
        else if (a.starts_with("--")) { std::println(std::cerr, "okld: unknown option {}", a); return 2; }
        else paths.push_back(a);
    }
    if (!package.empty()) {
        // A PACKAGE MCPP STAGED (mcpp SPEC-014 §4.5): its images are the files
        // of role `image', at `lib/<arch>/<file>'; its entry per architecture
        // is `launch.entry'; its name and version are the package's. Every
        // other role (launcher, loader, resource, metadata) is not a member of
        // an okb of this version.
        if (!paths.empty() || !entry.empty()) { std::println(std::cerr, "okld: --package names the images and the entry; give neither beside it"); return 2; }
        const std::string at = (std::filesystem::path(package) / "mcpp-package.json").string();
        auto text = read_file(at);
        if (!text) { std::println(std::cerr, "okld: {} cannot be read; --package names a tree mcpp staged", at); return 1; }
        json_value doc;
        json_reader r{ std::string_view(reinterpret_cast<const char*>(text->data()), text->size()) };
        if (!r.value(doc) || doc.kind != json_value::object) { std::println(std::cerr, "okld: {} is not a JSON object", at); return 1; }
        const json_value* schema = doc.get("schema");
        if (!schema || schema->kind != json_value::number || schema->n != 1) { std::println(std::cerr, "okld: {}: schema {} is not the one this okld reads (1)", at, schema && schema->kind == json_value::number ? std::format("{}", schema->n) : std::string("(none)")); return 1; }
        if (name.empty()) name = doc.str("name");
        if (version.empty()) version = doc.str("version");
        const json_value* launch = doc.get("launch");
        const json_value* entries = launch ? launch->get("entry") : nullptr;
        if (!entries || entries->kind != json_value::object || entries->fields.empty()) { std::println(std::cerr, "okld: {}: no launch.entry; the package is not a universal package of images", at); return 1; }
        for (const auto& [arch, e] : entries->fields) {
            if (e.kind != json_value::string || !e.s.starts_with("lib/" + arch + "/")) { std::println(std::cerr, "okld: {}: launch.entry.{} is not lib/{}/<image>", at, arch, arch); return 1; }
            arch_entry[arch] = base_name(e.s);
        }
        const json_value* files = doc.get("files");
        if (!files || files->kind != json_value::array) { std::println(std::cerr, "okld: {}: no files", at); return 1; }
        for (const auto& f : files->items) {
            if (f.str("role") != "image") continue;
            const std::string rel = f.str("path");
            const auto slash = rel.find('/', 4);
            if (!rel.starts_with("lib/") || slash == std::string::npos || rel.find('/', slash + 1) != std::string::npos) {
                std::println(std::cerr, "okld: {}: the image {} is not at lib/<arch>/<file>", at, rel);
                return 1;
            }
            const std::string path = (std::filesystem::path(package) / rel).string();
            paths.push_back(path);
            expected_arch[path] = rel.substr(4, slash - 4);
            if (const auto d = f.str("sha256"); !d.empty()) stated_digest[path] = d;
        }
        if (paths.empty()) { std::println(std::cerr, "okld: {}: no file of role `image'", at); return 1; }
    }
    if (paths.empty()) { std::println(std::cerr, "okld: an okb holds at least one image"); return 2; }
    std::optional<std::vector<unsigned char>> seed;
    if (!seed_file.empty()) {
        seed = read_file(seed_file);
        if (!seed || seed->size() != 32) { std::println(std::cerr, "okld: {} is not a 32-byte seed", seed_file); return 1; }
    }

    // The images, by architecture and name: each one an image of the format,
    // noted, of an architecture the format fixes a convention for.
    struct image { std::string arch, file; std::vector<unsigned char> bytes; };
    std::map<std::string, image> members;   // "<arch>/<file>" -> image, in order
    for (const auto& path : paths) {
        auto bytes = read_file(path);
        if (!bytes) { std::println(std::cerr, "okld: {} cannot be read", path); return 1; }
        okld_info info{};
        okld_why why{};
        if (okld_read(bytes->data(), bytes->size(), &info, &why) != 0) { std::println(std::cerr, "okld: {}: {}", path, why.text); return 1; }
        if (!info.has_requirements) { std::println(std::cerr, "okld: {}: no requirements note; `okld note' it first", path); return 1; }
        const char* arch = okld_okb_arch_of(info.machine);
        if (!arch) { std::println(std::cerr, "okld: {}: an architecture okb has no directory for", path); return 1; }
        if (auto e = expected_arch.find(path); e != expected_arch.end() && e->second != arch) {
            std::println(std::cerr, "okld: {}: an image of {}, in the directory of {}", path, arch, e->second);
            return 1;
        }
        if (auto d = stated_digest.find(path); d != stated_digest.end()) {
            unsigned char have[32];
            okld_sha256(bytes->data(), bytes->size(), have);
            if (hex(have, 32) != d->second) { std::println(std::cerr, "okld: {}: its content is not the one mcpp-package.json states (sha256)", path); return 1; }
        }
        const auto file = base_name(path);
        if (!file.ends_with(".oke") && !file.ends_with(".okso")) { std::println(std::cerr, "okld: {}: an image is named <name>.oke or <name>.okso", path); return 1; }
        if (seed && okld_sign(bytes->data(), bytes->size(), seed->data(), &why) != 0) { std::println(std::cerr, "okld: {}: {}", path, why.text); return 1; }
        const auto key = std::format("{}/{}", arch, file);
        if (members.contains(key)) { std::println(std::cerr, "okld: two images are {}", key); return 1; }
        members[key] = image{ arch, file, std::move(*bytes) };
    }
    std::set<std::string> archs;
    for (const auto& [k, m] : members) archs.insert(m.arch);
    if (entry.empty() && !arch_entry.empty()) entry = arch_entry.begin()->second;
    if (entry.empty())
        for (const auto& [k, m] : members) if (m.file.ends_with(".oke")) { entry = m.file; break; }
    if (entry.empty()) { std::println(std::cerr, "okld: no .oke among the images, and no --entry"); return 1; }
    for (const auto& a : archs) {
        if (!arch_entry.contains(a)) arch_entry[a] = entry;
        if (!members.contains(a + "/" + arch_entry[a])) { std::println(std::cerr, "okld: the architecture {} has no {}", a, arch_entry[a]); return 1; }
    }
    for (const auto& [a, e] : arch_entry)
        if (!archs.contains(a)) { std::println(std::cerr, "okld: an entry is stated for {}, which has no image", a); return 1; }
    if (name.empty()) name = entry.substr(0, entry.rfind('.'));

    // okb.json: keys in a fixed order, files by member name.
    // Version 1 where every member is stored, which every reader reads; 2 where
    // an image is compressed, which a reader of 1 refuses by its version rather
    // than by a member it cannot admit.
    const unsigned okb = compress ? 2u : 1u;
    std::string json = std::format("{{\n  \"okb\": {},\n  \"name\": {},\n", okb, json_string(name));
    if (!version.empty()) json += std::format("  \"version\": {},\n", json_string(version));
    json += std::format("  \"entry\": {},\n  \"architectures\": {{\n", json_string(entry));
    {
        std::size_t i = 0;
        for (const auto& a : archs)
            json += std::format("    {}: {{ \"dir\": {}, \"entry\": {} }}{}\n", json_string(a), json_string(a),
                                json_string(arch_entry[a]), ++i == archs.size() ? "" : ",");
    }
    json += "  },\n  \"files\": {\n";
    {
        std::size_t i = 0;
        for (const auto& [k, m] : members) {
            unsigned char d[32];
            okld_sha256(m.bytes.data(), m.bytes.size(), d);
            // AN IMAGE'S CHUNKS TOO (docs/okb.md, 0.1.8): a runner verifies them
            // in parallel, where one SHA-256 of the whole cannot be shared out.
            std::string chunks;
            if (okld_okb_is_image(k.data(), k.size()) && !compress) {
                chunks = std::format(",\n      \"chunks\": {{ \"size\": {}, \"sha256\": [", okld::okb_chunk);
                for (std::size_t at = 0; at < m.bytes.size(); at += okld::okb_chunk) {
                    unsigned char c[32];
                    okld_sha256(m.bytes.data() + at, std::min<std::size_t>(okld::okb_chunk, m.bytes.size() - at), c);
                    chunks += std::format("{}\"{}\"", at ? ", " : " ", hex(c, 32));
                }
                chunks += " ] }";
            }
            json += std::format("    {}: {{ \"sha256\": \"{}\", \"size\": {}{} }}{}\n", json_string(k), hex(d, 32),
                                m.bytes.size(), chunks, ++i == members.size() ? "" : ",");
        }
    }
    json += "  }\n}\n";

    std::array<unsigned char, 96> signature{};
    std::vector<okld_zip_input> in;
    in.push_back({ "okb.json", json.data(), json.size(), 0, 0, 0, 0 });
    if (seed) {
        okld_public_key(seed->data(), signature.data());
        okld_sign_message(seed->data(), json.data(), json.size(), signature.data() + 32);
        in.push_back({ "okb.sig", signature.data(), signature.size(), 0, 0, 0, 0 });
    }
    // COMPRESSED (0.4): each image a DEFLATE stream, which is not mapped and so
    // not aligned; a runner expands it once, holds it to its digest, and maps
    // what it expanded.
    std::vector<std::vector<unsigned char>> deflated;
    deflated.reserve(members.size());
    for (const auto& [k, m] : members) {
        if (!compress) { in.push_back({ k.c_str(), m.bytes.data(), m.bytes.size(), 1, 0, 0, 0 }); continue; }
        z_stream z{};
        if (deflateInit2(&z, 9, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY) != Z_OK) { std::println(std::cerr, "okld: the compressor cannot start"); return 1; }
        std::vector<unsigned char> d(deflateBound(&z, static_cast<uLong>(m.bytes.size())));
        z.next_in = const_cast<Bytef*>(m.bytes.data());
        z.avail_in = static_cast<uInt>(m.bytes.size());
        z.next_out = d.data();
        z.avail_out = static_cast<uInt>(d.size());
        const int r = deflate(&z, Z_FINISH);
        d.resize(z.total_out);
        deflateEnd(&z);
        if (r != Z_STREAM_END) { std::println(std::cerr, "okld: {} could not be compressed", k); return 1; }
        deflated.push_back(std::move(d));
        const auto& c = deflated.back();
        in.push_back({ k.c_str(), c.data(), c.size(), 0, 8, m.bytes.size(), okld_crc32(0, m.bytes.data(), m.bytes.size()) });
    }
    const okld_u64 need = okld_zip_write(in.data(), in.size(), okld::okb_alignment, nullptr, 0);
    std::vector<unsigned char> archive(need);
    okld_zip_write(in.data(), in.size(), okld::okb_alignment, archive.data(), archive.size());
    if (!write_file(out, archive)) { std::println(std::cerr, "okld: {} cannot be written", out); return 1; }
    std::println("{}: okb {}, {}, {} architecture(s), {} image(s){}{}, {} bytes", out, okb, name,
                 archs.size(), members.size(), seed ? ", signed" : "", compress ? ", compressed" : "", archive.size());
    return 0;
}

int bundle_check(const std::vector<std::string>& args) {
    // okld bundle check <file.okb> [--require-signature] [--trust <hex>]...
    if (args.size() < 3) { std::println(std::cerr, "usage: okld bundle check <file.okb> [--require-signature] [--trust <hex>]..."); return 2; }
    const std::string path = args[2];
    bool require = false;
    std::vector<std::array<unsigned char, 32>> trusted;
    for (std::size_t i = 3; i < args.size(); ++i) {
        if (args[i] == "--require-signature") { require = true; continue; }
        if (args[i] == "--trust" && i + 1 < args.size() && args[i + 1].size() == 64) {
            std::array<unsigned char, 32> k{};
            for (int b = 0; b < 32; ++b) k[b] = static_cast<unsigned char>(std::stoi(args[i + 1].substr(2 * b, 2), nullptr, 16));
            trusted.push_back(k);
            ++i;
            continue;
        }
        std::println(std::cerr, "okld: unknown option {}", args[i]);
        return 2;
    }
    if (!trusted.empty()) require = true;
    auto bytes = read_file(path);
    if (!bytes) { std::println(std::cerr, "okld: {} cannot be read", path); return 1; }
    const auto& a = *bytes;
    int failures = 0;
    auto fail = [&](std::string s) { std::println(std::cerr, "okld: {}: {}", path, s); ++failures; };
    auto is_trusted = [&](const unsigned char* k) {
        if (trusted.empty()) return true;
        for (const auto& t : trusted) if (std::equal(t.begin(), t.end(), k)) return true;
        return false;
    };

    // The members, as the central directory states them.
    std::vector<okld_zip_member> list;
    okld_why why{};
    if (okld_zip_each(a.data(), a.size(), [](const okld_zip_member* m, void* c) -> int {
            static_cast<std::vector<okld_zip_member>*>(c)->push_back(*m);
            return 0;
        }, &list, &why) != 0) {
        fail(why.text);
        return 1;
    }
    auto member_name = [](const okld_zip_member& m) { return std::string(m.name, m.name_len); };
    const okld_zip_member* json = nullptr;
    const okld_zip_member* sig = nullptr;
    for (const auto& m : list) {
        const auto n = member_name(m);
        if (n == "okb.json") json = &m;
        if (n == "okb.sig") sig = &m;
        const bool image = okld_okb_is_image(n.data(), n.size());
        if (!(m.method == 0 && m.size == m.original) && !(image && m.method == 8))
            fail(std::format("{}: neither stored nor an image compressed (DEFLATE)", n));
    }
    if (!json) { fail("no okb.json"); return 1; }
    if (okld_okb_admit(a.data(), a.size(), json, nullptr, 0, &why) != 0) { fail(why.text); return 1; }
    const auto* text = a.data() + json->data;
    okld_okb_manifest manifest{};
    if (okld_okb_read_manifest(text, json->size, &manifest, &why) != 0) { fail(why.text); return 1; }

    // The manifest's signature.
    if (sig) {
        if (sig->size != 96) fail("okb.sig is not 96 bytes (a key and a signature)");
        else if (okld_okb_admit(a.data(), a.size(), sig, nullptr, 0, &why) != 0) fail(why.text);
        else {
            const auto* k = a.data() + sig->data;
            if (okld_verify_message(k, text, json->size, k + 32) != 1) fail("the signature of okb.json does not hold");
            else if (!is_trusted(k)) fail(std::format("okb.json is signed by {}, which is not trusted", hex(k, 32)));
        }
    } else if (require) {
        fail("okb.json is not signed (no okb.sig), and a signature is required");
    }

    // Every stated file is a member, and every member but the manifest's own is stated.
    std::set<std::string> stated;
    okld_okb_each_file(text, json->size, [](const char* n, okld_size l, void* c) -> int {
        static_cast<std::set<std::string>*>(c)->insert(std::string(n, l));
        return 0;
    }, &stated);
    std::set<std::string> present;
    for (const auto& m : list) present.insert(member_name(m));
    for (const auto& f : stated) if (!present.contains(f)) fail(std::format("okb.json states {}, which the archive does not hold", f));

    // Each image: admitted (stored, aligned, its stated content), of its
    // directory's architecture, signed where asked, and following the
    // convention with the exports of its directory's other images.
    // An image refused here is still counted among its directory's exports,
    // so that one refusal is reported once and not again by each image that
    // needs it.
    std::map<std::string, std::vector<const okld_zip_member*>> by_dir;
    std::set<const okld_zip_member*> refused;
    // A compressed image's bytes, expanded and held to its digest (0.4).
    std::map<const okld_zip_member*, std::vector<unsigned char>> expanded;
    auto image_of = [&](const okld_zip_member* m) -> std::span<const unsigned char> {
        if (auto e = expanded.find(m); e != expanded.end()) return e->second;
        return std::span(a.data() + m->data, m->size);
    };
    for (const auto& m : list) {
        const auto n = member_name(m);
        if (n == "okb.json" || n == "okb.sig" || n.ends_with("/")) continue;
        if (m.method == 8) {
            std::vector<unsigned char> e(m.original);
            if (okld_okb_expand(a.data(), a.size(), &m, text, json->size, e.data(), e.size(), &why) != 0) { fail(why.text); refused.insert(&m); }
            else expanded[&m] = std::move(e);
        }
        else if (okld_okb_admit(a.data(), a.size(), &m, text, json->size, &why) != 0) { fail(why.text); refused.insert(&m); }
        // The chunks a runner verifies instead, where they are stated: both
        // digests hold, or the okb is refused (docs/okb.md, 0.1.8).
        else if (okld_okb_admit_chunked(a.data(), a.size(), &m, text, json->size, nullptr, nullptr, &why) != 0) {
            fail(why.text);
            refused.insert(&m);
        }
        if (!okld_okb_is_image(n.data(), n.size())) continue;
        const auto slash = n.find('/');
        by_dir[slash == std::string::npos ? std::string() : n.substr(0, slash)].push_back(&m);
    }
    for (const auto& arch : std::span(manifest.archs, manifest.arch_count)) {
        const std::string entry = std::format("{}/{}", arch.dir, arch.entry);
        if (!present.contains(entry)) fail(std::format("the entry of {}, {}, is not a member", arch.name, entry));
    }
    for (const auto& [dir, images] : by_dir) {
        const okld_okb_arch* arch = nullptr;
        for (const auto& x : std::span(manifest.archs, manifest.arch_count)) if (dir == x.dir) arch = &x;
        g_elsewhere.clear();
        for (const auto* m : images) {
            if (refused.contains(m)) continue;
            const auto b = image_of(m);
            okld_exports(b.data(), b.size(), [](const char* n, void*) { g_elsewhere.insert(n); }, nullptr);
        }
        for (const auto* m : images) {
            if (refused.contains(m)) continue;
            const auto n = member_name(*m);
            const auto bytes = image_of(m);
            const auto* image = bytes.data();
            const okld_size image_size = bytes.size();
            okld_info info{};
            if (okld_read(image, image_size, &info, &why) != 0) { fail(std::format("{}: {}", n, why.text)); continue; }
            const char* machine = okld_okb_arch_of(info.machine);
            if (!arch) fail(std::format("{}: in {}/, which okb.json names no architecture for", n, dir));
            else if (!machine || std::string_view(machine) != arch->name)
                fail(std::format("{}: an image of {}, in the directory of {}", n, machine ? machine : "another architecture", arch->name));
            unsigned char key[32];
            const int v = okld_verify(image, image_size, key);
            if (v < 0) fail(std::format("{}: its signature does not hold", n));
            else if (v == 0 && require) fail(std::format("{}: not signed, and a signature is required", n));
            else if (v == 1 && !is_trusted(key)) fail(std::format("{}: signed by {}, which is not trusted", n, hex(key, 32)));
            struct ctx { std::string* name; int* failures; const std::string* path; } c{ const_cast<std::string*>(&n), &failures, &path };
            okld_check(image, image_size,
                [](const char* x, void*) { return surface().contains(x) ? 1 : 0; },
                [](const char* x, void*) { return g_elsewhere.contains(x) ? 1 : 0; },
                [](const char* sentence, void* p) {
                    auto& c = *static_cast<ctx*>(p);
                    std::println(std::cerr, "okld: {}: {}: {}", *c.path, *c.name, sentence);
                    ++*c.failures;
                }, &c);
            okld_check_placement(image, image_size,
                [](const char* sentence, void* p) {
                    auto& c = *static_cast<ctx*>(p);
                    std::println(std::cerr, "okld: {}: {}: {}", *c.path, *c.name, sentence);
                    ++*c.failures;
                }, &c);
        }
    }
    if (failures == 0) {
        std::string archs_text;
        for (const auto& x : std::span(manifest.archs, manifest.arch_count))
            archs_text += std::format("{}{} ({} image(s))", archs_text.empty() ? "" : ", ", x.name, by_dir[x.dir].size());
        std::println("{}: okb {}, {}{}; {}; every member holds{}", path, manifest.okb, manifest.name,
                     manifest.version[0] ? std::format(" {}", manifest.version) : std::string(), archs_text,
                     sig ? ", signed" : "");
    }
    return failures == 0 ? 0 : 1;
}

}  // namespace

// --- the touch note, from the runner's reports (0.4) ---------------------------------
//
// A report's touches: `"touches": [{ "image": <path>, "offset": <n> }, ...]',
// read by a scan for the two keys, in order.
std::vector<std::pair<std::string, std::uint64_t>> touches_of(const std::string& text) {
    std::vector<std::pair<std::string, std::uint64_t>> out;
    const auto start = text.find("\"touches\"");
    if (start == std::string::npos) return out;
    std::size_t at = start;
    std::string image;
    for (;;) {
        const auto i = text.find("\"image\"", at), o = text.find("\"offset\"", at);
        if (o == std::string::npos) break;
        if (i != std::string::npos && i < o) {
            const auto q = text.find('"', text.find(':', i) + 1);
            const auto e = text.find('"', q + 1);
            image = text.substr(q + 1, e - q - 1);
        }
        std::size_t k = text.find(':', o) + 1;
        while (k < text.size() && text[k] == ' ') ++k;
        std::uint64_t v = 0;
        while (k < text.size() && text[k] >= '0' && text[k] <= '9') v = v * 10 + static_cast<std::uint64_t>(text[k++] - '0');
        out.emplace_back(image, v);
        at = k;
        const auto close = text.find(']', start);
        if (close != std::string::npos && at > close) break;
    }
    return out;
}

int touch(const std::vector<std::string>& args) {
    if (args.size() < 3) { std::println(std::cerr, "okld touch <image> <report or directory>..."); return 2; }
    auto image = read_file(args[1]);
    if (!image) { std::println(std::cerr, "okld: {} cannot be read", args[1]); return 1; }
    std::vector<std::filesystem::path> files;
    for (std::size_t i = 2; i < args.size(); ++i) {
        std::error_code ec;
        if (std::filesystem::is_directory(args[i], ec)) {
            for (auto const& e : std::filesystem::directory_iterator(args[i], ec))
                if (e.path().filename().string().starts_with("okprof-") && e.path().extension() == ".json") files.push_back(e.path());
        } else files.push_back(args[i]);
    }
    std::ranges::sort(files);
    // The blocks in the order first touched, each once, over every report: a
    // page another start touched first is placed where that start first did.
    const auto stem = std::filesystem::path(args[1]).filename().string();
    std::vector<okld_u32> order;
    std::set<okld_u32> seen;
    for (auto const& f : files) {
        auto bytes = read_file(f.string());
        if (!bytes) continue;
        const std::string text(bytes->begin(), bytes->end());
        auto t = touches_of(text);
        bool named = false;
        for (auto const& [img, off] : t) named = named || std::filesystem::path(img).filename().string() == stem;
        for (auto const& [img, off] : t) {
            if (named && std::filesystem::path(img).filename().string() != stem) continue;
            const okld_u32 block = static_cast<okld_u32>(off / 65536);
            if (seen.insert(block).second) order.push_back(block);
        }
    }
    if (order.empty()) { std::println(std::cerr, "okld: the reports record no touch of {}", stem); return 1; }
    // Runs of blocks that follow one another in the order.
    std::vector<okld_u32> ranges;
    for (std::size_t i = 0; i < order.size();) {
        std::size_t j = i + 1;
        while (j < order.size() && order[j] == order[j - 1] + 1) ++j;
        ranges.push_back(order[i]);
        ranges.push_back(static_cast<okld_u32>(j - i));
        i = j;
    }
    const okld_u32 count = static_cast<okld_u32>(std::min<std::size_t>(ranges.size() / 2, okld::touch_max));
    okld_why why{};
    if (okld_touch(image->data(), image->size(), ranges.data(), count, &why) != 0) {
        std::println(std::cerr, "okld: {}: {}", args[1], why.text);
        return 1;
    }
    if (!write_file(args[1], *image)) return 1;
    std::println("{}: {} block(s) in {} range(s){}", args[1], order.size(), count,
                 count < ranges.size() / 2 ? " (the first of them; the note holds no more)" : "");
    return 0;
}

// --- debug-split (0.4) -------------------------------------------------------------
//
// THE IMAGE A PROGRAM RUNS NEEDS ITS SEGMENTS, AND A DEBUGGER NEEDS EVERYTHING.
// The whole file is kept, as the debug file a debugger reads by the image's
// build-id; the image keeps what its segments hold and drops the section
// table and what lies only beyond the segments --- the debug sections and the
// symbol table, which a loader and the runner do not read (the runner names
// addresses from the debug file where the image has no table of its own).
int debug_split(const std::vector<std::string>& args) {
    if (args.size() != 2 && !(args.size() == 4 && args[2] == "-o")) {
        std::println(std::cerr, "okld debug-split <image> [-o <directory>]");
        return 2;
    }
    auto image = read_file(args[1]);
    if (!image) { std::println(std::cerr, "okld: {} cannot be read", args[1]); return 1; }
    const auto b = *image;   // the whole of it, for the debug file
    okld_why why{};
    const okld_u64 keep = okld_strip_sections(b.data(), b.size(), nullptr, 0, &why);
    if (keep != 0) {
        image->resize(keep);
        okld_strip_sections(b.data(), b.size(), image->data(), keep, &why);
    }
    const unsigned char* note = nullptr;
    okld_u32 note_size = 0;
    if (keep == 0 || okld_build_id(b.data(), b.size(), &note, &note_size, &why) != 0) {
        std::println(std::cerr, "okld: {}: {}", args[1], why.text);
        return 1;
    }
    const std::string id = hex(note, note_size);
    if (id.size() < 4) { std::println(std::cerr, "okld: {}: its build-id is too short to name a file", args[1]); return 1; }
    const std::filesystem::path dir = args.size() == 4 ? std::filesystem::path(args[3]) : std::filesystem::path(args[1]).parent_path();
    const auto debug = dir / ".build-id" / id.substr(0, 2) / (id.substr(2) + ".debug");
    std::error_code ec;
    std::filesystem::create_directories(debug.parent_path(), ec);
    if (!write_file(debug.string(), b)) return 1;
    // The image: its segments, what precedes them, and their sections' table.
    if (!write_file(args[1], *image)) return 1;
    std::println("{}: {} bytes kept; {} bytes for the debugger in {}", args[1], image->size(), b.size(), debug.string());
    return 0;
}

int main(int argc, char** argv) {
    const std::vector<std::string> args(argv + 1, argv + argc);
    auto usage = [] { std::println(std::cerr, "usage: okld check|note|place|inspect <image> | touch <image> <report>... | debug-split <image> | sign <image> <seed-file> | abi list|check|update|exports ... | keygen <seed-file> | note-source | bundle <out.okb> <image>... | bundle check <file.okb>"); return 2; };
    if (args.empty()) return usage();
    const auto& verb = args[0];
    if (verb == "abi") return okld_abi::run(args);

    if (verb == "note-source") {
        std::print("{}",
            "# The five notes of an ok image (SPEC 12.4): requirements, written by `okld note';\n"
            "# a signature, written by `okld sign'; a placement, written by `okld place'\n"
            "# (format 1.1); the pages it touches when it starts, written by `okld touch'\n"
            "# (format 1.1, room for 512 ranges); and the openkal version that declares the\n"
            "# names it imports, written by `okld note'. All but the first are zero until\n"
            "# written.\n"
            "\t.section .note.openkal,\"a\",@note\n"
            "\t.p2align 2\n"
            "\t.long 8, 16, 1\n\t.asciz \"OPENKAL\"\n\t.long 1, 1\n\t.quad 0\n"
            "\t.p2align 2\n"
            "\t.long 8, 96, 2\n\t.asciz \"OPENKAL\"\n\t.fill 96, 1, 0\n"
            "\t.p2align 2\n"
            "\t.long 8, 208, 3\n\t.asciz \"OPENKAL\"\n\t.fill 208, 1, 0\n"
            "\t.p2align 2\n"
            "\t.long 8, 4104, 4\n\t.asciz \"OPENKAL\"\n\t.fill 4104, 1, 0\n"
            "\t.p2align 2\n"
            "\t.long 8, 12, 6\n\t.asciz \"OPENKAL\"\n\t.long 0, 0, 0\n");
        return 0;
    }
    if (verb == "keygen" && args.size() == 2) {
        std::array<unsigned char, 32> seed{};
        std::random_device rd;
        for (auto& b : seed) b = static_cast<unsigned char>(rd());
        if (!write_file(args[1], std::vector<unsigned char>(seed.begin(), seed.end()))) return 1;
        unsigned char key[32];
        okld_public_key(seed.data(), key);
        std::println("{}", hex(key, 32));
        return 0;
    }
    if (verb == "bundle" && args.size() >= 2 && args[1] == "check") return bundle_check(args);
    if (verb == "touch") return touch(args);
    if (verb == "debug-split") return debug_split(args);
    if (verb == "bundle") return bundle(args);
    if (args.size() < 2) return usage();
    auto image = read_file(args[1]);
    if (!image) { std::println(std::cerr, "okld: {} cannot be read", args[1]); return 1; }

    if (verb == "check") {
        for (std::size_t i = 2; i + 1 < args.size(); i += 2) {
            if (args[i] != "--with") return usage();
            auto other = read_file(args[i + 1]);
            if (!other) { std::println(std::cerr, "okld: {} cannot be read", args[i + 1]); return 1; }
            if (!given_by(args[i + 1], *other)) return 1;
        }
        return check(*image);
    }
    if (verb == "note") {
        const needs n = needs_of(*image);
        okld_why why{};
        if (okld_set_requirements(image->data(), image->size(), n.interfaces, &why) != 0) { std::println(std::cerr, "okld: {}", why.text); return 1; }
        // No version is stated where a name is beyond this tool's ledger.
        const release stated = n.unknown.empty() ? n.openkal : release{ 0, 0, 0 };
        if (okld_set_required_version(image->data(), image->size(), stated.major, stated.minor, stated.patch, &why) < 0) {
            std::println(std::cerr, "okld: {}", why.text);
            return 1;
        }
        if (!write_file(args[1], *image)) return 1;
        std::println("{}: requires {}", args[1], interfaces(n.interfaces));
        if (!n.unknown.empty()) {
            std::println(std::cerr, "okld: {}: {} is not in this okld's ledger, so the image states no openkal version; "
                         "note it with a later okld", args[1], n.unknown);
        } else if (!reasons(n).empty()) {
            const auto runner = runner_for(n);
            std::println("{}: needs openkal {} ({}), {}{}", args[1], text(n.openkal), reasons(n),
                         runner ? "okrun " + text(*runner) + " or later" : std::string("an okrun later than this okld knows"),
                         n.replaced.empty() ? std::string() : std::format("; {} is a replaced name", n.replaced));
        }
        return 0;
    }
    if (verb == "place" && (args.size() == 2 || (args.size() == 4 && args[2] == "--base"))) {
        okld_u64 base = 0;
        if (args.size() == 4) base = std::stoull(args[3], nullptr, 16);
        okld_why why{};
        const okld_u64 need = okld_place(image->data(), image->size(), base, nullptr, 0, &why);
        if (need == 0) { std::println(std::cerr, "okld: {}: {}", args[1], why.text); return 1; }
        std::vector<unsigned char> placed(need);
        if (okld_place(image->data(), image->size(), base, placed.data(), need, &why) != need) {
            std::println(std::cerr, "okld: {}: {}", args[1], why.text);
            return 1;
        }
        if (!write_file(args[1], placed)) return 1;
        okld_u64 at = 0; okld_u32 count = 0;
        okld_placement(placed.data(), placed.size(), &at, &count);
        std::println("{}: placed at {:#x}, {} writable segment(s) stored", args[1], at, count);
        return 0;
    }
    if (verb == "sign" && args.size() == 3) {
        auto seed = read_file(args[2]);
        if (!seed || seed->size() != 32) { std::println(std::cerr, "okld: {} is not a 32-byte seed", args[2]); return 1; }
        okld_why why{};
        if (okld_sign(image->data(), image->size(), seed->data(), &why) != 0) { std::println(std::cerr, "okld: {}", why.text); return 1; }
        if (!write_file(args[1], *image)) return 1;
        unsigned char key[32];
        okld_public_key(seed->data(), key);
        std::println("{}: signed by {}", args[1], hex(key, 32));
        return 0;
    }
    if (verb == "inspect") {
        okld_info info{};
        okld_why why{};
        if (okld_read(image->data(), image->size(), &info, &why) != 0) { std::println(std::cerr, "okld: {}", why.text); return 1; }
        const char* arch = okld_okb_arch_of(info.machine);
        okld_u32 length = 0;
        if (const char* stated = okld_package(image->data(), image->size(), &length)) {
            json_value package;
            json_reader r{ std::string_view(stated, length) };
            if (r.value(package)) std::println("package       {} {}", package.str("name"), package.str("version"));
        }
        std::println("architecture  {}", arch ? arch : "other");
        std::println("format        {}", info.has_requirements ? std::format("{}.{}", info.format_major, info.format_minor) : std::string("no requirements note"));
        std::println("requires      {}", interfaces(info.interfaces));
        for (const std::string& interface : provided_by(*image)) std::println("provides      {}", interface);
        {
            const needs n = needs_of(*image);
            const release stated{ info.required_major, info.required_minor, info.required_patch };
            const auto runner = runner_for(n);
            if (!n.unknown.empty()) {
                std::println("openkal       {} ({} is not in this okld's ledger)",
                             stated > n.openkal ? text(stated) + " stated" : std::string("later than this okld knows"), n.unknown);
                std::println("okrun         later than this okld knows");
            } else if (reasons(n).empty()) {
                std::println("openkal       none");
                std::println("okrun         any");
            } else {
                std::println("openkal       {}", n.by.empty() ? std::string("none") : std::format("{} ({})", text(n.openkal), n.by));
                std::println("okrun         {}{}{}", runner ? ">=" + text(*runner) : std::string("later than this okld knows"),
                             n.loader_by.empty() ? std::string() : std::format(" ({})", n.loader_by),
                             n.replaced.empty() ? std::string() : std::format(" ({} is a replaced name)", n.replaced));
            }
        }
        if (const auto nodes = nodes_of(*image, true); !nodes.empty()) std::println("offers        {}", nodes);
        if (const auto nodes = nodes_of(*image, false); !nodes.empty()) std::println("nodes         {}", nodes);
        unsigned char key[32];
        const int v = okld_verify(image->data(), image->size(), key);
        std::println("signature     {}", v == 1 ? "valid, by " + hex(key, 32) : v == 0 ? std::string("none") : std::string("PRESENT AND WRONG"));
        std::println("span          {:#x}", info.span);
        okld_u64 base = 0; okld_u32 count = 0;
        if (okld_placement(image->data(), image->size(), &base, &count) == 1)
            std::println("placement     {:#x}, {} writable segment(s) stored", base, count);
        else
            std::println("placement     none");
        {
            std::vector<okld_u32> ranges(2 * okld::touch_max);
            const okld_u32 n = okld_touches(image->data(), image->size(), ranges.data(), okld::touch_max);
            okld_u64 blocks = 0;
            for (okld_u32 i = 0; i < n && i < okld::touch_max; ++i) blocks += ranges[2 * i + 1];
            if (n) std::println("touches       {} block(s) in {} range(s)", blocks, n);
            else std::println("touches       none");
        }
        std::println("entry         {:#x}", info.entry);
        std::println("needs         {} image(s)", info.needed_count);
        std::vector<std::string> imports;
        okld_imports(image->data(), image->size(), [](const char* n, void* c) { static_cast<std::vector<std::string>*>(c)->push_back(n); }, &imports);
        std::println("imports       {}", imports.size());
        for (const auto& n : imports) std::println("  {}", n);
        return 0;
    }
    return usage();
}

// `okld abi' --- the ledger of an interface that outlives a build (docs/abi.md).
//
//   okld abi list    <image> [<measured>]
//   okld abi check   <ledger> [<image>] [<measured>] [--since <earlier ledger>]
//   okld abi update  <ledger> <image> [<measured>] --version <x.y.z> [--group <word>] [--per-arch]
//   okld abi exports <ledger> --library <LIB> [--open] [--arch <arch>]
//
//   <measured>: --headers <dir or header>... [--type <type>]... -- <compiler> <flag>...
//   --debug <directory>: the debug files `okld debug-split' wrote, for the names of its image.
//
// An image is read by libokld (okld_dynamic_symbols), never here. A header is
// compiled, never parsed: what it states of a type or a constant is what the
// compiler the command names says.
module;
// Headers, not `import std': every program of the package links its modules, and
// the object of the module std would bring the library's streams into okrun.
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <print>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>
#if __has_include(<cxxabi.h>)
#include <cxxabi.h>   // the names of a virtual table's entries
#endif

export module okld.abi;

export namespace okld_abi {

// `okld abi list|check|update|exports': `args' from `abi' on. The answer is
// the status okld ends with.
int run(const std::vector<std::string>& args);

// An interface a plugin's image states it provides (openkal.plugin's openkal_plugin.h), and its description
// (openidl, clause 4); read from the file without loading it.
struct provided {
    std::string name, description;
};
std::vector<provided> provided_by(const std::vector<unsigned char>& image);

}  // namespace okld_abi

module :private;

import openkal.ld;
import openkal.tools.start;

namespace okld_abi {
namespace {

namespace fs = std::filesystem;

// The command line or a file cannot be read: status 2.
struct cannot { std::string why; };

std::optional<std::vector<unsigned char>> bytes_of(const std::string& path) {
    const auto text = contents_of(path);
    if (!text) return std::nullopt;
    return std::vector<unsigned char>(text->begin(), text->end());
}

// The lines of a text, as std::getline gives them.
// The lines of a text, as a checkout of either convention ends them.
std::vector<std::string> split_lines(std::string_view text) {
    std::vector<std::string> out;
    for (std::size_t at = 0; at < text.size();) {
        const auto end = std::min(text.find('\n', at), text.size());
        auto line = text.substr(at, end - at);
        if (line.ends_with('\r')) line.remove_suffix(1);
        out.emplace_back(line);
        at = end + 1;
    }
    return out;
}

struct version {
    unsigned major = 0, minor = 0, patch = 0;
    auto operator<=>(const version&) const = default;
    std::string node() const { return std::format("{}.{}", major, minor); }
};

std::optional<version> version_of(std::string_view text) {
    unsigned part[3]{};
    for (int i = 0; i < 3; ++i) {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), part[i]);
        if (error != std::errc{}) return std::nullopt;
        text.remove_prefix(static_cast<std::size_t>(end - text.data()));
        if (i < 2) {
            if (!text.starts_with('.')) return std::nullopt;
            text.remove_prefix(1);
        }
    }
    if (!text.empty()) return std::nullopt;
    return version{ part[0], part[1], part[2] };
}

// The version a node is of: what follows the last `_' of `<LIB>_<major>.<minor>'.
std::string node_of(std::string_view node) { return std::string(node.substr(node.rfind('_') + 1)); }

std::vector<std::string> words(std::string_view line) {
    std::vector<std::string> out;
    for (std::size_t at = 0; (at = line.find_first_not_of(" \t\r", at)) != std::string_view::npos;) {
        const auto end = std::min(line.find_first_of(" \t\r", at), line.size());
        out.emplace_back(line.substr(at, end - at));
        at = end;
    }
    return out;
}

std::string joined(const std::vector<std::string>& w, std::size_t n) {
    std::string s;
    for (std::size_t i = 0; i < n && i < w.size(); ++i) { if (i) s += ' '; s += w[i]; }
    return s;
}

// The lines of a file that state something: neither empty nor a comment.
struct text_line { std::size_t at; std::string text; };   // `at' counts from zero

std::vector<std::string> lines_of(const fs::path& file) {
    const auto text = contents_of(file);
    if (!text) throw cannot{ std::format("{} cannot be read", file.string()) };
    return split_lines(*text);
}

std::vector<text_line> statements(const std::vector<std::string>& lines) {
    std::vector<text_line> out;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto w = words(lines[i]);
        if (!w.empty() && !w[0].starts_with('#')) out.push_back({ i, joined(w, w.size()) });
    }
    return out;
}

void put_lines(const fs::path& file, const std::vector<std::string>& lines) {
    std::string text;
    for (const auto& l : lines) text += l + '\n';
    if (!write_contents(file, text)) throw cannot{ std::format("{} cannot be written", file.string()) };
}

// --- the names -------------------------------------------------------------------

struct entry {
    std::string name, group, first, successor, withdrawn;
    std::size_t line = 0;
    bool current() const { return successor.empty(); }
    std::string node() const { return version_of(first)->node(); }
    std::string text() const {
        return current() ? std::format("{} {} {}", name, group, first)
                         : std::format("{} {} {} {} {}", name, group, first, successor, withdrawn);
    }
};

struct names {
    fs::path file;
    std::vector<std::string> lines;   // as the file holds them
    std::vector<entry> entries;
    std::vector<std::string> wrong;   // lines that are no line of a ledger
};

names read_names(const fs::path& file) {
    names out{ file, lines_of(file), {}, {} };
    for (const auto& s : statements(out.lines)) {
        const auto w = words(s.text);
        const bool whole = (w.size() == 3 || w.size() == 5) && version_of(w[2]) && (w.size() == 3 || version_of(w[4]));
        if (!whole) {
            out.wrong.push_back(std::format("{}:{}: not a line of a ledger (<name> <group> <first> [<successor> <withdrawn>]): {}",
                                            file.string(), s.at + 1, s.text));
            continue;
        }
        entry e{ w[0], w[1], w[2], w.size() == 5 ? w[3] : "", w.size() == 5 ? w[4] : "", s.at };
        out.entries.push_back(std::move(e));
    }
    return out;
}

// A ledger: a file of names, or a directory that holds `names.txt' and the lists
// of facts, each of which may be of one architecture (`<list>-<arch>.txt').
struct ledger {
    fs::path where;
    bool directory = false;
    std::string arch;
    bool per_arch = false;

    fs::path file_of(std::string_view list) const {
        if (!directory) return list == "names" ? where : fs::path{};
        if (!arch.empty()) {
            auto own = where / std::format("{}-{}.txt", list, arch);
            if (per_arch || fs::exists(own)) return own;
        }
        return where / std::format("{}.txt", list);
    }
};

// Opens a ledger. One that is to be written need not be there: a name that ends
// in `.txt' is then a file of names, and any other a directory.
ledger ledger_at(const fs::path& where, std::string arch, bool per_arch, bool writing) {
    ledger out{ where, false, std::move(arch), per_arch };
    std::error_code ec;
    if (fs::is_directory(where, ec)) out.directory = true;
    else if (!fs::is_regular_file(where, ec)) {
        if (!writing) throw cannot{ std::format("{} is neither a ledger's file nor its directory", where.string()) };
        out.directory = where.extension() != ".txt";
    }
    return out;
}

names names_of(const ledger& l, bool writing) {
    const auto file = l.file_of("names");
    if (writing && !fs::exists(file)) return { file, {}, {}, {} };
    return read_names(file);
}

// What the file of names states against itself: rule 1's shape.
std::vector<std::string> names_alone(const names& n) {
    std::vector<std::string> out = n.wrong;
    std::set<std::string> current, stated, under;
    std::set<std::string> all;
    for (const auto& e : n.entries) all.insert(e.name);
    for (const auto& e : n.entries) {
        if (!stated.insert(e.text()).second) { out.push_back(std::format("{}: the line `{}' is stated twice", e.name, e.text())); continue; }
        if (e.current() && !current.insert(e.name).second) out.push_back(std::format("{}: stated twice as offered", e.name));
        if (!under.insert(e.name + " " + e.node()).second)
            out.push_back(std::format("{}: two definitions under the node of {}", e.name, e.node()));
        if (e.current()) continue;
        if (e.successor != "-" && !all.contains(e.successor))
            out.push_back(std::format("{}: its successor {} is not a name of the ledger", e.name, e.successor));
        if (*version_of(e.withdrawn) < *version_of(e.first))
            out.push_back(std::format("{}: withdrawn in {}, before it was first offered in {}", e.name, e.withdrawn, e.first));
    }
    return out;
}

// --- what an image states --------------------------------------------------------

struct offered {
    std::string name, node;   // `node' empty: under none
    bool kept = false;        // name@NODE: a new link does not find it
};

struct image_facts {
    std::string arch;
    std::vector<offered> names;
    std::set<std::string> required;   // imported other than weakly
};

image_facts image_at(const std::string& path) {
    const auto bytes = bytes_of(path);
    if (!bytes) throw cannot{ std::format("{} cannot be read", path) };
    okld_info info{};
    okld_why why{};
    if (okld_read(bytes->data(), bytes->size(), &info, &why) != 0) throw cannot{ std::format("{}: {}", path, why.text) };
    image_facts out;
    out.arch = info.machine == 62 ? "x86_64" : info.machine == 183 ? "aarch64" : "i686";
    const int read = okld_dynamic_symbols(
        bytes->data(), bytes->size(),
        [](const okld_symbol_entry* s, void* c) {
            auto& f = *static_cast<image_facts*>(c);
            if (!*s->name) return;
            if (!s->defined) { if (!s->weak) f.required.insert(s->name); return; }
            const std::string node = s->version ? s->version : "";
            if (node == s->name) return;   // the name a linker gives a node itself
            f.names.push_back({ s->name, node, s->hidden != 0 });
        },
        &out, &why);
    if (read != 0) throw cannot{ std::format("{}: {}", path, why.text) };
    std::ranges::sort(out.names, {}, [](const offered& o) { return std::tie(o.name, o.kept, o.node); });
    return out;
}

// The names an image offers, by name: what a new link finds, and what is kept.
struct by_name {
    std::map<std::string, std::string> found;                     // name -> node
    std::map<std::string, std::set<std::string>> kept;            // name -> nodes, as versions
};

by_name sorted_of(const image_facts& image) {
    by_name out;
    for (const auto& o : image.names)
        if (o.kept) out.kept[o.name].insert(node_of(o.node));
        else out.found.emplace(o.name, o.node);
    return out;
}

bool keeps(const by_name& image, const std::string& name, const std::string& node) {
    const auto it = image.kept.find(name);
    return it != image.kept.end() && it->second.contains(node);
}

std::vector<std::string> names_against(const names& n, const image_facts& image) {
    std::vector<std::string> out;
    const auto have = sorted_of(image);
    std::set<std::string> current;
    std::set<std::pair<std::string, std::string>> withdrawn;
    for (const auto& e : n.entries)
        if (e.current()) current.insert(e.name);
        else withdrawn.emplace(e.name, e.node());
    for (const auto& e : n.entries) {
        const auto found = have.found.find(e.name);
        if (e.current()) {
            if (found == have.found.end())
                out.push_back(std::format("{}: offered since {}, and the image does not have it", e.name, e.first));
            else if (found->second.empty())
                out.push_back(std::format("{}: offered since {}, and the image has it under no node", e.name, e.first));
            else if (node_of(found->second) != e.node())
                out.push_back(std::format("{}: offered since {}, and the image has it under {}", e.name, e.first, found->second));
            continue;
        }
        if (!keeps(have, e.name, e.node()))
            out.push_back(std::format("{}: withdrawn in {}, and the image does not answer what was built before: it keeps no {}@<LIB>_{}",
                                      e.name, e.withdrawn, e.name, e.node()));
        if (!current.contains(e.name) && found != have.found.end())
            out.push_back(std::format("{}: withdrawn in {}, and a new link still finds it", e.name, e.withdrawn));
    }
    std::set<std::string> any;
    for (const auto& e : n.entries) any.insert(e.name);
    for (const auto& o : image.names) {
        if (!o.kept && !any.contains(o.name))
            out.push_back(std::format("{}: the image offers it, and the ledger does not state it", o.name));
        if (o.kept && !withdrawn.contains({ o.name, node_of(o.node) }))
            out.push_back(std::format("{}@{}: the image keeps it, and the ledger states no withdrawal of it", o.name, o.node));
    }
    return out;
}

// What the library's image imports, within what the ledger allows it.
std::vector<std::string> requires_against(const ledger& l, const image_facts& image) {
    const auto file = l.file_of("requires");
    std::vector<std::string> out;
    if (file.empty() || !fs::exists(file)) return out;
    std::set<std::string> stated;
    for (const auto& s : statements(lines_of(file))) stated.insert(s.text);
    for (const auto& name : image.required)
        if (!stated.contains(name))
            out.push_back(std::format("{}: the image requires it, and {} does not state it", name, file.filename().string()));
    return out;
}

// --- the compiler ----------------------------------------------------------------

struct compiler {
    std::vector<std::string> command;   // the program and its flags, as after `--'
    std::string language;               // "c" or "c++"

    captured run(const std::vector<std::string>& more, std::string_view input) const {
        auto whole = command;
        std::ranges::copy(more, std::back_inserter(whole));
        for (const char* a : { "-w", "-ferror-limit=0", "-x" }) whole.emplace_back(a);
        whole.push_back(language);
        whole.emplace_back("-");
        auto done = run_captured(whole, input);
        if (!done.ran) throw cannot{ std::format("{} cannot be run: {}", command.front(), done.why) };
        return done;
    }

    // Where the compiler fails its own words are passed on.
    cannot refusal(const captured& done) const {
        return { std::format("{} refuses what was to be measured:\n{}", command.front(), done.err) };
    }

    std::string output(const std::vector<std::string>& more, std::string_view input) const {
        auto done = run(more, input);
        if (!done.ok) throw refusal(done);
        return std::move(done.out);
    }

    // Which of `statements', each one line after `prelude', the compiler takes:
    // those it names in an error are left out, until what is left compiles.
    std::vector<bool> taken(const std::string& prelude, const std::vector<std::string>& statements,
                            const std::vector<std::string>& more, std::string* out = nullptr) const {
        std::vector<bool> keep(statements.size(), true);
        const auto before = static_cast<std::size_t>(std::ranges::count(prelude, '\n'));
        for (;;) {
            std::string source = prelude;
            for (std::size_t i = 0; i < statements.size(); ++i) source += (keep[i] ? statements[i] : "") + "\n";
            auto done = run(more, source);
            if (done.ok) { if (out) *out = std::move(done.out); return keep; }
            bool left = false;
            for (const auto& line : split_lines(done.err)) {
                if (!line.starts_with("<stdin>:") || line.find("error:") == std::string::npos) continue;
                const auto at = std::strtoull(line.c_str() + 8, nullptr, 10);
                if (at > before && at - before <= keep.size() && keep[at - before - 1]) { keep[at - before - 1] = false; left = true; }
            }
            if (!left) throw refusal(done);
        }
    }
};

compiler compiler_of(const std::vector<std::string>& command) {
    compiler out{ command, "" };
    for (std::size_t i = 1; i < command.size(); ++i)
        if (command[i] == "-x" && i + 1 < command.size()) out.language = command[i + 1];
        else if (command[i].starts_with("-x") && command[i].size() > 2) out.language = command[i].substr(2);
    if (out.language.empty()) out.language = fs::path(command.front()).stem().string().ends_with("++") ? "c++" : "c";
    return out;
}

// --- the headers -----------------------------------------------------------------

struct headers {
    std::vector<fs::path> roots;    // as given, made whole
    std::vector<fs::path> files;    // each header under them
    std::string prelude;            // the lines that include those that compile

    bool holds(const std::string& file) const {
        std::error_code ec;
        const auto whole = fs::weakly_canonical(file, ec);
        return std::ranges::any_of(roots, [&](const fs::path& root) {
            return std::ranges::mismatch(root, whole).in1 == root.end();
        });
    }
};

// Each header under the directories, or a header named itself. A directory
// `bits' holds what the headers beside it include and no program includes.
void gather(const fs::path& at, std::vector<fs::path>& files) {
    static const std::set<std::string> kinds = { ".h", ".hh", ".hpp", ".hxx" };
    if (!fs::is_directory(at)) { files.push_back(at); return; }
    for (auto it = fs::recursive_directory_iterator(at); it != fs::recursive_directory_iterator(); ++it) {
        if (it->is_directory() && it->path().filename() == "bits") it.disable_recursion_pending();
        else if (it->is_regular_file() && kinds.contains(it->path().extension().string())) files.push_back(it->path());
    }
}

std::string including(const fs::path& file) { return std::format("#include \"{}\"\n", file.generic_string()); }

// The lines, counted from one, of a source of `#include' lines whose header an
// error of `diagnostics' is in: clang names the line by which a file is reached
// before the errors in it.
std::set<std::size_t> failing_includes(const std::string& diagnostics) {
    std::set<std::size_t> out;
    std::size_t from = 0;
    const auto line_after = [](const std::string& text, std::string_view key) {
        return text.starts_with(key) ? std::strtoull(text.c_str() + key.size(), nullptr, 10) : 0ull;
    };
    for (const auto& line : split_lines(diagnostics)) {
        if (const auto at = line_after(line, "In file included from <stdin>:")) from = at;
        else if (line.find(": note:") != std::string::npos) from = 0;
        else if (line.find("error:") != std::string::npos) {
            const auto at = line_after(line, "<stdin>:");
            if (at || from) out.insert(at ? at : from);
        }
    }
    return out;
}

headers headers_of(const std::vector<std::string>& named, const compiler& cc) {
    headers out;
    for (const auto& name : named) {
        std::error_code ec;
        const auto root = fs::canonical(name, ec);
        if (ec) throw cannot{ std::format("{} cannot be read", name) };
        out.roots.push_back(root);
        gather(root, out.files);
    }
    std::ranges::sort(out.files);
    out.files.erase(std::ranges::unique(out.files).begin(), out.files.end());
    const auto left_out = [](const fs::path& f) {
        std::println(stderr, "okld: {} does not compile after the headers before it: it is measured as far as they include it",
                     f.string());
    };
    const auto compiles = [&](const std::string& source) { return cc.run({ "-fsyntax-only" }, source); };
    // All at once, without those an error is in, until what is left compiles.
    for (auto kept = out.files;;) {
        std::string prelude;
        for (const auto& f : kept) prelude += including(f);
        const auto done = kept.empty() ? captured{ true, true, {}, {}, {} } : compiles(prelude);
        if (done.ok) { out.prelude = std::move(prelude); return out; }
        const auto failing = failing_includes(done.err);
        if (failing.empty() || *failing.rbegin() > kept.size()) break;
        for (auto it = failing.rbegin(); it != failing.rend(); ++it) {
            left_out(kept[*it - 1]);
            kept.erase(kept.begin() + static_cast<std::ptrdiff_t>(*it - 1));
        }
    }
    // Where an error names no line that includes: one header at a time.
    for (const auto& f : out.files)
        if (compiles(out.prelude + including(f)).ok) out.prelude += including(f);
        else left_out(f);
    return out;
}

// --- the types a header declares ---------------------------------------------------

// A type as the ledger writes it, and whether it is a record the compiler lays
// out under that very name.
struct declared { std::string type; bool record = false; };

bool reserved(std::string_view name) {
    return name.size() > 1 && name[0] == '_' && (name[1] == '_' || std::isupper(static_cast<unsigned char>(name[1])));
}

// The declarations of types in the compiler's `-ast-dump=json', read as it
// comes: a node's kind and name, what it lies in, and the file it is written
// in, which the dump states only where it changes, in the order of its keys.
struct ast_reader {
    std::string_view text;
    const headers& heads;
    bool cxx;
    std::vector<declared> found;
    std::string file;
    std::map<std::string, bool> within;   // file -> under a root
    std::size_t at = 0;

    [[noreturn]] void broken() const { throw cannot{ "the compiler's dump of its declarations is not JSON" }; }
    char next() {
        while (at < text.size() && std::isspace(static_cast<unsigned char>(text[at]))) ++at;
        if (at >= text.size()) broken();
        return text[at];
    }
    std::string string() {
        if (next() != '"') broken();
        std::string out;
        for (++at; at < text.size() && text[at] != '"'; ++at) {
            if (text[at] == '\\' && at + 1 < text.size()) ++at;
            out += text[at];
        }
        ++at;
        return out;
    }
    // Any value; its objects state locations, which move `file'.
    void value() {
        const char c = next();
        if (c == '"') { string(); return; }
        if (c == '{') { each_key([&](const std::string& key) { plain(key); }); return; }
        if (c == '[') { each_item([&] { value(); }); return; }
        const auto from = at;
        while (at < text.size() && text[at] != ',' && text[at] != '}' && text[at] != ']') ++at;
        if (at == from) broken();
    }
    void plain(const std::string& key) {
        if (key == "includedFrom") { const auto was = file; value(); file = was; }
        else if (key == "file") file = string();
        else value();
    }
    template <class F> void each_key(F&& each) {
        next();
        ++at;
        while (next() != '}') {
            const auto key = string();
            if (next() != ':') broken();
            ++at;
            each(key);
            if (next() == ',') ++at;
        }
        ++at;
    }
    template <class F> void each_item(F&& each) {
        next();
        ++at;
        while (next() != ']') {
            each();
            if (next() == ',') ++at;
        }
        ++at;
    }
    bool in_headers() {
        auto [it, anew] = within.try_emplace(file, false);
        if (anew) it->second = !file.empty() && heads.holds(file);
        return it->second;
    }

    // A declaration and those inside it; `scope' is what names it in C++, and
    // `open' false inside what no program names by a plain name.
    void declaration(const std::string& scope, bool open) {
        std::string kind, name, tag;
        bool complete = false, implicit = false, here = false, recorded = false;
        const auto record = [&] {
            if (recorded) return;
            recorded = true;
            if (!open || !here || implicit || name.empty() || reserved(name)) return;
            const bool is_record = kind == "RecordDecl" || kind == "CXXRecordDecl";
            const bool is_enum = kind == "EnumDecl";
            if (!(is_record && complete) && !is_enum && kind != "TypedefDecl" && kind != "TypeAliasDecl") return;
            const std::string keyword = cxx ? "" : is_record ? tag + " " : is_enum ? "enum " : "";
            found.push_back({ keyword + scope + name, is_record });
        };
        if (next() != '{') { value(); return; }
        each_key([&](const std::string& key) {
            if (key == "kind") kind = string();
            else if (key == "name") name = string();
            else if (key == "tagUsed") tag = string();
            else if (key == "completeDefinition") { complete = next() == 't'; value(); }
            else if (key == "isImplicit") { implicit = next() == 't'; value(); }
            else if (key == "loc") { value(); here = in_headers(); }
            else if (key == "inner") {
                record();
                const bool named = kind == "NamespaceDecl" || kind == "CXXRecordDecl";
                const bool plain_scope = kind == "TranslationUnitDecl" || kind == "LinkageSpecDecl" || kind == "RecordDecl"
                                         || (named && !name.empty());
                const auto inside = cxx && named && !name.empty() ? scope + name + "::" : scope;
                each_item([&] { declaration(inside, open && plain_scope && !implicit); });
            } else plain(key);
        });
        record();
    }
};

std::vector<declared> types_of(const headers& heads, const compiler& cc) {
    if (heads.files.empty()) return {};
    const auto dump = cc.output({ "-fsyntax-only", "-Xclang", "-ast-dump=json" }, heads.prelude);
    ast_reader reader{ dump, heads, cc.language == "c++" };
    reader.declaration("", true);
    std::vector<declared> out;
    std::set<std::string> seen;
    for (auto& d : reader.found)
        if (seen.insert(d.type).second) out.push_back(std::move(d));
    return out;
}

// --- the layouts -----------------------------------------------------------------

// One record of the compiler's `-fdump-record-layouts': its lines, each with the
// depth it is nested at, and the size and alignment that close it.
struct laid {
    struct line { std::string offset, text; std::size_t depth; };
    std::vector<line> lines;
    std::uint64_t size = 0, align = 0;
};

std::uint64_t stated_after(const std::string& line, std::string_view key) {
    const auto at = line.find(key);
    return at == std::string::npos ? 0 : std::strtoull(line.c_str() + at + key.size(), nullptr, 10);
}

std::map<std::string, laid> records_of(const std::string& dump) {
    std::map<std::string, laid> out;
    laid one;
    const auto close = [&] {
        if (!one.lines.empty()) {
            auto name = one.lines.front().text;
            if (name.ends_with(" (empty)")) name.resize(name.size() - 8);
            out.emplace(std::move(name), std::move(one));
        }
        one = {};
    };
    for (const auto& line : split_lines(dump)) {
        if (line.starts_with("*** Dumping")) { close(); continue; }
        const auto bar = line.find('|');
        if (bar == std::string::npos) continue;
        const auto text = line.substr(std::min(bar + 2, line.size()));
        if (const auto s = stated_after(text, "[sizeof="); s || text.find("[sizeof=") != std::string::npos) one.size = s;
        if (const auto a = stated_after(text, " align="); a) one.align = a;
        const auto first = line.find_first_not_of(' ');
        if (first >= bar) continue;                       // the closing lines state no member
        const auto indent = text.find_first_not_of(' ');
        if (indent == std::string::npos) continue;
        one.lines.push_back({ line.substr(first, line.find_last_not_of(' ', bar - 1) - first + 1), text.substr(indent), indent / 2 });
    }
    close();
    return out;
}

// The fields of the member or record at `from': its own, those of its bases and
// those of a member without a name, each at its offset. A bit-field has none,
// and one with a name reserved to the implementation is no public field: what a
// standard library calls its own changes between its releases, and its size and
// alignment are what a program built.
std::string fields_of(const laid& r, std::size_t from, std::uint64_t base) {
    std::string out;
    const auto depth = r.lines[from].depth;
    for (std::size_t i = from + 1; i < r.lines.size() && r.lines[i].depth > depth; ++i) {
        if (r.lines[i].depth != depth + 1) continue;
        auto text = r.lines[i].text;
        if (text.ends_with(" (empty)")) text.resize(text.size() - 8);
        if (text.ends_with(')')) {
            const bool inside = text.ends_with("base)") || text.find("(anonymous at ") != std::string::npos
                                || text.find("(unnamed at ") != std::string::npos;
            if (inside) out += fields_of(r, i, base);
            continue;                                     // a pointer to a table is no field
        }
        if (r.lines[i].offset.find(':') != std::string::npos) continue;
        const auto name = text.substr(text.rfind(' ') + 1);
        if (reserved(name)) continue;
        out += std::format(" {}@{}", name, std::strtoull(r.lines[i].offset.c_str(), nullptr, 10) - base);
    }
    return out;
}

// What the compiler says of each type: `<type> <size> <align> [<field>@<offset>]...'.
// A record it lays out under its own name is asked for as it is; any other type
// as the one member of a record, which has its size and alignment.
std::map<std::string, std::string> layouts_of(const headers& heads, const compiler& cc, const std::vector<declared>& types) {
    std::vector<std::string> statements;
    for (std::size_t i = 0; i < types.size(); ++i) {
        const auto& t = types[i];
        const std::string_view assert_ = cc.language == "c++" ? "static_assert" : "_Static_assert";
        statements.push_back(t.record
            ? std::format("{}(sizeof({}), \"\");", assert_, t.type)
            : std::format("struct __okld_probe_{0} {{ {1} m; }}; extern {1} __okld_array_{0}[1]; "
                          "{2}(sizeof(struct __okld_probe_{0}), \"\");", i, t.type, assert_));
    }
    std::string dump;
    const auto taken = cc.taken(heads.prelude, statements, { "-fsyntax-only", "-Xclang", "-fdump-record-layouts" }, &dump);
    const auto records = records_of(dump);
    std::map<std::string, std::string> out;
    for (std::size_t i = 0; i < types.size(); ++i) {
        if (!taken[i]) continue;
        const auto& t = types[i];
        std::vector<std::string> names;
        if (!t.record) names = { std::format("struct __okld_probe_{}", i) };
        else if (cc.language == "c++") names = { "struct " + t.type, "class " + t.type, "union " + t.type };
        else names = { t.type };
        for (const auto& name : names) {
            const auto it = records.find(name);
            if (it == records.end()) continue;
            const auto& r = it->second;
            std::string fields;
            if (t.record) fields = fields_of(r, 0, 0);
            else if (r.lines.size() > 1) fields = fields_of(r, 1, 0);
            out.emplace(t.type, std::format("{} {} {}{}", t.type, r.size, r.align, fields));
            break;
        }
    }
    return out;
}

// --- the constants ---------------------------------------------------------------

// The object-like macros the headers define and leave defined, but for names
// reserved to the implementation.
std::set<std::string> macros_of(const headers& heads, const compiler& cc) {
    std::set<std::string> out;
    std::map<std::string, bool> within;
    bool here = false;
    for (const auto& line : split_lines(cc.output({ "-E", "-dD" }, heads.prelude))) {
        if (line.starts_with("# ") && line.size() > 2 && std::isdigit(static_cast<unsigned char>(line[2]))) {
            const auto open = line.find('"'), end = line.rfind('"');
            if (open == std::string::npos || end == open) continue;
            const auto file = line.substr(open + 1, end - open - 1);
            auto [it, anew] = within.try_emplace(file, false);
            if (anew) it->second = !file.starts_with('<') && heads.holds(file);
            here = it->second;
        } else if (line.starts_with("#undef ")) {
            out.erase(words(line).back());
        } else if (here && line.starts_with("#define ")) {
            const auto end = line.find_first_of(" (", 8);
            if (end == std::string::npos || line[end] == '(' || line.find_first_not_of(' ', end) == std::string::npos) continue;
            const auto name = line.substr(8, end - 8);
            if (!reserved(name)) out.insert(name);
        }
    }
    return out;
}

// Whether what a macro expands to can be a constant expression at all: what
// holds a brace, a semicolon or a parenthesis without its pair is kept from the
// compiler, whose errors would otherwise reach the lines after it.
bool expression(std::string_view text) {
    int depth = 0;
    for (const char c : text) {
        if (c == '{' || c == '}' || c == ';' || c == '"') return false;
        depth += c == '(' ? 1 : c == ')' ? -1 : 0;
        if (depth < 0) return false;
    }
    return depth == 0 && text.find_first_not_of(' ') != std::string_view::npos;
}

// The value of each name that is an integer constant: `<macro> <value>'.
std::map<std::string, std::string> constants_of(const headers& heads, const compiler& cc, const std::set<std::string>& asked) {
    std::map<std::string, std::string> out;
    if (asked.empty()) return out;
    std::string source = heads.prelude;
    std::size_t i = 0;
    for (const auto& name : asked) source += std::format("__okld_b{0} {1} __okld_e{0}\n", i++, name);
    const auto expanded = cc.output({ "-E", "-P" }, source);
    std::vector<std::string> names, tests;
    i = 0;
    for (const auto& name : asked) {
        const auto open = std::format("__okld_b{} ", i), shut = std::format("__okld_e{}", i);
        ++i;
        const auto from = expanded.find(open);
        const auto to = from == std::string::npos ? from : expanded.find(shut, from);
        if (to == std::string::npos) continue;
        const auto body = std::string_view(expanded).substr(from + open.size(), to - from - open.size());
        if (!expression(body) || body == name + " ") continue;
        tests.push_back(std::format("enum {{ __okld_c_{} = ({}) }};", names.size(), name));
        names.push_back(name);
    }
    const auto constant = cc.taken(heads.prelude, tests, { "-fsyntax-only" });
    std::string values = heads.prelude;
    const std::string_view linkage = cc.language == "c++" ? "extern \"C\" " : "";
    for (std::size_t k = 0; k < names.size(); ++k)
        if (constant[k])
            values += std::format("{0}__attribute__((used)) const unsigned long long __okld_v_{1} = (unsigned long long)({2});\n"
                                  "{0}__attribute__((used)) const int __okld_s_{1} = ((({2}) * 0 - 1) < 0);\n", linkage, k, names[k]);
    std::map<std::size_t, std::uint64_t> value;
    std::set<std::size_t> with_sign;
    for (const auto& line : split_lines(cc.output({ "-S", "-emit-llvm", "-o", "-" }, values))) {
        if (!line.starts_with("@__okld_")) continue;
        const bool sign = line[8] == 's';
        const auto k = std::strtoull(line.c_str() + 10, nullptr, 10);
        const auto at = line.find(sign ? " i32 " : " i64 ");
        if (at == std::string::npos) continue;
        const auto number = std::strtoll(line.c_str() + at + 5, nullptr, 10);
        if (!sign) value[k] = static_cast<std::uint64_t>(number);
        else if (number) with_sign.insert(k);
    }
    for (std::size_t k = 0; k < names.size(); ++k)
        if (const auto it = value.find(k); it != value.end())
            out.emplace(names[k], with_sign.contains(k) ? std::format("{} {}", names[k], static_cast<std::int64_t>(it->second))
                                                        : std::format("{} {}", names[k], it->second));
    return out;
}

// --- the virtual tables ------------------------------------------------------------

// What a slot of a table says of the function that fills it, without the class:
// the class's own definition in the place of its base's is the same entry.
std::string entry_of(const std::string& name) {
    if (name == "__cxa_pure_virtual") return "pure";
    if (name == "__cxa_deleted_virtual") return "deleted";
    if (!name.starts_with("_Z")) return name;
#if __has_include(<cxxabi.h>)
    int status = 0;
    char* raw = ::abi::__cxa_demangle(name.c_str(), nullptr, nullptr, &status);
    std::string s = status == 0 && raw ? raw : name;
    std::free(raw);
#else
    std::string s;
    throw cannot{ "this okld was built without a demangler, and reads no virtual table" };
#endif
    if (s.starts_with("typeinfo for ")) return "typeinfo";
    std::string prefix;
    for (const std::string_view thunk : { "non-virtual thunk to ", "virtual thunk to ", "covariant return thunk to " })
        if (s.starts_with(thunk)) { prefix = "thunk:"; s.erase(0, thunk.size()); break; }
    for (std::size_t at; (at = s.find("(anonymous namespace)")) != std::string::npos;) s.replace(at, 21, "{anonymous}");
    // The function's own name begins after the last `::' outside every `<' that
    // comes before its parameters.
    std::size_t begin = 0;
    if (const auto op = s.find("::operator"); op != std::string::npos) {
        begin = op + 2;
    } else {
        int depth = 0;
        for (std::size_t i = 0; i < s.size() && !(s[i] == '(' && depth == 0); ++i) {
            depth += s[i] == '<' ? 1 : s[i] == '>' ? -1 : 0;
            if (depth == 0 && s.compare(i, 2, "::") == 0) begin = i + 2;
        }
    }
    s.erase(0, begin);
    if (s.starts_with("~")) return prefix + (name.find("D0Ev") != std::string::npos ? "~deleting" : "~");
    std::string out = prefix;
    for (std::size_t i = 0; i < s.size(); ++i)
        if (s[i] != ' ') out += s[i];
        else if (i && s[i - 1] != ',' && s[i - 1] != ')') out += '_';
    return out;
}

// Whether the function `name' is a member of the class whose encoding is `of': `_ZNK6shapes5shape4areaEv' and
// a thunk to it are, of `N6shapes5shapeE'.
bool member(std::string_view name, std::string_view of) {
    if (of.starts_with('N') && of.ends_with('E')) of = of.substr(1, of.size() - 2);
    auto before = name.substr(0, name.find(of));
    if (before.size() == name.size()) return false;
    while (!before.empty() && std::string_view("rVK").contains(before.back())) before.remove_suffix(1);
    return before == "_ZN" || (before.starts_with("_ZT") && before.ends_with('N'));
}

// Each virtual table the image offers: `<table> <entry>...'. An entry whose
// function has no name in the image is `?', which holds nothing.
// The names are those of the file's symbol table, where it has one, those it
// offers, and, for an image `okld debug-split' wrote, those of its debug file
// below `debug'.
//
// A FUNCTION OF SEVERAL NAMES is what the linker leaves of functions whose bodies are the same (`--icf'), so
// the names say nothing of each other. The entry is the one the ledger states (`stated'), where the function has
// that name; else that of a member of the table's class, or of the nearest class it derives from.
std::map<std::string, std::string> tables_of(const std::string& path, const std::string& debug,
                                             const std::map<std::string, std::string>& stated = {}) {
    const auto bytes = bytes_of(path);
    if (!bytes) throw cannot{ std::format("{} cannot be read", path) };
    struct table { std::string name; std::uint64_t value, size; const unsigned char* data; };
    struct moved { std::optional<std::string> name; std::uint64_t addend; };   // no name: an address in the image
    struct extent { std::uint64_t begin, size; };
    struct read {
        std::vector<table> tables;
        std::map<std::uint64_t, std::set<std::string>> at;      // the names of each address
        std::map<std::uint64_t, moved> words;                   // the words a relocation fills
        std::map<std::string, extent> types;                    // a class -> its run-time type information
        void called(std::uint64_t value, std::uint64_t size, const std::string& name) {
            at[value].insert(name);
            if (name.starts_with("_ZTI")) types.try_emplace(name.substr(4), extent{ value, size });
        }
        std::set<std::string> names_at(const moved& m) const {
            if (m.name) return { *m.name };
            const auto it = at.find(m.addend);
            return it == at.end() ? std::set<std::string>{} : it->second;
        }
        // A class and those it derives from, the nearer first: the type information of a class names that of
        // each of its bases after its own kind and its name, two words.
        std::vector<std::string> line_of(const std::string& of, std::uint64_t word) const {
            std::vector<std::string> out{ of };
            for (std::size_t i = 0; i < out.size(); ++i) {
                const auto type = types.find(out[i]);
                if (type == types.end()) continue;
                const auto [begin, size] = type->second;
                for (auto w = words.lower_bound(begin + 2 * word); w != words.end() && w->first < begin + size; ++w)
                    for (const auto& name : names_at(w->second))
                        if (name.starts_with("_ZTI") && std::ranges::find(out, name.substr(4)) == out.end()) out.push_back(name.substr(4));
            }
            return out;
        }
    } r;
    okld_why why{};
    const auto names = [&r](const auto& of) {
        okld_symbols(of.data(), of.size(), [](okld_u64 value, okld_u64 size, const char* name, void* c) {
            static_cast<read*>(c)->called(value, size, name);
        }, &r);
    };
    names(*bytes);
    if (!debug.empty()) {
        const unsigned char* id = nullptr;
        okld_u32 length = 0;
        if (okld_build_id(bytes->data(), bytes->size(), &id, &length, &why) != 0 || length < 2)
            throw cannot{ std::format("{}: no build-id names its debug file", path) };
        std::string digits;
        for (okld_u32 i = 0; i < length; ++i) digits += std::format("{:02x}", id[i]);
        const auto file = fs::path(debug) / ".build-id" / digits.substr(0, 2) / (digits.substr(2) + ".debug");
        const auto whole = bytes_of(file.string());
        if (!whole) throw cannot{ std::format("{} cannot be read: it is where `okld debug-split' writes the debug file of {}",
                                              file.string(), path) };
        names(*whole);
    }
    int status = okld_dynamic_symbols(bytes->data(), bytes->size(), [](const okld_symbol_entry* s, void* c) {
        auto& into = *static_cast<read*>(c);
        if (!s->defined) return;
        into.called(s->value, s->size, s->name);
        if (!s->hidden && s->kind == okld::symbol_object && std::string_view(s->name).starts_with("_ZTV"))
            into.tables.push_back({ s->name, s->value, s->size, s->data });
    }, &r, &why);
    if (status == 0)
        status = okld_relocations(bytes->data(), bytes->size(), [](const okld_relocation_entry* e, void* c) {
            static_cast<read*>(c)->words[e->address] = { e->symbol ? std::optional<std::string>(e->symbol) : std::nullopt, e->addend };
        }, &r, &why);
    if (status != 0) throw cannot{ std::format("{}: {}", path, why.text) };
    okld_info info{};
    okld_read(bytes->data(), bytes->size(), &info, &why);
    const std::uint64_t word = info.machine == 3 ? 4 : 8;
    const auto entry_at = [&](std::uint64_t address, const std::vector<std::string>& classes, const std::string& said) -> std::string {
        const auto named = r.at.find(address);
        if (named == r.at.end()) return "?";
        if (std::ranges::any_of(named->second, [&](const auto& name) { return entry_of(name) == said; })) return said;
        const auto distance = [&](const std::string& name) {
            return std::ranges::find_if(classes, [&](const auto& of) { return member(name, of); }) - classes.begin();
        };
        return entry_of(*std::ranges::min_element(named->second, {}, distance));
    };
    std::map<std::string, std::string> out;
    for (const auto& t : r.tables) {
        std::string line = t.name;
        const auto classes = r.line_of(t.name.substr(4), word);
        const auto known = stated.find(t.name);
        const auto said = known == stated.end() ? std::vector<std::string>{} : words(known->second);
        for (std::uint64_t k = 0; k < t.size / word; ++k) {
            line += ' ';
            const auto it = r.words.find(t.value + k * word);
            if (it == r.words.end()) {                                  // a number
                if (!t.data) throw cannot{ std::format("{}: the file does not hold the table {}", path, t.name) };
                std::uint64_t number = 0;
                for (std::uint64_t i = word; i-- > 0;) number = number << 8 | t.data[k * word + i];
                line += std::format("{}", word == 4 ? static_cast<std::int64_t>(static_cast<std::int32_t>(number))
                                                    : static_cast<std::int64_t>(number));
            } else if (const auto& m = it->second; !m.name) {           // an address in the image
                line += entry_at(m.addend, classes, k + 1 < said.size() ? said[k + 1] : "");
            } else if (!m.name->empty()) {                              // a name's address
                line += entry_of(*m.name);
                if (m.addend) line += std::format("+{}", m.addend);
            } else {
                line += std::format("{}", m.addend);
            }
        }
        out.emplace(t.name, std::move(line));
    }
    return out;
}

// --- against an earlier ledger ---------------------------------------------------

void names_since(const names& earlier, const names& now, std::vector<std::string>& out) {
    for (const auto& e : earlier.entries) {
        const entry* same = nullptr;
        const entry* named = nullptr;
        for (const auto& n : now.entries) {
            if (n.name != e.name) continue;
            named = &n;
            if (n.group == e.group && n.first == e.first) same = &n;
        }
        if (!named) out.push_back(std::format("{}: `{}' was removed", e.name, e.text()));
        else if (!same) out.push_back(std::format("{}: was `{}', and is `{}'", e.name, e.text(), named->text()));
        else if (!e.current() && (same->successor != e.successor || same->withdrawn != e.withdrawn))
            out.push_back(std::format("{}: was `{}', and is `{}'", e.name, e.text(), same->text()));
    }
}

// The first word that a list's line is known by: the type, the table, the macro.
// A type may be several words, followed by its size, its alignment and its
// fields, each `<field>@<offset>'.
std::string key_of(const std::string& list, const std::string& line) {
    auto w = words(line);
    if (!list.starts_with("layouts")) return w.front();
    while (!w.empty() && w.back().contains('@')) w.pop_back();
    return w.size() > 2 ? joined(w, w.size() - 2) : line;
}

// One list against the same file of an earlier ledger. `requires' only
// shrinks; of every other list a line stays as it was.
void list_since(const fs::path& earlier, const fs::path& now, std::vector<std::string>& out) {
    const auto list = earlier.filename().string();
    std::map<std::string, std::string> before, after;
    for (const auto& s : statements(lines_of(earlier))) before.emplace(key_of(list, s.text), s.text);
    if (fs::exists(now))
        for (const auto& s : statements(lines_of(now))) after.emplace(key_of(list, s.text), s.text);
    if (list.starts_with("requires")) {
        for (const auto& [key, line] : after)
            if (!before.contains(key)) out.push_back(std::format("{}: added to {}, to which nothing is added", key, list));
        return;
    }
    for (const auto& [key, line] : before) {
        const auto it = after.find(key);
        if (it == after.end()) out.push_back(std::format("{}: `{}' was removed from {}", key, line, list));
        else if (it->second != line) out.push_back(std::format("{}: {} stated `{}', and states `{}'", key, list, line, it->second));
    }
}

std::vector<std::string> since(const ledger& earlier, const ledger& now) {
    std::vector<std::string> out;
    if (!earlier.directory || !now.directory) {
        names_since(names_of(earlier, false), names_of(now, false), out);
        return out;
    }
    std::set<std::string> files;
    for (const auto& f : fs::directory_iterator(earlier.where))
        if (f.path().extension() == ".txt") files.insert(f.path().filename().string());
    for (const auto& file : files) {
        const auto was = earlier.where / file, is = now.where / file;
        if (file == "names.txt" || file.starts_with("names-")) {
            if (fs::exists(is)) names_since(read_names(was), read_names(is), out);
            else out.push_back(std::format("{}: the file was removed", file));
        } else if (file.starts_with("layouts") || file.starts_with("tables") || file.starts_with("constants")
                   || file.starts_with("requires")) {
            list_since(was, is, out);
        }
    }
    return out;
}

// --- the command line ------------------------------------------------------------

struct command {
    std::string verb;
    std::vector<std::string> paths;
    std::map<std::string, std::string> values;
    std::set<std::string> flags;
    std::vector<std::string> headers, types, compiler;   // what is measured

    std::string value(const std::string& name) const {
        const auto it = values.find(name);
        return it == values.end() ? std::string() : it->second;
    }
};

constexpr std::string_view kUsage =
    "usage: okld abi list <image> [<measured>]\n"
    "       okld abi check <ledger> [<image>] [<measured>] [--since <earlier ledger>]\n"
    "       okld abi update <ledger> <image> [<measured>] --version <x.y.z> [--group <word>] [--per-arch]\n"
    "       okld abi exports <ledger> --library <LIB> [--open] [--arch <arch>]\n"
    "       <measured>: --headers <dir>... [--type <type>]... -- <compiler> <flag>...\n"
    "       --debug <directory>, of list, check and update: where `okld debug-split' wrote the image's names";

command command_of(const std::vector<std::string>& args) {
    static const std::map<std::string, std::pair<std::set<std::string>, std::set<std::string>>> takes = {
        { "list", { { "--debug" }, {} } },
        { "check", { { "--since", "--debug" }, {} } },
        { "update", { { "--version", "--group", "--debug" }, { "--per-arch" } } },
        { "exports", { { "--library", "--arch" }, { "--open" } } },
    };
    command out;
    if (args.size() < 2 || !takes.contains(args[1])) throw cannot{ std::string(kUsage) };
    out.verb = args[1];
    const auto& [values, flags] = takes.at(out.verb);
    const bool measures = out.verb != "exports";
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (measures && args[i] == "--") {
            out.compiler.assign(args.begin() + static_cast<std::ptrdiff_t>(i) + 1, args.end());
            if (out.compiler.empty()) throw cannot{ "`--' is followed by no compiler" };
            break;
        }
        if (measures && args[i] == "--headers") {                 // one or more
            const auto before = out.headers.size();
            while (i + 1 < args.size() && !args[i + 1].starts_with("--")) out.headers.push_back(args[++i]);
            if (out.headers.size() == before) throw cannot{ "--headers needs a value" };
        } else if (measures && args[i] == "--type") {
            if (i + 1 >= args.size()) throw cannot{ "--type needs a value" };
            out.types.push_back(args[++i]);
        } else if (values.contains(args[i])) {
            if (i + 1 >= args.size()) throw cannot{ std::format("{} needs a value", args[i]) };
            out.values[args[i]] = args[i + 1];
            ++i;
        } else if (flags.contains(args[i])) {
            out.flags.insert(args[i]);
        } else if (args[i].starts_with("--")) {
            throw cannot{ std::format("`okld abi {}' takes no {}\n{}", out.verb, args[i], kUsage) };
        } else {
            out.paths.push_back(args[i]);
        }
    }
    if ((!out.headers.empty() || !out.types.empty()) && out.compiler.empty())
        throw cannot{ "headers are compiled, not read: name the compiler and its flags after `--'" };
    return out;
}

int said(const std::vector<std::string>& sentences) {
    for (const auto& s : sentences) std::println("{}", s);
    return sentences.empty() ? 0 : 1;
}

// --- what is measured ------------------------------------------------------------

struct measured {
    std::map<std::string, std::string> layouts, constants;   // by type, by macro
};

std::set<std::string> keys_of(const std::string& list, const fs::path& file) {
    std::set<std::string> out;
    if (!file.empty() && fs::exists(file))
        for (const auto& s : statements(lines_of(file))) out.insert(key_of(list, s.text));
    return out;
}

// What the compiler of the command line says of the headers' types and macros,
// and of those the ledger states. The compiler's target is the image's.
std::optional<measured> measure(const command& c, const std::string& arch, const ledger* l) {
    if (c.compiler.empty()) return std::nullopt;
    const auto cc = compiler_of(c.compiler);
    const auto predefined = cc.output({ "-dM", "-E" }, "");
    const std::string_view target = arch == "x86_64" ? "__x86_64__ " : arch == "aarch64" ? "__aarch64__ " : "__i386__ ";
    if (predefined.find(std::format("#define {}", target)) == std::string::npos)
        throw cannot{ std::format("the image is of {}, and the compiler's target is not", arch) };
    const auto heads = headers_of(c.headers, cc);

    auto types = types_of(heads, cc);
    std::set<std::string> have;
    for (const auto& t : types) have.insert(t.type);
    auto asked = c.types;
    if (l) std::ranges::copy(keys_of("layouts", l->file_of("layouts")), std::back_inserter(asked));
    for (const auto& type : asked)
        if (have.insert(type).second) types.push_back({ type, false });

    measured out;
    out.layouts = layouts_of(heads, cc, types);
    for (const auto& type : c.types)
        if (!out.layouts.contains(type)) throw cannot{ std::format("--type {}: no such type after these headers", type) };

    auto macros = heads.files.empty() ? std::set<std::string>{} : macros_of(heads, cc);
    if (l) macros.merge(keys_of("constants", l->file_of("constants")));
    out.constants = constants_of(heads, cc, macros);
    return out;
}

// A ledger that states facts of headers is held to them, or nothing is said of it.
void need_measured(const command& c, const ledger& l) {
    for (const auto* list : { "layouts", "constants" })
        if (const auto file = l.file_of(list); !file.empty() && fs::exists(file) && c.compiler.empty())
            throw cannot{ std::format("{} states facts of headers: give --headers <dir> and -- <compiler> <flag>...", file.string()) };
}

bool unnamed(const std::string& line) {
    const auto w = words(line);
    return std::ranges::find(w, "?") != w.end();
}

// The facts a ledger states that are no longer so. What is new is free.
std::string unnamed_slot(const std::string& table, const std::string& line) {
    return std::format("{}: a slot of the table has no name in the image, and cannot be held: `{}' (an image `okld "
                       "debug-split' wrote has these names in its debug file: --debug <directory>)", table, line);
}

// The lines of a list of the ledger, by what each is of.
std::map<std::string, std::string> stated_in(const ledger& l, const std::string& list) {
    std::map<std::string, std::string> out;
    if (const auto file = l.file_of(list); !file.empty() && fs::exists(file))
        for (const auto& s : statements(lines_of(file))) out.emplace(key_of(list, s.text), s.text);
    return out;
}

std::vector<std::string> facts_against(const ledger& l, const std::string& list,
                                       const std::map<std::string, std::string>& now) {
    std::vector<std::string> out;
    const auto file = l.file_of(list);
    if (file.empty() || !fs::exists(file)) return out;
    const auto name = file.filename().string();
    for (const auto& s : statements(lines_of(file))) {
        const auto key = key_of(list, s.text);
        const auto it = now.find(key);
        if (it == now.end()) {
            // A table that is gone is a name that is gone, and is said of the name.
            if (list != "tables")
                out.push_back(std::format("{}: {} states `{}', and the headers declare no such {}", key, name, s.text,
                                          list == "layouts" ? "type" : "integer constant"));
        } else if (list == "tables" && unnamed(it->second)) {
            out.push_back(unnamed_slot(key, it->second));
        } else if (it->second != s.text) {
            out.push_back(std::format("{}: {} states `{}', and it is `{}'", key, name, s.text, it->second));
        }
    }
    return out;
}

// One list with what is new of `now', sorted; written where it changes.
void write_list(const fs::path& file, const std::string& list, const std::map<std::string, std::string>& now) {
    std::vector<std::string> before, out;
    std::map<std::string, std::string> all;
    if (fs::exists(file)) {
        before = lines_of(file);
        for (const auto& line : before)
            if (const auto w = words(line); !w.empty() && w[0].starts_with('#')) out.push_back(line);
        for (const auto& s : statements(before)) all.emplace(key_of(list, s.text), s.text);
    }
    const auto stated = all.size();
    all.insert(now.begin(), now.end());
    if (all.size() == stated) return;
    for (const auto& [key, line] : all) out.push_back(line);
    put_lines(file, out);
}

// --- list ------------------------------------------------------------------------

int list(const command& c) {
    if (c.paths.size() != 1) throw cannot{ std::string(kUsage) };
    const auto image = image_at(c.paths[0]);
    const auto tables = tables_of(c.paths[0], c.value("--debug"));
    const auto facts = measure(c, image.arch, nullptr);
    std::println("# names");
    for (const auto& o : image.names)
        std::println("{}{}{}", o.name, o.node.empty() ? "" : o.kept ? "@" : "@@", o.node);
    std::println("# requires.txt");
    for (const auto& name : image.required) std::println("{}", name);
    std::println("# tables.txt");
    for (const auto& [name, line] : tables) std::println("{}", line);
    if (!facts) return 0;
    std::println("# layouts.txt");
    for (const auto& [type, line] : facts->layouts) std::println("{}", line);
    std::println("# constants.txt");
    for (const auto& [macro, line] : facts->constants) std::println("{}", line);
    return 0;
}

// The bytes of an image at an address it states, where the file holds them: a PT_LOAD segment's. The image is a
// stranger's, so every number is held to the file.
const unsigned char* at_address(const std::vector<unsigned char>& image, okld_u64 address, okld_u64 length) {
    const auto read = [&](okld_u64 offset, int bytes) {
        okld_u64 value = 0;
        if (offset <= image.size() && static_cast<okld_u64>(bytes) <= image.size() - offset)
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
}  // namespace

std::vector<provided> provided_by(const std::vector<unsigned char>& image) {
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
    const auto text = [&](okld_u64 address) {
        std::string out;
        for (okld_u64 i = 0; i < (1u << 20); ++i) {
            const unsigned char* c = at_address(image, address + i, 1);
            if (!c || *c == 0) break;
            out.push_back(*c == '\n' || (*c >= 0x20 && *c != 0x7f) ? static_cast<char>(*c) : '?');
        }
        return out;
    };
    std::vector<provided> out;
    // A statement: its size, the layout's count, then name, description, layout, make, call.
    for (okld_u64 at = first; at < end && out.size() < 4096;) {
        const okld_u32 size = word(at);
        if (size < 48 || size > end - at) break;
        provided one{ text(pointers.targets[at + 8]), text(pointers.targets[at + 16]) };
        std::ranges::replace(one.name, '\n', '?');
        if (!one.name.empty()) out.push_back(std::move(one));
        at += size;
    }
    return out;
}

namespace {

// --- the interfaces of plugins ---------------------------------------------
//
// An interface package keeps the descriptions it released in `interfaces.txt', and the major version it released
// them as. Within one major version a description only grows at its end (openidl, clause 7).

struct released {
    version at;
    std::map<std::string, std::string> descriptions;   // by interface
};

std::optional<released> released_in(const fs::path& file) {
    if (!fs::exists(file)) return std::nullopt;
    std::optional<version> at;
    released out;
    std::string name;
    for (const auto& line : lines_of(file)) {
        if (line.starts_with("#")) continue;
        if (line.starts_with("version ")) {
            at = version_of(line.substr(8));
        } else if (line.starts_with("provides ")) {
            name = line.substr(9);
        } else if (!name.empty() && !line.empty()) {
            out.descriptions[name] += line + "\n";
        }
    }
    // Which version it is of decides what may change: one that does not say is held to nothing.
    if (!at) throw cannot{ std::format("{}: it has no line `version <major>.<minor>.<patch>'", file.string()) };
    out.at = *at;
    return out;
}

// The blocks of a description, by their first lines.
std::map<std::string, std::vector<std::string>> blocks_of(const std::string& description) {
    std::map<std::string, std::vector<std::string>> out;
    std::string head;
    for (const auto& line : split_lines(description))
        if (line.starts_with("  ")) out[head].push_back(line);
        else out[head = line];
    return out;
}

// What `now' changes of `was' beyond adding at the end, a function with a default.
void no_addition(const std::string& name, const std::string& was, const std::string& now, std::vector<std::string>& out) {
    const auto bare = [](std::string line) {
        if (line.ends_with(" {}")) line.resize(line.size() - 3);
        return line;
    };
    const auto after = blocks_of(now);
    for (const auto& [head, lines] : blocks_of(was)) {
        const auto found = after.find(head);
        if (found == after.end()) {
            out.push_back(std::format("{}: `{}' is no more", name, head));
            continue;
        }
        const auto& is = found->second;
        const auto differs = std::ranges::mismatch(lines, is, {}, bare, bare);
        if (differs.in1 != lines.end()) {
            out.push_back(std::format("{}: {}: `{}' is now {}", name, head, differs.in1->substr(2),
                                      differs.in2 == is.end() ? std::string("gone")
                                                              : std::format("`{}'", differs.in2->substr(2))));
        } else if (head.starts_with("interface ")) {
            for (auto added = differs.in2; added != is.end(); ++added)
                if (!added->ends_with(" {}"))
                    out.push_back(std::format("{}: {}: `{}' is added without a default", name, head, added->substr(2)));
        }
    }
}

void interfaces_against(const std::map<std::string, std::string>& was,
                        const std::map<std::string, std::string>& now, std::vector<std::string>& out) {
    for (const auto& [name, description] : was) {
        const auto found = now.find(name);
        if (found == now.end()) out.push_back(std::format("{}: provided before, and not now", name));
        else no_addition(name, description, found->second, out);
    }
}

std::map<std::string, std::string> descriptions_of(const std::string& image) {
    const auto bytes = bytes_of(image);
    if (!bytes) throw cannot{ std::format("{} cannot be read", image) };
    std::map<std::string, std::string> out;
    for (auto& one : provided_by(*bytes)) out.emplace(std::move(one.name), std::move(one.description));
    return out;
}

// A ledger of interfaces is a directory that keeps `interfaces.txt' and no names, or is to keep it for the image.
bool of_interfaces(const fs::path& ledger, const std::string& image) {
    if (fs::exists(ledger / "names.txt")) return false;
    if (fs::exists(ledger / "interfaces.txt")) return true;
    return !image.empty() && !fs::exists(ledger) && ledger.extension() != ".txt" && !descriptions_of(image).empty();
}

constexpr std::string_view kAnotherMajor =
    "an interface grows at its end; any other change is another major version of its package, with a ledger of its own";

int check_interfaces(const command& c) {
    const auto was = released_in(fs::path(c.paths[0]) / "interfaces.txt");
    std::vector<std::string> out;
    if (was && c.paths.size() == 2) interfaces_against(was->descriptions, descriptions_of(c.paths[1]), out);
    if (const auto earlier = c.value("--since"); was && !earlier.empty())
        if (const auto before = released_in(fs::path(earlier) / "interfaces.txt"); before && before->at.major == was->at.major)
            interfaces_against(before->descriptions, was->descriptions, out);
    if (!out.empty()) out.emplace_back(kAnotherMajor);
    return said(out);
}

int update_interfaces(const command& c) {
    const auto at = version_of(c.value("--version"));
    if (c.paths.size() != 2 || !at) throw cannot{ std::string(kUsage) };
    const fs::path file = fs::path(c.paths[0]) / "interfaces.txt";
    const auto now = descriptions_of(c.paths[1]);
    if (const auto was = released_in(file); was && at->major <= was->at.major) {
        std::vector<std::string> out;
        interfaces_against(was->descriptions, now, out);
        if (!out.empty()) {
            out.emplace_back(kAnotherMajor);
            return said(out);
        }
    }
    std::vector<std::string> lines{
        "# The interfaces of this package as they were released (openkal-image, docs/abi.md).",
        std::format("version {}.{}.{}", at->major, at->minor, at->patch) };
    for (const auto& [name, description] : now) {
        lines.push_back("provides " + name);
        for (auto& line : split_lines(description)) lines.push_back(std::move(line));
    }
    std::error_code ec;
    fs::create_directories(c.paths[0], ec);
    put_lines(file, lines);
    return 0;
}

// --- check -----------------------------------------------------------------------

int check_ledger(const command& c) {
    if (c.paths.empty() || c.paths.size() > 2) throw cannot{ std::string(kUsage) };
    if (of_interfaces(c.paths[0], c.paths.size() == 2 ? c.paths[1] : std::string())) return check_interfaces(c);
    std::optional<image_facts> image;
    if (c.paths.size() == 2) image = image_at(c.paths[1]);
    const auto l = ledger_at(c.paths[0], image ? image->arch : "", false, false);
    const auto n = names_of(l, false);
    auto out = names_alone(n);
    if (image) {
        need_measured(c, l);
        std::ranges::move(names_against(n, *image), std::back_inserter(out));
        std::ranges::move(requires_against(l, *image), std::back_inserter(out));
        if (const auto file = l.file_of("tables"); !file.empty() && fs::exists(file))
            std::ranges::move(facts_against(l, "tables", tables_of(c.paths[1], c.value("--debug"), stated_in(l, "tables"))), std::back_inserter(out));
        if (const auto facts = measure(c, image->arch, &l)) {
            std::ranges::move(facts_against(l, "layouts", facts->layouts), std::back_inserter(out));
            std::ranges::move(facts_against(l, "constants", facts->constants), std::back_inserter(out));
        }
    }
    if (const auto earlier = c.value("--since"); !earlier.empty())
        std::ranges::move(since(ledger_at(earlier, l.arch, false, false), l), std::back_inserter(out));
    return said(out);
}

// --- update ----------------------------------------------------------------------

struct update_of {
    const image_facts& image;
    by_name have;
    version at;
    std::string group;
    bool first;                        // the ledger states no name yet
    std::vector<entry> added;
    std::vector<std::string> refused;

    std::string group_of(const std::string& name) const {
        return !group.empty() ? group : name.starts_with("_Z") ? "c++" : "c";
    }
    // The version a name under a node the ledger does not yet know is first
    // offered in: that of this update, which the node must be of. A ledger that
    // is begun from a library with earlier nodes takes each node's own.
    std::optional<std::string> first_of(const std::string& name, const std::string& node) {
        if (node.empty() || node_of(node) == at.node())
            return std::format("{}.{}.{}", at.major, at.minor, at.patch);
        const auto own = version_of(node_of(node) + ".0");
        if (first && own && *own < at) return node_of(node) + ".0";
        refused.push_back(std::format("{}: new under {}, and --version states {}.{}.{}", name, node, at.major, at.minor, at.patch));
        return std::nullopt;
    }
};

// What an offered name's line becomes: unchanged, or withdrawn in this version.
void update_offered(update_of& u, entry& e) {
    const auto found = u.have.found.find(e.name);
    const bool there = found != u.have.found.end();
    const auto now = std::format("{}.{}.{}", u.at.major, u.at.minor, u.at.patch);
    if (keeps(u.have, e.name, e.node())) {   // the definition of this line is kept for what was built before
        e.successor = there ? e.name : "-";
        e.withdrawn = now;
        if (!there) return;                  // else a second meaning, a new line
        if (const auto first = u.first_of(e.name, found->second)) u.added.push_back({ e.name, e.group, *first, "", "" });
    } else if (!there) {
        u.refused.push_back(std::format("{}: offered since {}, and the image does not have it: a name is not removed, "
                                        "and is withdrawn by keeping its definition as {}@<LIB>_{}",
                                        e.name, e.first, e.name, e.node()));
    } else if (!found->second.empty() && node_of(found->second) != e.node()) {
        u.refused.push_back(std::format("{}: offered since {}, and the image has it under {}", e.name, e.first, found->second));
    }
}

int update(const command& c) {
    const auto at = version_of(c.value("--version"));
    if (c.paths.size() != 2 || !at) throw cannot{ std::string(kUsage) };
    if (of_interfaces(c.paths[0], c.paths[1])) return update_interfaces(c);
    const auto image = image_at(c.paths[1]);
    const auto l = ledger_at(c.paths[0], image.arch, c.flags.contains("--per-arch"), true);
    auto n = names_of(l, true);
    const auto before = n.lines;
    if (const auto wrong = names_alone(n); !wrong.empty()) return said(wrong);
    update_of u{ image, sorted_of(image), *at, c.value("--group"), n.entries.empty(), {}, {} };

    std::set<std::string> offered_names;
    std::set<std::pair<std::string, std::string>> withdrawn;
    for (auto& e : n.entries) {
        if (!e.current()) {
            withdrawn.emplace(e.name, e.node());
            if (!keeps(u.have, e.name, e.node()))
                u.refused.push_back(std::format("{}: withdrawn in {}, and the image keeps no {}@<LIB>_{}", e.name, e.withdrawn,
                                                e.name, e.node()));
            continue;
        }
        offered_names.insert(e.name);
        update_offered(u, e);
        if (!e.current()) {
            withdrawn.emplace(e.name, e.node());
            n.lines[e.line] += std::format(" {} {}", e.successor, e.withdrawn);
        }
    }
    for (const auto& [name, node] : u.have.found)
        if (!offered_names.contains(name))
            if (const auto first = u.first_of(name, node)) u.added.push_back({ name, u.group_of(name), *first, "", "" });
    // A definition kept that no line accounts for: what a library that is older
    // than its ledger already answers, and nothing a later one gains.
    for (const auto& [name, nodes] : u.have.kept)
        for (const auto& node : nodes) {
            if (withdrawn.contains({ name, node })) continue;
            const auto own = version_of(node + ".0");
            if (!u.first || !own) {
                u.refused.push_back(std::format("{}: the image keeps {}@<LIB>_{}, which the ledger never offered", name, name, node));
                continue;
            }
            u.added.push_back({ name, u.group_of(name), node + ".0", u.have.found.contains(name) ? name : "-",
                                std::format("{}.{}.{}", at->major, at->minor, at->patch) });
        }

    // The facts: what the ledger states stays, and what is new is added.
    need_measured(c, l);
    std::map<std::string, std::map<std::string, std::string>> lists;
    if (l.directory) {
        lists.emplace("tables", tables_of(c.paths[1], c.value("--debug"), stated_in(l, "tables")));
        for (const auto& [name, line] : lists["tables"])
            if (unnamed(line))
                u.refused.push_back(unnamed_slot(name, line));
        if (auto facts = measure(c, image.arch, &l)) {
            lists.emplace("layouts", std::move(facts->layouts));
            lists.emplace("constants", std::move(facts->constants));
        }
        for (const auto& [list, now] : lists)
            for (auto& s : facts_against(l, list, now))
                if (std::ranges::find(u.refused, s) == u.refused.end()) u.refused.push_back(std::move(s));
    } else if (!c.compiler.empty()) {
        throw cannot{ std::format("{} is a file of names: the facts of headers are kept by a ledger that is a directory", l.where.string()) };
    }

    const auto requires_file = l.file_of("requires");
    const bool requires_new = !requires_file.empty() && !fs::exists(requires_file);
    if (!requires_new)
        for (auto& s : requires_against(l, image))
            u.refused.push_back(s + ": nothing is added to it");
    if (!u.refused.empty()) return said(u.refused);

    std::error_code ec;
    if (l.directory) fs::create_directories(l.where, ec);
    if (n.lines.empty())
        n.lines.push_back("# The names of an interface (openkal-image, docs/abi.md): <name> <group> <first> [<successor> <withdrawn>]");
    std::ranges::sort(u.added, {}, [](const entry& e) { return std::tie(e.name, e.first); });
    for (const auto& e : u.added) n.lines.push_back(e.text());
    // An unchanged library changes nothing, byte for byte.
    if (n.lines != before || !fs::exists(n.file)) put_lines(n.file, n.lines);
    if (requires_new) put_lines(requires_file, { image.required.begin(), image.required.end() });
    for (const auto& [list, now] : lists) write_list(l.file_of(list), list, now);
    return 0;
}

// --- exports ---------------------------------------------------------------------

int exports(const command& c) {
    const auto library = c.value("--library");
    if (c.paths.size() != 1 || library.empty()) throw cannot{ std::string(kUsage) };
    const auto l = ledger_at(c.paths[0], c.value("--arch"), false, false);
    const auto n = names_of(l, false);
    if (const auto wrong = names_alone(n); !wrong.empty()) return said(wrong);

    std::map<std::pair<unsigned, unsigned>, std::set<std::string>> nodes;   // each with the names it offers
    std::set<std::pair<unsigned, unsigned>> kept;                           // nodes a kept definition is of
    for (const auto& e : n.entries) {
        const auto v = *version_of(e.first);
        auto& offered_under = nodes[{ v.major, v.minor }];
        if (e.current()) offered_under.insert(e.name);
        else kept.insert({ v.major, v.minor });
    }
    // ld.lld applies a node's `local: *' to the definitions kept at that node
    // as well, so the line is in the last node that keeps none, else in a node
    // of its own.
    std::optional<std::pair<unsigned, unsigned>> local;
    for (const auto& [v, under] : nodes)
        if (!kept.contains(v)) local = v;

    const bool open = c.flags.contains("--open");
    std::println("/* Written by `okld abi exports' from the ledger{}. */",
                 open ? ": the nodes alone, for the link `okld abi update' reads" : "");
    std::string previous;
    for (const auto& [v, under] : nodes) {
        const auto node = std::format("{}_{}.{}", library, v.first, v.second);
        std::println("{} {{", node);
        if (!open && !under.empty()) {
            std::println("  global:");
            for (const auto& name : under)
                if (name.find_first_of("*?[") == std::string::npos) std::println("    {};", name);
                else std::println("    \"{}\";", name);
        }
        if (!open && local == v) std::println("  local:\n    *;");
        std::println("}}{}{};", previous.empty() ? "" : " ", previous);
        previous = node;
    }
    if (!open && !local) std::println("{}_local {{\n  local:\n    *;\n}}{}{};", library, previous.empty() ? "" : " ", previous);
    return 0;
}

}  // namespace

int run(const std::vector<std::string>& args) {
    try {
        const auto c = command_of(args);
        return c.verb == "list" ? list(c) : c.verb == "check" ? check_ledger(c) : c.verb == "update" ? update(c) : exports(c);
    } catch (const cannot& e) {
        std::println(stderr, "okld: {}", e.why);
    } catch (const fs::filesystem_error& e) {
        std::println(stderr, "okld: {}", e.what());
    }
    return 2;
}

}  // namespace okld_abi

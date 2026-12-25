// What the headers of a library declare, as the compiler that built the library
// reads them: with its target, its macros and the headers of its C and C++ library.
// Nothing here parses C or C++. Three readings:
//
//   the branches   the preprocessor alone, over copies of the headers in which each
//                  branch says that it was taken, so that the text a program is given
//                  has the branches the library was built with;
//   the others     the headers that are not the library's --- a C library's, another
//                  package's --- compiled once and put aside, so that the reading that
//                  follows states the library's own declarations and no others;
//   the headers    their declarations, each with the place it is written at.
//
// The units of a module's interface are read with them (openkal.interface.units), and once more as
// units, for the names their functions have in the library.
export module openkal.interface.reader;

import std;
import openkal.interface.text;
import openkal.interface.units;

export namespace okb {

namespace fs = std::filesystem;

struct answer { bool ok = false; std::string out, err; };
// Runs the compiler as it compiles the library's units, with these words after its
// own and `unit' as its input.
using compiler = std::function<answer(const std::vector<std::string>& words, std::string_view unit)>;

struct question {
    std::vector<fs::path> include_dirs;
    std::vector<std::string> headers;     // as a program includes them
    std::vector<unit> units;              // of a module's interface, in their order (units.cppm)
    std::vector<fs::path> beside;         // of each unit, the directory it lies in
    std::vector<std::string> defines;
    bool cxx = false;
    std::string standard;                 // the word after `-std='
    fs::path scratch;                     // a directory of this reading's own
    compiler compile;
};

struct header {
    std::string name;                     // as it lies under its include directory
    fs::path file;
    std::string text;
    std::vector<token> tokens;
    changes made;                         // what a program's copy has otherwise
    const unit* of = nullptr;             // where it is a unit, whose text this has blanked
};

// Where a declaration is written: a header of the reading, or -1 for none of them.
struct place {
    int header = -1;
    std::size_t begin = 0, end = 0;
    std::size_t name = 0;                 // where the name of what is declared stands
    long line = 0;
};

// A declaration, or a part of one, as the compiler states it.
struct node {
    std::string kind, name, id;
    std::string type, desugared;
    place at;
    std::map<std::string, std::string> facts;   // `storageClass', `inline', `value', `dtor.trivial': what is true or one word
    std::string refers;                         // the declaration an expression or a type names
    std::vector<node> inner;

    bool is(std::string_view k) const { return kind == k; }
    bool has(const std::string& fact) const { return facts.contains(fact); }
    std::string fact(const std::string& name) const { const auto f = facts.find(name); return f == facts.end() ? std::string() : f->second; }
};

struct reading {
    std::vector<header> headers;
    std::vector<std::string> others;      // `<stddef.h>': the headers they include of others, as written
    bool aside = false;                   // whether there is anything of others, compiled and put aside
    std::vector<node> declarations;

    // Whether what stands there can be named by who includes the header, or imports the module.
    bool shows(const place& at) const {
        const auto* u = at.header < 0 ? nullptr : headers[static_cast<std::size_t>(at.header)].of;
        return !u || u->shows(at.begin);
    }
};

std::expected<reading, std::string> read(const question& asked);

// The first of the question's headers that its compiler refuses, as they are read one after the other, and why;
// nothing where it takes them all.
struct refusal { std::size_t header = 0; std::string why; };
std::optional<refusal> refused_header(const question& asked);

// The same headers with `unit' after them: its declarations whose names begin with
// `named', by name. A line of it that is no C or C++ is left out by the compiler.
std::expected<std::map<std::string, node>, std::string> probed(const question& asked, const reading& r, std::string_view unit, const std::string& named = "okb_");

// `zlib.h:265': a place, as a message names it.
std::string named(const reading& r, const place& at);

// The macros in force after the headers (or after `unit' alone), each with what it stands for.
std::expected<std::map<std::string, std::string>, std::string> macros(const question& asked, std::string_view unit);

}  // namespace okb

module :private;

import nlohmann.json;

namespace okb {
namespace {

using json = nlohmann::ordered_json;     // a place is stated against the one before it, in the order of the text

std::string contents(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

// The name an `#include' asks for, with its quotes or brackets; empty for a macro.
std::string asked_for(std::string_view rest) {
    const auto from = rest.find_first_not_of(" \t");
    if (from == std::string_view::npos || (rest[from] != '"' && rest[from] != '<')) return {};
    const auto end = rest.find(rest[from] == '<' ? '>' : '"', from + 1);
    return end == std::string_view::npos ? std::string() : std::string(rest.substr(from, end + 1 - from));
}

struct library {
    const question& asked;
    std::vector<header> headers;
    std::map<fs::path, int> known;        // the file of each

    std::string under(const fs::path& file) const {
        for (const auto& dir : asked.include_dirs) {
            const auto name = file.lexically_relative(dir.lexically_normal()).generic_string();
            if (!name.empty() && !name.starts_with("..")) return name;
        }
        return {};
    }
    // The library's header that `name' says, included from `from'; or nothing.
    std::optional<fs::path> found(std::string_view name, const fs::path& from) const {
        const auto bare = name.substr(1, name.size() - 2);
        std::vector<fs::path> dirs(asked.include_dirs);
        if (name.front() == '"') dirs.insert(dirs.begin(), asked.beside.begin(), asked.beside.end());
        if (name.front() == '"' && !from.empty()) dirs.insert(dirs.begin(), from.parent_path());
        for (const auto& dir : dirs)
            if (const auto file = (dir / bare).lexically_normal(); fs::is_regular_file(file)) return file;
        return std::nullopt;
    }
    void add(const fs::path& file) {
        if (known.contains(file) || under(file).empty()) return;
        header h{ under(file), file, contents(file), {}, {} };
        h.tokens = tokens_of(h.text);
        known.emplace(file, static_cast<int>(headers.size()));
        headers.push_back(std::move(h));
    }
    void add(const unit& u, std::size_t number) {
        const auto file = (asked.scratch / "units" / std::format("{}.cppm", number)).lexically_normal();
        fs::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary | std::ios::trunc) << u.blanked;
        auto name = u.name();
        std::ranges::replace(name, ':', '-');
        header h{ name + ".cppm", file, u.blanked, tokens_of(u.blanked), {}, &u };
        known.emplace(file, static_cast<int>(headers.size()));
        headers.push_back(std::move(h));
    }
    // From the ones added on, those they include: the list grows as it is walked.
    void follow() {
        for (std::size_t i = 0; i < headers.size(); ++i) {
            const auto file = headers[i].file;
            for (const auto& name : includes(headers[i]))
                if (const auto other = found(name, file)) add(*other);
        }
    }
    static std::vector<std::string> includes(const header& h) {
        std::vector<std::string> out;
        for (const auto& d : directives_of(h.text, h.tokens)) {
            if (!d.name.starts_with("include")) continue;
            if (auto name = asked_for(std::string_view(h.text).substr(d.rest, d.end - d.rest)); !name.empty()) out.push_back(std::move(name));
        }
        return out;
    }
};

std::vector<std::string> language(const question& q, bool as_header = false) {
    return { "-x", std::string(q.cxx ? "c++" : "c") + (as_header ? "-header" : ""), "-std=" + q.standard, "-w", "-ferror-limit=0" };
}

std::vector<std::string> searched(const question& q) {
    std::vector<std::string> out;
    for (const auto& d : q.defines) out.push_back("-D" + d);
    for (const auto& d : q.include_dirs) out.push_back("-I" + d.generic_string());
    for (const auto& d : q.beside) out.insert(out.end(), { "-iquote", d.generic_string() });
    return out;
}

std::string including(const question& q) {
    std::string out;
    for (const auto& h : q.headers) out += std::format("#include <{}>\n", h);
    for (std::size_t i = 0; i < q.units.size(); ++i) out += std::format("#include \"{}\"\n", (q.scratch / "units" / std::format("{}.cppm", i)).lexically_normal().generic_string());
    return out;
}

std::vector<std::string> joined(std::vector<std::string> a, const std::vector<std::string>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// What the preprocessor took of the headers.
struct taken {
    std::vector<int> reads;                         // of each header
    std::vector<std::map<int, int>> branches;       // of each header, of each branch
    std::vector<std::string> others;                // headers of others, in the order they were asked for
    std::vector<fs::path> unknown;                  // the library's, included by a macro's name
};

void put(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}

std::string unescaped(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) ++i;
        out += s[i];
    }
    return out;
}

// One line of the preprocessor's output at a time.
struct listener {
    const library& lib;
    taken out;
    int within = -1;                                // the header being read; -1 for one of others

    void line(std::string_view l) {
        if (l.starts_with("#pragma okb_file ")) { ++out.reads[number(l, 17)]; return; }
        if (l.starts_with("#pragma okb_branch ")) {
            const auto file = number(l, 19);
            ++out.branches[file][static_cast<int>(number(l, l.rfind(' ') + 1))];
            return;
        }
        if (l.starts_with("# ") && l.size() > 2 && l[2] >= '0' && l[2] <= '9') {
            const auto open = l.find('"'), end = l.rfind('"');
            if (open == std::string_view::npos || end == open) return;
            const auto whole = fs::path(unescaped(l.substr(open + 1, end - open - 1))).lexically_normal();
            const auto own = lib.known.find(whole);
            within = own == lib.known.end() ? -1 : own->second;
            if (within < 0 && !lib.under(whole).empty() && !std::ranges::contains(out.unknown, whole)) out.unknown.push_back(whole);
            return;
        }
        if (within < 0 || !l.starts_with("#include")) return;
        const auto name = asked_for(l.substr(l.find_first_of(" <\"")));
        if (name.empty() || std::ranges::contains(out.others, name)) return;
        if (!lib.found(name, lib.headers[static_cast<std::size_t>(within)].file)) out.others.push_back(name);
    }
    static std::size_t number(std::string_view l, std::size_t at) {
        std::size_t n = 0;
        std::from_chars(l.data() + at, l.data() + l.size(), n);
        return n;
    }
};

std::expected<taken, std::string> preprocessed(const library& lib) {
    const auto& q = lib.asked;
    listener l{ lib, {}, -1 };
    // Each copy stands where its header does (clang's overlay of files), so that the words the
    // library is compiled with find it, whichever directories they name first.
    json overlay = { { "version", 0 }, { "use-external-names", "false" }, { "roots", json::array() } };
    l.out.reads.resize(lib.headers.size());
    l.out.branches.resize(lib.headers.size());
    for (std::size_t i = 0; i < lib.headers.size(); ++i) {
        const auto& h = lib.headers[i];
        changes says;
        says.insert(0, std::format("#pragma okb_file {}\n", i));
        for (const auto& c : choices_of(h.text, directives_of(h.text, h.tokens)))
            for (const auto& b : c.branches) says.insert(b.begin, std::format("\n#pragma okb_branch {} {}\n", i, b.number));
        const auto copy = q.scratch / "copies" / std::format("{}.h", i);
        put(copy, says.applied(h.text));
        overlay["roots"].push_back({ { "type", "file" }, { "name", h.file.string() }, { "external-contents", copy.string() } });
    }
    put(q.scratch / "copies.yaml", overlay.dump());
    const auto done = q.compile(joined(joined(language(q), { "-E", "-dI", "-ivfsoverlay", (q.scratch / "copies.yaml").generic_string() }), searched(q)), including(q));
    if (!done.ok) return std::unexpected(done.err);
    for (std::size_t at = 0; at < done.out.size();) {
        const auto end = std::min(done.out.find('\n', at), done.out.size());
        auto text = std::string_view(done.out).substr(at, end - at);
        if (text.ends_with('\r')) text.remove_suffix(1);
        l.line(text);
        at = end + 1;
    }
    return std::move(l.out);
}

// The compiler's description, taken into nodes. It states a file and a line only
// where they are not those of the place before.
struct describer {
    const library& lib;
    std::map<std::string, int> files;     // a file as the compiler names it -> its header
    std::string file;
    long line = 0;

    int header() {
        auto [it, anew] = files.try_emplace(file, -1);
        if (anew) if (const auto h = lib.known.find(fs::path(file).lexically_normal()); h != lib.known.end()) it->second = h->second;
        return it->second;
    }
    struct point { int header = -1; std::size_t at = 0, size = 0; long line = 0; };
    point bare(const json& loc) {
        if (const auto f = loc.find("file"); f != loc.end()) file = f->get<std::string>();
        if (const auto n = loc.find("line"); n != loc.end()) line = n->get<long>();
        if (!loc.contains("offset")) return {};
        return { header(), loc["offset"].get<std::size_t>(), loc.value("tokLen", std::size_t{ 0 }), line };
    }
    // Where a macro was written, not where the words of its body are.
    point location(const json& loc) {
        if (!loc.is_object()) return {};
        if (const auto s = loc.find("spellingLoc"); s != loc.end()) bare(*s);
        if (const auto e = loc.find("expansionLoc"); e != loc.end()) return bare(*e);
        return bare(loc);
    }

    static void fact(node& n, const std::string& name, const json& v) {
        if (v.is_boolean()) { if (v.get<bool>()) n.facts.emplace(name, "true"); }
        else if (v.is_string()) n.facts.emplace(name, v.get<std::string>());
        else if (v.is_number()) n.facts.emplace(name, v.dump());
    }
    static void typed(node& n, const json& t) {
        n.type = t.value("qualType", "");
        n.desugared = t.value("desugaredQualType", n.type);
        if (t.contains("typeAliasDeclId")) n.facts.emplace("alias", t["typeAliasDeclId"].get<std::string>());
    }

    node described(const json& j) {
        node n;
        for (auto it = j.begin(); it != j.end(); ++it) {
            const auto& key = it.key();
            const auto& v = it.value();
            if (key == "inner") for (const auto& c : v) n.inner.push_back(described(c));
            else if (key == "kind") n.kind = v.get<std::string>();
            else if (key == "name") n.name = v.get<std::string>();
            else if (key == "id") n.id = v.get<std::string>();
            else if (key == "type") typed(n, v);
            else if (key == "loc") { const auto p = location(v); n.at.name = p.at; if (n.at.line == 0) n.at.line = p.line; }
            else if (key == "range") {
                const auto from = v.contains("begin") ? location(v["begin"]) : point{};
                const auto to = v.contains("end") ? location(v["end"]) : point{};
                n.at.header = from.header;
                n.at.begin = from.at;
                n.at.end = to.header == from.header ? to.at + to.size : from.at + from.size;
            }
            else if (key == "bases") for (const auto& b : v) {
                node base;
                base.kind = "Base";
                for (auto k = b.begin(); k != b.end(); ++k) if (k.key() == "type") typed(base, k.value()); else fact(base, k.key(), k.value());
                n.inner.push_back(std::move(base));
            }
            else if (key == "definitionData") {
                for (auto k = v.begin(); k != v.end(); ++k) {
                    if (k.value().is_object()) for (auto m = k.value().begin(); m != k.value().end(); ++m) fact(n, k.key() + "." + m.key(), m.value());
                    else fact(n, k.key(), k.value());
                }
            }
            else if (key == "referencedMemberDecl") n.refers = v.get<std::string>();
            else if ((key == "referencedDecl" || key == "decl" || key == "ownedTagDecl" || key == "foundReferencedDecl" || key == "conversionFunc" || key == "anyInit") && v.is_object()) {
                if (n.refers.empty()) n.refers = v.value("id", "");
            }
            else if ((key == "fixedUnderlyingType" || key == "ctorType" || key == "delegatingInit" || key == "baseInit") && v.is_object()) n.facts.emplace(key, v.value("qualType", ""));
            else fact(n, key, v);
        }
        return n;
    }
};

// The compiler run over the headers and `more', its description on its output.
answer describes(const question& q, const reading& r, std::string_view more, const std::vector<std::string>& what) {
    auto words = language(q);
    if (r.aside) {
        const auto aside = q.scratch / "others.pch";
        words.insert(words.end(), { "-include-pch", aside.generic_string() });
    }
    return q.compile(joined(joined(joined(words, { "-fsyntax-only", "-fno-access-control", "-Xclang", "-ast-dump=json" }), what), searched(q)), including(q) + std::string(more));
}

std::expected<std::vector<node>, std::string> declared(const question& q, const library& lib, const reading& r) {
    const auto done = describes(q, r, {}, {});
    if (!done.ok) return std::unexpected(done.err);
    const auto tree = json::parse(done.out, nullptr, false);
    if (tree.is_discarded() || !tree.contains("inner")) return std::unexpected(done.err.empty() ? "the compiler's description of the headers cannot be read" : done.err);
    describer d{ lib, {}, {}, 0 };
    return std::move(d.described(tree).inner);
}

// WHAT THE FUNCTIONS OF A MODULE ARE CALLED IN THE LIBRARY. A name of a module's has the module in it, which
// what is read as a header has not; so each unit is compiled as what it is, in their order, and its functions
// are found again by where they stand.
std::expected<void, std::string> named_as_units(const question& q, reading& r) {
    std::map<std::pair<int, std::size_t>, std::string> names;
    std::vector<std::string> made;
    for (std::size_t i = 0; i < q.units.size(); ++i) {
        const auto& u = q.units[i];
        const auto of = std::ranges::find_if(r.headers, [&](const header& h) { return h.of == &u; });
        if (of == r.headers.end()) continue;
        const auto index = static_cast<int>(of - r.headers.begin());
        const auto words = joined(joined({ "-x", "c++-module", "-std=" + q.standard, "-w" }, made), searched(q));
        const auto file = (q.scratch / "units" / std::format("{}.pcm", i)).generic_string();
        const auto built = q.compile(joined(words, { "--precompile", "-o", file }), u.source);
        if (!built.ok) return std::unexpected(std::format("`{}', as a unit of a module: {}", u.name(), built.err));
        made.push_back(std::format("-fmodule-file={}={}", u.name(), file));
        const auto told = q.compile(joined(words, { "-fsyntax-only", "-Xclang", "-ast-dump=json" }), u.source);
        const auto tree = json::parse(told.out, nullptr, false);
        if (tree.is_discarded() || !tree.contains("inner")) return std::unexpected(std::format("the compiler's description of `{}' cannot be read: {}", u.name(), told.err));
        const library itself{ q, {}, { { fs::path("<stdin>"), index } } };
        describer d{ itself, {}, {}, 0 };
        const auto walk = [&](this const auto& self, const node& n) -> void {
            if (const auto name = n.fact("mangledName"); !name.empty() && n.at.header == index && !n.has("isImplicit")) names.emplace(std::pair(index, n.at.name), name);
            for (const auto& c : n.inner) self(c);
        };
        walk(d.described(tree));
    }
    const auto rename = [&](this const auto& self, node& n) -> void {
        if (const auto name = names.find({ n.at.header, n.at.name }); name != names.end() && n.has("mangledName")) n.facts["mangledName"] = name->second;
        for (auto& c : n.inner) self(c);
    };
    for (auto& n : r.declarations) rename(n);
    return {};
}

library again(const question& q, const reading& r) {
    library lib{ q, {}, {} };
    for (std::size_t i = 0; i < r.headers.size(); ++i) lib.known.emplace(r.headers[i].file, static_cast<int>(i));
    return lib;
}

}  // namespace

std::expected<reading, std::string> read(const question& asked) {
    library lib{ asked, {}, {} };
    for (const auto& name : asked.headers) {
        const auto file = lib.found("<" + name + ">", {});
        if (!file) return std::unexpected(std::format("{} is in none of the library's include directories", name));
        lib.add(*file);
    }
    for (std::size_t i = 0; i < asked.units.size(); ++i) lib.add(asked.units[i], i);
    lib.follow();
    std::expected<taken, std::string> took;
    for (std::size_t before = 0; before != lib.headers.size();) {
        before = lib.headers.size();
        took = preprocessed(lib);
        if (!took) return std::unexpected(took.error());
        for (const auto& file : took->unknown) lib.add(file);
        lib.follow();
    }
    reading out;
    for (std::size_t i = 0; i < lib.headers.size(); ++i) {
        auto& h = lib.headers[i];
        if (!took->reads[i]) continue;
        const auto& branches = took->branches[i];
        const auto count = [&](int b) { if (b < 0) return took->reads[i]; const auto n = branches.find(b); return n == branches.end() ? 0 : n->second; };
        settle(choices_of(h.text, directives_of(h.text, h.tokens)), count, !asked.cxx, h.made);
        out.headers.push_back(std::move(h));
    }
    out.others = std::move(took->others);
    auto unit = included_by(asked.units);
    for (const auto& name : out.others) unit += "#include " + name + "\n";
    if (out.aside = !unit.empty(); out.aside) {
        const auto done = asked.compile(joined(joined(language(asked, true), { "-fno-access-control", "-o", (asked.scratch / "others.pch").generic_string() }), searched(asked)), unit);
        if (!done.ok) return std::unexpected(done.err);
    }
    const auto own = again(asked, out);
    auto declarations = declared(asked, own, out);
    if (!declarations) return std::unexpected(declarations.error());
    out.declarations = std::move(*declarations);
    if (auto named = named_as_units(asked, out); !named) return std::unexpected(named.error());
    return out;
}

std::optional<refusal> refused_header(const question& asked) {
    const auto done = asked.compile(joined(joined(language(asked), { "-fsyntax-only" }), searched(asked)), including(asked));
    if (done.ok) return std::nullopt;
    // Each header stands on a line of its own: `In file included from <stdin>:7:', `<stdin>:7:10: fatal error: '.
    constexpr std::string_view input = "<stdin>:", error = "error: ";
    refusal out;
    if (const auto at = done.err.find(input); at != std::string::npos)
        out.header = std::min(std::size_t(std::max(std::strtoul(done.err.c_str() + at + input.size(), nullptr, 10), 1ul)), asked.headers.size()) - 1;
    const auto at = done.err.find(error);
    const auto begin = at == std::string::npos ? 0 : at + error.size();
    out.why = done.err.substr(begin, done.err.find('\n', begin) - begin);
    return out;
}

std::expected<std::map<std::string, node>, std::string> probed(const question& asked, const reading& r, std::string_view unit, const std::string& named) {
    const auto own = again(asked, r);
    const auto done = describes(asked, r, unit, { "-Xclang", "-ast-dump-filter=" + named });
    if (done.out.empty() && !unit.empty()) return std::unexpected(done.err.empty() ? "the compiler describes nothing of what it was asked" : done.err);
    std::map<std::string, node> out;
    std::istringstream all(done.out);         // one description after the other
    while (all >> std::ws && !all.eof()) {
        json one;
        try { all >> one; } catch (const json::exception& e) { return std::unexpected(std::format("the compiler's description cannot be read: {}", e.what())); }
        describer d{ own, {}, {}, 0 };
        auto n = d.described(one);
        for (auto& c : n.inner) if (n.is("EnumDecl") && c.name.starts_with(named)) out.emplace(c.name, c);
        if (n.name.starts_with(named)) out.emplace(n.name, std::move(n));
    }
    return out;
}

std::expected<std::map<std::string, std::string>, std::string> macros(const question& asked, std::string_view unit) {
    const auto done = asked.compile(joined(joined(language(asked), { "-E", "-dM" }), searched(asked)), unit);
    if (!done.ok) return std::unexpected(done.err);
    std::map<std::string, std::string> out;
    for (std::size_t at = 0; at < done.out.size();) {
        const auto end = std::min(done.out.find('\n', at), done.out.size());
        const auto l = std::string_view(done.out).substr(at, end - at);
        at = end + 1;
        if (!l.starts_with("#define ")) continue;
        const auto stop = std::min(l.find_first_of(" (", 8), l.size());
        out.emplace(l.substr(8, stop - 8), stop < l.size() && l[stop] == ' ' ? l.substr(stop + 1) : l.substr(stop));
    }
    return out;
}

std::string named(const reading& r, const place& at) {
    return at.header < 0 ? std::format("line {}", at.line) : std::format("{}:{}", r.headers[static_cast<std::size_t>(at.header)].name, at.line);
}

}  // namespace okb

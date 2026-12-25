// The units of a module's interface, read as headers are.
//
// The declarations of a unit are those of a header with a few words more. A unit is therefore
// given to the compiler as one, with those words blanked --- `export', and the lines by which it
// is a unit and imports others --- so that everything else stands where it stood and a place in one
// is a place in the other. What the words said is kept here.
export module openkal.interface.units;

import std;
import openkal.interface.text;

export namespace okb {

struct unit {
    // What follows an `export': where the word stands, and the text it is said of.
    struct exported { std::size_t word, begin, end; };
    // `import std;', `import :word;', `import <vector>;'; `begin' where the word `import' stands.
    struct imported { std::string name; std::size_t begin, end; };

    std::string module, partition;             // `text' and `word' of `text:word'
    std::string source, blanked;               // of one length
    std::vector<exported> exports;
    std::vector<imported> imports;
    std::optional<std::size_t> fragment;       // after `module;'
    std::size_t begins = 0;                    // where `export module' stands
    std::optional<std::size_t> ends;           // where `module :private;' does

    std::string name() const { return partition.empty() ? module : module + ":" + partition; }
    std::string whole(const imported& i) const { return i.name.starts_with(":") ? module + i.name : i.name; }
    bool shows(std::size_t at) const { return std::ranges::any_of(exports, [&](const exported& x) { return x.begin <= at && at < x.end; }); }
};

// The unit a text is, or why it is none.
std::expected<unit, std::string> unit_of(std::string text);

// Each after those of them it imports, whose import is then blanked too: their text stands before it.
std::expected<void, std::string> in_order(std::vector<unit>& all);

// What the units import that is no unit of theirs and that a header includes: `import std;' as the
// headers of the C++ library, those that this one has, and `import <vector>;'.
std::string included_by(const std::vector<unit>& all);

}  // namespace okb

module :private;

namespace okb {
namespace {

// A walk over the tokens that say something, the preprocessor's lines passed over.
struct walk {
    std::string_view text;
    std::vector<token> all;
    std::size_t at = 0;

    explicit walk(std::string_view t) : text(t) {
        const auto whole = tokens_of(text);
        const auto lines = directives_of(text, whole);
        auto line = lines.begin();
        for (const auto& one : whole) {
            while (line != lines.end() && line->end <= one.at) ++line;
            const bool within = line != lines.end() && line->begin <= one.at;
            if (!within && one.kind != token::blank && one.kind != token::comment && one.kind != token::line) all.push_back(one);
        }
    }
    bool over() const { return at >= all.size(); }
    std::string_view word() const { return over() ? std::string_view() : word_at(text, all[at]); }
    std::string_view here() const { return over() ? std::string_view() : text.substr(all[at].at, all[at].size); }
    std::size_t begin() const { return over() ? text.size() : all[at].at; }
    std::size_t end() const { return over() ? text.size() : all[at].end(); }
    void next() { if (!over()) ++at; }
};

void blank(std::string& text, std::size_t from, std::size_t to) {
    for (auto i = from; i < to && i < text.size(); ++i) if (text[i] != '\n' && text[i] != '\r') text[i] = ' ';
}

// Where what begins at `w' ends: after its `;', or after the brace that closes its body.
std::size_t extent(walk& w) {
    const auto back = w.at;
    int round = 0, braces = 0;
    for (; !w.over(); w.next()) {
        const auto t = w.here();
        if (t == "(" || t == "[") ++round;
        if (t == ")" || t == "]") --round;
        if (t == "{") ++braces;
        if ((t == "}" && --braces == 0 && round == 0) || (t == ";" && braces == 0 && round == 0)) break;
    }
    const auto end = w.end();
    w.at = back;
    return end;
}

std::string trimmed(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return std::string(s);
}

struct reader {
    unit u;
    walk w;
    int depth = 0;
    bool starts = true;                        // a statement begins here
    std::vector<int> blocks;                   // the depths at which an `export {' stands

    explicit reader(std::string text) : u{ .source = text, .blanked = text }, w(u.source) {}

    // The words from here to the `;', which are blanked with what stands before them from `from'.
    std::string said(std::size_t from) {
        const auto begin = w.begin();
        while (!w.over() && w.here() != ";") w.next();
        const auto text = trimmed(std::string_view(u.source).substr(begin, w.begin() - begin));
        blank(u.blanked, from, w.end());
        return text;
    }
    // `module' at the beginning of a statement. False where nothing more is of the interface.
    bool of_module(std::size_t from, bool exports) {
        w.next();
        if (w.here() == ";" && !exports) { blank(u.blanked, from, w.end()); u.fragment = w.end(); return true; }
        if (w.here() == ":") { u.ends = from; blank(u.blanked, from, u.blanked.size()); return false; }
        auto name = said(from);
        if (const auto attribute = name.find("[["); attribute != std::string::npos) name = trimmed(name.substr(0, attribute));
        const auto colon = name.find(':');
        u.module = trimmed(name.substr(0, colon));
        if (colon != std::string::npos) u.partition = trimmed(name.substr(colon + 1));
        u.begins = from;
        return true;
    }
    // Another package's module stays imported where that is written: the preprocessor may have a say in it.
    void of_import(std::size_t from) {
        const auto word = w.begin();
        blank(u.blanked, from, word);
        w.next();
        const auto name = w.begin();
        while (!w.over() && w.here() != ";") w.next();
        u.imports.push_back({ trimmed(std::string_view(u.source).substr(name, w.begin() - name)), word, w.end() });
    }

    std::expected<unit, std::string> read() {
        for (; !w.over(); w.next()) {
            const auto from = w.begin();
            const auto word = std::string(w.word());
            if (word == "export") {
                w.next();
                if (w.word() == "module" && depth == 0) { if (!of_module(from, true)) break; starts = true; continue; }
                if (w.word() == "import" && depth == 0) { of_import(from); starts = true; continue; }
                blank(u.blanked, from, from + 6);
                u.exports.push_back({ from, w.begin(), extent(w) });
                if (w.here() == "{") { blank(u.blanked, w.begin(), w.end()); blocks.push_back(depth++); starts = true; continue; }
            } else if (depth == 0 && starts && word == "module") { if (!of_module(from, false)) break; starts = true; continue; }
            else if (depth == 0 && starts && word == "import") { of_import(from); starts = true; continue; }
            const auto t = w.here();
            if (t == "{") ++depth;
            if (t == "}") {
                --depth;
                if (!blocks.empty() && blocks.back() == depth) { blocks.pop_back(); blank(u.blanked, w.begin(), w.end()); }
            }
            starts = t == ";" || t == "{" || t == "}";
        }
        if (u.module.empty()) return std::unexpected("it is no unit of a module");
        return std::move(u);
    }
};

bool included(std::string_view name) { return name == "std" || name == "std.compat" || name.starts_with("<") || name.starts_with("\""); }

// Every header of the C++ library that this one has.
std::string standard_headers() {
    std::string out;
    for (const std::string_view h : { "algorithm", "any", "array", "atomic", "barrier", "bit", "bitset", "charconv", "chrono", "compare", "complex", "concepts", "condition_variable", "coroutine", "deque", "exception",
                                      "execution", "expected", "filesystem", "flat_map", "flat_set", "format", "forward_list", "fstream", "functional", "future", "generator", "initializer_list", "iomanip", "ios", "iosfwd",
                                      "iostream", "istream", "iterator", "latch", "limits", "list", "locale", "map", "mdspan", "memory", "memory_resource", "mutex", "new", "numbers", "numeric", "optional", "ostream", "print",
                                      "queue", "random", "ranges", "ratio", "regex", "scoped_allocator", "semaphore", "set", "shared_mutex", "source_location", "span", "spanstream", "sstream", "stack", "stacktrace",
                                      "stdexcept", "stdfloat", "stop_token", "streambuf", "string", "string_view", "syncstream", "system_error", "thread", "tuple", "type_traits", "typeindex", "typeinfo", "unordered_map",
                                      "unordered_set", "utility", "valarray", "variant", "vector", "version", "cassert", "cctype", "cerrno", "cfenv", "cfloat", "cinttypes", "climits", "clocale", "cmath", "csetjmp", "csignal",
                                      "cstdarg", "cstddef", "cstdint", "cstdio", "cstdlib", "cstring", "ctime", "cuchar", "cwchar", "cwctype" })
        out += std::format("#if __has_include(<{0}>)\n#include <{0}>\n#endif\n", h);
    return out;
}

}  // namespace

std::expected<unit, std::string> unit_of(std::string text) {
    reader r(std::move(text));
    return r.read();
}

std::expected<void, std::string> in_order(std::vector<unit>& all) {
    std::vector<unit> out;
    const auto among = [](const std::vector<unit>& list, const std::string& name) { return std::ranges::any_of(list, [&](const unit& u) { return u.name() == name; }); };
    while (!all.empty()) {
        const auto ready = std::ranges::find_if(all, [&](const unit& u) {
            return std::ranges::none_of(u.imports, [&](const auto& i) { return among(all, u.whole(i)); });
        });
        if (ready == all.end()) return std::unexpected(std::format("`{}' is imported by what it imports", all.front().name()));
        for (const auto& i : ready->imports) {
            const bool own = among(out, ready->whole(i));
            if (i.name.starts_with(":") && !own) return std::unexpected(std::format("`{}' imports `{}', which the package does not publish", ready->name(), i.name));
            if (own || included(i.name)) blank(ready->blanked, i.begin, i.end);
        }
        out.push_back(std::move(*ready));
        all.erase(ready);
    }
    all = std::move(out);
    return {};
}

std::string included_by(const std::vector<unit>& all) {
    std::set<std::string> asked;
    for (const auto& u : all) for (const auto& i : u.imports) if (included(i.name)) asked.insert(i.name);
    std::string out;
    if (asked.erase("std") + asked.erase("std.compat")) out += standard_headers();
    for (const auto& h : asked) out += std::format("#include {}\n", h);
    return out;
}

}  // namespace okb

// The text of C and C++ headers: its tokens, the branches a preprocessor chose of
// it, and changes made to it where they stand.
//
// The header an interface gives a program is the library's own, changed at the
// places the boundary needs and nowhere else: its comments, constants, macros and
// default arguments are the author's. A place is an offset into the header as the
// library has it, which is how the compiler states one, so every change is made
// against that text and applied at once.
export module openkal.interface.text;

import std;

export namespace okb {

struct token {
    enum kind_t { word, number, quoted, mark, comment, blank, line } kind = blank;
    std::size_t at = 0, size = 0;
    std::size_t end() const { return at + size; }
};

// The whole of `text', in order; the tokens join to it again.
std::vector<token> tokens_of(std::string_view text);

// A line of the preprocessor's, with the lines that continue it.
struct directive {
    std::string name;                  // `include', `define', `if'
    std::size_t begin = 0, end = 0;    // from the line's beginning to the next line's
    std::size_t rest = 0;              // where what follows the name begins
};

std::vector<directive> directives_of(std::string_view text, const std::vector<token>& tokens);

// What `#if' to `#endif' chooses among. The branches are numbered through the
// file, and `within' is the branch the choice stands in, or -1.
struct branch { int number = 0; std::size_t begin = 0, end = 0; };
struct choice {
    int within = -1;
    std::size_t begin = 0, end = 0;    // the lines of `#if' and `#endif' included
    std::vector<branch> branches;
    std::string conditions;            // what its lines ask, one after the other
    bool guard = false;                // the whole file, read once
};

std::vector<choice> choices_of(std::string_view text, const std::vector<directive>& lines);

// Changes to one text. Where one is within another, the larger is made.
class changes {
public:
    void replace(std::size_t begin, std::size_t end, std::string with) { made.push_back({ begin, end, std::move(with) }); }
    void remove(std::size_t begin, std::size_t end) { replace(begin, end, {}); }
    void insert(std::size_t at, std::string text) { replace(at, at, std::move(text)); }
    bool removed(std::size_t at) const;   // within a change that leaves nothing
    std::string applied(std::string_view text) const;

private:
    struct change { std::size_t begin, end; std::string with; };
    std::vector<change> made;
};

// Leaves of each choice the branch that was chosen, `count' being how often a
// branch was, and -1 how often the file was read. A choice that fell out
// differently from one reading to another stays, as does the guard of the file,
// and one that asks whether the language is C++ where `ask_language' holds: the
// header of a C library is read as C here and by programs of either.
void settle(const std::vector<choice>& choices, const std::function<int(int)>& count, bool ask_language, changes& into);

// THE WIDTHS OF AN IMAGE. `long' has 64 bits in an image and in a program of Linux
// or macOS, and 32 in one of Windows; `wchar_t' has 32, and 16 there. Where a text
// states one of them --- in its own words, or by a name of `longs', the system's
// for a `long' --- the text says a name instead that has the image's width everywhere,
// and is the same type where the widths are. The parts `kept' stay as they are written.
// Whether anything was changed.
using part = std::pair<std::size_t, std::size_t>;
bool write_widths(std::string_view text, const std::vector<token>& tokens, const std::map<std::string, std::string>& longs, changes& into, const std::vector<part>& kept = {});
std::string with_widths(std::string_view text, const std::map<std::string, std::string>& longs);

// The definition of those names, for the head of a header that says them.
std::string_view width_names();

// A word of the text at `at', or empty.
std::string_view word_at(std::string_view text, const token& t);

// Where the statement that begins at `from' ends: after its `;', or the text's end.
std::size_t statement_end(std::string_view text, const std::vector<token>& tokens, std::size_t from);

// `text' as a literal of C.
std::string c_string(std::string_view text);

// Whether the compiler builds for one of `systems', as `#if' asks it.
std::string on_one_of(const std::vector<std::string>& systems);

}  // namespace okb

module :private;

namespace okb {
namespace {

bool letter(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '$' || static_cast<unsigned char>(c) >= 0x80; }
bool digit(char c) { return std::isdigit(static_cast<unsigned char>(c)); }

// Reads one token at a time; what is not closed ends with the text.
struct lexer {
    std::string_view t;
    std::size_t at = 0;

    char look(std::size_t ahead = 0) const { return at + ahead < t.size() ? t[at + ahead] : '\0'; }
    // A line that goes on after a backslash.
    std::size_t continued() const {
        if (look() != '\\') return 0;
        if (look(1) == '\n') return 2;
        return look(1) == '\r' && look(2) == '\n' ? 3 : 0;
    }
    void to_line_end() {
        while (at < t.size() && t[at] != '\n') { const auto n = continued(); at += n ? n : 1; }
        if (at > 0 && at < t.size() && t[at - 1] == '\r') --at;
    }
    void quoted(char by) {
        for (++at; at < t.size() && t[at] != by && t[at] != '\n'; ++at)
            if (t[at] == '\\') ++at;
        if (at < t.size() && t[at] == by) ++at;
        at = std::min(at, t.size());
    }
    void raw() {   // at the `"' of R"x( ... )x"
        const auto open = t.find('(', at);
        if (open == std::string_view::npos) { at = t.size(); return; }
        const auto close = std::format("){}\"", t.substr(at + 1, open - at - 1));
        const auto end = t.find(close, open);
        at = end == std::string_view::npos ? t.size() : end + close.size();
    }

    token::kind_t next() {
        const char c = look();
        if (c == '\n' || (c == '\r' && look(1) == '\n')) { at += c == '\r' ? 2 : 1; return token::line; }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\v' || c == '\f' || continued()) {
            for (std::size_t n; at < t.size(); at += n)
                if (n = continued(); !n) { if (t[at] != ' ' && t[at] != '\t' && t[at] != '\v' && t[at] != '\f' && !(t[at] == '\r' && look(1) != '\n')) break; n = 1; }
            return token::blank;
        }
        if (c == '/' && look(1) == '/') { to_line_end(); return token::comment; }
        if (c == '/' && look(1) == '*') {
            const auto end = t.find("*/", at + 2);
            at = end == std::string_view::npos ? t.size() : end + 2;
            return token::comment;
        }
        if (letter(c)) {
            const auto from = at;
            while (at < t.size() && (letter(t[at]) || digit(t[at]))) ++at;
            const auto w = t.substr(from, at - from);
            if (look() == '"' && (w == "R" || w == "LR" || w == "uR" || w == "UR" || w == "u8R")) { raw(); return token::quoted; }
            return token::word;
        }
        if (digit(c) || (c == '.' && digit(look(1)))) {
            for (++at; at < t.size(); ++at) {
                const char p = t[at - 1], n = t[at];
                const bool sign = (n == '+' || n == '-') && (p == 'e' || p == 'E' || p == 'p' || p == 'P');
                if (!letter(n) && !digit(n) && n != '.' && n != '\'' && !sign) break;
            }
            return token::number;
        }
        if (c == '"' || c == '\'') { quoted(c); return token::quoted; }
        ++at;
        return token::mark;
    }
};

}  // namespace

std::vector<token> tokens_of(std::string_view text) {
    std::vector<token> out;
    for (lexer l{ text }; l.at < text.size();) {
        const auto from = l.at;
        const auto kind = l.next();
        out.push_back({ kind, from, l.at - from });
    }
    return out;
}

std::string_view word_at(std::string_view text, const token& t) {
    return t.kind == token::word ? text.substr(t.at, t.size) : std::string_view{};
}

std::vector<directive> directives_of(std::string_view text, const std::vector<token>& tokens) {
    std::vector<directive> out;
    bool begins = true;             // nothing but blanks and comments on this line yet
    std::size_t line = 0;           // where the line begins
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const auto& t = tokens[i];
        if (t.kind == token::line) { begins = true; line = t.end(); continue; }
        if (t.kind == token::blank || t.kind == token::comment) continue;
        if (!begins || t.kind != token::mark || text[t.at] != '#') { begins = false; continue; }
        directive d;
        d.begin = line;
        auto k = i + 1;
        while (k < tokens.size() && (tokens[k].kind == token::blank || tokens[k].kind == token::comment)) ++k;
        d.name = k < tokens.size() ? std::string(word_at(text, tokens[k])) : std::string();
        d.rest = d.name.empty() ? t.end() : tokens[k].end();
        while (k < tokens.size() && tokens[k].kind != token::line) ++k;
        d.end = k < tokens.size() ? tokens[k].end() : text.size();
        out.push_back(std::move(d));
        begins = true;
        line = out.back().end;
        i = k;
    }
    return out;
}

std::vector<choice> choices_of(std::string_view text, const std::vector<directive>& lines) {
    std::vector<choice> out;
    std::vector<std::size_t> open;      // the choices not ended yet
    int number = 0;
    const auto begins = [&](choice& c, const directive& d) {
        c.branches.push_back({ number++, d.end, d.end });
        c.conditions += std::format("{} {}\n", d.name, text.substr(d.rest, d.end - d.rest));
    };
    for (const auto& d : lines) {
        if (d.name.starts_with("if")) {
            choice c;
            c.within = open.empty() ? -1 : out[open.back()].branches.back().number;
            c.begin = d.begin;
            begins(c, d);
            open.push_back(out.size());
            out.push_back(std::move(c));
        } else if (d.name.starts_with("el") && !open.empty()) {
            auto& c = out[open.back()];
            c.branches.back().end = d.begin;
            begins(c, d);
        } else if (d.name == "endif" && !open.empty()) {
            auto& c = out[open.back()];
            c.branches.back().end = d.begin;
            c.end = d.end;
            open.pop_back();
        }
    }
    for (const auto i : open) { out[i].end = text.size(); out[i].branches.back().end = text.size(); }
    // `#ifndef X' and `#define X' around all there is. A choice of one branch.
    if (lines.size() < 3 || out.empty()) return out;
    auto& first = out.front();
    const auto name = [&](const directive& d) {
        const auto rest = text.substr(d.rest, d.end - d.rest);
        for (const auto& t : tokens_of(rest)) if (t.kind == token::word && rest.substr(t.at, t.size) != "defined") return std::string(rest.substr(t.at, t.size));
        return std::string();
    };
    const auto said = [&](std::size_t from, std::size_t to) {
        const auto part = text.substr(from, to - from);
        return std::ranges::any_of(tokens_of(part), [](const token& t) { return t.kind != token::comment && t.kind != token::blank && t.kind != token::line; });
    };
    const bool asks = lines[0].name == "ifndef" || (lines[0].name == "if" && text.substr(lines[0].rest, lines[0].end - lines[0].rest).contains('!'));
    first.guard = first.begin == lines[0].begin && first.branches.size() == 1 && asks && lines[1].name == "define"
                  && name(lines[0]) == name(lines[1]) && !said(0, first.begin) && !said(first.end, text.size());
    return out;
}

bool changes::removed(std::size_t at) const {
    return std::ranges::any_of(made, [&](const change& c) { return c.with.empty() && c.begin <= at && at < c.end; });
}

std::string changes::applied(std::string_view text) const {
    auto order = made;
    std::ranges::stable_sort(order, [](const change& a, const change& b) {
        return a.begin != b.begin ? a.begin < b.begin : a.end == a.begin ? b.end != b.begin : b.end != b.begin && a.end > b.end;
    });
    std::string out;
    std::size_t at = 0;
    for (const auto& c : order) {
        if (c.begin < at) continue;
        out += text.substr(at, c.begin - at);
        out += c.with;
        at = c.end;
    }
    out += text.substr(std::min(at, text.size()));
    return out;
}

void settle(const std::vector<choice>& choices, const std::function<int(int)>& count, bool ask_language, changes& into) {
    for (const auto& c : choices) {
        const int reached = count(c.within);
        if (c.guard || reached == 0 || (ask_language && c.conditions.contains("__cplusplus"))) continue;
        int chosen = 0;
        const branch* one = nullptr;
        for (const auto& b : c.branches) {
            const int n = count(b.number);
            chosen += n;
            if (n == reached) one = &b;
        }
        if (chosen == 0) into.remove(c.begin, c.end);
        if (!one || chosen != reached) continue;
        into.remove(c.begin, one->begin);
        into.remove(one->end, c.end);
    }
}

namespace {

// The words that together say one integer type, and what stands between them.
struct run {
    int longs = 0, others = 0;       // `others': what makes it no `long' (double, short, char)
    bool is_unsigned = false;
    std::vector<token> parts;        // the words that are replaced: not `const', not `volatile'
    std::size_t next = 0;            // the first token after the run
};

run run_at(std::string_view text, const std::vector<token>& tokens, std::size_t i) {
    static const std::set<std::string_view> plain = { "long", "int", "signed", "unsigned", "double", "short", "char", "__signed__" };
    run r;
    r.next = i;
    for (; i < tokens.size(); ++i) {
        const auto& t = tokens[i];
        if (t.kind == token::blank || t.kind == token::comment || t.kind == token::line) continue;
        const auto w = word_at(text, t);
        if (w == "const" || w == "volatile") continue;
        if (!plain.contains(w)) break;
        r.longs += w == "long";
        r.others += w == "double" || w == "short" || w == "char";
        r.is_unsigned |= w == "unsigned";
        r.parts.push_back(t);
        r.next = i + 1;
    }
    return r;
}

}  // namespace

bool write_widths(std::string_view text, const std::vector<token>& tokens, const std::map<std::string, std::string>& longs, changes& into, const std::vector<part>& kept) {
    bool any = false;
    const auto lines = directives_of(text, tokens);
    std::size_t line = 0;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const auto& t = tokens[i];
        // Of the preprocessor's lines only a definition states types.
        while (line < lines.size() && lines[line].end <= t.at) ++line;
        if (line < lines.size() && t.at >= lines[line].begin && lines[line].name != "define") continue;
        if (t.kind != token::word || std::ranges::any_of(kept, [&](const part& p) { return p.first <= t.at && t.at < p.second; })) continue;
        const auto w = word_at(text, t);
        if (const auto known = longs.find(std::string(w)); known != longs.end()) {
            into.replace(t.at, t.end(), known->second);
            any = true;
            continue;
        }
        const auto r = run_at(text, tokens, i);
        if (r.parts.empty()) continue;
        i = r.next - 1;
        if (r.longs != 1 || r.others) continue;
        into.replace(r.parts.front().at, r.parts.front().end(), r.is_unsigned ? "okb_ulong" : "okb_long");
        for (std::size_t k = 1; k < r.parts.size(); ++k) {
            auto from = r.parts[k].at;
            while (from > 0 && text[from - 1] == ' ') --from;
            into.remove(from, r.parts[k].end());
        }
        any = true;
    }
    return any;
}

std::string with_widths(std::string_view text, const std::map<std::string, std::string>& longs) {
    changes c;
    write_widths(text, tokens_of(text), longs, c);
    return c.applied(text);
}

std::string_view width_names() {
    return "#ifndef OPENKAL_BIND_WIDTHS_1\n"
           "#define OPENKAL_BIND_WIDTHS_1\n"
           "/* The widths the library was built with, where this system has others. */\n"
           "#include <stddef.h>\n"
           "#include <stdint.h>\n"
           "#ifdef _WIN32\n"
           "typedef int64_t  okb_long;\n"
           "typedef uint64_t okb_ulong;\n"
           "typedef int32_t  okb_wchar;\n"
           "#else\n"
           "typedef long          okb_long;\n"
           "typedef unsigned long okb_ulong;\n"
           "typedef wchar_t       okb_wchar;\n"
           "#endif\n"
           "#endif\n";
}

std::size_t statement_end(std::string_view text, const std::vector<token>& tokens, std::size_t from) {
    int depth = 0;
    for (const auto& t : tokens) {
        if (t.at < from || t.kind != token::mark) continue;
        const char c = text[t.at];
        if (c == '(' || c == '[' || c == '{') ++depth;
        if (c == ')' || c == ']' || c == '}') --depth;
        if (c == ';' && depth == 0) return t.end();
    }
    return text.size();
}

std::string c_string(std::string_view s) {
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c >= ' ' && c < 127) out += c;
        else out += std::format("\\{:03o}", static_cast<unsigned char>(c));
    }
    return out + '"';
}

std::string on_one_of(const std::vector<std::string>& systems) {
    std::string out;
    for (const auto& s : systems) out += std::format("{}defined({})", out.empty() ? "" : " || ", s == "windows" ? "_WIN32" : s == "macos" ? "__APPLE__" : "__linux__");
    return out;
}

}  // namespace okb

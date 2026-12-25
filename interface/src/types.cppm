// A type as the compiler writes one --- `const char *', `int (*)(void *, int, char
// **)' --- taken apart, so that a rule can ask what it is made of, and written
// again with a name in it or without.
export module openkal.interface.types;

import std;

export namespace okb {

struct type {
    enum kind_t { plain, pointer, reference, array, function } kind = plain;
    std::string words;          // plain: its own words, without the qualifiers: `unsigned int', `struct point'
    std::string qualifiers;     // `const', `volatile const', `restrict'; of a reference `&' or `&&'
    std::vector<type> of;       // what it points to or holds; of a function its result, then its parameters
    std::string bound;          // an array's
    bool variadic = false;      // a function's, with `prototyped': `int ()' in C has no prototype
    bool prototyped = true;

    bool is(std::string_view w) const { return kind == plain && words == w; }
    bool is_void() const { return is("void"); }
    bool is_const() const { return qualifiers.contains("const"); }
    bool to_function() const { return kind == pointer && of[0].kind == function; }
};

// Nothing for a text that is no type, or one of a form that is not read here.
std::optional<type> type_of(std::string_view text);

// The type, declaring `name' where one is given: `int (*visit)(void *)'.
std::string written(const type& t, std::string name = {});

}  // namespace okb

module :private;

namespace okb {
namespace {

std::string trimmed(std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return std::string(s);
}

// Where the bracket at `at' closes, or npos.
std::size_t closing(std::string_view s, std::size_t at) {
    int depth = 0;
    for (; at < s.size(); ++at) {
        if (s[at] == '(' || s[at] == '[' || s[at] == '{') ++depth;
        if ((s[at] == ')' || s[at] == ']' || s[at] == '}') && --depth == 0) return at;
    }
    return std::string_view::npos;
}

// The parts of a list between the commas that belong to it.
std::vector<std::string> parts_of(std::string_view s) {
    std::vector<std::string> out;
    int depth = 0;
    std::size_t from = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '(' || c == '[' || c == '{' || c == '<') ++depth;
        if (c == ')' || c == ']' || c == '}' || (c == '>' && (i == 0 || s[i - 1] != '-'))) --depth;
        if (c == ',' && depth == 0) { out.push_back(trimmed(s.substr(from, i - from))); from = i + 1; }
    }
    if (const auto last = trimmed(s.substr(from)); !last.empty()) out.push_back(last);
    return out;
}

constexpr std::string_view qualifier_words[] = { "const", "volatile", "restrict", "__restrict", "__restrict__", "_Nonnull", "_Nullable", "_Null_unspecified" };

struct reader {
    std::string_view s;
    std::size_t at = 0;

    void blanks() { while (at < s.size() && s[at] == ' ') ++at; }
    char look() { blanks(); return at < s.size() ? s[at] : '\0'; }
    std::string word() {
        blanks();
        const auto from = at;
        while (at < s.size() && (std::isalnum(static_cast<unsigned char>(s[at])) || s[at] == '_')) ++at;
        return std::string(s.substr(from, at - from));
    }
    // The qualifiers here, joined; a word that is none is left.
    std::string qualified() {
        std::string out;
        for (;;) {
            const auto from = at;
            const auto w = word();
            if (!std::ranges::contains(qualifier_words, w)) { at = from; return out; }
            if (w.starts_with("_N")) continue;     // says nothing of the type
            if (!out.empty()) out += ' ';
            out += w.starts_with("__") ? "restrict" : w;
        }
    }

    std::optional<type> whole() {
        type base;
        // The words before the first mark that builds on them; a template's arguments are among them.
        int depth = 0;
        std::string words;
        while (at < s.size()) {
            const char c = s[at];
            if (depth == 0 && (c == '*' || c == '&' || c == '(' || c == '[')) {
                // `(unnamed struct at ...)' and `(lambda at ...)' are names.
                if (c != '(' || !(s.substr(at).starts_with("(unnamed ") || s.substr(at).starts_with("(anonymous ") || s.substr(at).starts_with("(lambda "))) break;
                const auto end = closing(s, at);
                if (end == std::string_view::npos) return std::nullopt;
                words += s.substr(at, end + 1 - at);
                at = end + 1;
                continue;
            }
            if (c == '<') ++depth;
            if (c == '>') --depth;
            if (depth == 0 && (std::isalpha(static_cast<unsigned char>(c)) || c == '_') && (words.empty() || words.back() == ' ')) {
                const auto from = at;
                const auto w = word();
                if (std::ranges::contains(qualifier_words, w)) {
                    if (!w.starts_with("_N")) base.qualifiers += (base.qualifiers.empty() ? "" : " ") + w;
                } else words += s.substr(from, at - from);
                continue;
            }
            if (c != ' ' || (!words.empty() && words.back() != ' ')) words += c;
            ++at;
        }
        base.words = trimmed(words);
        if (base.words.empty()) return std::nullopt;
        auto out = declared(std::move(base));
        blanks();
        return at == s.size() ? out : std::nullopt;
    }

    // What is built on `base' from here on.
    std::optional<type> declared(type base) {
        while (look() == '*' || look() == '&') {
            type outer;
            if (s[at] == '*') { outer.kind = type::pointer; ++at; outer.of.push_back(std::move(base)); outer.qualifiers = qualified(); }
            else {
                outer.kind = type::reference;
                outer.qualifiers = "&";
                if (++at < s.size() && s[at] == '&') { outer.qualifiers = "&&"; ++at; }
                outer.of.push_back(std::move(base));
            }
            base = std::move(outer);
        }
        // `(*' groups what is built; any other `(' begins parameters.
        std::string_view inner;
        if (look() == '(' && groups()) {
            const auto end = closing(s, at);
            if (end == std::string_view::npos) return std::nullopt;
            inner = s.substr(at + 1, end - at - 1);
            at = end + 1;
        }
        auto suffixed = followed(std::move(base));
        if (!suffixed || inner.empty()) return suffixed;
        reader within{ inner };
        auto out = within.declared(std::move(*suffixed));
        within.blanks();
        return within.at == inner.size() ? out : std::nullopt;
    }
    bool groups() const {
        auto k = at + 1;
        while (k < s.size() && s[k] == ' ') ++k;
        return k < s.size() && (s[k] == '*' || s[k] == '&' || s[k] == '(' || s[k] == '[');
    }

    // The parameters and the bounds that follow, the nearest applied last.
    std::optional<type> followed(type base) {
        const char c = look();
        if (c != '(' && c != '[') return base;
        const auto end = closing(s, at);
        if (end == std::string_view::npos) return std::nullopt;
        const auto held = s.substr(at + 1, end - at - 1);
        at = end + 1;
        type outer;
        if (c == '(') {
            qualified();                                            // of a member function
            if (const auto from = at; word() != "noexcept") at = from;
        }
        auto rest = followed(std::move(base));
        if (!rest) return std::nullopt;
        outer.of.push_back(std::move(*rest));
        if (c == '[') { outer.kind = type::array; outer.bound = trimmed(held); return outer; }
        outer.kind = type::function;
        const auto parameters = parts_of(held);
        outer.prototyped = !parameters.empty();
        for (const auto& p : parameters) {
            if (p == "...") { outer.variadic = true; continue; }
            if (p == "void") continue;
            auto one = type_of(p);
            if (!one) return std::nullopt;
            outer.of.push_back(std::move(*one));
        }
        return outer;
    }
};

}  // namespace

std::optional<type> type_of(std::string_view text) { return reader{ text }.whole(); }

std::string written(const type& t, std::string name) {
    switch (t.kind) {
        case type::plain:
            return (t.qualifiers.empty() ? "" : t.qualifiers + " ") + t.words + (name.empty() || name.starts_with('*') ? "" : " ") + (name.starts_with('*') ? " " : "") + name;
        case type::pointer: {
            auto mark = "*" + (t.qualifiers.empty() ? "" : t.qualifiers + (name.empty() ? "" : " ")) + name;
            return written(t.of[0], t.of[0].kind == type::function || t.of[0].kind == type::array ? "(" + mark + ")" : mark);
        }
        case type::reference: {
            auto mark = t.qualifiers + name;
            return written(t.of[0], t.of[0].kind == type::function || t.of[0].kind == type::array ? "(" + mark + ")" : mark);
        }
        case type::array: return written(t.of[0], name + "[" + t.bound + "]");
        case type::function: {
            std::string list;
            for (std::size_t i = 1; i < t.of.size(); ++i) list += (i > 1 ? ", " : "") + written(t.of[i]);
            if (t.variadic) list += list.empty() ? "..." : ", ...";
            if (list.empty() && t.prototyped) list = "void";
            return written(t.of[0], name + "(" + list + ")");
        }
    }
    return {};
}

}  // namespace okb

// THE C INTERFACE OF AN IMAGE for a program of the system: the library's headers
// with what the boundary needs changed in them, and a C source that defines their
// functions, each a call of the image's (docs/interface.md).
//
// A function is passed on under its own name, by the types it is declared with. What
// cannot be --- a file descriptor, whose number is of one side's C library --- is
// said, with its place and the systems it holds for, and nothing is passed on that
// would do another thing there.
export module openkal.interface.c;

import std;
import openkal.interface.image;
import openkal.interface.reader;
import openkal.interface.result;

export namespace okb {

struct c_question {
    std::string package;                  // `compat.zlib', for messages
    std::string stem;                     // `zlib', the source's name
    const question* asked = nullptr;
    const std::vector<image>* images = nullptr;      // the library's of each architecture
    const std::vector<std::set<std::string>>* native = nullptr;   // what the library offers where it is built for a system
    const settings* stated = nullptr;
    bool as_written = false;              // the program reads the library's own header, unchanged
};

std::expected<product, std::string> c_interface(const c_question& q);

}  // namespace okb

module :private;

import openkal.interface.text;
import openkal.interface.types;
import openkal.interface.support;

namespace okb {
namespace {

const std::vector<std::string> kWindows = { "windows" };
const std::vector<std::string> kWindowsAndMacos = { "macos", "windows" };

// Types of the system that are the same bytes in an image and in a program of the
// systems named; a structure of a C library that is none of them is on none.
const std::map<std::string, std::vector<std::string>>& differing() {
    static const std::map<std::string, std::vector<std::string>> table = {
        { "struct tm", kWindows }, { "struct timespec", kWindows }, { "struct iovec", kWindows },
        { "struct timeval", kWindowsAndMacos }, { "struct in_addr", {} }, { "struct in6_addr", {} },
        { "div_t", {} }, { "lldiv_t", {} }, { "ldiv_t", kWindows },
    };
    return table;
}

// Names of the system for a `long' whose width is the same wherever 64 bits are.
bool of_fixed_width(std::string_view name) {
    static const std::set<std::string_view> fixed = {
        "size_t", "ptrdiff_t", "intptr_t", "uintptr_t", "int64_t", "uint64_t", "int_least64_t", "uint_least64_t",
        "int_fast64_t", "uint_fast64_t", "intmax_t", "uintmax_t", "time_t",
    };
    return fixed.contains(name);
}

bool built_in(std::string_view w) {
    static const std::set<std::string_view> words = {
        "void", "char", "short", "int", "long", "float", "double", "signed", "unsigned", "_Bool", "bool", "struct", "union",
        "enum", "const", "volatile", "restrict", "_Complex", "_Atomic", "__int128",
    };
    return words.contains(w);
}

bool narrow(std::string_view w) {
    return w == "_Bool" || w == "bool" || w == "char" || w == "signed char" || w == "unsigned char" || w == "short" || w == "unsigned short";
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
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

// How a value is passed on.
struct passage {
    enum kind_t { plain, callback, list, lent } kind = plain;
    int number = 0;                       // of the callback's type, or of the structure
};

struct callback { type function; std::string text; bool widens = false; };   // `widens': a narrow parameter
struct lent { std::string record; std::vector<std::pair<std::string, int>> fields; };

struct function {
    const node* declared = nullptr;
    type shape;
    std::vector<std::string> names;       // of its parameters
    std::vector<passage> passages;
    const function* listed = nullptr;     // of `...': the same with a list of arguments
    int words = 0;                        // of `...': how many words may follow
    bool formatted = false;               // of `...': its last parameter says what follows, as printf's does
};

struct c_side {
    const c_question& q;
    reading r;
    std::map<std::string, type> aliases;                    // the library's typedefs
    std::map<std::string, const node*> records;             // `struct point', and a typedef's name where it has no other
    std::map<std::string, type> system;                     // names of the C library -> what they stand for
    std::set<std::string> others;                           // structures the C library's headers define
    std::map<std::string, std::string> longs;               // of these, those that are a `long' of the image
    std::map<std::string, std::vector<const node*>> functions, variables;   // each declaration, the first first
    std::vector<std::pair<place, absence>> missing;
    std::map<const node*, absence> marked;                  // declarations the program's header says are not there
    std::vector<callback> callbacks;
    std::vector<lent> lents;
    std::vector<function> passed;                           // in the order of the headers

    // --- what is declared ---------------------------------------------------------

    std::map<std::string, const node*> by_id;               // the structures, by the compiler's names for them

    // A structure, and those defined within it.
    void structure(const node& n) {
        if (!n.has("completeDefinition")) return;
        by_id.emplace(n.id, &n);
        if (!n.name.empty()) records[n.fact("tagUsed") + " " + n.name] = &n;
        for (const auto& i : n.inner) if (i.is("RecordDecl")) structure(i);
    }
    void gather(const std::vector<node>& nodes) {
        for (const auto& n : nodes) {
            if (n.is("LinkageSpecDecl")) { gather(n.inner); continue; }
            if (n.at.header < 0) continue;
            if (n.is("RecordDecl")) structure(n);
            else if (n.is("TypedefDecl")) {
                auto t = parsed(n.type);
                if (!t) continue;
                // `typedef struct { ... } point;': the structure has the typedef's name alone.
                if (t->kind == type::plain && t->words == n.name)
                    for (const auto& i : n.inner) if (const auto rec = by_id.find(named_record(i)); rec != by_id.end()) records.emplace(n.name, rec->second);
                aliases.insert_or_assign(n.name, std::move(*t));
            } else if (n.is("FunctionDecl")) {
                if (n.fact("storageClass") != "static" && !n.has("inline")) functions[n.name].push_back(&n);
            } else if (n.is("VarDecl")) {
                if (n.fact("storageClass") != "static") variables[n.name].push_back(&n);
            }
        }
    }
    static std::string named_record(const node& n) {
        if (n.is("RecordType")) return n.refers;
        for (const auto& i : n.inner) if (auto id = named_record(i); !id.empty()) return id;
        return {};
    }

    // A type of a declaration. A list of arguments is an array on x86-64, which a
    // parameter of a function is the address of; it is a list to a program all the same.
    static std::optional<type> parsed(const std::string& text) {
        auto t = type_of(text);
        if (t) name_lists(*t);
        return t;
    }
    static void name_lists(type& t) {
        if (t.kind == type::pointer && t.of[0].is("struct __va_list_tag")) { t = type{}; t.words = "va_list"; return; }
        for (auto& part : t.of) name_lists(part);
    }

    // Every name the declarations take from the C library, and what it stands for.
    std::expected<void, std::string> ask_the_system() {
        std::set<std::string> names;
        const auto names_of = [&](std::string_view text) {
            for (const auto& t : tokens_of(text)) {
                const std::string w(word_at(text, t));
                if (!w.empty() && !built_in(w) && !aliases.contains(w) && !records.contains(w)) names.insert(w);
            }
        };
        for (const auto& [name, all] : functions) for (const auto* n : all) names_of(n->type);
        for (const auto& [name, all] : variables) for (const auto* n : all) names_of(n->type);
        for (const auto& [name, t] : aliases) names_of(written(t));
        for (const auto& [name, rec] : records) for (const auto& f : rec->inner) if (f.is("FieldDecl")) names_of(f.type);
        std::string unit;
        int i = 0;
        for (const auto& n : names) unit += std::format("extern {} okb_t_{};\n", n, i++);
        int k = 0;
        for (const auto& n : names) unit += std::format("enum {{ okb_s_{} = (int)sizeof(struct {}) }};\n", k++, n);
        const auto answers = probed(*q.asked, r, unit);
        if (!answers) return std::unexpected(answers.error());
        i = 0;
        for (const auto& n : names) {
            if (const auto a = answers->find(std::format("okb_s_{}", i)); a != answers->end() && !value_in(a->second).empty()) others.insert("struct " + n);
            const auto a = answers->find(std::format("okb_t_{}", i++));
            if (a == answers->end()) continue;
            if (auto t = type_of(a->second.desugared)) system.emplace(n, std::move(*t));
            if (n == "wchar_t") longs.emplace(n, "okb_wchar");
            else if (!of_fixed_width(n) && (a->second.desugared == "long" || a->second.desugared == "unsigned long"))
                longs.emplace(n, a->second.desugared == "long" ? "okb_long" : "okb_ulong");
        }
        return {};
    }

    // What a type stands for, as far as its outermost form; a name whose width is the
    // same on every system stays, unless all of it is asked for.
    type stands_for(type t, bool whole = false) const {
        for (int guard = 0; guard < 32 && t.kind == type::plain && (whole || !of_fixed_width(t.words)); ++guard) {
            const auto own = aliases.find(t.words);
            const auto other = system.find(t.words);
            if (records.contains(t.words) || (own == aliases.end() && other == system.end())) break;
            auto next = own != aliases.end() ? own->second : other->second;
            if (next.kind == type::plain && next.words == t.words) break;
            if (!t.qualifiers.empty()) next.qualifiers += (next.qualifiers.empty() ? "" : " ") + t.qualifiers;
            t = std::move(next);
        }
        return t;
    }
    static bool is_list(const type& t) {
        return t.kind == type::plain && (t.words == "va_list" || t.words == "__va_list" || t.words == "__gnuc_va_list" || t.words == "__builtin_va_list");
    }
    const node* record_of(const type& t) const {
        const auto rec = records.find(t.words);
        return t.kind != type::plain || rec == records.end() ? nullptr : rec->second;
    }

    // --- what does not cross ------------------------------------------------------

    struct objection { std::string why; std::vector<std::string> systems; };

    // The first reason a value of this type means another thing on the other side. A
    // structure is looked into once, wherever a type leads to it.
    std::optional<objection> against(const type& given, std::set<std::string>& seen) const {
        if (is_list(given)) return objection{ "a list of arguments within another type", {} };
        const auto t = stands_for(given);
        switch (t.kind) {
            case type::pointer:
                if (t.to_function()) return against_callback(t.of[0], seen);
                [[fallthrough]];
            case type::reference:
            case type::array: return against(t.of[0], seen);
            case type::function: return against_callback(t, seen);
            case type::plain: break;
        }
        if (q.as_written && (t.words == "long" || t.words == "unsigned long" || given.words == "wchar_t"))
            return objection{ std::format("`{}' ({})", given.words == "wchar_t" ? "wchar_t" : "long", given.words == "wchar_t" ? "16 bits on Windows, 32 in an image" : "32 bits on Windows, 64 in an image; `int64_t' or `int32_t' is one size on both"), kWindows };
        if (t.words == "long double") return objection{ "`long double', of which a program of this system has another form", kWindowsAndMacos };
        if (const auto* rec = record_of(t)) {
            if (!seen.insert(t.words).second) return std::nullopt;
            for (const auto& f : rec->inner) {
                if (!f.is("FieldDecl")) continue;
                if (auto o = against_field(t, f, seen)) return o;
            }
            return std::nullopt;
        }
        if (given.words == "FILE" || t.words == "struct _IO_FILE") return objection{ "a `FILE', which is of one side's C library", {} };
        if (t.words == "wchar_t" || !t.words.starts_with("struct ") || !opaque_of_system(given, t)) return std::nullopt;
        const auto d = differing().find(differing().contains(given.words) ? given.words : t.words);
        if (d == differing().end()) return objection{ std::format("`{}', a structure of the C library", given.words), {} };
        return d->second.empty() ? std::nullopt : std::optional(objection{ std::format("`{}', which this system lays out otherwise", given.words), d->second });
    }
    // A structure the library names and does not define is its own secret; one of the
    // C library's headers is not the library's.
    bool opaque_of_system(const type& given, const type& t) const {
        return system.contains(given.words) || others.contains(t.words);
    }
    std::optional<objection> against_field(const type& of, const node& f, std::set<std::string>& seen) const {
        const auto t = parsed(f.type);
        if (!t) return std::nullopt;
        const auto s = stands_for(*t);
        if (s.to_function() && std::ranges::contains(lent_records(), of.words)) return std::nullopt;
        if (s.to_function()) {
            const auto o = against_callback(s.of[0], seen);
            const bool everywhere = o && o->systems.empty();
            const bool macos = o && std::ranges::contains(o->systems, "macos");
            if (everywhere) return o;
            return objection{ std::format("`{}', whose field `{}' is a function", of.words, f.name), macos || widens(s.of[0]) ? kWindowsAndMacos : kWindows };
        }
        if (descriptor(f.name, s)) return objection{ std::format("`{}', whose field `{}' is a file descriptor", of.words, f.name), {} };
        auto o = against(*t, seen);
        if (o) o->why += std::format(", in the field `{}' of `{}'", f.name, of.words);
        return o;
    }
    // The structures the package says are lent, by the names their definitions have.
    std::vector<std::string> lent_records() const {
        std::vector<std::string> out;
        for (const auto& name : q.stated->lent) {
            out.push_back("struct " + name);
            out.push_back(name);
            if (const auto a = aliases.find(name); a != aliases.end()) out.push_back(stands_for(a->second).words);
        }
        return out;
    }
    static std::string bare(std::string_view words) { return std::string(words.starts_with("struct ") ? words.substr(7) : words); }

    std::optional<objection> against_callback(const type& f, std::set<std::string>& seen) const {
        if (!f.prototyped) return objection{ "a function without a prototype", {} };
        if (f.variadic) return objection{ "a function of the program with `...'", kWindowsAndMacos };
        const auto result = stands_for(f.of[0]);
        if (result.to_function()) return objection{ "a function that returns one", kWindows };
        for (std::size_t i = 1; i < f.of.size(); ++i) {
            if (is_list(f.of[i])) return objection{ "a function of the program that takes a list of arguments", kWindowsAndMacos };
            if (stands_for(f.of[i]).to_function()) return objection{ "a function that is given one", kWindows };
        }
        for (const auto& part : f.of) if (auto o = against(part, seen)) return o;
        return std::nullopt;
    }
    bool widens(const type& f) const {
        for (std::size_t i = 1; i < f.of.size(); ++i) if (const auto t = stands_for(f.of[i]); t.kind == type::plain && narrow(t.words)) return true;
        return false;
    }
    static bool descriptor(std::string_view name, const type& t) {
        if (!t.is("int")) return false;
        const auto n = lower(name);
        return n == "fd" || n == "fildes" || n == "filedes" || n == "filedescriptor" || n == "file_descriptor" || n == "sockfd" || n.ends_with("_fd") || n.starts_with("fd_");
    }

    // --- one function --------------------------------------------------------------

    int callback_of(const type& f, std::string text) {
        const auto s = written(f);
        for (std::size_t i = 0; i < callbacks.size(); ++i) if (written(callbacks[i].function) == s) return static_cast<int>(i);
        callbacks.push_back({ f, std::move(text), widens(f) });
        return static_cast<int>(callbacks.size()) - 1;
    }
    int lent_of(const type& t, const node& rec) {
        for (std::size_t i = 0; i < lents.size(); ++i) if (lents[i].record == t.words) return static_cast<int>(i);
        lent one{ t.words, {} };
        for (const auto& f : rec.inner) {
            const auto ft = f.is("FieldDecl") ? parsed(f.type) : std::nullopt;
            if (!ft) continue;
            if (const auto s = stands_for(*ft); s.to_function()) one.fields.emplace_back(f.name, callback_of(s.of[0], f.type));
        }
        lents.push_back(std::move(one));
        return static_cast<int>(lents.size()) - 1;
    }

    // How each value of the function is passed on, and the reason that holds on the most
    // systems why one cannot be; the function is there on the others.
    std::optional<objection> examined(function& f) {
        const auto& n = *f.declared;
        if (!f.shape.prototyped) return objection{ "it has no prototype; its parameters, or `(void)', are to be written", {} };
        std::optional<objection> worst;
        const auto said = [&](std::optional<objection> o) {
            if (o && (!worst || (!worst->systems.empty() && (o->systems.empty() || o->systems.size() > worst->systems.size())))) worst = std::move(o);
        };
        std::set<std::string> seen;
        const auto result = stands_for(f.shape.of[0]);
        if (result.to_function()) said(objection{ "it returns a function, which a program of this system calls otherwise", kWindows });
        else if (auto o = against(f.shape.of[0], seen)) { o->why = "it returns " + o->why; said(std::move(o)); }
        if (result.is("int") && (lower(n.name).ends_with("fileno") || lower(n.name).ends_with("_fd")) && !as_number(n.name, ""))
            said(objection{ "it returns a file descriptor, which is of one side's C library", {} });
        for (std::size_t i = 1; i < f.shape.of.size(); ++i) {
            std::optional<objection> o;
            f.passages.push_back(passed_on(n.name, f.shape.of[i], f.names[i - 1], o));
            if (o) o->why = f.names[i - 1].empty() ? "it takes " + o->why : std::format("`{}' is {}", f.names[i - 1], o->why);
            said(std::move(o));
        }
        return worst;
    }
    passage passed_on(const std::string& of, const type& given, const std::string& name, std::optional<objection>& o) {
        if (is_list(given)) return { passage::list };
        std::set<std::string> seen;
        const auto t = stands_for(given);
        if (t.to_function()) {
            o = against_callback(t.of[0], seen);
            return o && o->systems.empty() ? passage{} : passage{ passage::callback, callback_of(t.of[0], given.kind == type::plain ? given.words : written(given)) };
        }
        o = against(given, seen);
        if (descriptor(name, t) && !as_number(of, name)) o = objection{ "a file descriptor, which is of one side's C library", {} };
        const auto to = t.kind == type::pointer ? stands_for(t.of[0]) : type{};
        const auto* rec = record_of(to);
        if (!rec || !std::ranges::contains(lent_records(), to.words)) return {};
        if (t.of[0].is_const()) { o = objection{ std::format("a constant `{}', whose functions cannot be made the image's for the call", to.words), kWindows }; return {}; }
        return { passage::lent, lent_of(to, *rec) };
    }
    bool as_number(const std::string& f, const std::string& parameter) const {
        return std::ranges::any_of(q.stated->numbers, [&](const auto& s) { return s == f + "." + parameter || s == f; });
    }

    // Whether what follows is said by a format: the last parameter is a text, called one.
    bool says_what_follows(const function& f) const {
        if (f.shape.of.size() < 2) return false;
        const auto t = stands_for(f.shape.of.back());
        const auto name = lower(f.names.back());
        const bool called = name.ends_with("format") || name.ends_with("fmt")
                            || std::ranges::any_of(f.declared->inner, [](const node& i) { return i.is("FormatAttr"); });
        return called && t.kind == type::pointer && stands_for(t.of[0]).is("char");
    }

    // The function that takes as a list what this one takes as `...': its name with a `v' more.
    const function* list_form(const function& f) const {
        const auto name = lower(f.declared->name);
        for (const auto& g : passed) {
            const auto other = lower(g.declared->name);
            if (g.shape.variadic || other.size() != name.size() + 1 || g.shape.of.size() != f.shape.of.size() + 1 || !is_list(g.shape.of.back())) continue;
            bool same = false;
            for (std::size_t i = 0; i < other.size() && !same; ++i) same = other[i] == 'v' && other.substr(0, i) + other.substr(i + 1) == name;
            for (std::size_t i = 0; i < f.shape.of.size() && same; ++i) same = written(f.shape.of[i]) == written(g.shape.of[i]);
            if (same) return &g;
        }
        return nullptr;
    }

    // --- every one of them -----------------------------------------------------------

    std::string instead_of(const std::string& name) const {
        for (const auto& [source, names] : q.stated->provided) if (std::ranges::contains(names, name)) return source;
        return {};
    }
    void lost(const std::vector<const node*>& all, objection o) {
        absence a{ all.front()->name, named(r, all.front()->at), std::move(o.why), std::move(o.systems) };
        for (const auto* n : all) marked.emplace(n, a);
        missing.emplace_back(all.front()->at, std::move(a));
    }
    static objection not_exported() { return { "the image does not export it", {} }; }
    // Whether the library offers the name; where not even one built for a system does, it
    // is not of this configuration and nobody misses it.
    enum presence { there, nowhere, lacking };
    presence present(const std::string& name) const {
        if (std::ranges::all_of(*q.images, [&](const image& i) { return i.offers.contains(name); })) return there;
        if (std::ranges::any_of(q.stated->absent, [&](const auto& p) { return matches(p, name); })) return nowhere;
        if (!q.native->empty() && std::ranges::none_of(*q.native, [&](const auto& n) { return n.contains(name); })) return nowhere;
        return lacking;
    }

    void functions_in_order() {
        std::vector<const std::vector<const node*>*> order;
        for (const auto& [name, all] : functions) order.push_back(&all);
        std::ranges::sort(order, {}, [](const auto* all) { return std::pair(all->front()->at.header, all->front()->at.begin); });
        std::vector<std::pair<function, const std::vector<const node*>*>> open;     // those with `...'
        passed.reserve(order.size());
        for (const auto* all : order) {
            const auto& n = *all->front();
            const auto shape = parsed(n.type);
            const auto where = present(n.name);
            if (!instead_of(n.name).empty() || where == nowhere) continue;
            if (!shape || shape->kind != type::function) { lost(*all, { std::format("its type is not understood: {}", n.type), {} }); continue; }
            function f{ &n, *shape, {}, {} };
            for (const auto& p : n.inner) if (p.is("ParmVarDecl")) f.names.push_back(p.name);
            if (shape->variadic) { open.emplace_back(std::move(f), all); continue; }
            auto o = examined(f);
            if (o && (o->systems.empty() || q.as_written)) { lost(*all, std::move(*o)); continue; }
            if (where == lacking) { lost(*all, not_exported()); continue; }
            if (o) lost(*all, std::move(*o));
            passed.push_back(std::move(f));
        }
        for (auto& [f, all] : open) {
            auto o = examined(f);
            f.listed = list_form(f);
            if (const auto w = q.stated->words.find(f.declared->name); w != q.stated->words.end()) f.words = w->second;
            else if (!f.listed) f.formatted = says_what_follows(f);
            if (!f.listed && !f.words && !f.formatted) o = objection{ "it takes `...', and nothing says what follows", {} };
            if (o) { const bool everywhere = o->systems.empty() || q.as_written; lost(*all, std::move(*o)); if (everywhere) continue; }
            if (present(f.declared->name) == lacking) { lost(*all, not_exported()); continue; }
            passed.push_back(f);
        }
    }

    // --- the program's header -------------------------------------------------------

    // Where the statement a declaration stands in ends: after its `;', or before a body.
    std::size_t statement_end(const place& at) const {
        const auto& h = r.headers[static_cast<std::size_t>(at.header)];
        int depth = 0;
        for (const auto& t : h.tokens) {
            if (t.at < at.begin || t.kind != token::mark) continue;
            const char c = h.text[t.at];
            if (c == '(' || c == '[' || c == '{') ++depth;
            if (c == ')' || c == ']' || c == '}') --depth;
            if (c == ';' && depth == 0) return t.end();
        }
        return h.text.size();
    }
    static std::string condition(const std::vector<std::string>& systems) {
        std::string out;
        for (const auto& s : systems) out += std::format("{}defined({})", out.empty() ? "" : " || ", s == "windows" ? "_WIN32" : s == "macos" ? "__APPLE__" : "__linux__");
        return out;
    }

    std::string variables_text;           // what defines them, for the source
    int variable_number = 0;

    void variables_in_header() {
        std::map<std::pair<int, std::size_t>, std::string> instead;      // a statement -> what stands there
        for (const auto& [name, all] : variables) {
            const auto t = parsed(all.front()->type);
            if (!instead_of(name).empty()) continue;
            const auto where = present(name);
            if (where == nowhere) continue;
            if (q.as_written || !t) { lost(all, { "a variable of an image is not in the program's reach; a function that returns it is", {} }); continue; }
            if (where == lacking) { lost(all, not_exported()); continue; }
            if (auto value = constant(name, *t)) { variables_text += std::format("{} = {};\n", with_widths(written(*t, name), longs), *value); continue; }
            type to;
            to.kind = type::pointer;
            to.of.push_back(*t);
            const auto head = with_widths(written(to, std::format("okb_at_{}(void)", name)), longs);
            variables_text += std::format("{} {{\n    static void* kept;\n    return okb_at(&kept, \"{}\");\n}}\n", head, name);
            for (std::size_t i = 0; i < all.size(); ++i) {
                auto& text = instead[{ all[i]->at.header, all[i]->at.begin }];
                if (i == 0) text += std::format("extern {};\n#define {} (*okb_at_{}())\n", head, name, name);
            }
        }
        for (const auto& [at, text] : instead) {
            const place p{ at.first, at.second, at.second, 0 };
            r.headers[static_cast<std::size_t>(at.first)].made.replace(at.second, statement_end(p), text);
        }
    }

    // The value of a constant, the same in every image; nothing for one that is written to,
    // or of a type that has no literal here.
    std::optional<std::string> constant(const std::string& name, const type& t) const {
        std::optional<std::string> out;
        for (const auto& i : *q.images) {
            const auto one = literal(t, i.offers.at(name));
            if (!one || (out && *out != *one)) return std::nullopt;
            out = one;
        }
        return out;
    }
    std::optional<std::string> literal(const type& given, const offered& o) const {
        const auto t = stands_for(given, true);
        if (t.kind == type::array) {
            const auto e = stands_for(t.of[0], true);
            if (!e.is_const() || !e.is("char") || o.moved || o.bytes.empty() || o.bytes.back() != '\0') return std::nullopt;
            return c_string(std::string_view(o.bytes).substr(0, o.bytes.size() - 1));
        }
        if (!t.is_const()) return std::nullopt;
        if (t.kind == type::pointer) return o.text && stands_for(t.of[0]).is("char") ? std::optional(c_string(*o.text)) : std::nullopt;
        if (t.kind != type::plain || o.moved || o.bytes.empty() || o.bytes.size() > 8) return std::nullopt;
        std::uint64_t bits = 0;
        for (std::size_t i = o.bytes.size(); i-- > 0;) bits = bits << 8 | static_cast<unsigned char>(o.bytes[i]);
        const auto exact = [](auto v) { return std::format("{}0x{:a}", std::signbit(v) ? "-" : "", std::abs(v)); };
        if (t.words == "double") return exact(std::bit_cast<double>(bits));
        if (t.words == "float") return exact(std::bit_cast<float>(static_cast<std::uint32_t>(bits))) + "f";
        static const std::set<std::string_view> integers = { "char", "signed char", "unsigned char", "short", "unsigned short", "int", "unsigned int", "long", "unsigned long", "long long", "unsigned long long", "_Bool" };
        if (!integers.contains(t.words) && !t.words.starts_with("enum ")) return std::nullopt;
        if (t.words.starts_with("unsigned") || t.words == "_Bool") return std::format("{}u{}", bits, o.bytes.size() == 8 ? "ll" : "");
        const int shift = 64 - 8 * static_cast<int>(o.bytes.size());
        const auto value = static_cast<std::int64_t>(bits << shift) >> shift;
        return value == std::numeric_limits<std::int64_t>::min() ? "(-9223372036854775807ll - 1)" : std::format("{}{}", value, o.bytes.size() == 8 ? "ll" : "");
    }

    void headers_for_the_program(product& out) {
        for (const auto& [n, a] : marked) {
            auto& h = r.headers[static_cast<std::size_t>(n->at.header)];
            const auto end = statement_end(n->at);
            const auto says = std::format(" __attribute__((unavailable({})))", c_string(std::format("{}: {}", a.name, a.why)));
            if (a.systems.empty()) h.made.insert(end - 1, says);
            else h.made.insert(end - 1, std::format("\n#if {}\n{}\n#endif\n", condition(a.systems), says));
        }
        for (std::size_t i = 0; i < r.headers.size(); ++i) {
            auto& h = r.headers[i];
            for (const auto& d : directives_of(h.text, h.tokens)) {
                if (d.name != "include") continue;
                const auto name = std::string_view(h.text).substr(d.rest, d.end - d.rest);
                if (const auto system_header = not_everywhere(name); !system_header.empty())
                    h.made.replace(d.begin, d.end, std::format("#if __has_include({0})\n#include {0}\n#endif\n", system_header));
            }
            if (write_widths(h.text, h.tokens, longs, h.made)) h.made.insert(0, std::string(width_names()));
            out.files.push_back({ h.name, h.made.applied(h.text) });
        }
    }
    // A header of others that is not one of the C standard's, which another system may not have.
    std::string not_everywhere(std::string_view rest) const {
        static const std::set<std::string_view> standard = {
            "assert", "complex", "ctype", "errno", "fenv", "float", "inttypes", "iso646", "limits", "locale", "math", "setjmp", "signal",
            "stdalign", "stdarg", "stdatomic", "stdbool", "stddef", "stdint", "stdio", "stdlib", "stdnoreturn", "string", "tgmath", "time",
            "uchar", "wchar", "wctype",
        };
        for (const auto& name : r.others) {
            if (!rest.contains(name)) continue;
            const auto bare = std::string_view(name).substr(1, name.size() - 2);
            const bool c = bare.ends_with(".h") && !standard.contains(bare.substr(0, bare.size() - 2));
            return c ? name : std::string();
        }
        return {};
    }

    // --- the program's source ---------------------------------------------------------

    std::string text(const type& t, std::string name = {}) const { return with_widths(written(t, std::move(name)), longs); }

    // The entries of a callback's type, where the program's functions are called through them.
    std::string callback_text(int i) const {
        const auto& c = callbacks[static_cast<std::size_t>(i)];
        const auto& f = c.function;
        std::string list, args, natives;
        for (std::size_t k = 1; k < f.of.size(); ++k) {
            const auto t = stands_for(f.of[k]);
            const bool wide = t.kind == type::plain && narrow(t.words);
            list += std::format("{}{}", k > 1 ? ", " : "", wide ? std::format("unsigned int a{}", k) : text(f.of[k], std::format("a{}", k)));
            args += std::format("{}{}a{}", k > 1 ? ", " : "", wide ? std::format("({})", text(unqualified(f.of[k]))) : "", k);
            natives += std::format("{}{}", k > 1 ? ", " : "", text(f.of[k]));
        }
        if (list.empty()) { list = "void"; natives = "void"; }
        const bool nothing = stands_for(f.of[0]).is_void();
        const auto native = text(f.of[0], std::format("(*)({})", natives));
        std::string o = std::format("/* {} */\n#define okb_{}_entered ({})\n#if okb_{}_entered\nstatic uintptr_t okb_{}_slots[16];\n",
                                    with_widths(c.text, longs), i, c.widens ? "OKB_CONVERTS || OKB_WIDENS" : "OKB_CONVERTS", i, i);
        for (int k = 0; k < 16; ++k)
            o += std::format("static OKB_CALL {} {{ {}(({})okb_{}_slots[{}])({}); }}\n",
                             text(f.of[0], std::format("okb_{}_entry_{}({})", i, k, list)), nothing ? "" : "return ", native, i, k, args);
        o += std::format("static uintptr_t okb_{0}_given(uintptr_t f) {{\n    static const uintptr_t entries[16] = {{", i);
        for (int k = 0; k < 16; ++k) o += std::format("{}(uintptr_t)okb_{}_entry_{}", k ? ", " : " ", i, k);
        o += std::format(" }};\n    return okb_entry_for(f, okb_{}_slots, entries, 16, {});\n}}\n#else\n#define okb_{}_given(f) (f)\n#endif\n\n", i, c_string(c.text), i);
        return o;
    }
    static type unqualified(type t) { t.qualifiers.clear(); return t; }

    std::string lent_text(int i) const {
        const auto& l = lents[static_cast<std::size_t>(i)];
        std::string when, own, lend, back;
        for (const auto& [name, c] : l.fields) {
            when += std::format("{}okb_{}_entered", when.empty() ? "" : " || ", c);
            own += std::format(" uintptr_t {};", name);
            lend += std::format("    own->{0} = (uintptr_t)s->{0};\n    s->{0} = (__typeof__(s->{0}))okb_{1}_given(own->{0});\n", name, c);
            back += std::format("    if (!okb_stays(own->{0})) s->{0} = (__typeof__(s->{0}))own->{0};\n", name);
        }
        return std::format("/* The functions of `{0}' are the program's again when the call is over. */\n"
                           "#if {1}\nstruct okb_lent_{2} {{{3} }};\n"
                           "static void okb_lend_{2}({0}* s, struct okb_lent_{2}* own) {{\n    memset(own, 0, sizeof *own);\n    if (!s) return;\n{4}}}\n"
                           "static void okb_return_{2}({0}* s, const struct okb_lent_{2}* own) {{\n    if (!s) return;\n{5}}}\n#endif\n\n",
                           l.record, when.empty() ? "0" : when, i, own, lend, back);
    }
    std::string lent_condition(int i) const {
        std::string when;
        for (const auto& [name, c] : lents[static_cast<std::size_t>(i)].fields) when += std::format("{}okb_{}_entered", when.empty() ? "" : " || ", c);
        return when.empty() ? "0" : when;
    }

    // In parentheses a name is the function's where the header has a macro of it as well.
    std::string function_text(const function& f) const {
        const auto& name = f.declared->name;
        std::string list, types, args, before, after;
        for (std::size_t i = 1; i < f.shape.of.size(); ++i) {
            const auto& t = f.shape.of[i];
            const auto& p = f.passages[i - 1];
            const auto a = std::format("a{}", i);
            const auto comma = i > 1 ? ", " : "";
            list += comma + text(t, a);
            types += comma + (p.kind == passage::list ? std::string("okb_list") : text(t));
            switch (p.kind) {
                case passage::plain: args += comma + a; break;
                case passage::callback: args += std::format("{}({})okb_{}_given((uintptr_t){})", comma, text(unqualified(t)), p.number, a); break;
                case passage::list:
                    before += std::format("    OKB_WITH_LIST(list, {}, {});\n", format_before(f, i), a);
                    args += std::format("{}OKB_LIST(list, {})", comma, a);
                    break;
                case passage::lent:
                    before += std::format("#if {0}\n    struct okb_lent_{1} l{2};\n    okb_lend_{1}({3}, &l{2});\n#endif\n", lent_condition(p.number), p.number, i, a);
                    after += std::format("#if {0}\n    okb_return_{1}({3}, &l{2});\n#endif\n", lent_condition(p.number), p.number, i, a);
                    args += comma + a;
                    break;
            }
        }
        const auto result = stands_for(f.shape.of[0]);
        const bool nothing = result.is_void();
        if (f.shape.variadic) {
            const auto last = std::format("a{}", f.shape.of.size() - 1);
            auto o = text(f.shape.of[0], std::format("({})({}, ...)", name, list)) + " {\n    va_list list;\n" + std::format("    va_start(list, {});\n", last);
            if (f.listed) {
                std::string same;
                for (std::size_t i = 1; i < f.shape.of.size(); ++i) same += std::format("a{}, ", i);
                o += std::format("    {}({})({}list);\n    va_end(list);\n", nothing ? "" : text(unqualified(f.shape.of[0]), "r") + " = ", f.listed->declared->name, same);
                return o + (nothing ? "}\n\n" : "    return r;\n}\n\n");
            }
            if (f.formatted) return o + formatted(f, name, result, types, args, before, after);
            o += std::format("    uintptr_t w[{0}];\n    for (int i = 0; i < {0}; ++i) w[i] = va_arg(list, uintptr_t);\n    va_end(list);\n", f.words);
            for (int i = 0; i < f.words; ++i) { types += ", uintptr_t"; args += std::format(", okb_word(w[{}])", i); }
            return o + called(f, name, result, types, args, before, after);
        }
        if (list.empty()) { list = "void"; types = "void"; }
        return text(f.shape.of[0], std::format("({})({})", name, list)) + " {\n" + called(f, name, result, types, args, before, after);
    }
    // A call with what a format says follows. An image's function finds its integers and its
    // floating-point numbers each in the registers of their kind, in their order, and in
    // memory what these do not hold; so the call names as many of each as there are left.
    std::string formatted(const function& f, const std::string& name, const type& result, const std::string& types, const std::string& args,
                          const std::string& before, const std::string& after) const {
        int whole = 0, floating = 0;
        for (std::size_t i = 1; i < f.shape.of.size(); ++i) {
            const auto t = stands_for(f.shape.of[i], true);
            ++(t.kind == type::plain && (t.words == "double" || t.words == "float") ? floating : whole);
        }
        const auto spread = [&](int registers) {
            std::string kinds, given;
            for (int i = whole; i < registers; ++i) { kinds += ", int64_t"; given += std::format(", s.whole[{}]", i - whole); }
            for (int i = floating; i < 8; ++i) { kinds += ", double"; given += std::format(", s.floating[{}]", i - floating); }
            for (int i = 0; i < 16; ++i) { kinds += ", int64_t"; given += std::format(", s.stack[{}]", i); }
            return std::pair(kinds, given);
        };
        const auto x_given = spread(6).second;
        const auto [a_kinds, a_given] = spread(8);
        const auto last = std::format("a{}", f.shape.of.size() - 1);
        return std::format("    struct okb_spread s;\n    okb_spread_out({}, list, &s, OKB_REGISTERS - {}, {});\n    va_end(list);\n#if defined(__x86_64__)\n", last, whole, 8 - floating)
               + called(f, name, result, types + ", ...", args + x_given, before, after, false) + "#else\n"
               + called(f, name, result, types + a_kinds, args + a_given, before, after, false) + "#endif\n}\n\n";
    }
    // The text that says what a list holds: the last `const char *' before it.
    std::string format_before(const function& f, std::size_t i) const {
        while (--i > 0) if (const auto t = stands_for(f.shape.of[i]); t.kind == type::pointer && stands_for(t.of[0]).is("char") && stands_for(t.of[0]).is_const()) return std::format("a{}", i);
        return "0";
    }
    // The call itself. A result narrower than 32 bits is taken as the 32 the register has.
    std::string called(const function& f, const std::string& name, const type& result, const std::string& types, const std::string& args,
                       const std::string& before, const std::string& after, bool ends = true) const {
        const std::string end = ends ? "}\n\n" : "";
        const bool nothing = result.is_void();
        const bool small = result.kind == type::plain && narrow(result.words);
        const auto as = small ? std::format("unsigned int (OKB_CALL*)({})", types) : text(unqualified(f.shape.of[0]), std::format("(OKB_CALL*)({})", types));
        std::string o = "    static void* kept;\n" + before + std::format("    void* const at = okb_at(&kept, \"{}\");\n    const struct okb_state state = okb_enter();\n", name);
        const auto call = std::format("(({})at)({})", as, args);
        if (nothing) o += std::format("    {};\n", call);
        else o += std::format("    {} = {};\n", small ? "const unsigned int r" : text(unqualified(f.shape.of[0]), "r"), call);
        o += "    okb_leave(state);\n" + after;
        if (nothing) return o + end;
        if (!small) return o + "    return r;\n" + end;
        return o + (result.words == "_Bool" || result.words == "bool" ? "    return (r & 0xff) != 0;\n" : std::format("    return ({})r;\n", text(unqualified(f.shape.of[0])))) + end;
    }

    // The numbers of the image's C library, by their names, as this system numbers them.
    std::expected<std::string, std::string> errors() const {
        const auto defined = macros(*q.asked, "#include <errno.h>\n");
        if (!defined) return std::string();              // a library without a C library
        const auto at = defined->find("errno");
        if (at == defined->end()) return std::string();
        std::string asks;
        for (const auto& t : tokens_of(at->second)) if (t.kind == token::word) { asks = word_at(at->second, t); break; }
        if (!q.stated->error_number.empty()) asks = q.stated->error_number;
        const auto uses = [&](const image& i) { return i.asks.contains(asks) || i.offers.contains(asks); };
        if (asks.empty() || !std::ranges::all_of(*q.images, uses)) return std::string();
        std::map<int, std::string> names;
        for (const auto& [name, value] : *defined) {
            int n = 0;
            if (!name.starts_with("E") || std::from_chars(value.data(), value.data() + value.size(), n).ec != std::errc{}) continue;
            names.try_emplace(n, name);
        }
        std::string o = std::format("#define OKB_ERRNO \"{}\"\n#include \"okb_c.h\"\n\nstatic int okb_errno_of(int number) {{\n    switch (number) {{\n", asks);
        for (const auto& [n, name] : names) o += std::format("#ifdef {1}\n        case {0}: return {1};\n#endif\n", n, name);
        return o + "    }\n    return EIO;\n}\n\n";
    }

    // What the program's compiler is held to: the sizes and offsets the image was built with.
    std::expected<std::string, std::string> layouts() const {
        std::vector<std::string> of, unit_names;
        std::string unit;
        const auto ask = [&](std::string expression, std::string check) {
            unit += std::format("enum {{ okb_v_{} = (int)({}) }};\n", of.size(), expression);
            of.push_back(std::move(check));
        };
        std::set<const node*> laid;
        for (const auto& [name, rec] : records) {
            if (!laid.insert(rec).second) continue;
            ask(std::format("sizeof({})", name), std::format("sizeof({})", name));
            for (const auto& f : rec->inner)
                if (f.is("FieldDecl") && !f.name.empty() && !f.has("isBitfield")) ask(std::format("__builtin_offsetof({}, {})", name, f.name), std::format("__builtin_offsetof({}, {})", name, f.name));
        }
        const auto answers = probed(*q.asked, r, unit);
        if (!answers) return std::unexpected(answers.error());
        std::string o;
        for (std::size_t i = 0; i < of.size(); ++i) {
            const auto a = answers->find(std::format("okb_v_{}", i));
            const auto value = a == answers->end() ? std::string() : value_in(a->second);
            if (!value.empty()) o += std::format("_Static_assert({} == {}, \"laid out as in the image\");\n", of[i], value);
        }
        return o.empty() ? o : o + "\n";
    }
    static std::string value_in(const node& n) {
        if (n.has("value")) return n.fact("value");
        for (const auto& i : n.inner) if (auto v = value_in(i); !v.empty()) return v;
        return {};
    }

    std::expected<void, std::string> source(product& out) {
        std::string o = std::format("/* Generated by openkal-interface: the functions of {0}, the image of {1}, for a program of this system. */\n"
                                    "#define OKB_IMAGE \"{0}\"\n#define OKB_PACKAGE \"{1}\"\n", q.images->front().name, q.package);
        auto numbers = errors();
        if (!numbers) return std::unexpected(numbers.error());
        o += numbers->empty() ? "#include \"okb_c.h\"\n\n" : *numbers;
        for (const auto& h : q.asked->headers) o += std::format("#include <{}>\n", h);
        o += "\n" + std::string(width_names()) + "\n";
        auto laid = layouts();
        if (!laid) return std::unexpected(laid.error());
        o += *laid;
        if (!variables_text.empty()) o += variables_text + "\n";
        // A function whose header says it is not there is defined all the same, for the systems it is on.
        std::string bodies;
        for (const auto& f : passed) {
            const auto m = marked.find(f.declared);
            const auto body = std::format("/* {} */\n{}", named(r, f.declared->at), function_text(f));
            bodies += m == marked.end() || m->second.systems.empty() ? body : std::format("#if !({})\n{}#endif\n\n", condition(m->second.systems), body);
        }
        for (std::size_t i = 0; i < callbacks.size(); ++i) o += callback_text(static_cast<int>(i));
        for (std::size_t i = 0; i < lents.size(); ++i) o += lent_text(static_cast<int>(i));
        out.files.push_back({ std::format("src/{}.c", q.stem), o + bodies });
        out.files.push_back({ "src/okb_c.h", std::string(support_c()) });
        out.sources.push_back(std::format("src/{}.c", q.stem));
        for (const auto& [name, defines] : q.stated->provided) out.sources.push_back("src/" + std::filesystem::path(name).filename().generic_string());
        return {};
    }
};

}  // namespace

std::expected<product, std::string> c_interface(const c_question& q) {
    auto r = read(*q.asked);
    if (!r) return std::unexpected(r.error());
    c_side side{ q, std::move(*r) };
    side.gather(side.r.declarations);
    if (side.functions.empty()) return std::unexpected("the headers declare no function");
    if (auto done = side.ask_the_system(); !done) return std::unexpected(done.error());
    side.functions_in_order();
    side.variables_in_header();
    product out;
    if (auto done = side.source(out); !done) return std::unexpected(done.error());
    if (!q.as_written) side.headers_for_the_program(out);
    std::ranges::sort(side.missing, {}, [](const auto& m) { return std::pair(m.first.header, m.first.begin); });
    for (auto& [at, a] : side.missing) out.missing.push_back(std::move(a));
    return out;
}

}  // namespace okb

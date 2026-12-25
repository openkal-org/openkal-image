// The classes, functions and variables that the headers of a C++ library declare: what the
// compiler said of them (openkal.interface.reader), taken apart, each with the scope that the
// names in its types are of, so that a type can be written again outside of its class.
export module openkal.interface.entities;

import std;
import openkal.interface.reader;

export namespace okb {

struct klass;

struct base_class {
    std::string type;                     // as it is written
    klass* own = nullptr;                 // of the library, or null
    bool is_virtual = false, is_public = true;
};

struct data_member {
    const node* at = nullptr;
    std::string name;                     // none for a union or a structure without one
    std::string type, access;
    bool bits = false;
    bool in_union = false;                // of a union or a structure without a name
};

struct klass {
    const node* at = nullptr;             // its definition
    std::string name, path;               // `Deleter', `SQLite::Database::Deleter'
    std::vector<std::string> spaces;      // the namespaces it lies in
    klass* outer = nullptr;
    std::string access = "public";        // in `outer'
    std::vector<base_class> bases;
    std::vector<data_member> members;
    std::set<std::string> names;          // of its types and constants
    struct taken_over { const node* by; const node* constructor; };
    std::vector<taken_over> inherited;    // the constructors `using base::base' gives it
    bool shown = true;                    // false for one that its module does not export

    // Whether a program can name it; and whether the source in the library can, for which nothing is private.
    bool named_by_all() const { return access == "public" && (outer ? outer->named_by_all() : shown); }
    bool in_reach() const { return outer ? outer->in_reach() : shown; }
};

struct routine {
    enum kind_t { ordinary, constructor, destructor, conversion } kind = ordinary;
    const node* at = nullptr;             // the first declaration
    const node* body = nullptr;           // the one that has a body
    std::vector<const node*> all;         // every declaration
    klass* of = nullptr;
    std::vector<std::string> spaces;
    std::string access = "public";
    bool is_static = false, templated = false, befriended = false, is_virtual = false, is_pure = false;
    bool deleted = false, defaulted = false;
    std::string result;                   // a type, as written
    std::vector<std::string> parameters;
    std::string qualifiers;               // `const', `&&'
    std::string exceptions;               // `noexcept', with what it asks
    bool variadic = false, understood = false;
    bool shown = true;                    // as for a class
    std::string symbol;                   // its name in the library's image

    // As for a class; what one that derives from the class can name is a program's too.
    bool named_by_all() const { return access != "private" && (of ? of->named_by_all() : shown); }
    bool in_reach() const { return of ? of->in_reach() : shown; }
    bool is_const() const { return qualifiers.contains("const"); }
    std::string path() const { return (of ? of->path : joined()) + (of || !spaces.empty() ? "::" : "") + at->name; }
    std::string joined() const {
        std::string out;
        for (const auto& s : spaces) out += (out.empty() ? "" : "::") + s;
        return out;
    }
};

struct variable {
    const node* at = nullptr;
    klass* of = nullptr;
    std::vector<std::string> spaces;
    std::string access = "public", type;
    bool is_static = false, is_inline = false, is_extern = false, defined = false, constant = false;
    bool shown = true;
    std::string symbol;
};

struct entities {
    std::vector<std::unique_ptr<klass>> classes;       // a class within one stands before it
    std::vector<std::unique_ptr<routine>> routines;    // in the order of the headers
    std::vector<std::unique_ptr<variable>> variables;
    std::vector<const node*> made_elsewhere;                                  // `extern template'
    std::vector<std::pair<const node*, std::string>> undefined;               // members of class templates that the headers do not define
    std::map<std::string, klass*> by_path;
    std::map<std::string, routine*> routine_of;        // by the compiler's name for a declaration
    std::map<std::string, std::pair<klass*, std::size_t>> member_of;
    std::map<std::string, variable*> variable_of;

    klass* named(std::string_view type, const std::vector<std::string>& spaces, const klass* within) const;
    // The type with the names that only a class has written out: it may stand in the namespace.
    std::string outside(std::string_view type, const klass* within) const;
};

entities gathered(const reading& r);

// `int (const char *) const noexcept' taken apart: the result, and what follows the parameters.
struct signature { std::string result, qualifiers, exceptions; bool variadic = false; };
std::optional<signature> signature_of(std::string_view text);

// The type without what makes it a constant or a reference.
std::string bare_type(std::string_view type);

}  // namespace okb

module :private;

import openkal.interface.text;

namespace okb {
namespace {

std::string trimmed(std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return std::string(s);
}

struct gatherer {
    const reading& r;
    entities out{};
    std::set<std::string> exported;                        // the classes that a module exports before it defines them

    std::map<std::string, const node*> unnamed;            // structures without a name, until a typedef gives one
    const node* using_now = nullptr;

    // A class's definition; what is declared within it has it as its scope.
    void of_class(const node& n, const std::vector<std::string>& spaces, klass* outer, const std::string& access, const std::string& name = {}) {
        auto made = std::make_unique<klass>();
        auto* k = made.get();
        k->at = &n;
        k->name = name.empty() ? n.name : name;
        std::string arguments;
        for (const auto& i : n.inner) if (i.is("TemplateArgument") && !i.type.empty()) arguments += (arguments.empty() ? "" : ", ") + i.type;
        if (!arguments.empty()) k->name += "<" + arguments + ">";
        k->spaces = spaces;
        k->outer = outer;
        k->access = access;
        k->path = outer ? outer->path + "::" + k->name : joined(spaces) + k->name;
        k->shown = r.shows(n.at) || exported.contains(k->path);
        out.by_path.emplace(k->path, k);
        for (const auto& i : n.inner)
            if (i.is("Base")) k->bases.push_back({ i.type, out.named(i.desugared.empty() ? i.type : i.desugared, spaces, outer), i.has("isVirtual"), i.fact("access") == "public" });
        std::string now = n.fact("tagUsed") == "class" ? "private" : "public";
        for (const auto& i : n.inner) {
            if (i.is("AccessSpecDecl")) { now = i.fact("access"); continue; }
            if (i.has("isImplicit") && !i.is("ConstructorUsingShadowDecl")) continue;
            if (i.is("CXXRecordDecl") && i.name.empty() && i.has("completeDefinition")) {
                // The members of a union without a name are the class's.
                for (const auto& m : i.inner) if (m.is("FieldDecl") && !m.name.empty()) {
                    out.member_of.emplace(m.id, std::pair(k, k->members.size()));
                    k->members.push_back({ &m, m.name, m.type, now, m.has("isBitfield"), true });
                }
                continue;
            }
            if (i.is("FieldDecl")) {
                if (i.name.empty()) continue;
                out.member_of.emplace(i.id, std::pair(k, k->members.size()));
                k->members.push_back({ &i, i.name, i.type, now, i.has("isBitfield") });
                continue;
            }
            declared(i, spaces, k, now);
        }
        out.classes.push_back(std::move(made));
    }
    static std::string joined(const std::vector<std::string>& spaces) {
        std::string s;
        for (const auto& one : spaces) s += one + "::";
        return s;
    }

    static const node* body_of(const node& n) {
        for (const auto& i : n.inner) if (i.is("CompoundStmt") || i.is("CXXTryStmt")) return &i;
        return nullptr;
    }

    void of_routine(const node& n, const std::vector<std::string>& spaces, klass* of, const std::string& access, bool templated, bool befriended, const node& whole) {
        if (const auto before = out.routine_of.find(n.fact("previousDecl")); before != out.routine_of.end()) {
            auto* f = before->second;
            f->all.push_back(&whole);
            if (body_of(n)) f->body = &n;
            f->shown |= r.shows(n.at);
            f->befriended &= befriended;
            f->defaulted |= n.fact("explicitlyDefaulted") == "default";
            out.routine_of.emplace(n.id, f);
            out.routine_of.emplace(whole.id, f);
            return;
        }
        auto made = std::make_unique<routine>();
        auto* f = made.get();
        f->kind = n.is("CXXConstructorDecl") ? routine::constructor : n.is("CXXDestructorDecl") ? routine::destructor : n.is("CXXConversionDecl") ? routine::conversion : routine::ordinary;
        f->at = &n;
        f->all.push_back(&whole);
        f->body = body_of(n) ? &n : nullptr;
        f->of = of;
        f->spaces = spaces;
        f->access = access;
        f->is_static = n.fact("storageClass") == "static";
        f->templated = templated;
        f->befriended = befriended;
        f->is_virtual = n.has("virtual") || std::ranges::any_of(n.inner, [](const node& i) { return i.is("OverrideAttr") || i.is("FinalAttr"); });
        f->is_pure = n.has("pure");
        f->deleted = n.has("explicitlyDeleted") || n.fact("explicitlyDefaulted") == "deleted";
        f->defaulted = n.fact("explicitlyDefaulted") == "default";
        f->symbol = n.fact("mangledName");
        f->shown = r.shows(n.at);
        if (auto s = signature_of(n.type)) {
            f->understood = true;
            f->result = std::move(s->result);
            f->qualifiers = std::move(s->qualifiers);
            f->exceptions = std::move(s->exceptions);
            f->variadic = s->variadic;
        }
        for (const auto& i : n.inner) if (i.is("ParmVarDecl")) f->parameters.push_back(i.type);
        out.routine_of.emplace(n.id, f);
        out.routine_of.emplace(whole.id, f);
        out.routines.push_back(std::move(made));
    }

    void of_variable(const node& n, const std::vector<std::string>& spaces, klass* of, const std::string& access) {
        if (const auto before = out.variable_of.find(n.fact("previousDecl")); before != out.variable_of.end()) {
            before->second->defined |= n.has("init") || n.fact("storageClass") != "extern";
            before->second->shown |= r.shows(n.at);
            out.variable_of.emplace(n.id, before->second);
            return;
        }
        auto v = std::make_unique<variable>();
        v->at = &n;
        v->of = of;
        v->spaces = spaces;
        v->access = access;
        v->type = n.type;
        v->is_static = n.fact("storageClass") == "static";
        v->is_extern = n.fact("storageClass") == "extern";
        v->is_inline = n.has("inline");
        v->defined = n.has("init") || (!of && !v->is_extern);
        v->constant = n.has("constexpr") || (n.has("init") && n.type.starts_with("const "));
        v->symbol = n.fact("mangledName");
        v->shown = r.shows(n.at);
        out.variable_of.emplace(n.id, v.get());
        out.variables.push_back(std::move(v));
    }

    void declared(const node& n, const std::vector<std::string>& spaces, klass* of, const std::string& access) {
        if (n.at.header < 0 && !n.is("LinkageSpecDecl")) return;
        if (of && !n.name.empty() && !n.is("CXXMethodDecl") && !n.is("CXXConstructorDecl") && !n.is("CXXDestructorDecl") && !n.is("CXXConversionDecl") && !n.is("FunctionTemplateDecl")) of->names.insert(n.name);
        if (n.is("NamespaceDecl")) {
            if (n.name.empty()) return;                    // each unit's own
            auto inner = spaces;
            inner.push_back(n.name);
            for (const auto& i : n.inner) declared(i, inner, nullptr, "public");
        } else if (n.is("LinkageSpecDecl") || n.is("ExportDecl")) {
            for (const auto& i : n.inner) declared(i, spaces, of, access);
        } else if (n.is("CXXRecordDecl") || n.is("ClassTemplateSpecializationDecl")) {
            if (n.has("completeDefinition") && !n.name.empty() && !n.has("TemplateInstantiationPattern")) of_class(n, spaces, of, access);
            if (n.has("completeDefinition") && n.name.empty()) unnamed.emplace(n.id, &n);
            if (!n.has("completeDefinition") && !of && r.shows(n.at)) {
                exported.insert(joined(spaces) + n.name);
                if (const auto k = out.by_path.find(joined(spaces) + n.name); k != out.by_path.end()) k->second->shown = true;
            }
        } else if (n.is("TypedefDecl")) {
            // `typedef struct { ... } point;'
            for (const auto& i : n.inner) if (const auto rec = unnamed.find(i.refers); rec != unnamed.end()) of_class(*rec->second, spaces, of, access, n.name);
        } else if (n.is("ExplicitInstantiationDecl")) {
            if (n.has("isExternTemplate")) out.made_elsewhere.push_back(&n);
        } else if (n.is("UsingDecl")) {
            using_now = &n;
        } else if (n.is("ConstructorUsingShadowDecl")) {
            if (of && using_now) for (const auto& i : n.inner) if (i.is("CXXConstructorDecl")) of->inherited.push_back({ using_now, &i });
        } else if (n.is("EnumDecl")) {
            if (of && !n.has("scopedEnumTag")) for (const auto& i : n.inner) if (!i.name.empty()) of->names.insert(i.name);
        } else if (n.is("FunctionDecl") || n.is("CXXMethodDecl") || n.is("CXXConstructorDecl") || n.is("CXXDestructorDecl") || n.is("CXXConversionDecl")) {
            of_routine(n, spaces, of, access, false, false, n);
        } else if (n.is("FunctionTemplateDecl")) {
            for (const auto& i : n.inner)
                if (i.is("FunctionDecl") || i.is("CXXMethodDecl") || i.is("CXXConstructorDecl") || i.is("CXXConversionDecl")) { of_routine(i, spaces, of, access, true, false, n); break; }
        } else if (n.is("FriendDecl")) {
            for (const auto& i : n.inner) {
                if (i.is("FunctionDecl")) of_routine(i, spaces, nullptr, "public", false, true, i);
                if (i.is("FunctionTemplateDecl")) for (const auto& f : i.inner) if (f.is("FunctionDecl")) { of_routine(f, spaces, nullptr, "public", true, true, i); break; }
            }
        } else if (n.is("VarDecl")) of_variable(n, spaces, of, access);
        else if (n.is("ClassTemplateDecl")) of_template(n);
    }

    // A class template is the program's to make: what of it is not defined in the headers it cannot have.
    void of_template(const node& n) {
        std::set<std::string> defined;
        for (const auto& i : n.inner) {
            if (!i.is("CXXRecordDecl")) continue;
            for (const auto& m : i.inner) {
                const bool function = m.is("CXXMethodDecl") || m.is("CXXConstructorDecl") || m.is("CXXDestructorDecl") || m.is("CXXConversionDecl");
                if (function && !m.has("isImplicit") && !m.has("explicitlyDeleted") && !m.has("explicitlyDefaulted") && !m.has("pure") && !body_of(m)) pending.emplace(m.id, std::pair(&m, n.name));
            }
        }
    }
    std::map<std::string, std::pair<const node*, std::string>> pending;       // members of templates without a body so far

    // A member of a template defined after its class.
    void defines(const std::vector<node>& nodes) {
        for (const auto& n : nodes) {
            if (n.is("NamespaceDecl") || n.is("LinkageSpecDecl")) { defines(n.inner); continue; }
            const auto before = n.fact("previousDecl");
            if (!before.empty() && body_of(n)) pending.erase(before);
        }
    }
};

}  // namespace

entities gathered(const reading& r) {
    gatherer g{ r };
    for (const auto& n : r.declarations) g.declared(n, {}, nullptr, "public");
    g.defines(r.declarations);
    for (const auto& [id, m] : g.pending) g.out.undefined.emplace_back(m.first, m.second + "::" + m.first->name);
    return std::move(g.out);
}

klass* entities::named(std::string_view type, const std::vector<std::string>& spaces, const klass* within) const {
    auto name = bare_type(type);
    for (const std::string_view tag : { "class ", "struct ", "union " }) if (name.starts_with(tag)) name.erase(0, tag.size());
    if (name.starts_with("::")) name.erase(0, 2);
    for (const auto* k = within; k; k = k->outer) if (const auto at = by_path.find(k->path + "::" + name); at != by_path.end()) return at->second;
    for (auto n = spaces.size() + 1; n-- > 0;) {
        std::string whole;
        for (std::size_t i = 0; i < n; ++i) whole += spaces[i] + "::";
        if (const auto at = by_path.find(whole + name); at != by_path.end()) return at->second;
    }
    return nullptr;
}

namespace {

// The class, from this one through its bases, that has a type or a constant of this name.
const klass* has_name(const klass* k, const std::string& name) {
    if (k->names.contains(name)) return k;
    for (const auto& b : k->bases) if (b.own) if (const auto* found = has_name(b.own, name)) return found;
    return nullptr;
}

}  // namespace

std::string entities::outside(std::string_view type, const klass* within) const {
    if (!within) return std::string(type);
    changes c;
    bool qualified = false;               // after `::'
    for (const auto& t : tokens_of(type)) {
        if (t.kind == token::blank || t.kind == token::comment || t.kind == token::line) continue;
        const auto w = std::string(word_at(type, t));
        if (!w.empty() && !qualified) {
            const klass* found = nullptr;
            for (const auto* k = within; k && !found; k = k->outer) found = has_name(k, w);
            if (found) c.replace(t.at, t.end(), "::" + found->path + "::" + w);
        }
        qualified = t.kind == token::mark && type.substr(t.at, t.size).ends_with(':');
    }
    return c.applied(type);
}

std::optional<signature> signature_of(std::string_view text) {
    // The list of the parameters is the first in brackets that is not within the name of a type.
    std::size_t open = std::string_view::npos;
    int angles = 0;
    for (std::size_t i = 0; i < text.size() && open == std::string_view::npos; ++i) {
        if (text[i] == '<') ++angles;
        if (text[i] == '>' && i > 0 && text[i - 1] != '-') --angles;
        if (text[i] != '(' || angles > 0) continue;
        if (!trimmed(text.substr(0, i)).ends_with("decltype")) { open = i; break; }
        int depth = 0;
        for (; i < text.size(); ++i) { if (text[i] == '(') ++depth; if (text[i] == ')' && --depth == 0) break; }
    }
    if (open == std::string_view::npos) return std::nullopt;
    int depth = 0;
    std::size_t close = open;
    for (; close < text.size(); ++close) { if (text[close] == '(') ++depth; if (text[close] == ')' && --depth == 0) break; }
    if (close == text.size()) return std::nullopt;
    const auto list = trimmed(text.substr(open + 1, close - open - 1));
    if (list.starts_with("*") || list.starts_with("&")) return std::nullopt;      // it returns the address of a function
    signature s;
    s.result = trimmed(text.substr(0, open));
    s.variadic = list.ends_with("...") && (list == "..." || list.ends_with(", ..."));
    auto rest = trimmed(text.substr(close + 1));
    if (const auto after = rest.find("-> "); after != std::string::npos) {
        s.result = trimmed(std::string_view(rest).substr(after + 3));
        rest = trimmed(std::string_view(rest).substr(0, after));
    }
    const auto throws = std::min(rest.find("noexcept"), rest.find("throw("));
    s.qualifiers = trimmed(std::string_view(rest).substr(0, throws));
    if (throws != std::string::npos) s.exceptions = rest.substr(throws);
    if (s.exceptions == "throw()") s.exceptions = "noexcept";
    return s;
}

std::string bare_type(std::string_view type) {
    auto s = trimmed(type);
    while (s.ends_with('&') || s.ends_with(' ')) s.pop_back();
    if (s.ends_with(" const")) s.erase(s.size() - 6);
    for (const std::string_view q : { "const ", "volatile " }) if (s.starts_with(q)) s.erase(0, q.size());
    return s;
}

}  // namespace okb

// THE C++ INTERFACE OF AN IMAGE for a program of the system: the library's headers with
// what the boundary needs changed in them, and the two sources that meet at the boundary,
// one compiled with the program and one with the library (docs/interface.md).
//
// What the headers define stays where it is written, and the program's compiler makes it.
// What they only declare, and what they define over bytes that are not the program's, is
// passed on. Whether a type crosses, and how a class is laid out, is asked of the
// library's own compiler (support/okb_probe.hpp).
export module openkal.interface.cxx;

import std;
import openkal.interface.image;
import openkal.interface.reader;
import openkal.interface.result;

export namespace okb {

struct cxx_question {
    std::string package;                  // `compat.sqlitecpp', for messages
    std::string stem;                     // `sqlitecpp', of the sources and of the names between the sides
    const question* asked = nullptr;
    const std::vector<image>* images = nullptr;
    const settings* stated = nullptr;
};

std::expected<product, std::string> cxx_interface(const cxx_question& q);

}  // namespace okb

module :private;

import openkal.interface.entities;
import openkal.interface.support;
import openkal.interface.text;
import openkal.interface.units;

namespace okb {
namespace {

const std::vector<std::string> kWindows = { "windows" };
const std::vector<std::string> kWindowsAndMacos = { "macos", "windows" };

struct objection { std::string why; std::vector<std::string> systems; };

// What okb_probe.hpp answers, in its order.
objection said(long verdict) {
    static const char* const reasons[] = {
        "", "a `long double', of which a program of this system has another form", "a `FILE', which is of one side's C library",
        "a structure of the C library that this system lays out otherwise", "a type of the C++ library that has no form at the boundary",
        "the address of an object of the C++ library, whose bytes are each side's own", "a function, which a program of this system calls otherwise",
        "the address of a function within something else", "a variable of a type of the C++ library, whose bytes are each side's own",
        "a stream that is none of its parameters", "a reference to an owner that stays the program's", "an object that can be neither copied nor moved",
        "a list of arguments", "a type that has no form at the boundary",
    };
    objection o{ verdict / 8 < static_cast<long>(std::size(reasons)) ? reasons[verdict / 8] : "a type that has no form at the boundary", {} };
    if ((verdict & 7) == 6) o.systems = kWindowsAndMacos;
    if ((verdict & 7) == 4) o.systems = kWindows;
    return o;
}

struct member_facts { bool plain = true, read = false; long size = 0, align = 0, offset = -1; };

enum special_t { makes, copies, moves, assigns, takes, ends, specials };
struct special { bool possible = false, trivial = false, quiet = false, declared = false; };

struct class_facts {
    // How an object of the class is on the program's side.
    enum kind_t {
        same,            // the same bytes, and the header's own functions
        opaque,          // the library's bytes where they are not the same
        thrown,          // an exception: it lies with the library
        memberwise,      // a structure of public members: each side's own, crossing by its members
        own,             // of the headers alone: no function of the library knows of it
    } kind = same;
    long size = 0, align = 0, verdict = 0;
    bool polymorphic = false, abstract = false, aggregate = false, sealed = false, empty = false;
    bool flat = false;
    bool built = false;                   // the library builds and ends its objects
    bool derived = false;                 // a class of the library derives from it
    bool introduces = false;              // the first with virtual functions
    std::array<special, specials> life;
    std::vector<member_facts> members;
    std::optional<objection> against;
};

enum class fate { stays, passed, lost };
struct routine_facts {
    fate to = fate::stays;
    std::optional<objection> against;     // on some systems, where it is passed
    std::vector<long> verdicts;           // of the result, then of each parameter
    bool copied = false;                  // it returns a constant reference to what crosses as a value
    bool own_long = false;                // its `long' is the program's, and is widened on the way
    std::vector<std::string> one_on;      // the systems of which another is the same function
};

// A constructor a class has from its base by `using base::base'.
struct taken_over { const klass* of; const node* by; std::vector<std::string> parameters; std::string symbol; };

struct cxx_side {
    const cxx_question& q;
    reading r;
    entities e;
    std::map<const klass*, class_facts> of_class;
    std::map<const routine*, routine_facts> of_routine;
    std::vector<taken_over> inherited;
    std::vector<std::pair<place, absence>> missing;
    std::string space = "okb_" + q.stem;            // what `okb_own' is in this interface

    // --- the compiler's answers -------------------------------------------------------

    std::string unit;                     // the questions
    void ask(const std::string& name, const std::string& expression, const std::vector<std::string>& spaces = {}) {
        const auto one = std::format("enum {{ okb_v_{} = int({}) }};", name, expression);
        unit += spaces.empty() ? one + "\n" : within(spaces, one) + "\n";
    }
    static std::string within(const std::vector<std::string>& spaces, const std::string& text) {
        std::string open, close;
        for (const auto& s : spaces) { open += "namespace " + s + " { "; close += " }"; }
        return open + text + close;
    }
    std::expected<std::map<std::string, long>, std::string> answers(const std::string& stated) {
        if (unit.empty()) return {};          // a library of functions alone has no class to ask of
        const auto at = q.asked->scratch / "support";
        std::filesystem::create_directories(at);
        for (const auto& [name, text] : { std::pair("okb_class.hpp", support_class()), std::pair("okb_cxx.hpp", support_cxx()), std::pair("okb_probe.hpp", support_probe()) })
            std::ofstream(at / name, std::ios::binary | std::ios::trunc) << text;
        const auto all = probed(*q.asked, r, std::format("#define OKB_LIBRARY\n#include \"{}\"\nnamespace P = okb_own::probe;\n{}{}", (at / "okb_probe.hpp").generic_string(), stated, std::exchange(unit, {})), "okb_v_");
        if (!all) return std::unexpected(all.error());
        std::map<std::string, long> out;
        for (const auto& [name, n] : *all) if (const auto v = value_in(n)) out.emplace(name.substr(6), *v);
        return out;
    }
    static std::optional<long> value_in(const node& n) {
        if (n.has("value")) {
            const auto v = n.fact("value");
            if (v == "true") return 1;
            long out = 0;
            return std::from_chars(v.data(), v.data() + v.size(), out).ec == std::errc{} ? std::optional(out) : std::nullopt;
        }
        for (const auto& i : n.inner) if (auto v = value_in(i)) return v;
        return std::nullopt;
    }

    static std::string whole(const klass& k) { return "::" + k.path; }

    // Every class: its size, what it can do, and whether its members are the same bytes on both sides.
    std::expected<void, std::string> classes() {
        std::string first, stated;
        for (const auto& k : e.classes) {
            first += std::format("template <> inline constexpr bool P::of_library<{0}> = true;\ntemplate <> inline constexpr bool okb_own::exception_of<{0}> = __is_base_of(std::exception, {0});\n", whole(*k));
            stated += std::format("template <> inline constexpr bool P::flat<{}> = {};\n", whole(*k), flat(*k));
        }
        std::size_t i = 0;
        for (const auto& k : e.classes) {
            const auto x = whole(*k);
            const auto n = i++;
            ask(std::format("c{}_size", n), std::format("sizeof({})", x));
            ask(std::format("c{}_align", n), std::format("alignof({})", x));
            ask(std::format("c{}_is", n), std::format("__is_polymorphic({0}) | __is_abstract({0}) << 1 | __is_aggregate({0}) << 2 | __is_final({0}) << 3 | __is_base_of(std::exception, {0}) << 4 | __is_empty({0}) << 5 | P::flat<{0}> << 6", x));
            ask(std::format("c{}_life", n), std::format(
                "std::is_default_constructible_v<{0}> | std::is_copy_constructible_v<{0}> << 1 | std::is_move_constructible_v<{0}> << 2 | std::is_copy_assignable_v<{0}> << 3 | std::is_move_assignable_v<{0}> << 4 | std::is_destructible_v<{0}> << 5 | "
                "std::is_trivially_default_constructible_v<{0}> << 6 | std::is_trivially_copy_constructible_v<{0}> << 7 | std::is_trivially_move_constructible_v<{0}> << 8 | std::is_trivially_copy_assignable_v<{0}> << 9 | std::is_trivially_move_assignable_v<{0}> << 10 | std::is_trivially_destructible_v<{0}> << 11 | "
                "std::is_nothrow_default_constructible_v<{0}> << 12 | std::is_nothrow_copy_constructible_v<{0}> << 13 | std::is_nothrow_move_constructible_v<{0}> << 14 | std::is_nothrow_copy_assignable_v<{0}> << 15 | std::is_nothrow_move_assignable_v<{0}> << 16 | std::is_nothrow_destructible_v<{0}> << 17", x));
            for (std::size_t m = 0; m < k->members.size(); ++m) {
                const auto member = std::format("{}::{}", x, k->members[m].name);
                const auto id = std::format("c{}_{}", n, m);
                ask(id + "_plain", std::format("P::plain<decltype({})>()", member));
                ask(id + "_size", std::format("P::extent<decltype({})>::size", member));
                ask(id + "_align", std::format("P::extent<decltype({})>::align", member));
                if (!k->members[m].bits) ask(id + "_at", std::format("__builtin_offsetof({}, {})", x, k->members[m].name));
            }
        }
        const auto got = answers(first + stated);
        if (!got) return std::unexpected(got.error());
        const auto value = [&](const std::string& name) { const auto v = got->find(name); return v == got->end() ? -1 : v->second; };
        i = 0;
        for (const auto& k : e.classes) {
            auto& f = of_class[k.get()];
            const auto n = i++;
            const auto is = value(std::format("c{}_is", n)), life = value(std::format("c{}_life", n));
            if (is < 0) return std::unexpected(std::format("what `{}' is cannot be asked of the compiler", k->path));
            f.size = value(std::format("c{}_size", n));
            f.align = value(std::format("c{}_align", n));
            f.polymorphic = is & 1;
            f.abstract = is & 2;
            f.aggregate = is & 4;
            f.sealed = is & 8;
            f.empty = is & 32;
            f.flat = is & 64;
            for (int s = 0; s < specials; ++s) f.life[static_cast<std::size_t>(s)] = { (life >> s & 1) != 0, (life >> (s + 6) & 1) != 0, (life >> (s + 12) & 1) != 0, false };
            for (std::size_t m = 0; m < k->members.size(); ++m) {
                const auto id = std::format("c{}_{}", n, m);
                f.members.push_back({ value(id + "_plain") == 1, false, value(id + "_size"), value(id + "_align"), value(id + "_at") });
            }
            for (const auto& b : k->bases) if (b.own) of_class[b.own].derived = true;
            f.introduces = f.polymorphic && std::ranges::none_of(k->bases, [&](const auto& b) { return b.own && of_class[b.own].polymorphic; });
            f.kind = is & 16 ? class_facts::thrown : f.flat ? class_facts::same : class_facts::opaque;
        }
        for (const auto& u : e.routines) if (u->of) if (const auto s = special_of(*u)) of_class[u->of].life[*s].declared = true;
        return {};
    }
    // Whether the class is the same bytes: its bases and its members are, and it has no table of virtual functions.
    static std::string flat(const klass& k) {
        std::string out = std::format("!__is_polymorphic({})", whole(k));
        for (const auto& b : k.bases) {
            if (b.is_virtual) return "false";
            out += b.own ? std::format(" && P::flat<{}>", whole(*b.own)) : std::format(" && std::is_empty_v<{}>", b.type);
        }
        for (const auto& m : k.members) out += std::format(" && P::plain<decltype({}::{})>()", whole(k), m.name);
        return out;
    }

    // Which of the six a routine is, where it is one.
    static std::optional<std::size_t> special_of(const routine& u) {
        if (u.templated || !u.of) return std::nullopt;
        if (u.kind == routine::destructor) return ends;
        const bool one = u.parameters.size() == 1 && bare_type(u.parameters[0]).ends_with(u.of->name) && u.parameters[0].ends_with('&');
        const bool rvalue = one && u.parameters[0].ends_with("&&");
        if (u.kind == routine::constructor) return u.parameters.empty() ? std::optional<std::size_t>(makes) : !one ? std::nullopt : std::optional<std::size_t>(rvalue ? moves : copies);
        if (u.at->name == "operator=" && one) return rvalue ? takes : assigns;
        return std::nullopt;
    }
    static bool delegates(const routine& u) {
        return u.body && std::ranges::any_of(u.body->inner, [](const node& i) { return i.is("CXXCtorInitializer") && i.has("delegatingInit"); });
    }

    // --- what each class is -------------------------------------------------------------

    void lost_class(const klass& k, objection o) {
        if (k.named_by_all()) missing.emplace_back(k.at->at, absence{ k.path, named(r, k.at->at), o.why, o.systems });
        of_class[&k].against = std::move(o);
    }

    static bool mentions(std::string_view type, const klass& k) {
        const auto name = std::string_view(k.name).substr(0, k.name.find('<'));
        return std::ranges::any_of(tokens_of(type), [&](const token& t) { return word_at(type, t) == name; });
    }

    void kinds() {
        // A structure of public members, of which one is of the C++ library, and that is only its members.
        const auto only_members = [&](const klass& k, const class_facts& f) {
            return f.aggregate && !f.flat && k.bases.empty() && !k.members.empty()
                   && std::ranges::all_of(k.members, [](const auto& m) { return m.access == "public" && !m.bits && !m.in_union && !m.type.contains('['); })
                   && std::ranges::none_of(e.routines, [&](const auto& u) { return u->of == &k && !u->body && !u->deleted && !u->defaulted && !u->templated; });
        };
        for (const auto& k : e.classes) if (auto& f = of_class[k.get()]; f.kind == class_facts::opaque && only_members(*k, f)) f.kind = class_facts::memberwise;
        headers_alone();
        for (const auto& k : e.classes) {
            auto& f = of_class[k.get()];
            if (f.kind != class_facts::opaque && f.kind != class_facts::thrown) continue;
            if (std::ranges::any_of(k->bases, [](const auto& b) { return b.is_virtual; })) lost_class(*k, { "it has a virtual base", {} });
            else if (f.kind == class_facts::thrown) of_an_exception(*k);
            else {
                if (std::ranges::count_if(k->bases, [&](const auto& b) { return b.own && of_class[b.own].polymorphic; }) > 1) lost_class(*k, { "two of its bases have virtual functions", {} });
                for (std::size_t m = 0; m < k->members.size(); ++m)
                    if (k->members[m].in_union && !f.members[m].plain) { lost_class(*k, { std::format("its member `{}' is of a union, and of a type whose bytes are each side's own", k->members[m].name), {} }); break; }
                for (const auto& b : k->bases)
                    if (!b.own && b.is_public) lost_class(*k, { std::format("its base `{}', a class of another library, whose bytes are each side's own", b.type), {} });
            }
            // A program that derives from it would have functions of its own called by the library, and has not.
            if (f.polymorphic && f.kind != class_facts::thrown && !f.sealed && !f.against && k->named_by_all() && !std::ranges::contains(q.stated->closed, k->path))
                missing.emplace_back(k->at->at, absence{ k->path, named(r, k->at->at), "a class with virtual functions, from which a class of the program cannot derive", {} });
            for (std::size_t m = 0; m < k->members.size(); ++m)
                if (f.kind == class_facts::opaque && !f.members[m].plain && k->members[m].access == "public" && k->named_by_all())
                    missing.emplace_back(k->members[m].at->at, absence{ k->path + "::" + k->members[m].name, named(r, k->members[m].at->at), "a member of a type of the C++ library, whose bytes are each side's own", {} });
        }
        for (const auto& k : e.classes) {
            auto& f = of_class[k.get()];
            f.built = f.kind == class_facts::opaque;
            if (f.kind == class_facts::same)
                f.built = std::ranges::any_of(e.routines, [&](const auto& u) {
                    return u->of == k.get() && !u->templated && !u->body && !u->deleted && !u->defaulted && (u->kind == routine::constructor || special_of(*u));
                });
        }
        // The bases of an object the library builds are built with it.
        for (std::size_t round = 0; round < e.classes.size(); ++round)
            for (const auto& k : e.classes) if (of_class[k.get()].built)
                for (const auto& b : k->bases) if (b.own && !(of_class[b.own].life[ends].trivial && !has_constructor(*b.own))) of_class[b.own].built = true;
    }
    bool has_constructor(const klass& k) const {
        return std::ranges::any_of(e.routines, [&](const auto& u) { return u->of == &k && u->kind == routine::constructor; }) || !k.inherited.empty();
    }

    // A class that the headers define whole and that nothing the library compiled is said to know of is the program's own.
    void headers_alone() {
        const auto defined = [&](const klass& k) {
            return std::ranges::all_of(e.routines, [&](const auto& u) { return u->of != &k || u->body || u->deleted || u->defaulted || u->templated; });
        };
        std::set<const klass*> alone;
        for (const auto& k : e.classes) if (of_class[k.get()].kind == class_facts::opaque && !k->outer && defined(*k)) alone.insert(k.get());
        const auto known = [&](const klass& k) {
            for (const auto& u : e.routines) {
                if (u->body || u->templated || (u->of && alone.contains(u->of))) continue;
                if (mentions(u->result, k) || std::ranges::any_of(u->parameters, [&](const auto& p) { return mentions(p, k); })) return true;
            }
            for (const auto& v : e.variables) if (mentions(v->type, k)) return true;
            for (const auto& other : e.classes) {
                if (alone.contains(other.get())) continue;
                if (std::ranges::any_of(other->members, [&](const auto& m) { return mentions(m.type, k); }) || std::ranges::any_of(other->bases, [&](const auto& b) { return b.own == &k; })) return true;
            }
            return false;
        };
        for (std::size_t before = alone.size() + 1; before != alone.size();) {
            before = alone.size();
            std::erase_if(alone, [&](const klass* k) { return known(*k); });
        }
        for (const auto* k : alone) of_class[k].kind = class_facts::own;
    }

    // The exceptions of the C++ library that are not made of a message.
    static const std::set<std::string_view>& of_their_own() {
        static const std::set<std::string_view> all = { "std::exception", "std::bad_alloc", "std::bad_cast", "std::bad_typeid", "std::bad_function_call", "std::bad_weak_ptr", "std::bad_optional_access", "std::bad_exception" };
        return all;
    }
    // An exception lies with the library; the program's own base says what it says.
    void of_an_exception(const klass& k) {
        static const std::set<std::string_view> that_say = { "std::logic_error", "std::domain_error", "std::invalid_argument", "std::length_error", "std::out_of_range", "std::runtime_error", "std::range_error", "std::overflow_error", "std::underflow_error" };
        if (k.bases.size() != 1) return lost_class(k, { "an exception with more than one base", {} });
        const auto& b = k.bases.front();
        if (!b.own && !that_say.contains(b.type) && !of_their_own().contains(b.type)) lost_class(k, { std::format("an exception whose base is `{}'", b.type), {} });
        for (const auto& m : k.members) if (m.access == "public") missing.emplace_back(m.at->at, absence{ k.path + "::" + m.name, named(r, m.at->at), "a member of an exception, which lies with the library", {} });
    }

    // --- what crosses --------------------------------------------------------------------------

    std::string result_of(const routine& u) const { return e.outside(u.result, u.of); }
    std::vector<std::string> parameters_of(const routine& u) const {
        std::vector<std::string> out;
        for (const auto& p : u.parameters) out.push_back(e.outside(p, u.of));
        return out;
    }
    static std::string joined(const std::vector<std::string>& parts, std::string_view by = ", ") {
        std::string out;
        for (const auto& p : parts) out += (out.empty() ? "" : std::string(by)) + p;
        return out;
    }
    std::string stated_of_classes() const {
        std::string out;
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            out += std::format("template <> inline constexpr bool P::of_library<{0}> = true;\n", whole(*k));
            if (f.kind == class_facts::thrown) out += std::format("template <> inline constexpr bool okb_own::exception_of<{}> = true;\n", whole(*k));
            if (f.kind == class_facts::memberwise) out += std::format("template <> inline constexpr bool P::memberwise<{}> = true;\n", whole(*k));
        }
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            out += std::format("template <> inline constexpr bool P::flat<{}> = {};\n", whole(*k), f.kind == class_facts::memberwise ? "false" : flat(*k));
            if (f.kind != class_facts::memberwise) continue;
            std::vector<std::string> each;
            for (const auto& m : k->members) each.push_back(std::format("P::crosses<decltype({}::{})>()", whole(*k), m.name));
            out += std::format("template <> inline constexpr int P::members_verdict<{}> = P::worst_of({});\n", whole(*k), joined(each));
        }
        return out;
    }
    std::expected<void, std::string> crossings() {
        std::size_t i = 0;
        for (const auto& u : e.routines) {
            const auto n = i++;
            if (u->templated || u->deleted || !u->understood) continue;
            const auto types = parameters_of(*u);
            const bool returns = u->kind == routine::ordinary || u->kind == routine::conversion;
            if (returns) {
                std::vector<std::string> all{ result_of(*u) };
                all.insert(all.end(), types.begin(), types.end());
                ask(std::format("r{}_0", n), std::format("P::result<{}>()", joined(all)), u->spaces);
                ask(std::format("r{}_copied", n), std::format("P::copied<{}>()", all.front()), u->spaces);
            }
            for (std::size_t p = 0; p < types.size(); ++p) ask(std::format("r{}_{}", n, p + 1), std::format("P::parameter<{}>()", types[p]), u->spaces);
        }
        i = 0;
        for (const auto& k : e.classes) {
            const auto n = i++;
            for (std::size_t m = 0; m < k->members.size(); ++m) {
                ask(std::format("m{}_{}_plain", n, m), std::format("P::plain<decltype({}::{})>()", whole(*k), k->members[m].name));
                ask(std::format("m{}_{}", n, m), std::format("P::crosses<decltype({}::{})>() | (P::owns<decltype({}::{})>() ? 4096 : 0)", whole(*k), k->members[m].name, whole(*k), k->members[m].name));
            }
            ask(std::format("k{}", n), std::format("P::flat<{0}> | P::members_verdict<{0}> << 1", whole(*k)));
        }
        i = 0;
        for (const auto& v : e.variables) {
            ask(std::format("v{}", i), std::format("P::plain<{}>()", e.outside(v->type, v->of)), v->spaces);
            ask(std::format("v{}_to", i++), std::format("P::target<{}>()", e.outside(v->type, v->of)), v->spaces);
        }
        auto got = answers(stated_of_classes());
        if (!got) return std::unexpected(got.error());
        i = 0;
        for (const auto& u : e.routines) {
            auto& f = of_routine[u.get()];
            const auto n = i++;
            if (u->templated || u->deleted || !u->understood) continue;
            const auto value = [&](const std::string& name) { const auto v = got->find(name); return v == got->end() ? 13 * 8 + 7L : v->second; };
            f.verdicts.push_back(u->kind == routine::ordinary || u->kind == routine::conversion ? value(std::format("r{}_0", n)) : 0);
            for (std::size_t p = 0; p < u->parameters.size(); ++p) f.verdicts.push_back(value(std::format("r{}_{}", n, p + 1)));
            f.copied = value(std::format("r{}_copied", n)) == 1;
        }
        i = 0;
        for (const auto& k : e.classes) {
            auto& f = of_class[k.get()];
            const auto n = i++;
            const auto flat_now = got->contains(std::format("k{}", n)) ? got->at(std::format("k{}", n)) : 0;
            f.verdict = flat_now >> 1;
            // The address of a structure that crosses by its members leads to each side's own bytes.
            if (f.kind == class_facts::same && !(flat_now & 1)) { f.kind = class_facts::opaque; f.built = true; }
            for (std::size_t m = 0; m < k->members.size(); ++m) {
                f.members[m].plain = got->contains(std::format("m{}_{}_plain", n, m)) && got->at(std::format("m{}_{}_plain", n, m)) == 1;
                const auto c = got->find(std::format("m{}_{}", n, m));
                f.members[m].read = c != got->end() && c->second == 0;          // it can be; whether it is is seen in the bodies
            }
        }
        answered = std::move(*got);
        return {};
    }
    std::map<std::string, long> answered;

    // FUNCTIONS THAT ARE ONE ELSEWHERE. The names of a width of 64 bits stand for `long' in an image. On Windows they
    // stand for `long long', which the image's `long' is there too, and on macOS some of them do. Of functions of one
    // name that a system does not tell apart, those that take a `long' as a value take the program's own, widened on
    // the way. Those that this leaves alike are one there, and the one that says the least of such words stays.
    struct width { std::string_view name, windows, macos; };
    static constexpr std::array<width, 14> widths{ {
        { "okb_long", "long long", "long" },           { "okb_ulong", "unsigned long long", "unsigned long" },
        { "int64_t", "long long", "long long" },       { "uint64_t", "unsigned long long", "unsigned long long" },
        { "int_least64_t", "long long", "long long" }, { "uint_least64_t", "unsigned long long", "unsigned long long" },
        { "int_fast64_t", "long long", "long long" },  { "uint_fast64_t", "unsigned long long", "unsigned long long" },
        { "intmax_t", "long long", "long" },           { "uintmax_t", "unsigned long long", "unsigned long" },
        { "intptr_t", "long long", "long" },           { "uintptr_t", "unsigned long long", "unsigned long" },
        { "ptrdiff_t", "long long", "long" },          { "size_t", "unsigned long long", "unsigned long" },
    } };
    static const width* width_of(std::string_view word) {
        const auto at = std::ranges::find_if(widths, [&](const width& w) { return w.name == word; });
        return at == widths.end() ? nullptr : &*at;
    }
    static bool says_long(std::string_view type) { const auto t = with_widths(type, {}); return t.contains("okb_long") || t.contains("okb_ulong"); }
    static bool widened(std::string_view type) { return says_long(type) && !type.contains('*') && (!type.ends_with('&') || type.contains("const")); }
    static long says_such(const routine* u) {
        return std::ranges::count_if(u->parameters, [](std::string_view p) { return says_long(p) || std::ranges::any_of(tokens_of(p), [&](const token& t) { return width_of(word_at(p, t)); }); });
    }

    // The parameters as the system's compiler has them, a `long' being the program's own or the image's.
    static std::string parameters_on(const std::string& system, const routine& u, bool own_long) {
        std::string out;
        for (std::string_view type : u.parameters) {
            if (type.starts_with("const ") && !type.ends_with('&') && !type.ends_with('*')) type.remove_prefix(6);
            out += (out.empty() ? "" : ", ") + on_system(system, own_long && widened(type) ? std::string(type) : with_widths(type, {}));
        }
        return out;
    }
    static std::string on_system(const std::string& system, const std::string& type) {
        std::string out;
        for (const auto& t : tokens_of(type)) {
            const auto* w = width_of(word_at(type, t));
            if (w && out.ends_with("std::")) out.resize(out.size() - 5);
            out += w ? (system == "windows" ? w->windows : w->macos) : std::string_view(type).substr(t.at, t.size);
        }
        return out;
    }

    void told_apart(const std::string& system) {
        std::map<std::string, std::map<std::string, std::vector<const routine*>>> all;      // by the image's `long', then by the program's
        for (const auto& u : e.routines) {
            if (u->templated || u->deleted || !u->understood) continue;
            const auto name = std::format("{} {} ", u->path(), u->qualifiers);
            all[name + parameters_on(system, *u, false)][parameters_on(system, *u, true)].push_back(u.get());
        }
        for (const auto& [_, by_own_long] : all) one_of_each(system, by_own_long);
    }
    void one_of_each(const std::string& system, const std::map<std::string, std::vector<const routine*>>& by_own_long) {
        for (const auto& [_, same] : by_own_long) {
            const auto* stays = *std::ranges::min_element(same, [](const routine* a, const routine* b) { return says_such(a) < says_such(b); });
            for (const auto* u : same) {
                if (by_own_long.size() > 1 && std::ranges::any_of(u->parameters, widened)) of_routine[u].own_long = true;
                if (u != stays) of_routine[u].one_on.push_back(system);
            }
        }
    }

    // --- what becomes of each function -------------------------------------------------------------

    // What a body says of the library's declarations.
    struct uses {
        std::set<const routine*> routines;
        std::set<const variable*> variables;
        std::set<std::pair<const klass*, std::size_t>> members;      // read as a value
        std::set<std::pair<const klass*, std::size_t>> touched;      // used in any other way
        bool keeps = false;                                         // a variable of its own that outlives a call
    };
    void look(const node& n, const routine& of, uses& u, bool read) const {
        if (n.is("VarDecl") && n.fact("storageClass") == "static" && !n.has("constexpr")) u.keeps = true;
        if (!n.refers.empty()) {
            if (const auto f = e.routine_of.find(n.refers); f != e.routine_of.end()) u.routines.insert(f->second);
            if (const auto v = e.variable_of.find(n.refers); v != e.variable_of.end()) u.variables.insert(v->second);
            if (const auto m = e.member_of.find(n.refers); m != e.member_of.end()) (read ? u.members : u.touched).insert(m->second);
        }
        if (n.is("CXXConstructExpr") || n.is("CXXTemporaryObjectExpr")) if (const auto* f = constructor(n, of)) u.routines.insert(f);
        static const std::set<std::string_view> takes_values = { "CXXConstructExpr", "CXXTemporaryObjectExpr", "ReturnStmt" };
        static const std::set<std::string_view> passes_on = { "ParenExpr", "ImplicitCastExpr", "CXXBindTemporaryExpr", "MaterializeTemporaryExpr", "ExprWithCleanups" };
        const bool call = n.is("CallExpr") || n.is("CXXMemberCallExpr");
        for (std::size_t i = 0; i < n.inner.size(); ++i) look(n.inner[i], of, u, takes_values.contains(n.kind) || (passes_on.contains(n.kind) && read) || (call && i > 0));
    }
    const routine* constructor(const node& n, const routine& of) const {
        const auto* k = e.named(n.desugared.empty() ? n.type : n.desugared, of.spaces, of.of);
        if (!k) return nullptr;
        for (const auto& u : e.routines) if (u->of == k && u->kind == routine::constructor && u->at->type == n.fact("ctorType")) return u.get();
        return nullptr;
    }

    bool offered(const std::string& symbol) const { return std::ranges::all_of(*q.images, [&](const image& i) { return i.offers.contains(symbol); }); }
    bool absent(const std::string& path) const { return std::ranges::any_of(q.stated->absent, [&](const auto& p) { return matches(p, path); }); }
    std::string instead_of(const std::string& path) const {
        for (const auto& [source, names] : q.stated->provided) if (std::ranges::contains(names, path)) return source;
        return {};
    }

    // Whether the class builds the function, whatever the header says of it: one of the six, and every
    // constructor that does not go through another.
    bool of_its_life(const routine& u) const {
        if (!u.of || u.templated || u.deleted) return false;
        const auto& f = of_class.at(u.of);
        if (!f.built) return false;
        if (const auto s = special_of(u)) return !(u.defaulted && f.life[*s].trivial) && !delegates(u);
        return u.kind == routine::constructor && !delegates(u);
    }

    bool is_virtual(const routine& u) const { return u.is_virtual || (u.of && !u.templated && !u.is_static && overrides(*u.of, u)); }
    bool overrides(const klass& k, const routine& u) const {
        return std::ranges::any_of(k.bases, [&](const auto& b) {
            if (!b.own) return false;
            return overrides(*b.own, u) || std::ranges::any_of(e.routines, [&](const auto& v) { return v->of == b.own && v->is_virtual && v->at->name == u.at->name && v->parameters == u.parameters && v->qualifiers == u.qualifiers; });
        });
    }

    // Why it cannot be passed on, where it cannot.
    std::optional<objection> against(const routine& u) const {
        const auto& f = of_routine.at(&u);
        if (!u.understood) return objection{ std::format("its type is not understood: {}", u.at->type), {} };
        if (u.variadic) return objection{ "it takes `...', and nothing says what follows", {} };
        if (u.of && of_class.at(u.of).against) return objection{ std::format("of `{}': {}", u.of->path, of_class.at(u.of).against->why), of_class.at(u.of).against->systems };
        if (u.of && of_class.at(u.of).abstract && u.kind == routine::constructor) return objection{ "a class with functions it does not define, from which a class of the program cannot derive", {} };
        if (u.qualifiers.contains("volatile")) return objection{ "a function of a volatile object", {} };
        if (const auto* k = unnameable(u)) return objection{ std::format("it is of `{}', which {}", k->path, k->in_reach() ? "is private to its class" : "its module does not export"), {} };
        std::optional<objection> worst;
        for (std::size_t i = 0; i < f.verdicts.size(); ++i) {
            if (!f.verdicts[i]) continue;
            auto o = said(f.verdicts[i]);
            const auto name = i ? parameter_name(u, i - 1) : std::string();
            o.why = i == 0 ? std::format("it returns {}", o.why) : name.empty() ? std::format("it takes {}", o.why) : std::format("`{}' is {}", name, o.why);
            if (!worst || (!worst->systems.empty() && (o.systems.empty() || o.systems.size() > worst->systems.size()))) worst = std::move(o);
        }
        return worst;
    }
    // A class of its type that neither source has a name for: one its module does not export, or a private one of
    // which the program has to say what its members are.
    const klass* unnameable(const routine& u) const {
        const auto of = [&](const std::string& type) -> const klass* {
            auto t = bare_type(type);
            while (t.ends_with('*') || t.ends_with(' ')) t.pop_back();
            const auto* k = e.named(bare_type(t), u.spaces, u.of);
            const auto kind = k ? of_class.at(k).kind : class_facts::same;
            return k && (!k->in_reach() || ((kind == class_facts::memberwise || kind == class_facts::thrown) && !k->named_by_all())) ? k : nullptr;
        };
        if (const auto* k = of(u.result)) return k;
        for (const auto& p : u.parameters) if (const auto* k = of(p)) return k;
        return nullptr;
    }
    static std::string parameter_name(const routine& u, std::size_t n) {
        for (const auto& i : u.at->inner) if (i.is("ParmVarDecl") && n-- == 0) return i.name;
        return {};
    }

    void lose(const routine& u, objection o) {
        auto& f = of_routine[&u];
        const bool everywhere = o.systems.empty();
        if (everywhere) f.to = fate::lost;
        if (!u.named_by_all()) return;           // no loss to a program, which has no name for it
        if (!f.against) missing.emplace_back(u.at->at, absence{ u.path(), named(r, u.at->at), o.why, o.systems });
        f.against = std::move(o);
    }

    void fates() {
        std::set<const routine*> gone;                      // what no body on the program's side can use
        const auto pass = [&](const routine& u) {
            auto& f = of_routine[&u];
            if (f.to == fate::lost) return;
            if (!u.in_reach()) { f.to = fate::lost; gone.insert(&u); return; }
            f.to = fate::passed;
            if (auto o = against(u)) { gone.insert(&u); lose(u, std::move(*o)); return; }
        };
        for (const auto& u : e.routines) {
            auto& f = of_routine[u.get()];
            if (u->of && of_class.at(u->of).kind == class_facts::own) continue;
            if (u->deleted || !instead_of(u->path()).empty()) continue;
            if (u->templated) {
                if (!u->body) lose(*u, { "a template that the headers do not define", {} });
                continue;
            }
            const auto kind = u->of ? of_class.at(u->of).kind : class_facts::same;
            if (kind == class_facts::thrown && special_of(*u) && *special_of(*u) != makes) continue;      // `object' copies and ends it
            if (of_its_life(*u) || (kind == class_facts::thrown && u->kind == routine::constructor && !delegates(*u))) { pass(*u); continue; }
            // Which function of a virtual one's is called is the object's to say, and the object is the library's.
            if (kind == class_facts::opaque && is_virtual(*u)) { pass(*u); continue; }
            if (u->body) { uses w; look(*u->body, *u, w, false); if (w.keeps) pass(*u); continue; }
            if (u->defaulted) { if (kind == class_facts::opaque) pass(*u); continue; }
            if (u->is_pure || offered(u->symbol)) { pass(*u); continue; }
            f.to = fate::lost;
            gone.insert(u.get());
            if (!absent(u->path())) lose(*u, { "the image does not export it", {} });
        }
        // What is defined in the headers stays there, unless it uses what is not on this side.
        for (bool more = true; more;) {
            more = false;
            for (const auto& u : e.routines) {
                auto& f = of_routine[u.get()];
                if (f.to != fate::stays || !u->body || (u->of && of_class.at(u->of).kind == class_facts::own)) continue;
                uses w;
                look(*u->body, *u, w, false);
                const auto why = stands_in_the_way(w, *u, gone);
                if (!why) continue;
                more = true;
                if (u->templated) { gone.insert(u.get()); lose(*u, { *why, {} }); f.to = fate::lost; }
                else pass(*u);
            }
        }
        for (const auto& [n, path] : e.undefined) missing.emplace_back(n->at, absence{ path, named(r, n->at), "a member of a template that the headers do not define", {} });
    }
    // The first thing a body uses that the program's side has not.
    std::optional<std::string> stands_in_the_way(const uses& w, const routine& u, const std::set<const routine*>& gone) {
        for (const auto* f : w.routines) if (gone.contains(f)) return std::format("it uses `{}', which the program does not have", f->path());
        const auto there = [&](const auto& m) { const auto& f = of_class.at(m.first); return f.kind == class_facts::own || f.kind == class_facts::memberwise || (f.kind != class_facts::thrown && f.members[m.second].plain); };
        for (const auto& m : w.touched) if (!there(m)) return std::format("it uses `{}::{}', whose bytes are the library's", m.first->path, m.first->members[m.second].name);
        for (const auto& m : w.members) {
            if (there(m)) continue;
            // A template reads it by its value, where it has one.
            if (!u.templated || of_class.at(m.first).kind == class_facts::thrown || !of_class.at(m.first).members[m.second].read) return std::format("it uses `{}::{}', whose bytes are the library's", m.first->path, m.first->members[m.second].name);
            read_by_templates.insert(m);
        }
        return std::nullopt;
    }
    std::set<std::pair<const klass*, std::size_t>> read_by_templates;

    // --- names -----------------------------------------------------------------------------------------

    std::string symbol(const std::string& of_the_library) const { return "okb_" + of_the_library; }
    static std::string symbol(const klass& k, std::string_view what) {
        std::string out = "okb_";
        for (const char c : k.path) out += std::isalnum(static_cast<unsigned char>(c)) ? c : '_';
        return std::format("{}__{}", out, what);
    }
    static std::string in_space(const klass& k) {           // `Database::Deleter', within its namespaces
        return k.outer ? in_space(*k.outer) + "::" + k.name : k.name;
    }
    std::string as(const std::string& type) const { return std::format("::{}::as<{}>", space, with_widths(type, {})); }

    static constexpr std::string_view special_names[] = { "makes", "copies", "moves", "assigns", "takes", "ends" };

    // The special functions of a class that the header does not state and the program's compiler would make otherwise.
    std::vector<std::size_t> implicit(const klass& k) const {
        std::vector<std::size_t> out;
        const auto& f = of_class.at(&k);
        if (!f.built) return out;
        for (std::size_t s = 0; s < specials; ++s) {
            const auto& l = f.life[s];
            if (l.declared || (l.possible && l.trivial && s != makes)) continue;
            if (s == makes && (has_constructor(k) || !l.possible)) continue;
            out.push_back(s);
        }
        return out;
    }

    // --- the program's headers -----------------------------------------------------------------------------

    header& in(const place& at) { return r.headers[static_cast<std::size_t>(at.header)]; }
    // The module a declaration is of; none for a header's.
    std::string module_at(const place& at) const {
        const auto* u = at.header < 0 ? nullptr : r.headers[static_cast<std::size_t>(at.header)].of;
        return u ? u->module : std::string();
    }
    // Where a declaration begins, with the `export' before it.
    static std::size_t with_export(const header& h, std::size_t begin) {
        if (h.of) for (const auto& x : h.of->exports) if (x.begin == begin) return x.word;
        return begin;
    }
    static std::size_t first_token(const header& h, std::size_t at) {
        return static_cast<std::size_t>(std::ranges::lower_bound(h.tokens, at, {}, [](const token& t) { return t.at; }) - h.tokens.begin());
    }
    static char mark(const header& h, const token& t) { return t.kind == token::mark ? h.text[t.at] : '\0'; }

    // Where what follows the parameters of a function begins.
    static std::size_t after_parameters(const header& h, const node& n) {
        std::size_t from = n.at.name;
        const node* last = nullptr;
        for (const auto& i : n.inner) if (i.is("ParmVarDecl")) last = &i;
        int depth = 0;
        auto i = first_token(h, last ? last->at.end : from);
        if (last) { for (; i < h.tokens.size(); ++i) { const char c = mark(h, h.tokens[i]); if (c == '(') ++depth; if (c == ')' && depth-- == 0) return h.tokens[i].end(); } return n.at.end; }
        bool operator_call = false;
        if (n.name == "operator()") operator_call = true;
        for (; i < h.tokens.size(); ++i) {
            const char c = mark(h, h.tokens[i]);
            if (c == '(') ++depth;
            if (c != ')' || --depth != 0) continue;
            if (!std::exchange(operator_call, false)) return h.tokens[i].end();
        }
        return n.at.end;
    }
    // Takes the words out of a part of a header, each with the blank after it, or before it at the end of a declaration.
    static void without(header& h, std::size_t from, std::size_t to, std::initializer_list<std::string_view> words, bool at_the_end = false) {
        const auto blank = [&](std::size_t i) { return i < h.tokens.size() && h.tokens[i].kind == token::blank; };
        for (auto i = first_token(h, from); i < h.tokens.size() && h.tokens[i].at < to; ++i) {
            if (!std::ranges::contains(words, word_at(h.text, h.tokens[i]))) continue;
            if (at_the_end) h.made.remove(i > 0 && blank(i - 1) ? h.tokens[i - 1].at : h.tokens[i].at, h.tokens[i].end());
            else h.made.remove(h.tokens[i].at, blank(i + 1) ? h.tokens[i + 1].end() : h.tokens[i].end());
        }
    }

    static std::string deleted(const objection& o) {
        return std::format(" {}({})", o.systems.empty() ? "OKB_DELETED" : o.systems.size() == 1 ? "OKB_DELETED_ON_WINDOWS" : "OKB_DELETED_ON_MACOS_AND_WINDOWS", c_string(o.why));
    }

    // One declaration of a function that is not the header's to define.
    void redeclare(const routine& u, const node& whole, bool first) {
        if (whole.at.header < 0) return;
        const node* n = &whole;
        if (whole.is("FunctionTemplateDecl")) for (const auto& i : whole.inner) if (i.is("FunctionDecl") || i.is("CXXMethodDecl") || i.is("CXXConstructorDecl")) { n = &i; break; }
        auto& h = in(whole.at);
        const auto& f = of_routine.at(&u);
        const bool here = u.of ? !whole.has("parentDeclContextId") : true;     // not a definition after the class
        const auto* body = u.defaulted ? nullptr : gathered_body(*n);
        if (!here || (body && !first)) { h.made.remove(whole.at.begin, end_of_definition(h, whole, body)); return; }
        without(h, whole.at.begin, n->at.name, { "inline", "constexpr", "virtual" });
        const auto after = after_parameters(h, *n);
        const auto end = body ? body->at.begin : statement_end(h.text, h.tokens, whole.at.begin) - 1;
        without(h, after, end, { "override", "final" }, true);
        if (f.copied && f.to == fate::passed) by_value(h, whole.at.begin, n->at.name, after, end);
        auto tail = first && f.against ? deleted(*f.against) : std::string();
        if (u.defaulted && u.exceptions.empty()) if (const auto s = special_of(u); s && *s != ends && of_class.at(u.of).life[*s].quiet) tail = " noexcept" + tail;
        const auto from = own_part(h, after, end, body != nullptr);
        if (body) h.made.replace(from, whole.at.end, tail + ";");
        else if (from < end || !tail.empty()) h.made.replace(from, end, tail);
    }
    static const node* gathered_body(const node& n) {
        for (const auto& i : n.inner) if (i.is("CompoundStmt") || i.is("CXXTryStmt")) return &i;
        return nullptr;
    }
    static std::size_t end_of_definition(const header& h, const node& whole, const node* body) {
        return body ? whole.at.end : statement_end(h.text, h.tokens, whole.at.begin);
    }
    // Where, after the parameters, what a definition has begins: `= default', `= 0', the members' initialisers, the body.
    static std::size_t own_part(const header& h, std::size_t after, std::size_t end, bool body) {
        int depth = 0;
        for (auto i = first_token(h, after); i < h.tokens.size() && h.tokens[i].at < end; ++i) {
            const char c = mark(h, h.tokens[i]);
            if (c == '(' || c == '[') ++depth;
            if (c == ')' || c == ']') --depth;
            if (depth) continue;
            const bool colon = c == ':' && !(i + 1 < h.tokens.size() && mark(h, h.tokens[i + 1]) == ':') && !(i > 0 && mark(h, h.tokens[i - 1]) == ':') && h.tokens[i].size == 1;
            if (c == '=' || (body && (colon || word_at(h.text, h.tokens[i]) == "try"))) {
                auto at = h.tokens[i].at;
                while (at > after && (h.text[at - 1] == ' ' || h.text[at - 1] == '\n' || h.text[at - 1] == '\t' || h.text[at - 1] == '\r')) --at;
                return at;
            }
        }
        if (!body) return end;
        auto at = end;
        while (at > after && std::isspace(static_cast<unsigned char>(h.text[at - 1]))) --at;
        return at;
    }
    // `const std::string&' of a result becomes `std::string'.
    static void by_value(header& h, std::size_t from, std::size_t name, std::size_t after, std::size_t end) {
        const auto edit = [&](std::size_t a, std::size_t b) {
            int angles = 0, round = 0;
            std::optional<token> reference, constant;
            for (auto i = first_token(h, a); i < h.tokens.size() && h.tokens[i].at < b; ++i) {
                const char c = mark(h, h.tokens[i]);
                angles += c == '<' ? 1 : c == '>' ? -1 : 0;
                round += c == '(' || c == '[' ? 1 : c == ')' || c == ']' ? -1 : 0;
                if (angles || round) continue;
                if (c == '&') reference = h.tokens[i];
                if (word_at(h.text, h.tokens[i]) == "const") constant = h.tokens[i];
            }
            if (!reference || !constant) return false;
            h.made.remove(reference->at, reference->end());
            h.made.remove(constant->at, constant->end() + (h.text[constant->end()] == ' ' ? 1 : 0));
            return true;
        };
        if (!edit(from, name)) edit(after, end);
    }

    // What a comment on the same line says is of what stands before it.
    static std::size_t with_its_comment(const header& h, std::size_t end) {
        auto i = first_token(h, end);
        if (i < h.tokens.size() && h.tokens[i].kind == token::blank) ++i;
        return i < h.tokens.size() && h.tokens[i].kind == token::comment ? h.tokens[i].end() : end;
    }

    void members_of(const klass& k) {
        const auto& f = of_class.at(&k);
        auto& h = in(k.at->at);
        // The declarations of the members, each with those it names.
        std::map<std::size_t, std::vector<std::size_t>> statements;
        for (std::size_t m = 0; m < k.members.size(); ++m) if (!k.members[m].in_union) statements[k.members[m].at->at.begin].push_back(m);
        for (const auto& [begin, all] : statements) {
            if (f.kind == class_facts::thrown) { h.made.remove(begin, with_its_comment(h, statement_end(h.text, h.tokens, begin))); continue; }
            const auto ends_otherwise = [&](std::size_t m) {
                const auto* own = k.members[m].type.ends_with('&') ? nullptr : e.named(k.members[m].type, k.spaces, &k);
                return own && f.built && !(of_class.at(own).life[makes].trivial && of_class.at(own).life[ends].trivial);
            };
            if (std::ranges::all_of(all, [&](auto m) { return f.members[m].plain && !ends_otherwise(m); })) continue;
            std::vector<std::string> now;
            for (const auto m : all) {
                const auto& one = k.members[m];
                const auto& p = f.members[m];
                const auto type = with_widths(one.type, {});
                if (p.plain && !ends_otherwise(m)) now.push_back(std::format("{} {};", as(type), one.name));
                else if (p.plain) now.push_back(std::format("union {{ {} {}; }};", type, one.name));        // built and ended with the whole
                else if (read_by_templates.contains({ &k, m }))
                    now.push_back(std::format("struct okb_of_{0} {{ alignas({1}) unsigned char okb_bytes[{2}]; operator {3}() const; }} {0};", one.name, p.align, p.size, type));
                else now.push_back(std::format("alignas({}) unsigned char {}{}[{}];", p.align, one.access == "public" ? "okb_" : "", one.name, p.size));
            }
            h.made.replace(begin, statement_end(h.text, h.tokens, begin), joined(now, "\n    "));
        }
    }

    // What a class has more in the program: the constructor that leaves it to the library, and what the compiler
    // would have made of itself.
    void complete(const klass& k) {
        const auto& f = of_class.at(&k);
        auto& h = in(k.at->at);
        const auto name = std::string_view(k.name).substr(0, k.name.find('<'));
        std::vector<std::string> lines;
        if (f.kind == class_facts::thrown) {
            lines.push_back(std::format("explicit {}(::{}::object);", name, space));
            if (!of_the_library(k)) if (std::ranges::none_of(e.routines, [&](const auto& u) { return u->of == &k && u->at->name == "what"; })) lines.push_back("const char* what() const noexcept override;");
        }
        if (f.built) lines.push_back(std::format("explicit {}(::{}::built);", name, space));
        for (const auto s : implicit(k)) {
            const auto& l = f.life[s];
            const std::string quiet = l.quiet && s != ends ? " noexcept" : "", end = !l.possible ? " = delete;" : quiet + ";";
            switch (s) {
                case makes: lines.push_back(std::format("{}(){}", name, end)); break;
                case copies: lines.push_back(std::format("{0}(const {0}&){1}", name, end)); break;
                case moves: if (l.possible) lines.push_back(std::format("{0}({0}&&){1}", name, end)); break;
                case assigns: lines.push_back(std::format("{0}& operator=(const {0}&){1}", name, end)); break;
                case takes: if (l.possible) lines.push_back(std::format("{0}& operator=({0}&&){1}", name, end)); break;
                default: lines.push_back(std::format("~{}(){}", name, end)); break;
            }
        }
        for (const auto& t : inherited) if (t.of == &k) lines.push_back(std::format("explicit {}({});", name, with_widths(joined(t.parameters), {})));
        const bool memory = f.kind != class_facts::thrown && (f.built || given_away(k)) && !has_memory(k);
        if (memory) lines.push_back(std::format("{}_MEMORY", upper(space)));
        if (lines.empty() && !f.built) return;
        std::string text = "\npublic:\n";
        for (const auto& l : lines) text += "    " + l + "\n";
        if (f.built || f.kind == class_facts::thrown) text += std::format("private:\n    friend struct ::{}::reach;\n", space);
        h.made.insert(k.at->at.end - 1, text);
        touched.insert(k.at->at.header);
    }
    std::set<int> touched;                // headers that name what okb_class.hpp has

    bool of_the_library(const klass& k) const { return !k.bases.empty() && k.bases.front().own; }
    static std::string upper(std::string_view s) {
        std::string out(s);
        for (auto& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return out;
    }
    // Whether a function of the library gives the address of one away, for the program to end.
    bool given_away(const klass& k) const {
        for (const auto& [u, f] : of_routine) {
            if (f.to != fate::passed) continue;
            const auto gives = [&](std::string_view type) { return mentions(type, k) && (type.contains('*') || type.contains("_ptr")); };
            if (gives(u->result) || std::ranges::any_of(u->parameters, gives)) return true;
        }
        return false;
    }
    bool has_memory(const klass& k) const {
        if (std::ranges::any_of(e.routines, [&](const auto& u) { return u->of == &k && u->at->name.starts_with("operator new"); })) return true;
        return std::ranges::any_of(k.bases, [&](const auto& b) { return b.own && (of_class.at(b.own).built || has_memory(*b.own)); });
    }

    // The bases of a class, and whether it can be one.
    void head_of(const klass& k) {
        const auto& f = of_class.at(&k);
        auto& h = in(k.at->at);
        const auto name_at = first_token(h, k.at->at.name);
        std::size_t colon = 0, open = 0;
        for (auto i = name_at; i < h.tokens.size() && !open; ++i) {
            const char c = mark(h, h.tokens[i]);
            if (c == ':' && !colon && !(i > 0 && mark(h, h.tokens[i - 1]) == ':') && !(i + 1 < h.tokens.size() && mark(h, h.tokens[i + 1]) == ':')) colon = h.tokens[i].end();
            if (c == '{') open = h.tokens[i].at;
        }
        const auto after_name = h.tokens[name_at].end();
        const bool seals = f.polymorphic && f.kind == class_facts::opaque && !f.sealed && !f.derived;
        std::string first;
        if (f.kind == class_facts::thrown && !of_the_library(k)) first = std::format("private ::{}::object", space);
        else if (f.introduces) first = std::format("private ::{}::table<{}>", space, k.name);
        if (seals) h.made.insert(after_name, " final");
        if (first.empty()) return;
        if (colon) h.made.insert(colon, " " + first + ",");
        else h.made.insert(open, ": " + first + " ");
        touched.insert(k.at->at.header);
    }

    void headers_for_the_program(product& out) {
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            if (f.kind == class_facts::own || k->at->at.header < 0) continue;
            if (f.kind == class_facts::opaque || f.kind == class_facts::thrown) head_of(*k);
            if (f.kind == class_facts::opaque || f.kind == class_facts::thrown || f.built) members_of(*k);
            complete(*k);
            for (const auto& t : k->inherited) if (f.built || f.kind == class_facts::thrown) in(t.by->at).made.remove(t.by->at.begin, statement_end(in(t.by->at).text, in(t.by->at).tokens, t.by->at.begin));
        }
        for (const auto& u : e.routines) {
            const auto& f = of_routine.at(u.get());
            const bool changes_kind = u->of && of_class.at(u->of).kind == class_facts::thrown && special_of(*u) && (u->body || !u->defaulted);
            if (f.to == fate::stays && !changes_kind) continue;
            bool first = true;
            for (const auto* n : u->all) { redeclare(*u, *n, first); first = false; if (f.against) touched.insert(n->at.header); }
        }
        std::map<int, std::vector<part>> kept;
        for (const auto& u : e.routines) {
            const auto& f = of_routine.at(u.get());
            if (!f.own_long && f.one_on.empty()) continue;
            for (const auto* n : u->all) {
                if (n->at.header < 0) continue;
                auto& h = in(n->at);
                if (f.own_long) for (const auto& i : n->inner) if (i.is("ParmVarDecl") && widened(i.type)) kept[n->at.header].emplace_back(i.at.begin, i.at.end);
                if (f.one_on.empty()) continue;
                h.made.insert(with_export(h, n->at.begin), std::format("\n#if !({})\n", on_one_of(f.one_on)));
                h.made.insert(gathered_body(*n) && f.to == fate::stays ? n->at.end : statement_end(h.text, h.tokens, n->at.begin), "\n#endif\n");
            }
        }
        for (const auto* n : e.made_elsewhere) if (n->at.header >= 0) in(n->at).made.remove(n->at.begin, statement_end(in(n->at).text, in(n->at).tokens, n->at.begin));
        for (std::size_t i = 0; i < r.headers.size(); ++i) {
            auto& h = r.headers[i];
            const bool widths = write_widths(h.text, h.tokens, {}, h.made, kept[static_cast<int>(i)]);
            std::string head;
            if (widths) head += width_names();
            if (touched.contains(static_cast<int>(i))) head += std::format("#include <{}.hpp>\n", space);
            if (!h.of) {
                if (!head.empty()) h.made.insert(0, head);
                out.files.push_back({ h.name, h.made.applied(h.text) });
                continue;
            }
            // A unit has what it includes in a part of its own before it, and what it keeps to itself after it.
            if (!head.empty() && h.of->fragment) h.made.insert(*h.of->fragment, "\n" + head);
            else if (!head.empty()) h.made.insert(h.of->begins, "module;\n" + head);
            if (h.of->ends) h.made.remove(*h.of->ends, h.of->source.size());
            out.files.push_back({ h.name, h.made.applied(h.of->source) });
            out.modules.push_back(h.name);
        }
        out.files.push_back({ space + ".hpp", named_for_library(support_class()) });
    }
    std::string named_for_library(std::string_view text) const {
        std::string out;
        for (std::size_t at = 0; at < text.size();) {
            const auto lower = text.find("okb_own", at), high = text.find("OKB_OWN", at);
            const auto next = std::min(lower, high);
            out += text.substr(at, next - at);
            if (next == std::string_view::npos) break;
            out += next == lower ? space : upper(space);
            at = next + 7;
        }
        return out;
    }

    // What is written on either side, function by function, each within its namespaces.
    struct item { std::vector<std::string> spaces; std::string text; };

    // --- variables -------------------------------------------------------------------------------------------

    using by_module = std::map<std::string, std::vector<item>>;       // of what module the declarations are; none for the headers'
    by_module variables_text;             // what defines them, for the program's sources

    void variables() {
        std::size_t i = 0;
        for (const auto& v : e.variables) {
            const auto n = i++;
            if (v->at->at.header < 0 || v->access == "private" || (v->of && (!v->of->named_by_all() || of_class.at(v->of).kind == class_facts::own))) continue;
            auto& defined = variables_text[module_at(v->at->at)];
            const auto path = (v->of ? v->of->path + "::" : std::accumulate(v->spaces.begin(), v->spaces.end(), std::string(), [](std::string a, const auto& s) { return a + s + "::"; })) + v->at->name;
            const bool in_header = v->defined || v->at->has("constexpr");
            if (in_header && (v->constant || !v->is_inline || !offered(v->symbol))) {
                // A constant that a class states is defined for a program that takes its address.
                if (v->of && v->constant && !v->is_inline && !v->at->has("constexpr")) defined.push_back({ v->spaces, std::format("{}{}::{};", before(e.outside(v->type, v->of)), in_space(*v->of), v->at->name) });
                continue;
            }
            const auto lose_it = [&](std::string why) { if (v->shown || v->of) missing.emplace_back(v->at->at, absence{ path, named(r, v->at->at), std::move(why), {} }); };
            if (!offered(v->symbol)) { if (!absent(path)) lose_it("the image does not export it"); continue; }
            if (const auto value = constant(*v)) {
                defined.push_back({ v->spaces, std::format("{}{}{} = {};", before(e.outside(v->type, v->of)), v->of ? in_space(*v->of) + "::" : "", v->at->name, *value) });
                continue;
            }
            const auto plain = answered.find(std::format("v{}", n)), to = answered.find(std::format("v{}_to", n));
            if (to == answered.end() || to->second != 0 || (plain != answered.end() && plain->second != 1 && !e.named(v->type, v->spaces, v->of))) { lose_it("a variable of a type of the C++ library, whose bytes are each side's own"); continue; }
            auto& h = in(v->at->at);
            const auto type = with_widths(v->type, {});
            h.made.replace(v->at->at.begin, statement_end(h.text, h.tokens, v->at->at.begin),
                           std::format("{0}inline {1}& {2} = ::{3}::variable<{4}>(\"{5}\");", v->of ? "static " : "", type.contains('(') || type.contains('[') ? as(v->type) : type, v->at->name, space, type, v->symbol));
            touched.insert(v->at->at.header);
        }
    }
    // The value of a constant, the same in every image.
    std::optional<std::string> constant(const variable& v) const {
        std::optional<std::string> out;
        for (const auto& i : *q.images) {
            const auto one = literal(v.type, i.offers.at(v.symbol));
            if (!one || (out && *out != *one)) return std::nullopt;
            out = one;
        }
        return out;
    }
    std::optional<std::string> literal(const std::string& type, const okb::offered& o) const {
        if (type == "const char *const") return o.text ? std::optional(c_string(*o.text)) : std::nullopt;
        if (!type.starts_with("const ") || type.contains('*') || type.contains('&') || type.contains('[') || o.moved || o.bytes.empty() || o.bytes.size() > 8) return std::nullopt;
        static const std::set<std::string_view> integers = { "char", "signed char", "short", "int", "long", "long long", "int8_t", "int16_t", "int32_t", "int64_t" };
        static const std::set<std::string_view> naturals = { "unsigned char", "unsigned short", "unsigned int", "unsigned long", "unsigned long long", "bool", "size_t", "std::size_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t" };
        const auto word = std::string_view(type).substr(6);
        std::uint64_t bits = 0;
        for (std::size_t i = o.bytes.size(); i-- > 0;) bits = bits << 8 | static_cast<unsigned char>(o.bytes[i]);
        if (word == "double") return std::format("{}0x{:a}", std::signbit(std::bit_cast<double>(bits)) ? "-" : "", std::abs(std::bit_cast<double>(bits)));
        if (word == "float") { const auto f = std::bit_cast<float>(static_cast<std::uint32_t>(bits)); return std::format("{}0x{:a}f", std::signbit(f) ? "-" : "", std::abs(f)); }
        if (naturals.contains(word)) return std::format("{}u{}", bits, o.bytes.size() == 8 ? "ll" : "");
        if (!integers.contains(word)) return std::nullopt;
        const int shift = 64 - 8 * static_cast<int>(o.bytes.size());
        const auto value = static_cast<std::int64_t>(bits << shift) >> shift;
        return value == std::numeric_limits<std::int64_t>::min() ? "(-9223372036854775807ll - 1)" : std::format("{}{}", value, o.bytes.size() == 8 ? "ll" : "");
    }

    // --- the two sources ----------------------------------------------------------------------------------------

    // The classes of the library that are thrown, the most derived first, and what they are called.
    std::vector<std::pair<const klass*, std::vector<std::string>>> thrown() const {
        std::vector<std::pair<const klass*, std::vector<std::string>>> out;
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            if (f.against || !k->named_by_all() || (f.kind != class_facts::thrown && !std::ranges::contains(q.stated->thrown, k->path))) continue;
            std::vector<std::string> names;
            const auto* at = k.get();
            for (;; at = at->bases.front().own) {
                names.push_back(at->path);
                if (at->bases.empty() || !at->bases.front().own) break;
            }
            if (f.kind == class_facts::thrown) names.push_back(at->bases.front().type.substr(5));
            out.emplace_back(k.get(), std::move(names));
        }
        std::ranges::reverse(out);        // a base stands before what derives from it
        return out;
    }
    // The modules that a source which is of one has the declarations of.
    std::set<std::string> known_to(const std::string& module) const {
        std::set<std::string> out{ module, "" };
        for (std::size_t before = 0; before != out.size();) {
            before = out.size();
            for (const auto& u : q.asked->units) if (out.contains(u.module)) for (const auto& i : u.imports)
                for (const auto& other : q.asked->units) if (other.name() == u.whole(i)) out.insert(other.module);
        }
        return out;
    }
    std::string classes_at_the_boundary(const std::set<std::string>* known = nullptr) const {
        const auto here = [&](const klass& k) { return k.named_by_all() && (!known || known->contains(module_at(k.at->at))); };
        std::string o = std::format("\n// What the library's classes are at the boundary.\nnamespace {} {{\n", space);
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            if (f.kind == class_facts::thrown && here(*k)) o += std::format("template <> inline constexpr bool exception_of<{}> = true;\n", whole(*k));
        }
        for (const auto& k : e.classes) {
            if (of_class.at(k.get()).kind != class_facts::memberwise || !here(*k)) continue;
            std::string members;
            for (const auto& m : k->members) members += std::format(", &{}::{}", whole(*k), m.name);
            o += std::format("template <> struct form<{0}> : by_members<{0}{1}> {{}};\n", whole(*k), members);
        }
        return o + "}\n\n";
    }
    std::string exceptions_told() const {
        auto o = std::format("namespace {} {{\nbool tell_own(call* c, const failure& f) noexcept {{\n    (void)c;\n    (void)f;\n    try {{ throw; }}\n", space);
        const auto all = thrown();
        for (const auto& [k, names] : all) {
            std::string list;
            for (const auto& n : names) list += ", " + c_string(n);
            o += std::format("    OKB_TELLS({}{})\n", whole(*k), list);
        }
        o += "    catch (...) { return false; }\n}\nvoid throw_own(const failure& f, const char* name) {\n    (void)f;\n    (void)name;\n";
        for (const auto& [k, names] : all) o += std::format("    OKB_THROWS({}, {})\n", whole(*k), c_string(names.front()));
        return o + "}\n}\n\n";
    }

    struct side { std::vector<item> program, library; };
    static std::string together(const std::vector<item>& items) {
        std::string o;
        const std::vector<std::string>* in = nullptr;
        const auto closes = [&] { if (in && !in->empty()) o += std::format("}}  // namespace {}\n\n", joined(*in, "::")); };
        for (const auto& i : items) {
            if (!in || *in != i.spaces) {
                closes();
                if (!i.spaces.empty()) o += std::format("namespace {} {{\n\n", joined(i.spaces, "::"));
                in = &i.spaces;
            }
            o += i.text + "\n";
        }
        closes();
        return o;
    }

    // A type before a name: one that surrounds the name is written as a whole.
    static std::string before(const std::string& type) { return stands_before(with_widths(type, {})); }
    static std::string stands_before(const std::string& t) {
        if (t.contains('(') || t.contains('[')) return std::format("okb::as<{}> ", t);
        return t.ends_with('*') || t.ends_with('&') ? t : t + " ";
    }

    struct written_parameters { std::string declared, types, names, there, given; };       // `there', `given': in the library
    written_parameters written(const std::vector<std::string>& types, bool own_long = false) const {
        written_parameters w;
        for (std::size_t i = 0; i < types.size(); ++i) {
            const auto a = std::format("a{}", i + 1);
            const std::string comma = i ? ", " : "";
            const bool stays = types[i].ends_with('&') && !types[i].ends_with("&&");
            const auto type = own_long && widened(types[i]) ? types[i] : with_widths(types[i], {});
            w.declared += comma + stands_before(type) + a;
            w.there += comma + stands_before(types[i]) + a;
            w.types += ", " + type;
            w.names += ", " + a;
            w.given += comma + (stays ? a : std::format("std::move({})", a));
        }
        return w;
    }

    void serve(side& o, const std::vector<std::string>& spaces, const std::string& symbol, const std::string& parameters, const std::string& result, const std::string& body) const {
        o.library.push_back({ spaces, std::format("OKB_SERVES({}) {{\n    okb::serve(at, c, []({}) -> {} {{ {} }});\n}}\n", symbol, parameters, result, body) });
    }
    static std::string defined(const std::string& head, const std::string& symbol, const std::string& body) {
        return std::format("{} {{\n    static okb::entry entry{{ \"{}\" }};\n{}}}\n", head, symbol, body);
    }

    // What a constructor of the program's says of the bases and the members that the library builds.
    std::string leaves(const klass& k) const {
        std::vector<std::string> out;
        const auto& f = of_class.at(&k);
        for (const auto& b : k.bases) if (b.own && of_class.at(b.own).built) out.push_back(std::format("{}(okb::built{{}})", b.type));
        for (std::size_t m = 0; m < k.members.size(); ++m) {
            const auto& one = k.members[m];
            if (one.in_union || !f.members[m].plain) continue;
            if (one.type.ends_with('&')) out.push_back(std::format("{}(okb::nothing<{}>(this))", one.name, with_widths(e.outside(std::string_view(one.type).substr(0, one.type.find('&')), &k), {})));
            else if (one.at->has("hasInClassInitializer") || one.type.starts_with("const ")) out.push_back(one.name + "()");
        }
        return out.empty() ? "" : " : " + joined(out);
    }
    // How many destructors the program's compiler calls after this one's, for the bases.
    std::size_t bases_ended(const klass& k) const {
        return static_cast<std::size_t>(std::ranges::count_if(k.bases, [&](const auto& b) { return b.own && of_class.at(b.own).built && !of_class.at(b.own).life[ends].trivial; }));
    }
    static std::string last_name(const klass& k) { return k.name.substr(0, k.name.find('<')); }

    void constructor(side& o, const klass& k, const std::string& symbol, const std::vector<std::string>& types, const std::string& exceptions, bool own_long = false) const {
        const auto w = written(types, own_long);
        const auto name = in_space(k);
        serve(o, k.spaces, symbol, w.there, name, std::format("return {}({});", name, w.given));
        const auto head = std::format("{}::{}({}){}", name, last_name(k), w.declared, exceptions);
        if (of_class.at(&k).kind == class_facts::thrown) {
            o.program.push_back({ k.spaces, std::format("{0} : {1}([&] {{\n    static okb::entry entry{{ \"{2}\" }};\n    return okb::ask_object<{3}{4}>(entry{5});\n}}()) {{}}\n", head, last_name(k), symbol, name, w.types, w.names) });
            return;
        }
        const auto asks = std::format("okb::ask_at<{}>(entry, this{});", w.types.empty() ? "" : w.types.substr(2), w.names);
        const auto n = exceptions.contains("noexcept") ? 0 : bases_ended(k);
        o.program.push_back({ k.spaces, defined(head + leaves(k), symbol, n ? std::format("    try {{\n        {}\n    }} catch (...) {{\n        okb::ending += {};\n        throw;\n    }}\n", asks, n) : std::format("    {}\n", asks)) });
    }

    void function_text(side& o, const routine& u) const {
        const auto s = symbol(u.symbol);
        const auto& f = of_routine.at(&u);
        auto exceptions = u.exceptions.empty() ? std::string() : " " + e.outside(u.exceptions, u.of);
        if (u.defaulted && exceptions.empty()) if (const auto sp = special_of(u); sp && *sp != ends && of_class.at(u.of).life[*sp].quiet) exceptions = " noexcept";
        if (u.kind == routine::constructor) return constructor(o, *u.of, s, parameters_of(u), exceptions, f.own_long);
        if (u.kind == routine::destructor) return destructor(o, *u.of, s);
        const auto w = written(parameters_of(u), f.own_long);
        const auto result = result_of(u);
        const auto here = with_widths(f.copied ? bare_type(result) : result, {});
        const bool converts = u.kind == routine::conversion;
        const auto converting = [](const std::string& t) { return "operator " + (t.contains('(') || t.contains('[') ? std::format("okb::as<{}>", t) : t); };
        const auto name = converts ? converting(here) : u.at->name, name_there = converts ? converting(result) : name;
        const auto scope = u.of ? in_space(*u.of) + "::" : "";
        if (u.of && !u.is_static) {
            const bool rvalue = u.qualifiers.contains("&&");
            const auto self = std::format("{}{}{}", u.is_const() ? "const " : "", in_space(*u.of), rvalue ? "&&" : "&");
            serve(o, u.spaces, s, self + " self" + (w.there.empty() ? "" : ", ") + w.there, result, std::format("return {}.{}({});", rvalue ? "std::move(self)" : "self", name_there, w.given));
            o.program.push_back({ u.spaces, defined(std::format("{}{}{}({}){}{}", converts ? "" : before(here), scope, name, w.declared, u.qualifiers.empty() ? "" : " " + u.qualifiers, exceptions), s,
                                                    std::format("    return okb::ask<{}, {}{}>(entry, *this{});\n", here, self, w.types, w.names)) });
            return;
        }
        serve(o, u.spaces, s, w.there, result, std::format("return {}{}({});", scope, name, w.given));
        o.program.push_back({ u.spaces, defined(std::format("{}{}{}({}){}", before(here), scope, name, w.declared, exceptions), s, std::format("    return okb::ask<{}{}>(entry{});\n", here, w.types, w.names)) });
    }

    void destructor(side& o, const klass& k, const std::string& s) const {
        const auto& f = of_class.at(&k);
        const auto name = in_space(k);
        const auto n = bases_ended(k);
        serve(o, k.spaces, s, name + "& self", "void", "std::destroy_at(&self);");
        o.program.push_back({ k.spaces, std::format("{}::~{}(){} {{\n{}    static okb::entry entry{{ \"{}\" }};\n    okb::ask<void, {}&>(entry, *this);\n{}}}\n", name, last_name(k), f.life[ends].quiet ? "" : " noexcept(false)",
                                                    f.derived ? std::format("    if (okb::ended({})) return;\n", n) : "", s, name, n ? std::format("    okb::ending += {};\n", n) : "") });
    }

    // What a class has that no declaration of the header says.
    void unsaid(side& o, const klass& k) const {
        const auto& f = of_class.at(&k);
        const auto name = in_space(k);
        if (f.kind == class_facts::thrown) {
            const auto& b = k.bases.front();
            const auto base = b.own ? std::format("{}(std::move(o))", b.type) : std::format("okb::object(std::move(o)), {}({})", b.type, of_their_own().contains(b.type) ? "" : "okb_what()");
            o.program.push_back({ k.spaces, std::format("{}::{}(okb::object o) : {} {{}}\n", name, last_name(k), base) });
            const bool says = std::ranges::any_of(e.routines, [&](const auto& u) { return u->of == &k && u->at->name == "what"; });
            if (!b.own && !says) o.program.push_back({ k.spaces, std::format("const char* {}::what() const noexcept {{ return okb_what(); }}\n", name) });
            return;
        }
        if (!f.built) return;
        o.program.push_back({ k.spaces, std::format("{}::{}(okb::built b){} {{ {} }}\n", name, last_name(k), leaves(k),
                                                    bases_ended(k) ? std::format("try {{ b(this); }} catch (...) {{ okb::ending += {}; throw; }}", bases_ended(k)) : "b(this);") });
        for (const auto s : implicit(k)) {
            if (!f.life[s].possible) continue;
            const auto sym = symbol(k, special_names[s]);
            const std::string quiet = f.life[s].quiet ? " noexcept" : "";
            if (s == makes) constructor(o, k, sym, {}, quiet);
            if (s == copies) constructor(o, k, sym, { "const " + name + " &" }, quiet);
            if (s == moves) constructor(o, k, sym, { name + " &&" }, quiet);
            if (s == ends) destructor(o, k, sym);
            if (s != assigns && s != takes) continue;
            const auto w = written({ s == assigns ? "const " + name + " &" : name + " &&" });
            serve(o, k.spaces, sym, std::format("{}& self, {}", name, w.there), "void", std::format("self = {};", w.given));
            o.program.push_back({ k.spaces, defined(std::format("{0}& {0}::operator=({1}){2}", name, w.declared, quiet), sym, std::format("    okb::ask<void, {}&{}>(entry, *this{});\n    return *this;\n", name, w.types, w.names)) });
        }
    }
    // A member that a template of the headers reads: its value, from the library's bytes.
    void read_member(side& o, const klass& k, std::size_t m) const {
        const auto& one = k.members[m];
        const auto there = e.outside(one.type, &k), type = with_widths(there, {});
        const auto s = symbol(k, one.name);
        serve(o, k.spaces, s, "const void* place", std::format("const okb::as<{}>&", there), std::format("return *static_cast<const okb::as<{}>*>(place);", there));
        o.program.push_back({ k.spaces, defined(std::format("{}::okb_of_{}::operator {}() const", in_space(k), one.name, type), s, std::format("    const void* place = this;\n    return okb::ask<{}, const void*>(entry, place);\n", type)) });
    }

    std::string layouts(const std::string& module) const {
        std::string o;
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            if (module_at(k->at->at) != module) continue;
            if ((f.kind != class_facts::same && f.kind != class_facts::opaque) || f.against || !k->named_by_all()) continue;
            const auto x = whole(*k);
            std::string holds = std::format("static_assert(sizeof({0}) == {1} && alignof({0}) == {2}, \"laid out as in the image\");", x, f.size, f.align);
            for (std::size_t m = 0; m < k->members.size(); ++m) {
                const auto& one = k->members[m];
                if (!f.members[m].plain || one.bits || f.members[m].offset < 0 || (one.access != "public" && !f.built)) continue;
                holds += std::format(" static_assert(offsetof({}, {}) == {}, \"laid out as in the image\");", x, one.name, f.members[m].offset);
            }
            o += std::format("template <> void reach::laid<{}>() {{ {} }}\n", x, holds);
        }
        return o.empty() ? o : std::format("namespace {} {{\n#if defined(__GNUC__)\n#pragma GCC diagnostic push\n#pragma GCC diagnostic ignored \"-Winvalid-offsetof\"\n#endif\n{}#if defined(__GNUC__)\n#pragma GCC diagnostic pop\n#endif\n}}\n\n", space, o);
    }

    void sources(product& out) {
        by_module program;
        std::vector<item> library;
        const auto take = [&](side&& one, const place& at, const std::string& before = {}, const std::string& systems = {}) {
            for (auto& i : one.library) library.push_back({ i.spaces, before + i.text });
            for (auto& i : one.program) program[module_at(at)].push_back({ i.spaces, before + (systems.empty() ? i.text : std::format("#if {}\n{}#endif\n", systems, i.text)) });
        };
        for (const auto& u : e.routines) {
            const auto& f = of_routine.at(u.get());
            const auto& at = u->at->at;
            const bool special_of_exception = u->of && of_class.at(u->of).kind == class_facts::thrown && !u->deleted && special_of(*u) && *special_of(*u) != makes;
            side one;
            if (special_of_exception && (u->body || !u->defaulted) && u->of->named_by_all()) {
                const auto w = written(parameters_of(*u));
                one.program.push_back({ u->spaces, std::format("{}{}::{}({}){} = default;\n", u->kind == routine::ordinary ? before(result_of(*u)) : "", in_space(*u->of), u->at->name, w.declared, u->exceptions.empty() ? "" : " " + u->exceptions) });
                take(std::move(one), at);
                continue;
            }
            if (f.to != fate::passed) continue;
            function_text(one, *u);
            auto absent = f.one_on;
            if (f.against) std::ranges::copy_if(f.against->systems, std::back_inserter(absent), [&](const auto& system) { return !std::ranges::contains(f.one_on, system); });
            take(std::move(one), at, std::format("// {}\n", named(r, at)), absent.empty() ? "" : std::format("!({})", on_one_of(absent)));
        }
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            if (f.against || !(f.kind == class_facts::thrown ? k->named_by_all() : k->in_reach()) || f.kind == class_facts::own || f.kind == class_facts::memberwise) continue;
            side one;
            unsaid(one, *k);
            take(std::move(one), k->at->at);
        }
        for (const auto& t : inherited) {
            side one;
            constructor(one, *t.of, t.symbol, t.parameters, "");
            take(std::move(one), t.of->at->at);
        }
        for (const auto& [k, m] : read_by_templates) {
            side one;
            read_member(one, *k, m);
            take(std::move(one), k->at->at);
        }

        std::string includes, imports;
        for (const auto& h : q.asked->headers) includes += std::format("#include <{}>\n", h);
        std::vector<std::string> modules;
        for (const auto& u : q.asked->units) if (!std::ranges::contains(modules, u.module)) modules.push_back(u.module);
        for (const auto& m : modules) imports += std::format("import {};\n", m);
        const auto opened = std::format("#define OKB_IMAGE \"lib{}-c.okso\"\n#define OKB_PACKAGE \"{}\"\n", q.stem, q.package);
        const auto known = std::format("#include \"okb_c.h\"\n\n{}\n#include \"{}_calls.hpp\"\n", includes, space), alias = std::format("namespace okb = {};\n", space);
        const auto passed_on = [&](const std::string& module) { return layouts(module) + together(variables_text[module]) + together(program[module]); };
        out.files.push_back({ std::format("src/{}.cpp", q.stem), std::format("// Generated by openkal-interface: what {} of {} declare, passed on to its image.\n", includes.empty() ? "the modules" : "the headers", q.package)
                                                                     + opened + known + imports + alias + classes_at_the_boundary() + exceptions_told() + passed_on("") });
        out.sources.push_back(std::format("src/{}.cpp", q.stem));
        // What a module declares is defined in it.
        for (const auto& m : modules) {
            const auto text = passed_on(m);
            if (text.empty()) continue;
            auto name = m;
            std::ranges::replace(name, '.', '_');
            const auto sees = known_to(m);
            const bool widths = std::ranges::any_of(std::array{ "okb_long", "okb_ulong", "okb_wchar" }, [&](const auto* w) { return text.contains(w); });
            out.files.push_back({ std::format("src/{}_{}.cpp", q.stem, name), std::format("// Generated by openkal-interface: what the module {} of {} declares, passed on to its image.\nmodule;\n#define OKB_PART\n", m, q.package)
                                                                                  + (widths ? std::string(width_names()) : "") + opened + known + std::format("module {};\n", m) + alias + classes_at_the_boundary(&sees) + text });
            out.sources.push_back(out.files.back().name);
        }
        out.files.push_back({ std::format("src/{}_calls.hpp", space), calls() });
        out.files.push_back({ "src/okb_c.h", std::string(support_c()) });
        out.library.push_back({ std::format("{}.cpp", q.stem), std::format("// Generated by openkal-interface: the functions of {} as a program of another C++ library calls them.\n#define OKB_LIBRARY\n{}\n#include \"{}_calls.hpp\"\n", q.package, includes, space)
                                                                   + imports + alias + classes_at_the_boundary() + exceptions_told() + together(library) });
        out.library.push_back({ std::format("{}_calls.hpp", space), calls() });
        out.library.push_back({ space + ".hpp", named_for_library(support_class()) });
    }
    std::string calls() const {
        auto text = named_for_library(support_cxx());
        const std::string from = "#include \"okb_class.hpp\"";
        text.replace(text.find(from), from.size(), std::format("#include \"{}.hpp\"", space));
        return text;
    }

    // `using base::base': the constructors the class has by it, which the library makes.
    void constructors_taken_over() {
        for (const auto& k : e.classes) {
            const auto& f = of_class.at(k.get());
            if (!f.built && f.kind != class_facts::thrown) continue;
            const auto* base = k->bases.empty() ? nullptr : k->bases.front().own;
            int n = 0;
            for (const auto& t : k->inherited) {
                std::vector<std::string> types;
                for (const auto& i : t.constructor->inner) if (i.is("ParmVarDecl")) types.push_back(base ? e.outside(i.type, base) : i.type == "const string &" ? "const std::string &" : i.type);
                const bool copy = types.size() == 1 && types[0].ends_with('&') && types[0] != "const std::string &" && bare_type(types[0]).ends_with(t.constructor->name);
                if (types.empty() || copy) continue;
                inherited.push_back({ k.get(), t.by, std::move(types), symbol(*k, std::format("from_base_{}", ++n)) });
            }
        }
    }
};

}  // namespace

std::expected<product, std::string> cxx_interface(const cxx_question& q) {
    auto r = read(*q.asked);
    if (!r) return std::unexpected(r.error());
    cxx_side s{ q, std::move(*r), {} };
    s.e = gathered(s.r);
    if (auto done = s.classes(); !done) return std::unexpected(done.error());
    s.kinds();
    if (auto done = s.crossings(); !done) return std::unexpected(done.error());
    for (const auto& system : kWindowsAndMacos) s.told_apart(system);
    s.fates();
    s.constructors_taken_over();
    s.variables();
    product out;
    s.headers_for_the_program(out);
    s.sources(out);
    std::ranges::stable_sort(s.missing, {}, [](const auto& m) { return std::pair(m.first.header, m.first.begin); });
    for (auto& [at, a] : s.missing) out.missing.push_back(std::move(a));
    return out;
}

}  // namespace okb

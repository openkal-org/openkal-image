// What crosses the boundary of a C++ interface, the same text on both sides (openkal-interface,
// docs/interface.md): a program and a library whose compilers and C++ libraries are not the same.
//
// EVERY FUNCTION CROSSES AS ONE TYPE OF A C FUNCTION, which is given the place of its result and
// of each argument. An object of a class of the library is one object at one address for both. A
// value of the C++ library, whose bytes are each side's own, is stated in a form of this file, and
// the receiver makes its own of it within the call. An exception crosses as what it is called and
// what it says, and is thrown again on the other side.
//
// The library's side is compiled with OKB_LIBRARY. Before this file the program's side has the
// functions of okb_c.h, by which it finds the library's and enters them.
#ifndef OKB_OWN_CXX_HPP
#define OKB_OWN_CXX_HPP

#include "okb_class.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <functional>
#include <istream>
#include <list>
#include <map>
#include <memory>
#include <new>
#include <optional>
#include <ostream>
#include <set>
#include <stdexcept>
#include <streambuf>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#if defined(__has_include)
#if __has_include(<span>)
#include <span>
#endif
#endif

namespace okb_own {

using std::int32_t;
using std::int64_t;
using std::uint64_t;

template <class T> using bare = std::remove_cv_t<std::remove_reference_t<T>>;

// --- a call ------------------------------------------------------------------------------------

struct text { const void* data; uint64_t size; };                    // so many units
struct row { const void* data; uint64_t size, step; };               // so many forms, `step' bytes apart

// An exception on its way. `names' are of its class and of those it derives from that the other
// side knows, the nearest first, and a null ends them.
struct failure {
    const char* const* names;
    const char* what;
    void* object;                      // of a class of the library: a copy, the receiver's from now on
    const object::kind* kind;
    void* token;                       // of the program's: what gives the exception itself back to it
    void (OKB_CALL* release)(void* token);
    const char* category;              // of a system error
    int64_t code;
    text paths[2];                     // of an error of the file system
};

struct call {
    void (OKB_CALL* receive)(call* c, void* into, const void* form);
    void (OKB_CALL* fail)(call* c, const failure* f);
};
using function = void (OKB_CALL*)(void* const* at, call* c);

// A FUNCTION THE OTHER SIDE CALLS is `there<f>::at', f being one of this side that does not throw. For
// Windows GCC writes nothing by which a function of another convention is unwound, and refuses one with a
// handler in it; so such a function holds nothing but a call, of one that is not made a part of it.
#define OKB_APART __attribute__((noinline))
template <auto F> struct there;
template <class R, class... A, R (*F)(A...) noexcept> struct there<F> {
    static R OKB_CALL at(A... a) { return F(a...); }
};

// The exception being handled, told to the caller; and what a caller is told, thrown.
void report(call* c) noexcept;
[[noreturn]] void raise(const failure& f);
// The same for the classes of the library, which the source that includes this knows: whether the
// exception being handled is of one of them; and one that is called `name', thrown.
bool tell_own(call* c, const failure& f) noexcept;
void throw_own(const failure& f, const char* name);

// --- the forms of the C++ library's types --------------------------------------------------------
//
// `form<T>::portable' is what crosses; `packed' makes it of a T and holds what it points to until
// the call is over; `taken' makes a T of it. A type without a form does not cross as a value.

template <class T, class = void> struct form;
template <class T, class = void> inline constexpr bool has_form = false;
template <class T> inline constexpr bool has_form<T, std::void_t<typename form<T>::portable>> = true;

template <class T> struct form<T, std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_null_pointer_v<T>
                                                   || (std::is_pointer_v<T> && !std::is_function_v<std::remove_pointer_t<T>>)>> {
    // A `long' has the 64 bits of the library's, whatever the program's has.
    using portable = std::conditional_t<std::is_same_v<T, long>, int64_t, std::conditional_t<std::is_same_v<T, unsigned long>, uint64_t, T>>;
    struct packed { portable value; packed(T x) : value(static_cast<portable>(x)) {} };
    static T taken(const portable& p) { return static_cast<T>(p); }
};

template <class C> struct form<std::basic_string<C>, std::enable_if_t<!std::is_same_v<C, wchar_t> || sizeof(wchar_t) == 4>> {
    using portable = text;
    struct packed { portable value; packed(const std::basic_string<C>& s) : value{ s.data(), s.size() } {} };
    static std::basic_string<C> taken(const portable& p) { return { static_cast<const C*>(p.data), static_cast<std::size_t>(p.size) }; }
};
template <class C> struct form<std::basic_string_view<C>, std::enable_if_t<!std::is_same_v<C, wchar_t> || sizeof(wchar_t) == 4>> {
    using portable = text;
    struct packed { portable value; packed(std::basic_string_view<C> s) : value{ s.data(), s.size() } {} };
    static std::basic_string_view<C> taken(const portable& p) { return { static_cast<const C*>(p.data), static_cast<std::size_t>(p.size) }; }
};
// A wide character has 32 bits in the library and 16 in a program of Windows, whose text is UTF-16.
template <class C> struct form<std::basic_string<C>, std::enable_if_t<std::is_same_v<C, wchar_t> && sizeof(wchar_t) == 2>> {
    using portable = text;
    struct packed {
        std::u32string held;
        portable value;
        packed(const std::basic_string<C>& s) {
            for (std::size_t i = 0; i < s.size(); ++i) {
                const char32_t u = static_cast<char16_t>(s[i]);
                const bool two = u >= 0xd800 && u < 0xdc00 && i + 1 < s.size();
                held += two ? 0x10000 + ((u - 0xd800) << 10) + (static_cast<char16_t>(s[++i]) - 0xdc00) : u;
            }
            value = { held.data(), held.size() };
        }
    };
    static std::basic_string<C> taken(const portable& p) {
        std::basic_string<C> out;
        for (uint64_t i = 0; i < p.size; ++i) {
            const char32_t u = static_cast<const char32_t*>(p.data)[i];
            if (u >= 0x10000) { out += static_cast<C>(0xd800 + ((u - 0x10000) >> 10)); out += static_cast<C>(0xdc00 + ((u - 0x10000) & 0x3ff)); }
            else out += static_cast<C>(u);
        }
        return out;
    }
};

template <> struct form<std::filesystem::path> {
    using portable = text;                                           // in UTF-8, its parts apart by `/'
    struct packed {
        std::string held;
        portable value;
        packed(const std::filesystem::path& p) {
            const auto u = p.generic_u8string();
            held.assign(reinterpret_cast<const char*>(u.data()), u.size());
            value = { held.data(), held.size() };
        }
        packed(packed&& other) noexcept : held(std::move(other.held)), value{ held.data(), held.size() } {}
    };
    static std::filesystem::path taken(const portable& p) {
#if defined(__cpp_char8_t)
        return std::filesystem::path(std::u8string(static_cast<const char8_t*>(p.data), static_cast<std::size_t>(p.size)));
#else
        return std::filesystem::u8path(std::string(static_cast<const char*>(p.data), static_cast<std::size_t>(p.size)));
#endif
    }
};

template <class R, class P> struct form<std::chrono::duration<R, P>> {
    using portable = std::conditional_t<std::is_floating_point_v<R>, double, int64_t>;
    struct packed { portable value; packed(const std::chrono::duration<R, P>& d) : value(static_cast<portable>(d.count())) {} };
    static std::chrono::duration<R, P> taken(const portable& p) { return std::chrono::duration<R, P>(static_cast<R>(p)); }
};

// An object of a class of the library as an element of something: its address; the receiver has a copy.
template <class T> struct placed {
    using portable = void*;
    struct packed { portable value; packed(const T& x) : value(const_cast<void*>(static_cast<const void*>(std::addressof(x)))) {} };
    static T taken(const portable& p) {
        if constexpr (std::is_copy_constructible_v<T>) return T(*static_cast<const T*>(p));
        else return T(std::move(*static_cast<T*>(p)));
    }
};

// An exception of the library: `exception_of<T>' holds for its class. It lies with the library, and is
// known by the address of its `std::exception'.
template <class T> inline constexpr bool exception_of = false;
struct held { void* at; const object::kind* kind; };
#if defined(OKB_LIBRARY)
template <class T> struct object_kind {
    static void* OKB_CALL copy(const void* at) { return static_cast<std::exception*>(new T(static_cast<const T&>(*static_cast<const std::exception*>(at)))); }
    static void OKB_CALL drop(void* at) { delete static_cast<T*>(static_cast<std::exception*>(at)); }
    static const char* OKB_CALL what(const void* at) { return static_cast<const std::exception*>(at)->what(); }
    static constexpr object::kind value{ copy, drop, what };
};
template <class T> void* place_of(const T& x) { return const_cast<std::exception*>(static_cast<const std::exception*>(std::addressof(x))); }
template <class T> const object::kind* kind_of(const T&) { return &object_kind<T>::value; }
template <class T> T& at_place(void* at) { return static_cast<T&>(*static_cast<std::exception*>(at)); }
#else
struct reach {
    template <class T> static const object& in(const T& x) { return static_cast<const object&>(x); }
    template <class T> static void laid();                       // holds the program's compiler to the library's sizes and offsets
};
template <class T> void* place_of(const T& x) { return reach::in(x).okb_at; }
template <class T> const object::kind* kind_of(const T& x) { return reach::in(x).okb_kind; }
#endif
template <class T> struct form<T, std::enable_if_t<exception_of<T>>> {
    using portable = held;
    struct packed { portable value; packed(const T& x) : value{ place_of(x), kind_of(x) } {} };
    static T taken(const portable& p) {
#if defined(OKB_LIBRARY)
        return T(at_place<T>(p.at));
#else
        return T(object(p.kind->copy(p.at), p.kind));
#endif
    }
};

template <class T> using crossing = std::conditional_t<has_form<T>, form<T>, placed<T>>;

// Elements one after the other. Those that are the same bytes on both sides cross where they lie.
template <class E, class R, class = void> struct where_they_lie { static const void* of(const R&) { return nullptr; } };
template <class E, class R>
struct where_they_lie<E, R, std::enable_if_t<std::is_same_v<typename crossing<E>::portable, E> && std::is_convertible_v<decltype(std::declval<const R&>().data()), const E*>>> {
    static const void* of(const R& r) { return static_cast<const E*>(r.data()); }
};
template <class E> struct elements {
    row value;
    std::vector<typename crossing<E>::packed> held;
    template <class R> elements(const R& r) : value{ where_they_lie<E, R>::of(r), r.size(), sizeof(E) } {
        if (value.data || r.empty()) return;
        held.reserve(r.size());                                      // so that none is moved after it is made
        for (const auto& e : r) held.emplace_back(e);
        value = { &held.front().value, held.size(), sizeof(typename crossing<E>::packed) };
    }
};
template <class E, class F> void each(const row& r, F&& f) {
    const auto* at = static_cast<const char*>(r.data);
    for (uint64_t i = 0; i < r.size; ++i, at += r.step) f(crossing<E>::taken(*reinterpret_cast<const typename crossing<E>::portable*>(at)));
}

template <class T, class E = typename T::value_type> struct sequence {
    using portable = row;
    using packed = elements<E>;
    static T taken(const portable& p) {
        T out;
        each<E>(p, [&](E&& e) { out.insert(out.end(), std::move(e)); });
        return out;
    }
};
template <class E> struct form<std::vector<E>> : sequence<std::vector<E>> {};
template <class E> struct form<std::deque<E>> : sequence<std::deque<E>> {};
template <class E> struct form<std::list<E>> : sequence<std::list<E>> {};
template <class E> struct form<std::set<E>> : sequence<std::set<E>> {};
template <class E> struct form<std::multiset<E>> : sequence<std::multiset<E>> {};
template <class E> struct form<std::unordered_set<E>> : sequence<std::unordered_set<E>> {};
template <class K, class V> struct form<std::map<K, V>> : sequence<std::map<K, V>, std::pair<K, V>> {};
template <class K, class V> struct form<std::multimap<K, V>> : sequence<std::multimap<K, V>, std::pair<K, V>> {};
template <class K, class V> struct form<std::unordered_map<K, V>> : sequence<std::unordered_map<K, V>, std::pair<K, V>> {};

template <class E, std::size_t N> struct form<std::array<E, N>> {
    using portable = row;
    using packed = elements<E>;
    static std::array<E, N> taken(const portable& p) { return made(p, std::make_index_sequence<N>()); }

private:
    template <std::size_t... I> static std::array<E, N> made(const portable& p, std::index_sequence<I...>) {
        const auto* at = static_cast<const char*>(p.data);
        return { { crossing<E>::taken(*reinterpret_cast<const typename crossing<E>::portable*>(at + I * p.step))... } };
    }
};
#if defined(__cpp_lib_span)
// Elements that are the same bytes on both sides, where they lie.
template <class E> struct form<std::span<E>> {
    using portable = row;
    struct packed { portable value; packed(std::span<E> s) : value{ s.data(), s.size(), sizeof(E) } {} };
    static std::span<E> taken(const portable& p) { return { static_cast<E*>(const_cast<void*>(p.data)), static_cast<std::size_t>(p.size) }; }
};
#endif

// Members one after the other: of a tuple, and of a structure of the library.
template <class... T> struct members { };
template <class H, class... T> struct members<H, T...> { H head; members<T...> rest; };
template <class... T> struct members_packed { members<> value; };
template <class H, class... T> struct members_packed<H, T...> {
    typename crossing<H>::packed head;
    members_packed<T...> rest;
    members<typename crossing<H>::portable, typename crossing<T>::portable...> value;
    members_packed(const H& h, const T&... t) : head(h), rest(t...), value{ head.value, rest.value } {}
};
template <std::size_t I, class H, class... T> const auto& member_at(const members<H, T...>& m) {
    if constexpr (I == 0) return m.head;
    else return member_at<I - 1>(m.rest);
}

template <class A, class B> struct form<std::pair<A, B>> {
    using X = std::remove_const_t<A>;
    using portable = members<typename crossing<X>::portable, typename crossing<B>::portable>;
    struct packed : members_packed<X, B> {
        template <class U, class V> packed(const std::pair<U, V>& p) : members_packed<X, B>(p.first, p.second) {}
    };
    static std::pair<A, B> taken(const portable& p) { return { crossing<X>::taken(member_at<0>(p)), crossing<B>::taken(member_at<1>(p)) }; }
};
template <class... T> struct form<std::tuple<T...>> {
    using portable = members<typename crossing<T>::portable...>;
    struct packed : members_packed<T...> {
        packed(const std::tuple<T...>& t) : packed(t, std::index_sequence_for<T...>()) {}
        template <std::size_t... I> packed(const std::tuple<T...>& t, std::index_sequence<I...>) : members_packed<T...>(std::get<I>(t)...) {}
    };
    static std::tuple<T...> taken(const portable& p) { return made(p, std::index_sequence_for<T...>()); }

private:
    template <std::size_t... I> static std::tuple<T...> made(const portable& p, std::index_sequence<I...>) { return { crossing<T>::taken(member_at<I>(p))... }; }
};
// A structure of public members, one of which is of the C++ library: `form' of it derives from this,
// with its members named.
template <class T> struct member_type;
template <class C, class M> struct member_type<M C::*> { using type = M; };
template <class T, auto... M> struct by_members {
    using portable = members<typename crossing<typename member_type<decltype(M)>::type>::portable...>;
    struct packed : members_packed<typename member_type<decltype(M)>::type...> {
        packed(const T& x) : members_packed<typename member_type<decltype(M)>::type...>(x.*M...) {}
    };
    static T taken(const portable& p) { return made(p, std::make_index_sequence<sizeof...(M)>()); }

private:
    template <std::size_t... I> static T made(const portable& p, std::index_sequence<I...>) {
        return T{ crossing<typename member_type<decltype(M)>::type>::taken(member_at<I>(p))... };
    }
};

template <class T> struct form<std::optional<T>> {
    struct portable { uint64_t has; union { typename crossing<T>::portable value; }; };
    struct packed {
        std::optional<typename crossing<T>::packed> held;
        portable value{};
        packed(const std::optional<T>& x) {
            if (!x) return;
            held.emplace(*x);
            value.has = 1;
            value.value = held->value;
        }
    };
    static std::optional<T> taken(const portable& p) {
        if (!p.has) return std::nullopt;
        return std::optional<T>(crossing<T>::taken(p.value));
    }
};

// What it points to is of a class of the library, and is given back to the library's memory (the
// class's own `operator delete').
template <class T> struct form<std::unique_ptr<T>, std::enable_if_t<!std::is_array_v<T>>> {
    using portable = void*;
    struct packed {
        portable value;
        packed(std::unique_ptr<T>&& p) : value(const_cast<std::remove_cv_t<T>*>(p.release())) {}
        packed(const std::unique_ptr<T>& p) : packed(std::move(const_cast<std::unique_ptr<T>&>(p))) {}     // an element of a sequence given away
    };
    static std::unique_ptr<T> taken(const portable& p) { return std::unique_ptr<T>(static_cast<T*>(p)); }
};

// A share of an owner of the other side is a copy of the owner there, which the last share here gives
// back. A share that came from the other side goes back to it as the one it was.
struct lender {
    void* (OKB_CALL* copy)(const void* owner);
    void (OKB_CALL* drop)(void* owner);
};
struct borrowed {
    void* owner;
    const lender* from;
    void operator()(const volatile void*) const { from->drop(owner); }
};
template <class Owner> struct lends {
    OKB_APART static void* copy(const void* owner) noexcept { return new Owner(*static_cast<const Owner*>(owner)); }
    OKB_APART static void drop(void* owner) noexcept { delete static_cast<Owner*>(owner); }
    static constexpr lender value{ there<copy>::at, there<drop>::at };
};
struct shared { const void* at; const void* owner; const lender* from; const void* own; };
template <class T> struct form<std::shared_ptr<T>, std::enable_if_t<!std::is_array_v<T>>> {
    using portable = shared;
    using owner = std::shared_ptr<const volatile void>;
    struct packed {
        owner held;
        portable value{};
        packed(const std::shared_ptr<T>& p) : held(p) {
            if (!p) return;
            const auto* lent = std::get_deleter<borrowed>(p);
            value = { const_cast<const void*>(static_cast<const volatile void*>(p.get())), &held, &lends<owner>::value, lent ? lent->owner : nullptr };
        }
        packed(packed&& other) noexcept : held(std::move(other.held)), value(other.value) { if (value.owner) value.owner = &held; }
    };
    static std::shared_ptr<T> taken(const portable& p) {
        T* const at = static_cast<T*>(const_cast<void*>(p.at));
        if (p.own) return std::shared_ptr<T>(*static_cast<const owner*>(p.own), at);
        return p.owner ? std::shared_ptr<T>(at, borrowed{ p.from->copy(p.owner), p.from }) : std::shared_ptr<T>();
    }
};

// A function of either side that the other calls.
template <class R, class... P> R ask(function f, std::remove_reference_t<P>&... a);
template <class F> void serve(void* const* at, call* c, F&& f) noexcept;

struct callable { const void* owner; const lender* from; function run; const void* own; };
template <class R, class... P> struct form<std::function<R(P...)>> {
    using owner = std::function<R(P...)>;
    using portable = callable;
    OKB_APART static void serves(void* const* at, call* c) noexcept {
        serve(at, c, [](const void* f, P... p) -> R { return (*static_cast<const owner*>(f))(static_cast<P&&>(p)...); });
    }
    struct called {
        std::shared_ptr<borrowed> lent;
        function run;
        R operator()(P... p) const {
            const void* owner = lent->owner;
            return ask<R, const void*, P...>(run, owner, p...);
        }
    };
    struct packed {
        portable value{};
        packed(const owner& f) {
            if (!f) return;
            const auto* back = f.template target<called>();
            value = { &f, &lends<owner>::value, &there<serves>::at, back ? back->lent->owner : nullptr };
        }
    };
    static owner taken(const portable& p) {
        if (p.own) return *static_cast<const owner*>(p.own);
        if (!p.owner) return owner();
        return called{ std::shared_ptr<borrowed>(new borrowed{ p.from->copy(p.owner), p.from }, [](borrowed* b) { b->from->drop(b->owner); delete b; }), p.run };
    }
};

// A function by its address is called in the convention of the side it is of. Where they differ the
// library is given an entry, one of sixteen for each type, which calls the program's function.
template <class F> struct entries;
template <class R, class... P> struct entries<R(P...)> {
#if !defined(OKB_LIBRARY) && (OKB_CONVERTS || OKB_WIDENS)
    static inline uintptr_t slots[16];
    template <int N> static OKB_CALL R entry(P... p) { return reinterpret_cast<R (*)(P...)>(__atomic_load_n(&slots[N], __ATOMIC_ACQUIRE))(static_cast<P&&>(p)...); }
    template <int... N> static uintptr_t of(uintptr_t f, std::integer_sequence<int, N...>) {
        static const uintptr_t all[] = { reinterpret_cast<uintptr_t>(&entry<N>)... };
        return okb_entry_for(f, slots, all, 16, "a function");
    }
    static uintptr_t of(uintptr_t f) { return of(f, std::make_integer_sequence<int, 16>()); }
#else
    static uintptr_t of(uintptr_t f) { return f; }
#endif
};
template <class R, class... P, bool N> struct form<R (*)(P...) noexcept(N)> {
    using T = R (*)(P...) noexcept(N);
    using portable = void*;
    struct packed { portable value; packed(T f) : value(reinterpret_cast<void*>(entries<R(P...)>::of(reinterpret_cast<uintptr_t>(f)))) {} };
    static T taken(const portable& p) { return reinterpret_cast<T>(p); }
};

// --- a stream --------------------------------------------------------------------------------------
//
// The library writes to and reads from a stream of its own that keeps nothing: every character is asked
// of the program's at once. How a stream writes a number, and what has gone wrong with it, is told
// before the call and after it.

struct stream_ways {
    int64_t (OKB_CALL* write)(void* s, const char* from, int64_t size);
    int64_t (OKB_CALL* read)(void* s, char* into, int64_t size);
    int32_t (OKB_CALL* one)(void* s, int32_t way);                   // 0 the next, left there; 1 the next, taken; 2 back by one; 3 all written out
    int64_t (OKB_CALL* seek)(void* s, int64_t by, int32_t from, int32_t which);
};
struct stream_state { int32_t flags, wrong; int64_t width, precision; int32_t fill; };
struct stream { void* at; const stream_ways* ways; stream_state state; };

inline int32_t bits_of(std::ios_base::fmtflags f) {
    using B = std::ios_base;
    const B::fmtflags all[] = { B::boolalpha, B::showbase, B::showpoint, B::showpos, B::skipws, B::unitbuf, B::uppercase, B::dec, B::hex, B::oct, B::fixed, B::scientific, B::internal, B::left, B::right };
    int32_t bits = 0;
    for (int i = 0; i < 15; ++i) if ((f & all[i]) == all[i]) bits |= 1 << i;
    return bits;
}
inline std::ios_base::fmtflags flags_of(int32_t bits) {
    using B = std::ios_base;
    const B::fmtflags all[] = { B::boolalpha, B::showbase, B::showpoint, B::showpos, B::skipws, B::unitbuf, B::uppercase, B::dec, B::hex, B::oct, B::fixed, B::scientific, B::internal, B::left, B::right };
    B::fmtflags f{};
    for (int i = 0; i < 15; ++i) if (bits & 1 << i) f |= all[i];
    return f;
}
inline stream_state state_of(std::ios& s) {
    const auto wrong = s.rdstate();
    return { bits_of(s.flags()), (wrong & std::ios::badbit ? 1 : 0) | (wrong & std::ios::eofbit ? 2 : 0) | (wrong & std::ios::failbit ? 4 : 0),
             static_cast<int64_t>(s.width()), static_cast<int64_t>(s.precision()), static_cast<unsigned char>(s.fill()) };
}
inline void give_state(std::ios& s, const stream_state& state) {
    s.flags(flags_of(state.flags));
    s.width(static_cast<std::streamsize>(state.width));
    s.precision(static_cast<std::streamsize>(state.precision));
    s.fill(static_cast<char>(state.fill));
    std::ios::iostate wrong = std::ios::goodbit;
    if (state.wrong & 1) wrong |= std::ios::badbit;
    if (state.wrong & 2) wrong |= std::ios::eofbit;
    if (state.wrong & 4) wrong |= std::ios::failbit;
    s.clear(wrong);                                                  // throws where the stream says so
}

struct stream_calls {
    static std::streambuf& in(void* s) { return *static_cast<std::ios*>(s)->rdbuf(); }
    OKB_APART static int64_t write(void* s, const char* from, int64_t size) noexcept {
        try { return in(s).sputn(from, static_cast<std::streamsize>(size)); } catch (...) { return -1; }
    }
    OKB_APART static int64_t read(void* s, char* into, int64_t size) noexcept {
        try { return in(s).sgetn(into, static_cast<std::streamsize>(size)); } catch (...) { return -1; }
    }
    OKB_APART static int32_t one(void* s, int32_t way) noexcept {
        using T = std::char_traits<char>;
        try {
            if (way == 3) return in(s).pubsync();
            const auto c = way == 0 ? in(s).sgetc() : way == 1 ? in(s).sbumpc() : in(s).sungetc();
            return T::eq_int_type(c, T::eof()) ? -1 : static_cast<unsigned char>(T::to_char_type(c));
        } catch (...) { return -1; }
    }
    OKB_APART static int64_t seek(void* s, int64_t by, int32_t from, int32_t which) noexcept {
        const auto w = (which & 1 ? std::ios::in : std::ios::openmode()) | (which & 2 ? std::ios::out : std::ios::openmode());
        try { return static_cast<int64_t>(std::streamoff(in(s).pubseekoff(static_cast<std::streamoff>(by), from == 0 ? std::ios::beg : from == 1 ? std::ios::cur : std::ios::end, w))); }
        catch (...) { return -1; }
    }
    static constexpr stream_ways value{ there<write>::at, there<read>::at, there<one>::at, there<seek>::at };
};
class relayed : public std::streambuf {
public:
    explicit relayed(const stream& s) : of(s) {}

protected:
    using T = std::char_traits<char>;
    static int_type unit(int32_t c) { return c < 0 ? T::eof() : T::to_int_type(static_cast<char>(c)); }
    int_type overflow(int_type c) override {
        if (T::eq_int_type(c, T::eof())) return T::not_eof(c);
        const char one = T::to_char_type(c);
        return of.ways->write(of.at, &one, 1) == 1 ? c : T::eof();
    }
    std::streamsize xsputn(const char* from, std::streamsize size) override { return std::max<std::streamsize>(static_cast<std::streamsize>(of.ways->write(of.at, from, size)), 0); }
    std::streamsize xsgetn(char* into, std::streamsize size) override { return std::max<std::streamsize>(static_cast<std::streamsize>(of.ways->read(of.at, into, size)), 0); }
    int_type underflow() override { return unit(of.ways->one(of.at, 0)); }
    int_type uflow() override { return unit(of.ways->one(of.at, 1)); }
    int_type pbackfail(int_type) override { return unit(of.ways->one(of.at, 2)); }
    int sync() override { return of.ways->one(of.at, 3); }
    pos_type seekoff(off_type by, std::ios::seekdir from, std::ios::openmode which) override {
        return pos_type(static_cast<off_type>(of.ways->seek(of.at, by, from == std::ios::beg ? 0 : from == std::ios::cur ? 1 : 2, (which & std::ios::in ? 1 : 0) | (which & std::ios::out ? 2 : 0))));
    }
    pos_type seekpos(pos_type to, std::ios::openmode which) override { return seekoff(off_type(to), std::ios::beg, which); }

private:
    stream of;
};

// --- a parameter --------------------------------------------------------------------------------------

template <class T> inline constexpr bool is_stream = std::is_same_v<T, std::ostream> || std::is_same_v<T, std::istream> || std::is_same_v<T, std::iostream>;

enum class way {
    value,        // in its form
    place,        // where it lies: an object of the library, and what is the same bytes on both sides
    changed,      // a variable of the caller's of a type of the C++ library: its value, and the new one after the call
    exception,    // an exception of the library
    stream,
};
template <class P> constexpr way way_of() {
    using T = bare<P>;
    if constexpr (is_stream<T>) return way::stream;
    else if constexpr (exception_of<T>) return way::exception;
    else if constexpr (!has_form<T>) return way::place;
    else if constexpr (std::is_scalar_v<T>) return std::is_lvalue_reference_v<P> ? way::place : way::value;
    else if constexpr (std::is_lvalue_reference_v<P> && !std::is_const_v<std::remove_reference_t<P>>) return way::changed;
    else return way::value;
}

struct changing { const void* value; void (OKB_CALL* receive)(call* c, void* into, const void* form); void* into; };

// What the caller gives for a parameter: `at' is what stands in the list of the call for it.
template <class P, way = way_of<P>()> struct given;
template <class P> struct given<P, way::value> {
    typename form<bare<P>>::packed held;
    given(P&& x) : held(static_cast<P&&>(x)) {}
    void* at() { return &held.value; }
    void over() {}
};
template <class P> struct given<P, way::place> {
    static_assert(!std::is_same_v<bare<P>, long> || sizeof(long) == 8, "a `long' of this system is not the library's");
    void* place;
    given(P&& x) : place(const_cast<void*>(static_cast<const volatile void*>(std::addressof(x)))) {}
    void* at() { return &place; }
    void over() {}
};
template <class P> struct given<P, way::exception> {
    void* place;
    given(P&& x) : place(place_of(x)) {}
    void* at() { return &place; }
    void over() {}
};
template <class P> struct given<P, way::changed> {
    using T = bare<P>;
    typename form<T>::packed held;
    changing form_of;
    OKB_APART static void receive(call* c, void* into, const void* value) noexcept {
        try { *static_cast<T*>(into) = form<T>::taken(*static_cast<const typename form<T>::portable*>(value)); } catch (...) { report(c); }
    }
    given(P&& x) : held(x), form_of{ &held.value, there<receive>::at, std::addressof(x) } {}
    void* at() { return &form_of; }
    void over() {}
};
template <class P> struct given<P, way::stream> {
    bare<P>& own;
    stream form_of;
    given(P&& x) : own(x), form_of{ static_cast<std::ios*>(std::addressof(x)), &stream_calls::value, state_of(x) } {}
    void* at() { return &form_of; }
    void over() { give_state(own, form_of.state); }
};

// A constant text, and a constant row of what is the same bytes on both sides, is the caller's own
// characters and elements, whose address a library may keep. The library's object is made around
// them: it is the bytes of one of its C++ library's, with the address and the end of theirs, and it
// is not ended. Where such an object has neither in words of its own, it is a copy like any other.
template <class T> struct around { static constexpr bool possible = false; };
#if defined(OKB_LIBRARY)
template <class T> struct words_of {
    static constexpr std::size_t count = sizeof(T) / sizeof(uintptr_t);
    uintptr_t word[count];
    int begin = -1, second = -1;
    // `second' is the one word that holds `end', beside the one that holds the address.
    words_of(const T& one, uintptr_t end) {
        std::memcpy(word, &one, sizeof one);
        const auto at = reinterpret_cast<uintptr_t>(one.data());
        for (std::size_t i = 0; i < count; ++i) {
            if (word[i] == at) begin = begin == -1 ? static_cast<int>(i) : -2;
            if (word[i] == end) second = second == -1 ? static_cast<int>(i) : -2;
        }
    }
    bool known() const { return begin >= 0 && second >= 0; }
};
template <class C> struct around<std::basic_string<C>> {
    static constexpr bool possible = true;
    static const words_of<std::basic_string<C>>& shape() {
        static const words_of<std::basic_string<C>> s = [] { std::basic_string<C> one; one.reserve(200); one.assign(100, C('x')); return words_of<std::basic_string<C>>(one, one.size()); }();
        return s;
    }
    static uintptr_t second(const text& t) { return static_cast<uintptr_t>(t.size); }
};
template <class E> struct around<std::vector<E>> {
    static constexpr bool possible = std::is_scalar_v<E> && !std::is_same_v<E, bool>;
    static const words_of<std::vector<E>>& shape() {
        static const words_of<std::vector<E>> s = [] { std::vector<E> one; one.reserve(200); one.resize(100); return words_of<std::vector<E>>(one, reinterpret_cast<uintptr_t>(one.data() + one.size())); }();
        return s;
    }
    static uintptr_t second(const row& r) { return reinterpret_cast<uintptr_t>(static_cast<const E*>(r.data) + r.size); }
};
#endif
template <class P> inline constexpr bool lent = around<bare<P>>::possible && std::is_lvalue_reference_v<P> && std::is_const_v<std::remove_reference_t<P>>;

// What the function has of it. The list ends before the result is told, so that what the function
// changed is the caller's by then.
template <class P, way = way_of<P>()> struct got;
template <class P> struct got<P, way::value> {
    using T = bare<P>;
    union { T value; };
    bool made;
    got(void* at, call*) {
        const auto& p = *static_cast<const typename form<T>::portable*>(at);
        if constexpr (lent<P>) {
            const auto& s = around<T>::shape();
            made = !s.known() || !p.size;
            if (!made) {
                uintptr_t word[s.count];
                std::memcpy(word, s.word, sizeof word);
                word[s.begin] = reinterpret_cast<uintptr_t>(p.data);
                word[s.second] = around<T>::second(p);
                std::memcpy(static_cast<void*>(std::addressof(value)), word, sizeof word);
                return;
            }
        }
        made = true;
        ::new (static_cast<void*>(std::addressof(value))) T(form<T>::taken(p));
    }
    ~got() { if (made) value.~T(); }
    got(const got&) = delete;
    P&& get() { return static_cast<P&&>(value); }
    void over() {}
    const void* same() { return nullptr; }
};
template <class P> struct got<P, way::place> {
    void* place;
    got(void* at, call*) : place(*static_cast<void**>(at)) {}
    P&& get() { return static_cast<P&&>(*static_cast<std::remove_reference_t<P>*>(place)); }
    void over() {}
    const void* same() { return nullptr; }
};
template <class P> struct got<P, way::exception> {
#if defined(OKB_LIBRARY)
    void* place;
    got(void* at, call*) : place(*static_cast<void**>(at)) {}
    P&& get() { return static_cast<P&&>(at_place<std::remove_reference_t<P>>(place)); }
#endif
    void over() {}
    const void* same() { return nullptr; }
};
template <class P> struct got<P, way::changed> {
    using T = bare<P>;
    T value;
    const changing& of;
    call* c;
    got(void* at, call* by) : value(form<T>::taken(*static_cast<const typename form<T>::portable*>(static_cast<const changing*>(at)->value))), of(*static_cast<const changing*>(at)), c(by) {}
    P&& get() { return static_cast<P&&>(value); }
    void over() {
        typename form<T>::packed now(value);
        of.receive(c, of.into, &now.value);
    }
    const void* same() { return nullptr; }
};
template <class P> struct got<P, way::stream> {
    stream& of;
    relayed buffer;
    bare<P> own;
    got(void* at, call*) : of(*static_cast<stream*>(at)), buffer(of), own(&buffer) { give_state(own, of.state); }
    P&& get() { return static_cast<P&&>(own); }
    void over() { own.exceptions(std::ios::goodbit); of.state = state_of(own); }
    const void* same() { return static_cast<std::ios*>(&own); }
};

template <class... P> struct all_given {
    all_given() {}
    void list(void**) {}
    void over() {}
    template <class R> R& stream_at(int) { std::abort(); }
};
template <class H, class... P> struct all_given<H, P...> {
    given<H> head;
    all_given<P...> rest;
    all_given(H&& h, P&&... p) : head(static_cast<H&&>(h)), rest(static_cast<P&&>(p)...) {}
    void list(void** at) { *at = head.at(); rest.list(at + 1); }
    void over() { head.over(); rest.over(); }
    template <class R> R& stream_at(int n) {
        if constexpr (std::is_same_v<bare<H>, R>) if (n == 0) return head.own;
        return rest.template stream_at<R>(n - 1);
    }
};
template <class... P> struct all_got {
    all_got(void* const*, call*) {}
    void over() {}
    int stream_at(const void*, int) { return -1; }
};
template <class H, class... P> struct all_got<H, P...> {
    got<H> head;
    all_got<P...> rest;
    all_got(void* const* at, call* c) : head(*at, c), rest(at + 1, c) {}
    void over() { head.over(); rest.over(); }
    int stream_at(const void* s, int n) { return head.same() == s ? n : rest.stream_at(s, n + 1); }
    template <std::size_t I> decltype(auto) get() {
        if constexpr (I == 0) return head.get();
        else return rest.template get<I - 1>();
    }
};

// --- a result ----------------------------------------------------------------------------------------------

struct frame : call { std::exception_ptr failed; };

OKB_APART inline void failed(call* c, const failure* f) noexcept {
    try { raise(*f); } catch (...) { static_cast<frame*>(c)->failed = std::current_exception(); }
}

// A result in its form is made by the caller where the caller has its place.
template <class T> OKB_APART void received(call* c, void* into, const void* value) noexcept {
    try { static_cast<std::optional<T>*>(into)->emplace(form<T>::taken(*static_cast<const typename form<T>::portable*>(value))); } catch (...) { report(c); }
}

template <class T, class = void> inline constexpr bool is_built = false;
template <class T> inline constexpr bool is_built<T, std::enable_if_t<std::is_constructible_v<T, built>>> = true;

#if !defined(OKB_LIBRARY)
// Around a call of the library's: the state its functions expect of the processor, and the error number.
struct entered {
    okb_state state = okb_enter();
    ~entered() { okb_leave(state); }
};
#else
struct entered { entered() {} };
#endif

// One call: its list, and what comes back beside its result.
template <class... P> struct passage {
    all_given<P...> args;
    void* at[sizeof...(P) + 1] = {};
    frame c{ { nullptr, there<failed>::at }, nullptr };
    passage(P&&... a) : args(static_cast<P&&>(a)...) { args.list(at + 1); }
    void run(function f, void* result = nullptr) {
        at[0] = result;
        { const entered in; f(at, &c); }
        if (!c.failed) args.over();
        if (c.failed) std::rethrow_exception(std::move(c.failed));
    }
};

// A constructor: the library builds the object at its place.
template <class... P> void ask_at(function f, void* place, std::remove_reference_t<P>&... a) { passage<P...>(static_cast<P&&>(a)...).run(f, place); }

// THE CALLER'S SIDE of a function of the type R(P...), given its parameters by their names.
template <class R, class... P> R ask(function f, std::remove_reference_t<P>&... a) {
    using T = bare<R>;
    passage<P...> p(static_cast<P&&>(a)...);
    if constexpr (std::is_void_v<R>) p.run(f);
    else if constexpr (is_stream<T>) {
        int32_t which = -1;
        p.run(f, &which);
        return p.args.template stream_at<T>(which);
    } else if constexpr (std::is_reference_v<R>) {
        void* place = nullptr;
        p.run(f, &place);
        return static_cast<R>(*static_cast<std::remove_reference_t<R>*>(place));
    } else if constexpr (std::is_scalar_v<T>) {
        typename form<T>::portable value{};
        p.run(f, &value);
        return form<T>::taken(value);
#if !defined(OKB_LIBRARY)
    } else if constexpr (exception_of<T>) {
        held value{};
        p.run(f, &value);
        return T(object(value.at, value.kind));
#endif
    } else if constexpr (has_form<T>) {
        std::optional<T> value;
        p.c.receive = there<received<T>>::at;
        p.run(f, &value);
        return std::move(*value);
    } else if constexpr (is_built<T>) {
        // The object is built where the caller's caller wants it: a constructor makes the call.
        struct maker { passage<P...>& p; function f; } with{ p, f };
        return T(built{ [](void* w, void* place) { auto* m = static_cast<maker*>(w); m->p.run(m->f, place); }, &with });
    } else {
        // A class that is the same bytes on both sides.
        alignas(T) unsigned char place[sizeof(T)];
        p.run(f, place);
        struct ends { T* x; ~ends() { x->~T(); } } end{ std::launder(reinterpret_cast<T*>(place)) };
        return T(std::move(*end.x));
    }
}

// THE FUNCTION'S SIDE: `f' has the parameters and the result as they are declared.
template <class R, class F, class A, std::size_t... I> void run(void* const* at, call* c, F& f, A& args, std::index_sequence<I...>) {
    using T = bare<R>;
    if constexpr (std::is_void_v<R>) { f(args.template get<I>()...); args.over(); }
    else if constexpr (is_stream<T>) {
        R r = f(args.template get<I>()...);
        *static_cast<int32_t*>(at[0]) = args.stream_at(static_cast<std::ios*>(std::addressof(r)), 0);
        args.over();
    } else if constexpr (std::is_reference_v<R> && !(has_form<T> && !std::is_scalar_v<T>)) {
        R r = f(args.template get<I>()...);
        *static_cast<void**>(at[0]) = const_cast<void*>(static_cast<const volatile void*>(std::addressof(r)));
        args.over();
    } else if constexpr (std::is_scalar_v<T>) {
        const typename form<T>::packed value(f(args.template get<I>()...));
        *static_cast<typename form<T>::portable*>(at[0]) = value.value;
        args.over();
    } else if constexpr (exception_of<T>) {
        auto* made = new T(f(args.template get<I>()...));
        *static_cast<held*>(at[0]) = { place_of(*made), kind_of(*made) };
        args.over();
    } else if constexpr (has_form<T>) {
        decltype(auto) r = f(args.template get<I>()...);
        typename form<T>::packed value(static_cast<decltype(r)&&>(r));
        args.over();
        c->receive(c, at[0], &value.value);
    } else {
        ::new (at[0]) T(f(args.template get<I>()...));
        args.over();
    }
}
template <class T> struct shape;
template <class C, class R, class... P> struct shape<R (C::*)(P...) const> { using result = R; using args = all_got<P...>; using numbers = std::index_sequence_for<P...>; };
template <class F> void serve(void* const* at, call* c, F&& f) noexcept {
    try {
        using S = shape<decltype(&bare<F>::operator())>;
        typename S::args args(at + 1, c);
        run<typename S::result>(at, c, f, args, typename S::numbers());
    } catch (...) { report(c); }
}

// --- an exception --------------------------------------------------------------------------------------------

inline bool named(const char* a, const char* b) { return std::strcmp(a, b) == 0; }

OKB_APART inline void release_token(void* token) noexcept { delete static_cast<std::exception_ptr*>(token); }

// An exception that has no class both sides know.
class unknown : public std::exception {
public:
    explicit unknown(const char* what) : said(what ? what : "an exception of a class its interface does not state") {}
    const char* what() const noexcept override { return said.c_str(); }

private:
    std::string said;
};

// An exception of the program on its way through the library: caught as what it is called, and the
// program's own when it comes back.
struct carried {
    std::shared_ptr<void> token;
    explicit carried(const failure& f) : token(f.token, [release = f.release](void* t) { if (t) release(t); }) {}
};
template <class T> struct carrying : T, carried {
    template <class... A> explicit carrying(const failure& f, A&&... a) : T(std::forward<A>(a)...), carried(f) {}
};

// The classes of the C++ library, the most derived first: those that are made of a message, and those
// that say their own.
#define OKB_EXCEPTIONS_THAT_SAY(X) \
    X(out_of_range) X(invalid_argument) X(length_error) X(domain_error) X(logic_error) X(range_error) X(overflow_error) X(underflow_error) X(runtime_error)
#define OKB_EXCEPTIONS_OF_THEIR_OWN(X) \
    X(bad_array_new_length) X(bad_alloc) X(bad_cast) X(bad_typeid) X(bad_optional_access) X(bad_function_call) X(bad_weak_ptr) X(bad_exception)

inline void tell(call* c, failure f, const char* name, const char* what) {
    const char* const names[] = { name, nullptr };
    if (!f.names) f.names = names;
    f.what = what;
    c->fail(c, &f);
}
inline const char* category_of(const std::error_code& e) { return e.category() == std::generic_category() ? "generic" : "system"; }

// The exception being handled, of a class of the C++ library or of none; `f' holds what is known of it.
inline void report_standard(call* c, failure f) noexcept {
    try { throw; }
    catch (const std::filesystem::filesystem_error& e) {
        const form<std::filesystem::path>::packed one(e.path1()), two(e.path2());
        f.paths[0] = one.value;
        f.paths[1] = two.value;
        f.category = category_of(e.code());
        f.code = e.code().default_error_condition().value();
        tell(c, f, "filesystem_error", e.what());
    } catch (const std::ios_base::failure& e) { tell(c, f, "ios_failure", e.what());
    } catch (const std::system_error& e) {
        f.category = category_of(e.code());
        f.code = e.code().default_error_condition().value();
        tell(c, f, "system_error", e.what());
    }
#define OKB_CATCH(name) catch (const std::name& e) { tell(c, f, #name, e.what()); }
    OKB_EXCEPTIONS_THAT_SAY(OKB_CATCH)
    OKB_EXCEPTIONS_OF_THEIR_OWN(OKB_CATCH)
#undef OKB_CATCH
    catch (const std::exception& e) { tell(c, f, "exception", e.what()); }
    catch (...) { tell(c, f, "", nullptr); }
}

// A class whose message the library has composed: it says that, and not what this side would make of it.
template <class E> struct saying : E {
    std::string said;
    template <class... A> explicit saying(const char* what, A&&... a) : E(std::forward<A>(a)...), said(what) {}
    const char* what() const noexcept override { return said.c_str(); }
};
template <class E, class... A> [[noreturn]] void throws(const failure& f, A&&... a) {
#if defined(OKB_LIBRARY)
    throw carrying<E>(f, std::forward<A>(a)...);
#else
    (void)f;
    throw E(std::forward<A>(a)...);
#endif
}
[[noreturn]] inline void raise_standard(const failure& f, const char* name) {
    const char* const what = f.what ? f.what : "";
    const std::error_code code(static_cast<int>(f.code), std::generic_category());
    if (named(name, "filesystem_error"))
        throws<saying<std::filesystem::filesystem_error>>(f, what, what, form<std::filesystem::path>::taken(f.paths[0]), form<std::filesystem::path>::taken(f.paths[1]), code);
    if (named(name, "ios_failure")) throws<saying<std::ios_base::failure>>(f, what, what);
    if (named(name, "system_error")) throws<saying<std::system_error>>(f, what, code);
#define OKB_THROW(name_) if (named(name, #name_)) throws<std::name_>(f, what);
    OKB_EXCEPTIONS_THAT_SAY(OKB_THROW)
#undef OKB_THROW
#define OKB_THROW(name_) if (named(name, #name_)) throws<std::name_>(f);
    OKB_EXCEPTIONS_OF_THEIR_OWN(OKB_THROW)
#undef OKB_THROW
    throws<unknown>(f, f.what);
}

// A class of the library. `names' are its name and those of the classes it derives from.
template <class E> struct object_of_library {
    static void* OKB_CALL copy(const void* at) { return new E(*static_cast<const E*>(at)); }
    static void OKB_CALL drop(void* at) { delete static_cast<E*>(at); }
    static constexpr object::kind value{ copy, drop, nullptr };
};
template <class E> bool tell_as(call* c, failure f, const E& e, const char* const* names) noexcept {
    f.names = names;
    if constexpr (exception_of<E>) {
#if defined(OKB_LIBRARY)
        f.object = place_of(*new E(e));
#else
        f.object = place_of(e);
#endif
        f.kind = kind_of(e);
        f.what = e.what();
    } else {
#if defined(OKB_LIBRARY)
        f.object = new E(e);
        f.kind = &object_of_library<E>::value;
#else
        f.object = const_cast<E*>(std::addressof(e));
#endif
    }
    c->fail(c, &f);
    return true;
}
template <class E> [[noreturn]] void throw_as(const failure& f) {
#if defined(OKB_LIBRARY)
    if constexpr (exception_of<E>) throw carrying<E>(f, at_place<E>(f.object));
    else throw carrying<E>(f, *static_cast<const E*>(f.object));
#else
    if constexpr (exception_of<E>) throw E(object(f.object, f.kind));
    else {
        struct drops { const failure& f; ~drops() { f.kind->drop(f.object); } } after{ f };
        throw E(std::move(*static_cast<E*>(f.object)));
    }
#endif
}
#define OKB_TELLS(E, ...)                                              \
    catch (const E& e) {                                               \
        static const char* const names[] = { __VA_ARGS__, nullptr };   \
        return tell_as<E>(c, f, e, names);                             \
    }
#define OKB_THROWS(E, name_) if (named(name, name_)) throw_as<E>(f);

inline void report(call* c) noexcept {
    failure f{};
#if defined(OKB_LIBRARY)
    try { throw; } catch (const carried& e) { f.token = e.token.get(); } catch (...) {}
#else
    f.token = new std::exception_ptr(std::current_exception());
    f.release = there<release_token>::at;
#endif
    if (!tell_own(c, f)) report_standard(c, f);
}
[[noreturn]] inline void raise(const failure& f) {
#if !defined(OKB_LIBRARY)
    if (f.token) std::rethrow_exception(*static_cast<std::exception_ptr*>(f.token));
#endif
    for (auto n = f.names; *n; ++n) throw_own(f, *n);
    auto last = f.names;
    while (last[0] && last[1]) ++last;
    raise_standard(f, *last ? *last : "");
}

#if defined(OKB_LIBRARY)

// --- the library's side ----------------------------------------------------------------------------------------

#define OKB_SERVES(name) extern "C" __attribute__((visibility("default"))) void name(void* const* at, ::okb_own::call* c)

OKB_SERVES(okb_own_allocate) { serve(at, c, [](uint64_t size) -> void* { return ::operator new(static_cast<std::size_t>(size)); }); }
OKB_SERVES(okb_own_release) { serve(at, c, [](void* p) -> void { ::operator delete(p); }); }

#else

// --- the program's side ----------------------------------------------------------------------------------------

struct entry {
    const char* name;
    void* kept = nullptr;
    operator function() { return reinterpret_cast<function>(okb_at(&kept, name)); }
};

#if !defined(OKB_PART)                 // one of several sources has these
void* allocate(std::size_t size) {
    static entry e{ "okb_own_allocate" };
    uint64_t so_many = size;
    return ask<void*, uint64_t>(e, so_many);
}
void release(void* at) noexcept {
    static entry e{ "okb_own_release" };
    if (at) ask<void, void*>(e, at);
}
void* address(const char* name) {
    void* kept = nullptr;
    return okb_at(&kept, name);
}

object::object(const object& other) : okb_at(other.okb_kind->copy(other.okb_at)), okb_kind(other.okb_kind) {}
object& object::operator=(const object& other) {
    if (this == &other) return *this;
    void* const copy = other.okb_kind->copy(other.okb_at);
    okb_kind->drop(okb_at);
    okb_at = copy;
    okb_kind = other.okb_kind;
    return *this;
}
object::~object() { okb_kind->drop(okb_at); }
const char* object::okb_what() const noexcept { return okb_kind->what(okb_at); }
#endif

// The object that a constructor of an exception's class has the library make.
template <class E, class... P> object ask_object(function f, std::remove_reference_t<P>&... a) {
    held value{};
    passage<P...>(static_cast<P&&>(a)...).run(f, &value);
    return object(value.at, value.kind);
}

// THE END OF AN OBJECT is one call: the library ends the whole of it. The program's compiler then ends
// each base of it by the base's own destructor, which does nothing, as many times as this says.
inline thread_local int ending = 0;
inline bool ended(int bases) {
    if (!ending) return false;
    ending += bases - 1;
    return true;
}

#endif

}  // namespace okb_own

#endif

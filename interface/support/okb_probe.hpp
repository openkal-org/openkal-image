// What of a library's interface crosses the boundary, asked of the library's own compiler. No program
// is given this: the generator reads the answers as constants of a unit that includes it.
//
// An answer is 0, or a reason and the systems it holds for: `reason * 8 + systems'.
#ifndef OKB_OWN_PROBE_HPP
#define OKB_OWN_PROBE_HPP

#include "okb_cxx.hpp"

#include <atomic>
#include <complex>
#include <cstdarg>
#include <cstdio>
#include <ctime>

namespace okb_own::probe {

inline constexpr int macos = 2, windows = 4, everywhere = 7;
enum reason {
    none,
    real,              // a `long double'
    c_file,            // a FILE
    c_structure,       // a structure of the C library that a system lays out otherwise
    no_form,           // a type of the C++ library that has no form
    other_layout,      // the address of an object of the C++ library
    function_back,     // a function by its address, given to the program
    function_within,   // the address of a function within something
    refers,            // a variable of the C++ library's type, returned by reference
    no_stream,         // a stream that is not a parameter
    owner_stays,       // a reference to an owner that stays the program's
    not_taken,         // a class that can be neither copied nor moved
    list,              // a list of arguments
    other,
};
constexpr int says(reason r, int systems = everywhere) { return r * 8 + systems; }
constexpr int worst(int a, int b) {
    if (!a || !b) return a ? a : b;
    return ((b & 7) == everywhere && (a & 7) != everywhere ? b : a) | (a & 7) | (b & 7);
}
template <class... I> constexpr int worst_of(I... each) { int w = 0; ((w = worst(w, each)), ...); return w; }

// Stated by the generator for each class of the library: that it is one, that it is the same bytes on
// both sides, and what is against a structure that crosses by its members.
template <class T> inline constexpr bool of_library = false;
template <class T> inline constexpr bool flat = false;
template <class T> inline constexpr bool memberwise = false;
template <class T> inline constexpr int members_verdict = 0;

template <class T> constexpr bool in_std() {
    std::string_view s = __PRETTY_FUNCTION__;
    s.remove_prefix(s.find("T = ") + 4);
    return s.starts_with("std::");
}

template <class T> constexpr int c_type() {
    if constexpr (std::is_same_v<T, FILE>) return says(c_file);
    else if constexpr (std::is_same_v<T, std::tm> || std::is_same_v<T, std::timespec>) return says(c_structure, windows);
    else return 0;
}

template <class F> constexpr int callback();

// What an address leads to.
template <class U> constexpr int target() {
    using T = std::remove_cv_t<U>;
    if constexpr (std::is_void_v<T>) return 0;
    else if constexpr (std::is_same_v<T, long double>) return says(real, macos | windows);
    else if constexpr (std::is_function_v<T>) return worst(says(function_within, windows), callback<T>());
    else if constexpr (std::is_pointer_v<T>) return target<std::remove_pointer_t<T>>();
    else if constexpr (std::is_array_v<T>) return target<std::remove_all_extents_t<T>>();
    else if constexpr (std::is_scalar_v<T>) return std::is_member_pointer_v<T> ? says(other) : 0;
    else if constexpr (of_library<T>) return exception_of<T> || memberwise<T> ? says(other_layout) : 0;
    else if constexpr (in_std<T>()) return says(other_layout);
    else return c_type<T>();
}

// Whether a member is the same bytes on both sides, and means the same.
template <class T> struct plain_of { static constexpr bool value = false; };
template <class U> constexpr bool plain() {
    using T = std::remove_cv_t<U>;
    if constexpr (std::is_reference_v<T>) return target<std::remove_reference_t<T>>() == 0;
    else if constexpr (std::is_pointer_v<T>) return target<std::remove_pointer_t<T>>() == 0;
    else if constexpr (std::is_array_v<T>) return plain<std::remove_all_extents_t<T>>();
    else if constexpr (std::is_same_v<T, long double> || std::is_member_pointer_v<T>) return false;
    else if constexpr (std::is_scalar_v<T>) return true;
    else if constexpr (of_library<T>) return flat<T>;
    else return plain_of<T>::value;
}
template <class E, std::size_t N> struct plain_of<std::array<E, N>> { static constexpr bool value = N > 0 && plain<E>(); };
template <class E> struct plain_of<std::atomic<E>> { static constexpr bool value = std::is_scalar_v<E> && plain<E>(); };
template <class E> struct plain_of<std::complex<E>> { static constexpr bool value = !std::is_same_v<E, long double>; };
template <class R, class P> struct plain_of<std::chrono::duration<R, P>> { static constexpr bool value = plain<R>(); };

// The place a member takes. A reference is the address of what it refers to.
template <class T> struct extent { static constexpr int size = sizeof(T), align = alignof(T); };
template <class T> struct extent<T&> { static constexpr int size = sizeof(void*), align = alignof(void*); };
template <class T> struct extent<T&&> : extent<T&> {};

// What is against a value of the type, and whether it owns what only one side can.
template <class T> constexpr int crosses();
template <class R, class... P> constexpr int result();
template <class P> constexpr int parameter();
template <class T> struct made_of { static constexpr int value = 0; static constexpr bool owns = false; };
template <class U> constexpr bool owns() { return made_of<std::remove_cv_t<U>>::owns; }
template <class... E> struct made_of_all { static constexpr int value = worst_of(crosses<E>()...); static constexpr bool owns = (probe::owns<E>() || ...); };
template <class E> struct made_of<std::vector<E>> : made_of_all<E> {};
template <class E> struct made_of<std::deque<E>> : made_of_all<E> {};
template <class E> struct made_of<std::list<E>> : made_of_all<E> {};
template <class E> struct made_of<std::set<E>> : made_of_all<E> {};
template <class E> struct made_of<std::multiset<E>> : made_of_all<E> {};
template <class E> struct made_of<std::unordered_set<E>> : made_of_all<E> {};
template <class K, class V> struct made_of<std::map<K, V>> : made_of_all<K, V> {};
template <class K, class V> struct made_of<std::multimap<K, V>> : made_of_all<K, V> {};
template <class K, class V> struct made_of<std::unordered_map<K, V>> : made_of_all<K, V> {};
template <class A, class B> struct made_of<std::pair<A, B>> : made_of_all<A, B> {};
template <class... T> struct made_of<std::tuple<T...>> : made_of_all<T...> {};
template <class T> struct made_of<std::optional<T>> : made_of_all<T> {};
template <class E, std::size_t N> struct made_of<std::array<E, N>> : made_of_all<E> {};
template <class E> struct made_of<std::span<E>> { static constexpr int value = plain<E>() ? target<E>() : says(other_layout); static constexpr bool owns = false; };
template <class T> struct made_of<std::unique_ptr<T>> { static constexpr int value = std::is_class_v<T> && of_library<std::remove_cv_t<T>> ? target<T>() : says(no_form); static constexpr bool owns = true; };
template <class T> struct made_of<std::shared_ptr<T>> { static constexpr int value = target<T>(); static constexpr bool owns = false; };
template <class R, class... P> struct made_of<std::function<R(P...)>> { static constexpr int value = worst_of(result<R, P...>(), parameter<P>()...); static constexpr bool owns = false; };
template <class C> struct made_of<std::basic_string_view<C>> { static constexpr int value = std::is_same_v<C, wchar_t> ? says(c_structure, windows) : 0; static constexpr bool owns = false; };

template <class U> constexpr int crosses() {
    using T = std::remove_cv_t<U>;
    if constexpr (std::is_same_v<T, long double>) return says(real, macos | windows);
    else if constexpr (std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>) return callback<std::remove_pointer_t<T>>();
    else if constexpr (std::is_pointer_v<T>) return target<std::remove_pointer_t<T>>();
    else if constexpr (std::is_member_pointer_v<T> || std::is_array_v<T> || std::is_reference_v<T>) return says(other);
    else if constexpr (std::is_scalar_v<T>) return 0;
    else if constexpr (is_stream<T>) return says(no_stream);
    else if constexpr (of_library<T>) {
        if constexpr (memberwise<T>) return members_verdict<T>;
        else return std::is_move_constructible_v<T> ? 0 : says(not_taken);
    } else if constexpr (in_std<T>()) return has_form<T> ? made_of<T>::value : says(no_form);
    else if constexpr (c_type<T>() != 0) return c_type<T>();
    else return std::is_move_constructible_v<T> ? 0 : says(not_taken);
}

// A function called by its address has parameters that are the same bytes on both sides.
template <class T> constexpr int direct() {
    if constexpr (std::is_void_v<T>) return 0;
    else if constexpr (std::is_reference_v<T>) return target<std::remove_reference_t<T>>();
    else if constexpr (std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>) return says(function_within, windows);
    else if constexpr (std::is_scalar_v<T> || of_library<std::remove_cv_t<T>>) return plain<T>() ? 0 : crosses<T>() ? crosses<T>() : says(no_form);
    else return says(no_form);
}
template <class F> struct callback_of { static constexpr int value = says(other); };
template <class R, class... P, bool N> struct callback_of<R(P...) noexcept(N)> { static constexpr int value = worst_of(direct<R>(), direct<P>()...); };
template <class F> constexpr int callback() { return callback_of<F>::value; }

template <class P> constexpr int parameter() {
    using T = bare<P>;
    if constexpr (std::is_same_v<std::remove_pointer_t<T>, std::remove_pointer_t<std::decay_t<va_list>>> && std::is_class_v<std::remove_pointer_t<T>>) return says(list);
    else if constexpr (is_stream<T>) return std::is_lvalue_reference_v<P> && !std::is_const_v<std::remove_reference_t<P>> ? 0 : says(no_form);
    else if constexpr (std::is_reference_v<P> && (exception_of<T> || (of_library<T> && !memberwise<T>))) return 0;
    else if constexpr (std::is_reference_v<P> && (std::is_scalar_v<T> || (std::is_class_v<T> && !of_library<T> && !in_std<T>()))) {
        return std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>> ? says(function_within, windows) : target<T>();
    } else if constexpr (std::is_reference_v<P> && std::is_const_v<std::remove_reference_t<P>>) return owns<T>() ? says(owner_stays) : crosses<T>();
    else return crosses<T>();
}

template <class R, class... P> constexpr int result() {
    using T = bare<R>;
    if constexpr (std::is_void_v<R>) return 0;
    else if constexpr (is_stream<T>) return std::is_lvalue_reference_v<R> && (std::is_same_v<bare<P>, T> || ...) ? 0 : says(no_stream);
    else if constexpr (std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>) return worst(says(function_back, windows), callback<std::remove_pointer_t<T>>());
    else if constexpr (std::is_reference_v<R> && !std::is_scalar_v<T> && (has_form<T> || memberwise<T>)) {
        return std::is_const_v<std::remove_reference_t<R>> ? crosses<T>() : says(refers);
    } else if constexpr (std::is_reference_v<R>) return target<std::remove_reference_t<R>>();
    else return crosses<R>();
}
// A constant reference to a value of the C++ library is returned as the value.
template <class R> constexpr bool copied() {
    using T = bare<R>;
    return std::is_reference_v<R> && std::is_const_v<std::remove_reference_t<R>> && !std::is_scalar_v<T> && !is_stream<T> && (has_form<T> || memberwise<T>);
}

}  // namespace okb_own::probe

#endif

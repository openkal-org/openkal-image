// What the headers of a C++ interface are written with (openkal-interface, docs/interface.md).
// `okb_own' stands for the library: each has these names of its own, so two that are used in one
// program need not be of one release.
#ifndef OKB_OWN_CLASS_HPP
#define OKB_OWN_CLASS_HPP

#include <cstddef>
#include <new>

// THE CONVENTION of an image's functions is System V on x86-64, whatever the system's.
#ifndef OKB_CALL
#if defined(_WIN32) && defined(__x86_64__)
#define OKB_CALL __attribute__((sysv_abi))
#else
#define OKB_CALL
#endif
#endif

// A function no program can have, on every system or on those named, and why.
#ifndef OKB_DELETED
#if defined(__cpp_deleted_function) && defined(__clang__)      // which has the message in every standard, and says so
#define OKB_DELETED(why) _Pragma("clang diagnostic push") _Pragma("clang diagnostic ignored \"-Wc++26-extensions\"") = delete(why) _Pragma("clang diagnostic pop")
#elif defined(__cpp_deleted_function)
#define OKB_DELETED(why) = delete(why)
#else
#define OKB_DELETED(why) = delete
#endif
#if defined(_WIN32)
#define OKB_DELETED_ON_WINDOWS(why) OKB_DELETED(why)
#else
#define OKB_DELETED_ON_WINDOWS(why)
#endif
#if defined(_WIN32) || defined(__APPLE__)
#define OKB_DELETED_ON_MACOS_AND_WINDOWS(why) OKB_DELETED(why)
#else
#define OKB_DELETED_ON_MACOS_AND_WINDOWS(why)
#endif
#endif

namespace okb_own {

// WHAT THE LIBRARY BUILDS. An object of a class of the library is one object for both sides, of the
// library's size, and the library's functions build it. A constructor that is given this leaves the
// members and the bases as they are: `make' has the whole object built at its place; where there is
// none, the class that derives from it does.
struct built {
    void (*make)(void* with, void* at) = nullptr;
    void* with = nullptr;
    void operator()(void* at) const { if (make) make(with, at); }
};

// What a member that is a reference refers to until the library has built it.
template <class T> T& nothing(void* object) { return *static_cast<T*>(object); }

// The place of the library's table of virtual functions, and of a base that is of its C++ library.
template <class Of> class table { const void* okb_table; };
template <std::size_t Size, std::size_t Align> class bytes { alignas(Align) unsigned char okb_bytes[Size]; };

// The type as it is written: a parameter of any form can be named after it.
template <class T> using as = T;

// The memory of an object is the library's, whichever side asks for it and whichever gives it back.
void* allocate(std::size_t size);
void release(void* at) noexcept;
#define OKB_OWN_MEMORY                                                                                                         \
    static void* operator new(std::size_t size) { return ::okb_own::allocate(size); }                                          \
    static void* operator new(std::size_t size, const std::nothrow_t&) noexcept { try { return ::okb_own::allocate(size); } catch (...) { return nullptr; } } \
    static void* operator new(std::size_t, void* at) noexcept { return at; }                                                   \
    static void operator delete(void* at) noexcept { ::okb_own::release(at); }

// A variable of the library's.
void* address(const char* name);
template <class T> T& variable(const char* name) { return *static_cast<T*>(address(name)); }

struct reach;                          // what the source of this interface may look at

// AN OBJECT OF THE LIBRARY THAT LIES WITH THE LIBRARY: an exception, whose base in the program is the
// program's own. A copy of one is a copy of the object, which the library makes.
class object {
public:
    struct kind {
        void* (OKB_CALL* copy)(const void* at);
        void (OKB_CALL* drop)(void* at);
        const char* (OKB_CALL* what)(const void* at);
    };
    object(void* at, const kind* of) noexcept : okb_at(at), okb_kind(of) {}
    object(const object& other);
    object& operator=(const object& other);
    ~object();
    const char* okb_what() const noexcept;

    void* okb_at;                  // as the `std::exception' of the library
    const kind* okb_kind;
};

}  // namespace okb_own

#endif

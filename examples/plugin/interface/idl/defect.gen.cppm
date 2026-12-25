// What a defective plugin does, for the tests of one that runs in a program of its own (docs/plugin.md).
export module acme.defect;
import std;
import openidl;
#line 3 "idl/defect.cppm"
import std;
import openidl;

export namespace acme {

struct Defect {
    virtual ~Defect() = default;
    virtual void crash() = 0;
    virtual void allocate() = 0;                    // without end
    virtual void spin() = 0;                        // never returns
    virtual void leave(std::int32_t status) = 0;    // exit
    // What a plugin that is confined is refused: "refused", or what was done.
    virtual std::string read(const std::string& file) = 0;
    virtual std::string write(const std::string& file) = 0;
    virtual std::string network() = 0;
    virtual std::uint64_t private_memory() const = 0;   // bytes, where the system says; else 0
};

// What goes on after every object of the plugin's is gone, and keeps the image it is code of. `told' is memory the two
// see: its first byte is set by the host when the thread may end, its second by the plugin when it has.
struct Lasting {
    virtual ~Lasting() = default;
    virtual void thread(openidl::Buffer told) = 0;   // a thread of the plugin's own
    virtual void local(openidl::Buffer told) = 0;    // an object of the calling thread's, destroyed as that thread ends
};

}  // namespace acme

// openidl-gen 0.2.1: what follows is generated from the declarations above; do not edit.
#line 36 "idl/defect.gen.cppm"
namespace acme::openidl_generated {
struct Defect_proxy final : ::acme::Defect {
    ::openidl::Reference openidl_ref_;
    Defect_proxy(::openidl::Side& side, std::uint32_t object) : openidl_ref_(side, object) {}
    Defect_proxy(std::shared_ptr<::openidl::Side> side, std::uint32_t object) : openidl_ref_(std::move(side), object) {}
    using openidl_f1 = void();
    using openidl_r1 = decltype(std::declval<::acme::Defect&>().crash());
    auto crash() -> openidl_r1 override;
    using openidl_f2 = void();
    using openidl_r2 = decltype(std::declval<::acme::Defect&>().allocate());
    auto allocate() -> openidl_r2 override;
    using openidl_f3 = void();
    using openidl_r3 = decltype(std::declval<::acme::Defect&>().spin());
    auto spin() -> openidl_r3 override;
    using openidl_f4 = void(std::int32_t status);
    using openidl_r4 = decltype(std::declval<::acme::Defect&>().leave(::openidl::argument<openidl_f4, 0>()));
    auto leave(std::int32_t status) -> openidl_r4 override;
    using openidl_f5 = void(const std::string& file);
    using openidl_r5 = decltype(std::declval<::acme::Defect&>().read(::openidl::argument<openidl_f5, 0>()));
    auto read(const std::string& file) -> openidl_r5 override;
    using openidl_f6 = void(const std::string& file);
    using openidl_r6 = decltype(std::declval<::acme::Defect&>().write(::openidl::argument<openidl_f6, 0>()));
    auto write(const std::string& file) -> openidl_r6 override;
    using openidl_f7 = void();
    using openidl_r7 = decltype(std::declval<::acme::Defect&>().network());
    auto network() -> openidl_r7 override;
    using openidl_f8 = void();
    using openidl_r8 = decltype(std::declval<const ::acme::Defect&>().private_memory());
    auto private_memory() const -> openidl_r8 override;
};
}
namespace acme::openidl_generated {
struct Lasting_proxy final : ::acme::Lasting {
    ::openidl::Reference openidl_ref_;
    Lasting_proxy(::openidl::Side& side, std::uint32_t object) : openidl_ref_(side, object) {}
    Lasting_proxy(std::shared_ptr<::openidl::Side> side, std::uint32_t object) : openidl_ref_(std::move(side), object) {}
    using openidl_f1 = void(openidl::Buffer told);
    using openidl_r1 = decltype(std::declval<::acme::Lasting&>().thread(::openidl::argument<openidl_f1, 0>()));
    auto thread(openidl::Buffer told) -> openidl_r1 override;
    using openidl_f2 = void(openidl::Buffer told);
    using openidl_r2 = decltype(std::declval<::acme::Lasting&>().local(::openidl::argument<openidl_f2, 0>()));
    auto local(openidl::Buffer told) -> openidl_r2 override;
};
}
namespace acme::openidl_generated {
template <class Openidl_to> struct Defect_root : ::acme::Defect {
    using earlier = Openidl_to;
    std::shared_ptr<Openidl_to> openidl_to;
    explicit Defect_root(std::shared_ptr<Openidl_to> to) : openidl_to(std::move(to)) {}
};
using Defect_f1 = void();
using Defect_r1 = decltype(std::declval<::acme::Defect&>().crash());
struct Defect_probe1 { int crash; };
template <class T> struct Defect_lacks1 : T, Defect_probe1 {};
template <class Openidl_to> inline constexpr int Defect_kind1 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r1>(&Openidl_to::crash, openidl_o); } ? 1
    : requires { &Defect_lacks1<Openidl_to>::crash; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from1 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from1<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto crash() -> Defect_r1 override {
        return ::openidl::relay_as<Defect_r1, decltype(&Openidl_base::earlier::crash)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->crash(std::forward<decltype(openidl_a)>(openidl_a)...); });
    }
};
template <class Openidl_base> struct Defect_from1<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto crash() -> Defect_r1 override = 0;
};
using Defect_f2 = void();
using Defect_r2 = decltype(std::declval<::acme::Defect&>().allocate());
struct Defect_probe2 { int allocate; };
template <class T> struct Defect_lacks2 : T, Defect_probe2 {};
template <class Openidl_to> inline constexpr int Defect_kind2 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r2>(&Openidl_to::allocate, openidl_o); } ? 1
    : requires { &Defect_lacks2<Openidl_to>::allocate; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from2 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from2<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto allocate() -> Defect_r2 override {
        return ::openidl::relay_as<Defect_r2, decltype(&Openidl_base::earlier::allocate)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->allocate(std::forward<decltype(openidl_a)>(openidl_a)...); });
    }
};
template <class Openidl_base> struct Defect_from2<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto allocate() -> Defect_r2 override = 0;
};
using Defect_f3 = void();
using Defect_r3 = decltype(std::declval<::acme::Defect&>().spin());
struct Defect_probe3 { int spin; };
template <class T> struct Defect_lacks3 : T, Defect_probe3 {};
template <class Openidl_to> inline constexpr int Defect_kind3 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r3>(&Openidl_to::spin, openidl_o); } ? 1
    : requires { &Defect_lacks3<Openidl_to>::spin; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from3 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from3<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto spin() -> Defect_r3 override {
        return ::openidl::relay_as<Defect_r3, decltype(&Openidl_base::earlier::spin)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->spin(std::forward<decltype(openidl_a)>(openidl_a)...); });
    }
};
template <class Openidl_base> struct Defect_from3<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto spin() -> Defect_r3 override = 0;
};
using Defect_f4 = void(std::int32_t status);
using Defect_r4 = decltype(std::declval<::acme::Defect&>().leave(::openidl::argument<Defect_f4, 0>()));
struct Defect_probe4 { int leave; };
template <class T> struct Defect_lacks4 : T, Defect_probe4 {};
template <class Openidl_to> inline constexpr int Defect_kind4 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r4>(&Openidl_to::leave, openidl_o, ::openidl::argument<Defect_f4, 0>()); } ? 1
    : requires { &Defect_lacks4<Openidl_to>::leave; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from4 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from4<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto leave(std::int32_t status) -> Defect_r4 override {
        return ::openidl::relay_as<Defect_r4, decltype(&Openidl_base::earlier::leave)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->leave(std::forward<decltype(openidl_a)>(openidl_a)...); }, status);
    }
};
template <class Openidl_base> struct Defect_from4<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto leave(std::int32_t status) -> Defect_r4 override = 0;
};
using Defect_f5 = void(const std::string& file);
using Defect_r5 = decltype(std::declval<::acme::Defect&>().read(::openidl::argument<Defect_f5, 0>()));
struct Defect_probe5 { int read; };
template <class T> struct Defect_lacks5 : T, Defect_probe5 {};
template <class Openidl_to> inline constexpr int Defect_kind5 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r5>(&Openidl_to::read, openidl_o, ::openidl::argument<Defect_f5, 0>()); } ? 1
    : requires { &Defect_lacks5<Openidl_to>::read; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from5 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from5<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto read(const std::string& file) -> Defect_r5 override {
        return ::openidl::relay_as<Defect_r5, decltype(&Openidl_base::earlier::read)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->read(std::forward<decltype(openidl_a)>(openidl_a)...); }, file);
    }
};
template <class Openidl_base> struct Defect_from5<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto read(const std::string& file) -> Defect_r5 override = 0;
};
using Defect_f6 = void(const std::string& file);
using Defect_r6 = decltype(std::declval<::acme::Defect&>().write(::openidl::argument<Defect_f6, 0>()));
struct Defect_probe6 { int write; };
template <class T> struct Defect_lacks6 : T, Defect_probe6 {};
template <class Openidl_to> inline constexpr int Defect_kind6 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r6>(&Openidl_to::write, openidl_o, ::openidl::argument<Defect_f6, 0>()); } ? 1
    : requires { &Defect_lacks6<Openidl_to>::write; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from6 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from6<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto write(const std::string& file) -> Defect_r6 override {
        return ::openidl::relay_as<Defect_r6, decltype(&Openidl_base::earlier::write)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->write(std::forward<decltype(openidl_a)>(openidl_a)...); }, file);
    }
};
template <class Openidl_base> struct Defect_from6<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto write(const std::string& file) -> Defect_r6 override = 0;
};
using Defect_f7 = void();
using Defect_r7 = decltype(std::declval<::acme::Defect&>().network());
struct Defect_probe7 { int network; };
template <class T> struct Defect_lacks7 : T, Defect_probe7 {};
template <class Openidl_to> inline constexpr int Defect_kind7 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r7>(&Openidl_to::network, openidl_o); } ? 1
    : requires { &Defect_lacks7<Openidl_to>::network; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from7 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from7<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto network() -> Defect_r7 override {
        return ::openidl::relay_as<Defect_r7, decltype(&Openidl_base::earlier::network)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->network(std::forward<decltype(openidl_a)>(openidl_a)...); });
    }
};
template <class Openidl_base> struct Defect_from7<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto network() -> Defect_r7 override = 0;
};
using Defect_f8 = void();
using Defect_r8 = decltype(std::declval<const ::acme::Defect&>().private_memory());
struct Defect_probe8 { int private_memory; };
template <class T> struct Defect_lacks8 : T, Defect_probe8 {};
template <class Openidl_to> inline constexpr int Defect_kind8 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Defect_r8>(&Openidl_to::private_memory, openidl_o); } ? 1
    : requires { &Defect_lacks8<Openidl_to>::private_memory; } ? 0 : 2;
template <class Openidl_base, int> struct Defect_from8 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Defect_from8<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto private_memory() const -> Defect_r8 override {
        return ::openidl::relay_as<Defect_r8, decltype(&Openidl_base::earlier::private_memory)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->private_memory(std::forward<decltype(openidl_a)>(openidl_a)...); });
    }
};
template <class Openidl_base> struct Defect_from8<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto private_memory() const -> Defect_r8 override = 0;
};
template <class Openidl_to> using Defect_from = Defect_from8<Defect_from7<Defect_from6<Defect_from5<Defect_from4<Defect_from3<Defect_from2<Defect_from1<Defect_root<Openidl_to>, Defect_kind1<Openidl_to>>, Defect_kind2<Openidl_to>>, Defect_kind3<Openidl_to>>, Defect_kind4<Openidl_to>>, Defect_kind5<Openidl_to>>, Defect_kind6<Openidl_to>>, Defect_kind7<Openidl_to>>, Defect_kind8<Openidl_to>>;
}
namespace acme::openidl_generated {
template <class Openidl_to> struct Lasting_root : ::acme::Lasting {
    using earlier = Openidl_to;
    std::shared_ptr<Openidl_to> openidl_to;
    explicit Lasting_root(std::shared_ptr<Openidl_to> to) : openidl_to(std::move(to)) {}
};
using Lasting_f1 = void(openidl::Buffer told);
using Lasting_r1 = decltype(std::declval<::acme::Lasting&>().thread(::openidl::argument<Lasting_f1, 0>()));
struct Lasting_probe1 { int thread; };
template <class T> struct Lasting_lacks1 : T, Lasting_probe1 {};
template <class Openidl_to> inline constexpr int Lasting_kind1 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Lasting_r1>(&Openidl_to::thread, openidl_o, ::openidl::argument<Lasting_f1, 0>()); } ? 1
    : requires { &Lasting_lacks1<Openidl_to>::thread; } ? 0 : 2;
template <class Openidl_base, int> struct Lasting_from1 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Lasting_from1<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto thread(openidl::Buffer told) -> Lasting_r1 override {
        return ::openidl::relay_as<Lasting_r1, decltype(&Openidl_base::earlier::thread)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->thread(std::forward<decltype(openidl_a)>(openidl_a)...); }, told);
    }
};
template <class Openidl_base> struct Lasting_from1<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto thread(openidl::Buffer told) -> Lasting_r1 override = 0;
};
using Lasting_f2 = void(openidl::Buffer told);
using Lasting_r2 = decltype(std::declval<::acme::Lasting&>().local(::openidl::argument<Lasting_f2, 0>()));
struct Lasting_probe2 { int local; };
template <class T> struct Lasting_lacks2 : T, Lasting_probe2 {};
template <class Openidl_to> inline constexpr int Lasting_kind2 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Lasting_r2>(&Openidl_to::local, openidl_o, ::openidl::argument<Lasting_f2, 0>()); } ? 1
    : requires { &Lasting_lacks2<Openidl_to>::local; } ? 0 : 2;
template <class Openidl_base, int> struct Lasting_from2 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Lasting_from2<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto local(openidl::Buffer told) -> Lasting_r2 override {
        return ::openidl::relay_as<Lasting_r2, decltype(&Openidl_base::earlier::local)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->local(std::forward<decltype(openidl_a)>(openidl_a)...); }, told);
    }
};
template <class Openidl_base> struct Lasting_from2<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto local(openidl::Buffer told) -> Lasting_r2 override = 0;
};
template <class Openidl_to> using Lasting_from = Lasting_from2<Lasting_from1<Lasting_root<Openidl_to>, Lasting_kind1<Openidl_to>>, Lasting_kind2<Openidl_to>>;
}
template <> struct openidl::Functions<::acme::Defect> {
    using Proxy_ = ::acme::openidl_generated::Defect_proxy;
    static constexpr std::string_view name = "acme::Defect";
    static constexpr auto list = std::tuple{
        ::openidl::Function<Proxy_::openidl_r1, Proxy_::openidl_f1>{ "crash", false, false },
        ::openidl::Function<Proxy_::openidl_r2, Proxy_::openidl_f2>{ "allocate", false, false },
        ::openidl::Function<Proxy_::openidl_r3, Proxy_::openidl_f3>{ "spin", false, false },
        ::openidl::Function<Proxy_::openidl_r4, Proxy_::openidl_f4>{ "leave", false, false },
        ::openidl::Function<Proxy_::openidl_r5, Proxy_::openidl_f5>{ "read", false, false },
        ::openidl::Function<Proxy_::openidl_r6, Proxy_::openidl_f6>{ "write", false, false },
        ::openidl::Function<Proxy_::openidl_r7, Proxy_::openidl_f7>{ "network", false, false },
        ::openidl::Function<Proxy_::openidl_r8, Proxy_::openidl_f8>{ "private_memory", true, false },
    };
};
template <> struct openidl::Functions<::acme::Lasting> {
    using Proxy_ = ::acme::openidl_generated::Lasting_proxy;
    static constexpr std::string_view name = "acme::Lasting";
    static constexpr auto list = std::tuple{
        ::openidl::Function<Proxy_::openidl_r1, Proxy_::openidl_f1>{ "thread", false, false },
        ::openidl::Function<Proxy_::openidl_r2, Proxy_::openidl_f2>{ "local", false, false },
    };
};
template <> struct openidl::Interface<::acme::Defect> {
    using Proxy = ::acme::openidl_generated::Defect_proxy;
    static constexpr const char* name = "acme::Defect";
    template <class Openidl_to> using From = ::acme::openidl_generated::Defect_from<Openidl_to>;
    static constexpr bool forwards = true;
    static constexpr const char* description = ::openidl::description<::acme::Defect>.data();
    static constexpr std::array<std::string_view, 1> blocks{ "acme::Defect" };
    static constexpr std::uint32_t layout[] = {
        0u,
    };
    static void dispatch(void* object, ::openidl::Side& side, std::uint32_t function, ::openidl::Reader& in,
                         ::openidl::Writer& out);
};
template <> struct openidl::Interface<::acme::Lasting> {
    using Proxy = ::acme::openidl_generated::Lasting_proxy;
    static constexpr const char* name = "acme::Lasting";
    template <class Openidl_to> using From = ::acme::openidl_generated::Lasting_from<Openidl_to>;
    static constexpr bool forwards = true;
    static constexpr const char* description = ::openidl::description<::acme::Lasting>.data();
    static constexpr std::array<std::string_view, 1> blocks{ "acme::Lasting" };
    static constexpr std::uint32_t layout[] = {
        0u,
    };
    static void dispatch(void* object, ::openidl::Side& side, std::uint32_t function, ::openidl::Reader& in,
                         ::openidl::Writer& out);
};
auto ::acme::openidl_generated::Defect_proxy::crash() -> openidl_r1 {
    return ::openidl::invoke<openidl_r1, openidl_f1>(openidl_ref_, 1);
}
auto ::acme::openidl_generated::Defect_proxy::allocate() -> openidl_r2 {
    return ::openidl::invoke<openidl_r2, openidl_f2>(openidl_ref_, 2);
}
auto ::acme::openidl_generated::Defect_proxy::spin() -> openidl_r3 {
    return ::openidl::invoke<openidl_r3, openidl_f3>(openidl_ref_, 3);
}
auto ::acme::openidl_generated::Defect_proxy::leave(std::int32_t status) -> openidl_r4 {
    return ::openidl::invoke<openidl_r4, openidl_f4>(openidl_ref_, 4, status);
}
auto ::acme::openidl_generated::Defect_proxy::read(const std::string& file) -> openidl_r5 {
    return ::openidl::invoke<openidl_r5, openidl_f5>(openidl_ref_, 5, file);
}
auto ::acme::openidl_generated::Defect_proxy::write(const std::string& file) -> openidl_r6 {
    return ::openidl::invoke<openidl_r6, openidl_f6>(openidl_ref_, 6, file);
}
auto ::acme::openidl_generated::Defect_proxy::network() -> openidl_r7 {
    return ::openidl::invoke<openidl_r7, openidl_f7>(openidl_ref_, 7);
}
auto ::acme::openidl_generated::Defect_proxy::private_memory() const -> openidl_r8 {
    return ::openidl::invoke<openidl_r8, openidl_f8>(openidl_ref_, 8);
}
void openidl::Interface<::acme::Defect>::dispatch(void* object, ::openidl::Side& side, std::uint32_t function,
                                     ::openidl::Reader& in, ::openidl::Writer& out) {
    [[maybe_unused]] auto& openidl_object = *static_cast<::acme::Defect*>(object);
    switch (function) {
    case 1: ::openidl::serve<Proxy::openidl_r1, Proxy::openidl_f1>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.crash(static_cast<decltype(a)&&>(a)...); }); return;
    case 2: ::openidl::serve<Proxy::openidl_r2, Proxy::openidl_f2>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.allocate(static_cast<decltype(a)&&>(a)...); }); return;
    case 3: ::openidl::serve<Proxy::openidl_r3, Proxy::openidl_f3>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.spin(static_cast<decltype(a)&&>(a)...); }); return;
    case 4: ::openidl::serve<Proxy::openidl_r4, Proxy::openidl_f4>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.leave(static_cast<decltype(a)&&>(a)...); }); return;
    case 5: ::openidl::serve<Proxy::openidl_r5, Proxy::openidl_f5>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.read(static_cast<decltype(a)&&>(a)...); }); return;
    case 6: ::openidl::serve<Proxy::openidl_r6, Proxy::openidl_f6>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.write(static_cast<decltype(a)&&>(a)...); }); return;
    case 7: ::openidl::serve<Proxy::openidl_r7, Proxy::openidl_f7>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.network(static_cast<decltype(a)&&>(a)...); }); return;
    case 8: ::openidl::serve<Proxy::openidl_r8, Proxy::openidl_f8>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.private_memory(static_cast<decltype(a)&&>(a)...); }); return;
    default: ::openidl::no_function("acme::Defect", function);
    }
}
auto ::acme::openidl_generated::Lasting_proxy::thread(openidl::Buffer told) -> openidl_r1 {
    return ::openidl::invoke<openidl_r1, openidl_f1>(openidl_ref_, 1, told);
}
auto ::acme::openidl_generated::Lasting_proxy::local(openidl::Buffer told) -> openidl_r2 {
    return ::openidl::invoke<openidl_r2, openidl_f2>(openidl_ref_, 2, told);
}
void openidl::Interface<::acme::Lasting>::dispatch(void* object, ::openidl::Side& side, std::uint32_t function,
                                     ::openidl::Reader& in, ::openidl::Writer& out) {
    [[maybe_unused]] auto& openidl_object = *static_cast<::acme::Lasting*>(object);
    switch (function) {
    case 1: ::openidl::serve<Proxy::openidl_r1, Proxy::openidl_f1>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.thread(static_cast<decltype(a)&&>(a)...); }); return;
    case 2: ::openidl::serve<Proxy::openidl_r2, Proxy::openidl_f2>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.local(static_cast<decltype(a)&&>(a)...); }); return;
    default: ::openidl::no_function("acme::Lasting", function);
    }
}

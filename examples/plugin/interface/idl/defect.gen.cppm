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

}  // namespace acme

// openidl-gen 0.2.0: what follows is generated from the declarations above; do not edit.
#line 28 "idl/defect.gen.cppm"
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
template <> struct openidl::Interface<::acme::Defect> {
    using Proxy = ::acme::openidl_generated::Defect_proxy;
    static constexpr const char* name = "acme::Defect";
    static constexpr const char* description = ::openidl::description<::acme::Defect>.data();
    static constexpr std::array<std::string_view, 1> blocks{ "acme::Defect" };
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

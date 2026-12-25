// The interface of examples/plugin, grown at its end: a field and a function added, which a program and a plugin of the first form accept.
export module acme.filter;
import std;
import openidl;
#line 3 "idl/grown.cppm"
import std;
import openidl;

export namespace acme {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
    int channels = 1;
};

// A failure of a type of the interface's: a host that shares the run-time with the plugin catches it as itself.
struct Busy : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// What a plugin is given to say something with.
struct Log {
    virtual ~Log() = default;
    virtual void line(const std::string& text) = 0;
};

struct Filter {
    virtual ~Filter() = default;
    virtual std::string name() const = 0;
    virtual Image apply(const Image& in, double strength, Log& log) = 0;
    virtual int add(int first, int second) const = 0;
    virtual int radius() const { return 1; }
};

// Memory both sides see: a description that has it takes the message form.
struct Store {
    virtual ~Store() = default;
    virtual openidl::Buffer make(std::uint64_t size) = 0;
    virtual void invert(openidl::Buffer memory) = 0;
    virtual std::uint64_t made() const = 0;
};

}  // namespace acme

// openidl-gen 0.2.0: what follows is generated from the declarations above; do not edit.
#line 49 "idl/grown.gen.cppm"
namespace acme::openidl_generated {
struct Log_proxy final : ::acme::Log {
    ::openidl::Reference openidl_ref_;
    Log_proxy(::openidl::Side& side, std::uint32_t object) : openidl_ref_(side, object) {}
    Log_proxy(std::shared_ptr<::openidl::Side> side, std::uint32_t object) : openidl_ref_(std::move(side), object) {}
    using openidl_f1 = void(const std::string& text);
    using openidl_r1 = decltype(std::declval<::acme::Log&>().line(::openidl::argument<openidl_f1, 0>()));
    auto line(const std::string& text) -> openidl_r1 override;
};
}
namespace acme::openidl_generated {
struct Filter_proxy final : ::acme::Filter {
    ::openidl::Reference openidl_ref_;
    Filter_proxy(::openidl::Side& side, std::uint32_t object) : openidl_ref_(side, object) {}
    Filter_proxy(std::shared_ptr<::openidl::Side> side, std::uint32_t object) : openidl_ref_(std::move(side), object) {}
    using openidl_f1 = void();
    using openidl_r1 = decltype(std::declval<const ::acme::Filter&>().name());
    auto name() const -> openidl_r1 override;
    using openidl_f2 = void(const Image& in, double strength, Log& log);
    using openidl_r2 = decltype(std::declval<::acme::Filter&>().apply(::openidl::argument<openidl_f2, 0>(), ::openidl::argument<openidl_f2, 1>(), ::openidl::argument<openidl_f2, 2>()));
    auto apply(const Image& in, double strength, Log& log) -> openidl_r2 override;
    using openidl_f3 = void(int first, int second);
    using openidl_r3 = decltype(std::declval<const ::acme::Filter&>().add(::openidl::argument<openidl_f3, 0>(), ::openidl::argument<openidl_f3, 1>()));
    auto add(int first, int second) const -> openidl_r3 override;
    using openidl_f4 = void();
    using openidl_r4 = decltype(std::declval<const ::acme::Filter&>().radius());
    auto radius() const -> openidl_r4 override;
};
}
namespace acme::openidl_generated {
struct Store_proxy final : ::acme::Store {
    ::openidl::Reference openidl_ref_;
    Store_proxy(::openidl::Side& side, std::uint32_t object) : openidl_ref_(side, object) {}
    Store_proxy(std::shared_ptr<::openidl::Side> side, std::uint32_t object) : openidl_ref_(std::move(side), object) {}
    using openidl_f1 = void(std::uint64_t size);
    using openidl_r1 = decltype(std::declval<::acme::Store&>().make(::openidl::argument<openidl_f1, 0>()));
    auto make(std::uint64_t size) -> openidl_r1 override;
    using openidl_f2 = void(openidl::Buffer memory);
    using openidl_r2 = decltype(std::declval<::acme::Store&>().invert(::openidl::argument<openidl_f2, 0>()));
    auto invert(openidl::Buffer memory) -> openidl_r2 override;
    using openidl_f3 = void();
    using openidl_r3 = decltype(std::declval<const ::acme::Store&>().made());
    auto made() const -> openidl_r3 override;
};
}
template <> struct openidl::Value<::acme::Image> {
    static constexpr std::string_view name = "acme::Image";
    static constexpr auto fields = std::tuple{ &::acme::Image::width, &::acme::Image::height, &::acme::Image::pixels, &::acme::Image::channels };
    static constexpr std::array<std::string_view, 4> names{ "width", "height", "pixels", "channels" };
};
template <> struct openidl::Functions<::acme::Log> {
    using Proxy_ = ::acme::openidl_generated::Log_proxy;
    static constexpr std::string_view name = "acme::Log";
    static constexpr auto list = std::tuple{
        ::openidl::Function<Proxy_::openidl_r1, Proxy_::openidl_f1>{ "line", false, false },
    };
};
template <> struct openidl::Functions<::acme::Filter> {
    using Proxy_ = ::acme::openidl_generated::Filter_proxy;
    static constexpr std::string_view name = "acme::Filter";
    static constexpr auto list = std::tuple{
        ::openidl::Function<Proxy_::openidl_r1, Proxy_::openidl_f1>{ "name", true, false },
        ::openidl::Function<Proxy_::openidl_r2, Proxy_::openidl_f2>{ "apply", false, false },
        ::openidl::Function<Proxy_::openidl_r3, Proxy_::openidl_f3>{ "add", true, false },
        ::openidl::Function<Proxy_::openidl_r4, Proxy_::openidl_f4>{ "radius", true, true },
    };
};
template <> struct openidl::Functions<::acme::Store> {
    using Proxy_ = ::acme::openidl_generated::Store_proxy;
    static constexpr std::string_view name = "acme::Store";
    static constexpr auto list = std::tuple{
        ::openidl::Function<Proxy_::openidl_r1, Proxy_::openidl_f1>{ "make", false, false },
        ::openidl::Function<Proxy_::openidl_r2, Proxy_::openidl_f2>{ "invert", false, false },
        ::openidl::Function<Proxy_::openidl_r3, Proxy_::openidl_f3>{ "made", true, false },
    };
};
template <> struct openidl::Interface<::acme::Log> {
    using Proxy = ::acme::openidl_generated::Log_proxy;
    static constexpr const char* name = "acme::Log";
    static constexpr const char* description = ::openidl::description<::acme::Log>.data();
    static constexpr std::array<std::string_view, 1> blocks{ "acme::Log" };
    static constexpr std::uint32_t layout[] = {
        0u,
    };
    static void dispatch(void* object, ::openidl::Side& side, std::uint32_t function, ::openidl::Reader& in,
                         ::openidl::Writer& out);
};
template <> struct openidl::Interface<::acme::Filter> {
    using Proxy = ::acme::openidl_generated::Filter_proxy;
    static constexpr const char* name = "acme::Filter";
    static constexpr const char* description = ::openidl::description<::acme::Filter, ::acme::Log, ::acme::Image>.data();
    static constexpr std::array<std::string_view, 3> blocks{ "acme::Filter", "acme::Log", "acme::Image" };
    static constexpr std::uint32_t layout[] = {
        0u,
        0u,
        static_cast<std::uint32_t>(sizeof(::acme::Image)), static_cast<std::uint32_t>(alignof(::acme::Image)),
        static_cast<std::uint32_t>(__builtin_offsetof(::acme::Image, width)),
        static_cast<std::uint32_t>(__builtin_offsetof(::acme::Image, height)),
        static_cast<std::uint32_t>(__builtin_offsetof(::acme::Image, pixels)),
        static_cast<std::uint32_t>(__builtin_offsetof(::acme::Image, channels)),
    };
    static void dispatch(void* object, ::openidl::Side& side, std::uint32_t function, ::openidl::Reader& in,
                         ::openidl::Writer& out);
};
template <> struct openidl::Interface<::acme::Store> {
    using Proxy = ::acme::openidl_generated::Store_proxy;
    static constexpr const char* name = "acme::Store";
    static constexpr const char* description = ::openidl::description<::acme::Store>.data();
    static constexpr std::array<std::string_view, 1> blocks{ "acme::Store" };
    static constexpr std::uint32_t layout[] = {
        0u,
    };
    static void dispatch(void* object, ::openidl::Side& side, std::uint32_t function, ::openidl::Reader& in,
                         ::openidl::Writer& out);
};
auto ::acme::openidl_generated::Log_proxy::line(const std::string& text) -> openidl_r1 {
    return ::openidl::invoke<openidl_r1, openidl_f1>(openidl_ref_, 1, text);
}
void openidl::Interface<::acme::Log>::dispatch(void* object, ::openidl::Side& side, std::uint32_t function,
                                     ::openidl::Reader& in, ::openidl::Writer& out) {
    [[maybe_unused]] auto& openidl_object = *static_cast<::acme::Log*>(object);
    switch (function) {
    case 1: ::openidl::serve<Proxy::openidl_r1, Proxy::openidl_f1>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.line(static_cast<decltype(a)&&>(a)...); }); return;
    default: ::openidl::no_function("acme::Log", function);
    }
}
auto ::acme::openidl_generated::Filter_proxy::name() const -> openidl_r1 {
    return ::openidl::invoke<openidl_r1, openidl_f1>(openidl_ref_, 1);
}
auto ::acme::openidl_generated::Filter_proxy::apply(const Image& in, double strength, Log& log) -> openidl_r2 {
    return ::openidl::invoke<openidl_r2, openidl_f2>(openidl_ref_, 2, in, strength, log);
}
auto ::acme::openidl_generated::Filter_proxy::add(int first, int second) const -> openidl_r3 {
    return ::openidl::invoke<openidl_r3, openidl_f3>(openidl_ref_, 3, first, second);
}
auto ::acme::openidl_generated::Filter_proxy::radius() const -> openidl_r4 {
    if (openidl_ref_.side().common("acme::Filter", 4) < 4) return ::acme::Filter::radius();
    return ::openidl::invoke<openidl_r4, openidl_f4>(openidl_ref_, 4);
}
void openidl::Interface<::acme::Filter>::dispatch(void* object, ::openidl::Side& side, std::uint32_t function,
                                     ::openidl::Reader& in, ::openidl::Writer& out) {
    [[maybe_unused]] auto& openidl_object = *static_cast<::acme::Filter*>(object);
    switch (function) {
    case 1: ::openidl::serve<Proxy::openidl_r1, Proxy::openidl_f1>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.name(static_cast<decltype(a)&&>(a)...); }); return;
    case 2: ::openidl::serve<Proxy::openidl_r2, Proxy::openidl_f2>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.apply(static_cast<decltype(a)&&>(a)...); }); return;
    case 3: ::openidl::serve<Proxy::openidl_r3, Proxy::openidl_f3>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.add(static_cast<decltype(a)&&>(a)...); }); return;
    case 4: ::openidl::serve<Proxy::openidl_r4, Proxy::openidl_f4>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.radius(static_cast<decltype(a)&&>(a)...); }); return;
    default: ::openidl::no_function("acme::Filter", function);
    }
}
auto ::acme::openidl_generated::Store_proxy::make(std::uint64_t size) -> openidl_r1 {
    return ::openidl::invoke<openidl_r1, openidl_f1>(openidl_ref_, 1, size);
}
auto ::acme::openidl_generated::Store_proxy::invert(openidl::Buffer memory) -> openidl_r2 {
    return ::openidl::invoke<openidl_r2, openidl_f2>(openidl_ref_, 2, memory);
}
auto ::acme::openidl_generated::Store_proxy::made() const -> openidl_r3 {
    return ::openidl::invoke<openidl_r3, openidl_f3>(openidl_ref_, 3);
}
void openidl::Interface<::acme::Store>::dispatch(void* object, ::openidl::Side& side, std::uint32_t function,
                                     ::openidl::Reader& in, ::openidl::Writer& out) {
    [[maybe_unused]] auto& openidl_object = *static_cast<::acme::Store*>(object);
    switch (function) {
    case 1: ::openidl::serve<Proxy::openidl_r1, Proxy::openidl_f1>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.make(static_cast<decltype(a)&&>(a)...); }); return;
    case 2: ::openidl::serve<Proxy::openidl_r2, Proxy::openidl_f2>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.invert(static_cast<decltype(a)&&>(a)...); }); return;
    case 3: ::openidl::serve<Proxy::openidl_r3, Proxy::openidl_f3>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.made(static_cast<decltype(a)&&>(a)...); }); return;
    default: ::openidl::no_function("acme::Store", function);
    }
}

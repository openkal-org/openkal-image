// The declarations of version 1 of the interface, as they were released, in a namespace of their own: the host
// of version 2 reads the plugins of version 1 by them. Their description states the names they were released with.
export module acme.filter.v1;
import std;
import openidl;
#line 4 "compat/v1.cppm"
import std;
import openidl;

export namespace acme::v1 {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;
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
};

}  // namespace acme::v1

// openidl-gen 0.2.1 (acme::v1 stated as acme): what follows is generated from the declarations above; do not edit.
#line 40 "compat/v1.gen.cppm"
namespace acme::v1::openidl_generated {
struct Log_proxy final : ::acme::v1::Log {
    ::openidl::Reference openidl_ref_;
    Log_proxy(::openidl::Side& side, std::uint32_t object) : openidl_ref_(side, object) {}
    Log_proxy(std::shared_ptr<::openidl::Side> side, std::uint32_t object) : openidl_ref_(std::move(side), object) {}
    using openidl_f1 = void(const std::string& text);
    using openidl_r1 = decltype(std::declval<::acme::v1::Log&>().line(::openidl::argument<openidl_f1, 0>()));
    auto line(const std::string& text) -> openidl_r1 override;
};
}
namespace acme::v1::openidl_generated {
struct Filter_proxy final : ::acme::v1::Filter {
    ::openidl::Reference openidl_ref_;
    Filter_proxy(::openidl::Side& side, std::uint32_t object) : openidl_ref_(side, object) {}
    Filter_proxy(std::shared_ptr<::openidl::Side> side, std::uint32_t object) : openidl_ref_(std::move(side), object) {}
    using openidl_f1 = void();
    using openidl_r1 = decltype(std::declval<const ::acme::v1::Filter&>().name());
    auto name() const -> openidl_r1 override;
    using openidl_f2 = void(const Image& in, double strength, Log& log);
    using openidl_r2 = decltype(std::declval<::acme::v1::Filter&>().apply(::openidl::argument<openidl_f2, 0>(), ::openidl::argument<openidl_f2, 1>(), ::openidl::argument<openidl_f2, 2>()));
    auto apply(const Image& in, double strength, Log& log) -> openidl_r2 override;
    using openidl_f3 = void(int first, int second);
    using openidl_r3 = decltype(std::declval<const ::acme::v1::Filter&>().add(::openidl::argument<openidl_f3, 0>(), ::openidl::argument<openidl_f3, 1>()));
    auto add(int first, int second) const -> openidl_r3 override;
};
}
namespace acme::v1::openidl_generated {
template <class Openidl_to> struct Log_root : ::acme::v1::Log {
    using earlier = Openidl_to;
    std::shared_ptr<Openidl_to> openidl_to;
    explicit Log_root(std::shared_ptr<Openidl_to> to) : openidl_to(std::move(to)) {}
};
using Log_f1 = void(const std::string& text);
using Log_r1 = decltype(std::declval<::acme::v1::Log&>().line(::openidl::argument<Log_f1, 0>()));
struct Log_probe1 { int line; };
template <class T> struct Log_lacks1 : T, Log_probe1 {};
template <class Openidl_to> inline constexpr int Log_kind1 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Log_r1>(&Openidl_to::line, openidl_o, ::openidl::argument<Log_f1, 0>()); } ? 1
    : requires { &Log_lacks1<Openidl_to>::line; } ? 0 : 2;
template <class Openidl_base, int> struct Log_from1 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Log_from1<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto line(const std::string& text) -> Log_r1 override {
        return ::openidl::relay_as<Log_r1, decltype(&Openidl_base::earlier::line)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->line(std::forward<decltype(openidl_a)>(openidl_a)...); }, text);
    }
};
template <class Openidl_base> struct Log_from1<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto line(const std::string& text) -> Log_r1 override = 0;
};
template <class Openidl_to> using Log_from = Log_from1<Log_root<Openidl_to>, Log_kind1<Openidl_to>>;
}
namespace acme::v1::openidl_generated {
template <class Openidl_to> struct Filter_root : ::acme::v1::Filter {
    using earlier = Openidl_to;
    std::shared_ptr<Openidl_to> openidl_to;
    explicit Filter_root(std::shared_ptr<Openidl_to> to) : openidl_to(std::move(to)) {}
};
using Filter_f1 = void();
using Filter_r1 = decltype(std::declval<const ::acme::v1::Filter&>().name());
struct Filter_probe1 { int name; };
template <class T> struct Filter_lacks1 : T, Filter_probe1 {};
template <class Openidl_to> inline constexpr int Filter_kind1 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Filter_r1>(&Openidl_to::name, openidl_o); } ? 1
    : requires { &Filter_lacks1<Openidl_to>::name; } ? 0 : 2;
template <class Openidl_base, int> struct Filter_from1 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Filter_from1<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto name() const -> Filter_r1 override {
        return ::openidl::relay_as<Filter_r1, decltype(&Openidl_base::earlier::name)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->name(std::forward<decltype(openidl_a)>(openidl_a)...); });
    }
};
template <class Openidl_base> struct Filter_from1<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto name() const -> Filter_r1 override = 0;
};
using Filter_f2 = void(const Image& in, double strength, Log& log);
using Filter_r2 = decltype(std::declval<::acme::v1::Filter&>().apply(::openidl::argument<Filter_f2, 0>(), ::openidl::argument<Filter_f2, 1>(), ::openidl::argument<Filter_f2, 2>()));
struct Filter_probe2 { int apply; };
template <class T> struct Filter_lacks2 : T, Filter_probe2 {};
template <class Openidl_to> inline constexpr int Filter_kind2 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Filter_r2>(&Openidl_to::apply, openidl_o, ::openidl::argument<Filter_f2, 0>(), ::openidl::argument<Filter_f2, 1>(), ::openidl::argument<Filter_f2, 2>()); } ? 1
    : requires { &Filter_lacks2<Openidl_to>::apply; } ? 0 : 2;
template <class Openidl_base, int> struct Filter_from2 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Filter_from2<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto apply(const Image& in, double strength, Log& log) -> Filter_r2 override {
        return ::openidl::relay_as<Filter_r2, decltype(&Openidl_base::earlier::apply)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->apply(std::forward<decltype(openidl_a)>(openidl_a)...); }, in, strength, log);
    }
};
template <class Openidl_base> struct Filter_from2<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto apply(const Image& in, double strength, Log& log) -> Filter_r2 override = 0;
};
using Filter_f3 = void(int first, int second);
using Filter_r3 = decltype(std::declval<const ::acme::v1::Filter&>().add(::openidl::argument<Filter_f3, 0>(), ::openidl::argument<Filter_f3, 1>()));
struct Filter_probe3 { int add; };
template <class T> struct Filter_lacks3 : T, Filter_probe3 {};
template <class Openidl_to> inline constexpr int Filter_kind3 =
    requires(Openidl_to& openidl_o) { ::openidl::relay<Filter_r3>(&Openidl_to::add, openidl_o, ::openidl::argument<Filter_f3, 0>(), ::openidl::argument<Filter_f3, 1>()); } ? 1
    : requires { &Filter_lacks3<Openidl_to>::add; } ? 0 : 2;
template <class Openidl_base, int> struct Filter_from3 : Openidl_base { using Openidl_base::Openidl_base; };
template <class Openidl_base> struct Filter_from3<Openidl_base, 1> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto add(int first, int second) const -> Filter_r3 override {
        return ::openidl::relay_as<Filter_r3, decltype(&Openidl_base::earlier::add)>(
            [this](auto&&... openidl_a) -> decltype(auto) {
                return this->openidl_to->add(std::forward<decltype(openidl_a)>(openidl_a)...); }, first, second);
    }
};
template <class Openidl_base> struct Filter_from3<Openidl_base, 2> : Openidl_base {
    using Openidl_base::Openidl_base;
    auto add(int first, int second) const -> Filter_r3 override = 0;
};
template <class Openidl_to> using Filter_from = Filter_from3<Filter_from2<Filter_from1<Filter_root<Openidl_to>, Filter_kind1<Openidl_to>>, Filter_kind2<Openidl_to>>, Filter_kind3<Openidl_to>>;
}
template <> struct openidl::Value<::acme::v1::Image> {
    static constexpr std::string_view name = "acme::Image";
    static constexpr auto fields = std::tuple{ &::acme::v1::Image::width, &::acme::v1::Image::height, &::acme::v1::Image::pixels };
    static constexpr std::array<std::string_view, 3> names{ "width", "height", "pixels" };
};
template <> struct openidl::Functions<::acme::v1::Log> {
    using Proxy_ = ::acme::v1::openidl_generated::Log_proxy;
    static constexpr std::string_view name = "acme::Log";
    static constexpr auto list = std::tuple{
        ::openidl::Function<Proxy_::openidl_r1, Proxy_::openidl_f1>{ "line", false, false },
    };
};
template <> struct openidl::Functions<::acme::v1::Filter> {
    using Proxy_ = ::acme::v1::openidl_generated::Filter_proxy;
    static constexpr std::string_view name = "acme::Filter";
    static constexpr auto list = std::tuple{
        ::openidl::Function<Proxy_::openidl_r1, Proxy_::openidl_f1>{ "name", true, false },
        ::openidl::Function<Proxy_::openidl_r2, Proxy_::openidl_f2>{ "apply", false, false },
        ::openidl::Function<Proxy_::openidl_r3, Proxy_::openidl_f3>{ "add", true, false },
    };
};
template <> struct openidl::Interface<::acme::v1::Log> {
    using Proxy = ::acme::v1::openidl_generated::Log_proxy;
    static constexpr const char* name = "acme::Log";
    template <class Openidl_to> using From = ::acme::v1::openidl_generated::Log_from<Openidl_to>;
    static constexpr bool forwards = true;
    static constexpr const char* description = ::openidl::description<::acme::v1::Log>.data();
    static constexpr std::array<std::string_view, 1> blocks{ "acme::Log" };
    static constexpr std::uint32_t layout[] = {
        0u,
    };
    static void dispatch(void* object, ::openidl::Side& side, std::uint32_t function, ::openidl::Reader& in,
                         ::openidl::Writer& out);
};
template <> struct openidl::Interface<::acme::v1::Filter> {
    using Proxy = ::acme::v1::openidl_generated::Filter_proxy;
    static constexpr const char* name = "acme::Filter";
    template <class Openidl_to> using From = ::acme::v1::openidl_generated::Filter_from<Openidl_to>;
    static constexpr bool forwards = true;
    static constexpr const char* description = ::openidl::description<::acme::v1::Filter, ::acme::v1::Log, ::acme::v1::Image>.data();
    static constexpr std::array<std::string_view, 3> blocks{ "acme::Filter", "acme::Log", "acme::Image" };
    static constexpr std::uint32_t layout[] = {
        0u,
        0u,
        static_cast<std::uint32_t>(sizeof(::acme::v1::Image)), static_cast<std::uint32_t>(alignof(::acme::v1::Image)),
        static_cast<std::uint32_t>(__builtin_offsetof(::acme::v1::Image, width)),
        static_cast<std::uint32_t>(__builtin_offsetof(::acme::v1::Image, height)),
        static_cast<std::uint32_t>(__builtin_offsetof(::acme::v1::Image, pixels)),
    };
    static void dispatch(void* object, ::openidl::Side& side, std::uint32_t function, ::openidl::Reader& in,
                         ::openidl::Writer& out);
};
auto ::acme::v1::openidl_generated::Log_proxy::line(const std::string& text) -> openidl_r1 {
    return ::openidl::invoke<openidl_r1, openidl_f1>(openidl_ref_, 1, text);
}
void openidl::Interface<::acme::v1::Log>::dispatch(void* object, ::openidl::Side& side, std::uint32_t function,
                                     ::openidl::Reader& in, ::openidl::Writer& out) {
    [[maybe_unused]] auto& openidl_object = *static_cast<::acme::v1::Log*>(object);
    switch (function) {
    case 1: ::openidl::serve<Proxy::openidl_r1, Proxy::openidl_f1>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.line(static_cast<decltype(a)&&>(a)...); }); return;
    default: ::openidl::no_function("acme::Log", function);
    }
}
auto ::acme::v1::openidl_generated::Filter_proxy::name() const -> openidl_r1 {
    return ::openidl::invoke<openidl_r1, openidl_f1>(openidl_ref_, 1);
}
auto ::acme::v1::openidl_generated::Filter_proxy::apply(const Image& in, double strength, Log& log) -> openidl_r2 {
    return ::openidl::invoke<openidl_r2, openidl_f2>(openidl_ref_, 2, in, strength, log);
}
auto ::acme::v1::openidl_generated::Filter_proxy::add(int first, int second) const -> openidl_r3 {
    return ::openidl::invoke<openidl_r3, openidl_f3>(openidl_ref_, 3, first, second);
}
void openidl::Interface<::acme::v1::Filter>::dispatch(void* object, ::openidl::Side& side, std::uint32_t function,
                                     ::openidl::Reader& in, ::openidl::Writer& out) {
    [[maybe_unused]] auto& openidl_object = *static_cast<::acme::v1::Filter*>(object);
    switch (function) {
    case 1: ::openidl::serve<Proxy::openidl_r1, Proxy::openidl_f1>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.name(static_cast<decltype(a)&&>(a)...); }); return;
    case 2: ::openidl::serve<Proxy::openidl_r2, Proxy::openidl_f2>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.apply(static_cast<decltype(a)&&>(a)...); }); return;
    case 3: ::openidl::serve<Proxy::openidl_r3, Proxy::openidl_f3>(side, in, out, [&](auto&&... a) -> decltype(auto) {
        return openidl_object.add(static_cast<decltype(a)&&>(a)...); }); return;
    default: ::openidl::no_function("acme::Filter", function);
    }
}

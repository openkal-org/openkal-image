// The adapter of version 1 with the changed function left out, which no host builds with (PLUGIN_VARIANT
// `two-incomplete'; docs/plugin.md).
export module acme.filter.compat;
import std;
import openidl;
import acme.filter.current;
import acme.filter.v1;

namespace acme::compat {

using Filter_of_1 = openidl::Interface<acme::Filter>::From<v1::Filter>;

struct Filter final : Filter_of_1 {
    using Filter_of_1::Filter_of_1;
};

}  // namespace acme::compat

template <> struct openidl::Earlier<acme::Filter> { using forms = std::tuple<acme::compat::Filter>; };

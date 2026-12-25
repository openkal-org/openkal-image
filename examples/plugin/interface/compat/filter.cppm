// What answers for a plugin of version 1 of the interface in a host of version 2 (docs/plugin.md). `add' takes and
// answers wider integers since; everything else did not change and is forwarded by what openidl-gen made
// (`openidl::Interface<I>::From'). A function it cannot forward is left pure, so a host does not build until it is
// written here.
export module acme.filter.compat;
import std;
import openidl;
import acme.filter.current;
import acme.filter.v1;

namespace acme::compat {

using Filter_of_1 = openidl::Interface<acme::Filter>::From<v1::Filter>;

struct Filter final : Filter_of_1 {
    using Filter_of_1::Filter_of_1;
    std::int64_t add(std::int64_t first, std::int64_t second) const override {
        return openidl_to->add(static_cast<int>(first), static_cast<int>(second));
    }
};

}  // namespace acme::compat

template <> struct openidl::Earlier<acme::Filter> { using forms = std::tuple<acme::compat::Filter>; };

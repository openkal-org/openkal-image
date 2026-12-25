// A library of C++ by the headers it is written with: what each rule of docs/interface.md says of it.
#include <atlas/atlas.hpp>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <type_traits>
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using atlas::place;
using atlas::sheet;

namespace {
place at(std::string name, double x = 0, double y = 0) { return { std::move(name), { x, y }, {}, {} }; }
sheet two() {
    sheet s("north");
    s.add({ "Oslo", { 1, 2 }, { "capital", "harbour" }, 709000 }).add({ "Hell", { 3, 4 }, { "station" }, {} });
    return s;
}
struct own_error : std::runtime_error {
    int n;
    explicit own_error(int n) : std::runtime_error("the program's own"), n(n) {}
};
template <class E, class F> std::optional<E> thrown(F f) {
    try { f(); } catch (const E& e) { return e; }
    return std::nullopt;
}
}

UTest same{"what is the same bytes on both sides stays where it lies", [] {
    atlas::point p{ 3, 4 };
    expect(p.from_origin() == 5 && p.mirrored().x == -3);
    static_assert(sizeof(atlas::count_of) == 16 && std::is_aggregate_v<atlas::point>);
    {
        atlas::pin held(p);
        held.move_by(0.25, 1);
        expect(p.x == 3.25 && p.y == 5 && atlas::pin::count() == 1);
    }
    expect(p.x == 3 && atlas::pin::count() == 0);
}};

UTest object{"an object of the library is built, copied, moved and ended by it", [] {
    const int before = sheet::sheets;
    {
        sheet s = two(), copy = s, none;
        expect(s == copy && s.size() == 2 && copy.title() == "north" && none.title() == "untitled" && !(s == none));
        copy.add(at("Moss"));
        expect(copy.size() == 3 && s.size() == 2);
        sheet moved = std::move(copy);
        expect(moved.size() == 3 && moved[2].name == "Moss");
        none = moved;
        s = std::move(moved);
        expect(none.size() == 3 && s.size() == 3 && static_cast<bool>(s) && !s.empty());
        expect(sheet::sheets == before + 4);
        std::vector<sheet> many(3, none);
        many.push_back(two());
        expect(many.size() == 4 && many.back().find("Hell").has_value());
        auto* own = new sheet("heap", sheet::relief);
        expect(own->what() == sheet::relief);
        delete own;
    }
    expect(sheet::sheets == before);
}};

UTest derived{"a class derived from one of the library's is one object of it", [] {
    const int before = sheet::sheets;
    {
        atlas::dated_sheet s("south", 1871);
        sheet& base = s;
        base.add(at("Bergen"));
        expect(s.year() == 1871 && s.size() == 1 && base.title() == "south" && atlas::dated_sheet::living() == 1 && sheet::sheets == before + 1);
        const auto e = thrown<atlas::unknown_place>([] { atlas::dated_sheet("nowhere", -1); });
        expect(e && e->code() == -1 && atlas::dated_sheet::living() == 1 && sheet::sheets == before + 1);
        sheet after("after the one that failed");
        expect(sheet::sheets == before + 2);
    }
    expect(atlas::dated_sheet::living() == 0 && sheet::sheets == before);
}};

UTest virtuals{"a virtual function is the object's, and the library's memory goes back to it", [] {
    auto round = atlas::figure_of("circle", 2), square = atlas::figure_of("square", 3);
    expect(round->area() == 13 && round->name() == "circle" && square->area() == 9 && !atlas::figure_of("star", 1));
    std::vector<std::shared_ptr<atlas::figure>> all;
    all.push_back(std::move(round));
    all.push_back(std::move(square));
    all.push_back(std::make_shared<atlas::circle>(1));
    expect(atlas::sum_of(all) == 25.25);
}};

UTest values{"a value of the C++ library is each side's own", [] {
    const sheet s = two();
    const auto oslo = s.find("Oslo");
    expect(fatal(oslo.has_value()));
    expect(oslo->people == 709000 && oslo->tags == std::vector<std::string>{ "capital", "harbour" } && oslo->at.y == 2 && !s.find("Atlantis"));
    expect(s.all().size() == 2 && !s.all()[1].people && s.numbered() == sheet::index{ { "Oslo", 1 }, { "Hell", 2 } });
    expect(s.tags() == std::set<std::string>{ "capital", "harbour", "station" } && two().tags() == "capital+harbour");
    expect(atlas::joined({ "a", "b" }) == "a, b" && atlas::joined({ "a", "b" }, "") == "ab" && atlas::joined({}).empty());
    std::string name = "a name that is longer than the ones that fit in the object";
    atlas::normalize(name);
    expect(name == "A name that is longer than the ones that fit in the object");
    const atlas::point points[] = { { 1, 5 }, { -1, 2 }, { 0, 9 } };
    const auto [low, high] = atlas::bounds(points);
    expect(low.x == -1 && low.y == 2 && high.x == 1 && high.y == 9);
    expect(atlas::parsed("12 km") == std::tuple(12, std::string("km"), true) && !std::get<2>(atlas::parsed("km")));
    expect(atlas::beside("maps/north.map", "south.map") == std::filesystem::path("maps") / "south.map");
    expect(sheet(std::filesystem::path("maps") / "west.map", atlas::unit::mile).title() == "west");
    const std::string text = "the characters are the program's own";
    expect(atlas::kept_text(text) == text.c_str());
    expect(std::string(two()) == "north (2)");
}};

UTest shares{"a share of an owner is one of the same owner on the other side", [] {
    auto mine = std::make_shared<sheet>("shared");
    std::weak_ptr<sheet> seen = mine;
    atlas::shared_sheet(std::move(mine));
    expect(!seen.expired());
    auto back = atlas::shared_sheet(nullptr);
    expect(back && back->title() == "shared" && seen.lock() == back);
    back.reset();
    expect(seen.expired());
}};

UTest functions{"a function of either side is called by the other", [] {
    const sheet s = two();
    std::vector<std::string> names;
    s.each([&](const place& p) { names.push_back(p.name); return p.name != "Oslo"; });
    expect(names == std::vector<std::string>{ "Oslo" });
    const auto twice = atlas::scale(2);
    const auto same = twice;
    expect(twice(1.5) == 3 && same(2) == 4);
    int n[] = { 2, 9, 4 };
    expect(atlas::sorted(n, 3, [](const int& a, const int& b) { return a > b; }) == 9 && n[2] == 2);
}};

UTest streams{"a stream of the program is written and read as its own", [] {
    std::ostringstream out;
    expect(&(out << std::setw(8) << std::setfill('.') << two()) == &out);
    expect(out.str() == "...north:2");
    std::istringstream in("1.5,2 rest");
    atlas::point p;
    std::string rest;
    in >> p >> rest;
    expect(p.x == 1.5 && p.y == 2 && rest == "rest" && !(in >> p));
}};

UTest exceptions{"an exception is of the class it was thrown as", [] {
    const auto e = thrown<atlas::unknown_place>([] { atlas::fail(0); });
    expect(fatal(e.has_value()));
    expect(std::string(e->what()) == "Atlantis was not found" && e->code() == 42 && e->place() == "Atlantis");
    expect(thrown<atlas::error>([] { atlas::fail(0); })->code() == 42);
    expect(std::string(thrown<std::runtime_error>([] { atlas::fail(0); })->what()) == "Atlantis was not found");
    expect(thrown<atlas::closed_road>([] { atlas::fail(1); })->number == 66);
    expect(std::string(thrown<std::invalid_argument>([] { atlas::fail(2); })->what()) == "a class of the library's own");
    expect(thrown<std::system_error>([] { atlas::fail(3); })->code() == std::errc::no_space_on_device);
    const auto f = thrown<std::filesystem::filesystem_error>([] { atlas::fail(4); });
    expect(f && f->code() == std::errc::no_such_file_or_directory && f->path1() == "/there/is/no/such/directory");
    expect(thrown<std::exception>([] { atlas::fail(5); }).has_value());
    expect(thrown<std::out_of_range>([] { std::string n = "nowhere"; atlas::normalize(n); }).has_value());
    expect(thrown<atlas::error>([] { sheet(""); })->code() == 3);
    expect(thrown<atlas::error>([] { throw atlas::error("the program throws it", 5); })->code() == 5);
}};

UTest passing{"an exception of the program passes through the library", [] {
    const sheet s = two();
    expect(thrown<own_error>([&] { s.each([](const place&) -> bool { throw own_error(9); }); })->n == 9);
    expect(thrown<int>([&] { s.each([](const place&) -> bool { throw 3; }); }) == 3);
    expect(thrown<atlas::error>([&] { s.each([](const place&) -> bool { throw atlas::error("again", 8); }); })->code() == 8);
}};

UTest header{"what the headers define is the program's to compile", [] {
    expect(atlas::doubled(std::string("ab")) == "abab" && atlas::pair_of<int>{ 1, 2 }.sum() == 3);
    expect(two().with_title([](const std::string& t) { return t.size(); }) == 5);
    std::string seen;
    atlas::title_case("own").each_word([&](const std::string& w) { seen = w; });
    expect(seen == "own" && atlas::title_case("x").text() == "x");
}};

UTest variables{"a constant is the program's, a variable and a function's state the library's", [] {
    expect(sheet::most_places == 3 && sheet::least_places == 1 && atlas::pi == 3.25 && std::string(atlas::edition) == "second");
    const int before = atlas::changes;
    two();
    expect(atlas::changes == before + 2);
    atlas::changes = 0;
    two();
    expect(atlas::changes == 2 && atlas::next_number() == 1 && atlas::next_number() == 2);
}};

UTest derived_from{"a class of the program derives from one of the library's", [] {
    struct mine : atlas::legend {
        explicit mine(int n) : legend("mine"), own(n) {}
        std::string said() const { return name() + " " + std::to_string(own) + " of " + std::to_string(legends()); }
        int own;
    };
    {
        mine one(1), two(2);
        expect(one.said() == "mine 1 of 2");
        const int number = 7;
        one.add(number).add(atlas::point{ 1, 2 });
        expect(one.bytes() == sizeof number + sizeof(atlas::point) && two.bytes() == 0);
    }
    struct counts : atlas::legend { using legend::legends; };
    expect(counts::legends() == 0);
}};

UTest widths{"a long has the library's width", [] {
    expect(atlas::total(-(1LL << 40), 2) == -(1LL << 40) + 2);
    expect(atlas::chosen(1) == 4 && atlas::chosen(1LL) == 88 && atlas::chosen(1L) == 8 && atlas::wide(std::int64_t{ 1 }) == 64);
    const long long several[] = { 7, 8 };
    expect(atlas::both(2L, 3LL) == 5 && atlas::both(2L, std::int64_t{ 4 }) == 6 && atlas::first_of(several) == 7);
}};

UTest refused{"what cannot cross is refused where it is used", [] {
    const auto appends = [](auto s) { return requires { s.append('x'); }; };
    const auto names = [](auto r) { return requires { r.name; }; };
    expect(!appends(sheet()) && !names(atlas::route()));
#if !defined(__clang__)      // for which the name of a function that is deleted is an error, asked about or not
    const auto takes = [](auto... a) { return requires { atlas::attach(a...); }; };
    const auto fills = [](auto* v) { return requires { atlas::fill(v); }; };
    const auto prints = [](auto* f) { return requires { atlas::print(f); }; };
    std::vector<int> v;
    expect(!takes(1) && !fills(&v) && !prints(stderr));
#endif
}};

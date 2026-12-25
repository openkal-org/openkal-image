#include <atlas/atlas.hpp>
#include <algorithm>
#include <cmath>
#include <istream>
#include <numeric>
#include <ostream>
#include <sstream>
#include <system_error>

namespace atlas {

error::error(const std::string& what, int code) : std::runtime_error(what), code_(code) {}
std::string unknown_place::place() const { return std::string(what()).substr(0, std::string(what()).find(' ')); }

double point::from_origin() const { return std::hypot(x, y); }

static int pins = 0;
pin::pin(point& at) : at_(at) { ++pins; }
pin::~pin() { --pins; if (moved_) at_.x = std::round(at_.x); }
void pin::move_by(double x, double y) { at_.x += x; at_.y += y; moved_ = true; }
int pin::count() { return pins; }

const int sheet::most_places = 3;
int sheet::sheets = 0;
int changes = 0;
extern const double pi = 3.25;
extern const char* const edition = "second";

sheet::sheet() : sheet("untitled") {}
sheet::sheet(std::string title, kind k) : title_(std::move(title)), kind_(k) { if (title_.empty()) throw error("a sheet has a title", 3); ++sheets; }
sheet::sheet(const std::filesystem::path& file, unit) : sheet(file.stem().string(), relief) {}
sheet::sheet(const sheet& s) : title_(s.title_), kind_(s.kind_), places_(s.places_) { ++sheets; }
sheet::sheet(sheet&& s) noexcept : title_(std::move(s.title_)), kind_(s.kind_), places_(std::move(s.places_)) { ++sheets; }
sheet::~sheet() { --sheets; }
std::size_t sheet::size() const noexcept { return places_.size(); }
sheet& sheet::add(place p) {
    if (places_.size() == static_cast<std::size_t>(most_places)) throw std::length_error("the sheet is full");
    places_.push_back(std::move(p));
    ++changes;
    return *this;
}
const place sheet::operator[](std::size_t n) const { return places_.at(n); }
std::optional<place> sheet::find(std::string_view name) const {
    const auto at = std::ranges::find(places_, name, &place::name);
    if (at == places_.end()) return std::nullopt;
    return *at;
}
std::vector<place> sheet::all() const { return places_; }
sheet::index sheet::numbered() const { index i; int n = 0; for (const auto& p : places_) i[p.name] = ++n; return i; }
sheet::operator std::string() const { return title_ + " (" + std::to_string(places_.size()) + ")"; }
void sheet::each(const std::function<bool(const place&)>& visit) const { for (const auto& p : places_) if (!visit(p)) return; }
std::set<std::string> sheet::tags() const & { std::set<std::string> s; for (const auto& p : places_) s.insert(p.tags.begin(), p.tags.end()); return s; }
std::string sheet::tags() && { return joined(places_.empty() ? std::vector<std::string>() : places_.front().tags, "+"); }
std::ostream& operator<<(std::ostream& out, const sheet& s) { return out << s.title_ << ':' << s.places_.size(); }

static int dated = 0;
dated_sheet::dated_sheet(const std::string& title, int year) : sheet(title), year_(year), note_(std::make_unique<int>(year)) {
    if (year < 0) throw unknown_place("Atlantis is on no sheet", year);
    ++dated;
}
dated_sheet::~dated_sheet() { --dated; }
int dated_sheet::living() { return dated; }

double circle::area() const { return pi * r_ * r_; }
namespace {
struct square : figure {
    double a;
    explicit square(double s) : a(s) {}
    double area() const override { return a * a; }
    std::string name() const override { return "square"; }
};
}
std::unique_ptr<figure> figure_of(std::string_view name, double size) {
    if (name == "circle") return std::make_unique<circle>(size);
    if (name == "square") return std::make_unique<square>(size);
    return nullptr;
}
double sum_of(const std::vector<std::shared_ptr<figure>>& all) { return std::accumulate(all.begin(), all.end(), 0.0, [](double s, const auto& f) { return s + f->area(); }); }
void watch(watcher*) {}

double distance(const point& a, const point& b, unit u) { return std::hypot(a.x - b.x, a.y - b.y) / (u == unit::mile ? 1609.344 : 1); }
std::string joined(const std::vector<std::string>& parts, std::string_view by) { std::string s; for (const auto& p : parts) { if (!s.empty()) s += by; s += p; } return s; }
void normalize(std::string& name) {
    if (name == "nowhere") throw std::out_of_range("there is no such place");
    if (!name.empty()) name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
}
static int living_legends = 0;
legend::legend(std::string name) : name_(std::move(name)) { ++living_legends; }
legend::~legend() { --living_legends; }
const std::string& legend::name() const { return name_; }
int legend::legends() { return living_legends; }
std::size_t legend::bytes() const { std::size_t n = 0; for (const auto& e : entries_) n += e.size; return n; }
void legend::put(const void* first, std::size_t size) { entries_.push_back({ first, size }); }
legend::entry legend::last() const { return entries_.back(); }
std::pair<point, point> bounds(std::span<const point> all) {
    std::pair<point, point> b{ all.front(), all.front() };
    for (const auto& p : all) { b.first = { std::min(b.first.x, p.x), std::min(b.first.y, p.y) }; b.second = { std::max(b.second.x, p.x), std::max(b.second.y, p.y) }; }
    return b;
}
std::tuple<int, std::string, bool> parsed(const char* text) { std::istringstream in(text); int n = 0; std::string unit; const bool ok = static_cast<bool>(in >> n >> unit); return { n, unit, ok }; }
std::shared_ptr<sheet> shared_sheet(std::shared_ptr<sheet> next) { static std::shared_ptr<sheet> kept; return std::exchange(kept, std::move(next)); }
std::istream& operator>>(std::istream& in, point& p) { char comma = 0; return in >> p.x >> comma >> p.y; }
std::function<double(double)> scale(double by) { return [by](double x) { return x * by; }; }
std::filesystem::path beside(const std::filesystem::path& file, const std::string& name) { return file.parent_path() / name; }
int sorted(int* first, int count, bool (*before)(const int&, const int&)) { std::sort(first, first + count, before); return first[0]; }
long total(long a, unsigned long b) { return a + static_cast<long>(b); }
int chosen(long) { return 8; }
int chosen(long long) { return 88; }
int chosen(int) { return 4; }
int wide(std::int64_t) { return 64; }
int wide(long long) { return 64; }
int both(long a, std::int64_t b) { return static_cast<int>(a + b); }
int both(long a, long long b) { return static_cast<int>(a + b); }
int first_of(const long* all) { return static_cast<int>(*all); }
int first_of(const long long* all) { return static_cast<int>(*all); }
void fail(int how) {
    struct inside : std::invalid_argument { using std::invalid_argument::invalid_argument; };
    if (how == 0) throw unknown_place("Atlantis was not found", 42);
    if (how == 1) throw closed_road{ 66 };
    if (how == 2) throw inside("a class of the library's own");
    if (how == 3) throw std::system_error(std::make_error_code(std::errc::no_space_on_device), "writing the sheet");
    if (how == 4) std::filesystem::directory_iterator("/there/is/no/such/directory");
    if (how == 5) throw 7;
}
const char* kept_text(const std::string& text) { return text.c_str(); }

std::string& shared_title() { static std::string s; return s; }
void attach(std::any) {}
void print(std::FILE*) {}
void log(const char*, ...) {}
void fill(std::vector<int>* into) { into->push_back(1); }
void borrow(const std::unique_ptr<sheet>&) {}
template <class T> T converted(const char* text) { std::istringstream in(text); T t{}; in >> t; return t; }
template int converted<int>(const char*);
template double converted<double>(const char*);
long double precise() { return 1; }
int route::length() const { return length_; }

}  // namespace atlas

#pragma once
#include <atlas/error.hpp>
#include <any>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#if defined(ATLAS_BUILT_BY_ANOTHER)
#error "a program is given the branch the library was built with"
#endif

namespace atlas {

// --- what is the same bytes on both sides ------------------------------------------------------

struct point {
    double x = 0, y = 0;
    double from_origin() const;                       // compiled in the library
    point mirrored() const { return { -x, -y }; }     // compiled by the program
};

struct count_of {
    long all;                                         // 64 bits, on Windows as well
    unsigned long named;
};

enum class unit { metre, mile };

/// It holds a reference, and its functions are the library's.
class pin {
public:
    explicit pin(point& at);
    ~pin();
    void move_by(double x, double y);
    static int count();

private:
    point& at_;
    bool moved_ = false;
};

// --- a structure of public members, which crosses by its members ----------------------------------

struct place {
    std::string name;
    point at;
    std::vector<std::string> tags;
    std::optional<int> people;
};

// --- a class whose members are of the C++ library ----------------------------------------------------

class sheet {
public:
    enum kind { road, relief };
    using index = std::map<std::string, int>;
    static const int most_places;                     // defined in the library
    static constexpr int least_places = 1;            // and here
    static int sheets;                                // a variable of the library's

    sheet();
    explicit sheet(std::string title, kind k = road);
    sheet(const std::filesystem::path& file, unit u);
    sheet(const sheet&);
    sheet(sheet&&) noexcept;
    sheet& operator=(const sheet&) = default;
    sheet& operator=(sheet&&) = default;
    ~sheet();

    const std::string& title() const { return title_; }     // returned as a value
    kind what() const { return kind_; }                      // read where the object lies
    bool empty() const noexcept { return places_.empty(); }
    std::size_t size() const noexcept;

    sheet& add(place p);
    sheet& operator+=(const place& p) { return add(p); }
    const place operator[](std::size_t n) const;
    std::optional<place> find(std::string_view name) const;
    std::vector<place> all() const;
    index numbered() const;
    explicit operator bool() const { return !places_.empty(); }
    operator std::string() const;

    void each(const std::function<bool(const place&)>& visit) const;
    std::set<std::string> tags() const &;
    std::string tags() &&;

    // A template of the header reads a member of the library's as a value.
    template <class F> auto with_title(F f) const { return f(std::string(title_)); }
    // One that uses the member itself has none in the program.
    template <class T> void append(const T& t) { title_ += t; }

    friend bool operator==(const sheet& a, const sheet& b) { return a.title_ == b.title_; }
    friend std::ostream& operator<<(std::ostream& out, const sheet& s);

protected:
    std::string& editable_title() { return title_; }

private:
    std::string title_;
    kind kind_ = road;
    std::vector<place> places_;
};

/// A class that derives from one of the library's.
class dated_sheet : public sheet {
public:
    dated_sheet(const std::string& title, int year);
    dated_sheet(const dated_sheet&) = delete;
    ~dated_sheet();
    int year() const { return year_; }
    static int living();

private:
    int year_;
    std::unique_ptr<int> note_;
};

/// A class to derive from: what it keeps for that is protected, and a template of its is made with what is private.
class legend {
public:
    template <class T> legend& add(const T& value) { put(&value, sizeof value); return *this; }
    std::size_t bytes() const;

protected:
    explicit legend(std::string name);
    ~legend();
    const std::string& name() const;
    static int legends();

private:
    struct entry { const void* first; std::size_t size; };
    void put(const void* first, std::size_t size);
    entry last() const;
    std::string name_;
    std::vector<entry> entries_;
};

// --- classes with virtual functions ---------------------------------------------------------------------

/// The package says that no program derives from it.
class figure {
public:
    virtual ~figure() = default;
    virtual double area() const = 0;
    virtual std::string name() const { return "figure"; }
};

class circle : public figure {
public:
    explicit circle(double r) : r_(r) {}
    double area() const override;
    std::string name() const override { return "circle"; }

private:
    double r_;
};

std::unique_ptr<figure> figure_of(std::string_view name, double size);
double sum_of(const std::vector<std::shared_ptr<figure>>& all);

/// Meant to be derived from: a program cannot.
class watcher {
public:
    virtual ~watcher() = default;
    virtual void changed(const sheet& s) = 0;
};
void watch(watcher* w);

// --- functions ----------------------------------------------------------------------------------------------

double distance(const point& a, const point& b, unit u = unit::metre);
std::string joined(const std::vector<std::string>& parts, std::string_view by = ", ");
void normalize(std::string& name);                          // changes what it is given
std::pair<point, point> bounds(std::span<const point> all);
std::tuple<int, std::string, bool> parsed(const char* text);
std::shared_ptr<sheet> shared_sheet(std::shared_ptr<sheet> next);
std::istream& operator>>(std::istream& in, point& p);
std::function<double(double)> scale(double by);
std::filesystem::path beside(const std::filesystem::path& file, const std::string& name);
int sorted(int* first, int count, bool (*before)(const int&, const int&));
long total(long a, unsigned long b);
int chosen(long);                                           // one of two that are one type on Windows
int chosen(long long);
int chosen(int);
int wide(std::int64_t);                                      // the same, by the name of a width, and on macOS too
int wide(long long);
int both(long, std::int64_t);                                // the same, beside a `long' that does not tell them apart
int both(long, long long);
int first_of(const long* all);                               // the same behind a pointer, which cannot be widened
int first_of(const long long* all);
void fail(int how);
const char* kept_text(const std::string& text);             // the library keeps the address of the characters
inline int next_number() { static int n = 0; return ++n; }  // its state is the library's
extern int changes;                                         // a variable, and a constant
extern const double pi;
extern const char* const edition;

template <class T> T doubled(const T& t) { return t + t; }
template <class T> struct pair_of { T a, b; T sum() const { return a + b; } };

/// Nothing the library compiled knows of it: it is the program's own.
class title_case {
public:
    explicit title_case(std::string s) : text_(std::move(s)) {}
    const std::string& text() const { return text_; }
    template <class F> void each_word(F f) const { f(text_); }

private:
    std::string text_;
};

// --- what a program cannot have --------------------------------------------------------------------------------

std::string& shared_title();                                // a reference to an object of the C++ library
void attach(std::any extra);                                // a type without a form
void print(std::FILE* to);                                  // of one side's C library
void log(const char* format, ...);                          // nothing says what follows
void fill(std::vector<int>* into);                          // the address of an object of the C++ library
void borrow(const std::unique_ptr<sheet>& s);               // an owner that stays the program's
template <class T> T converted(const char* text);           // compiled in the library for some types only
long double precise();                                      // another form on macOS and Windows
void never_defined();
void of_another_configuration();

/// Its members are part of its interface, and one of them is each side's own.
class route {
public:
    std::string name;
    int length() const;

private:
    int length_ = 0;
};

}  // namespace atlas

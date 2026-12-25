// Lines of words.
module;
#include <cstdint>
export module verse;

import std;
export import :word;

namespace verse {

int weight(std::string_view letters);              // the module's own: a program has no name for it
export class line;

export class error : public std::runtime_error {
public:
    error(const std::string& what, long column);
    long column() const noexcept { return column_; }

private:
    long column_;
};

class line {
public:
    explicit line(std::string text);
    std::size_t words() const noexcept;
    word at(std::size_t n) const;                  // throws `error'
    const std::string& text() const noexcept { return text_; }
    int heaviest() const {                         // defined here, and with what the module keeps
        int most = 0;
        for (std::size_t i = 0; i < words(); ++i) most = std::max(most, weight(at(i).letters));
        return most;
    }

private:
    std::string text_;
};

export {

inline constexpr std::int32_t longest = 120;
extern int read_so_far;

template <class F> int count_if(const line& l, F&& f) {
    int n = 0;
    for (std::size_t i = 0; i < l.words(); ++i) if (f(l.at(i))) ++n;
    return n;
}
// Gives each line of a stream to `each' until that answers no.
int read(std::istream& from, const std::function<bool(const line&)>& each);

}

}  // namespace verse

module :private;

namespace verse {
int weight(std::string_view letters) {
    int sum = 0;
    for (const char c : letters) sum += std::string_view("aeiou").contains(c) ? 1 : 2;
    return sum;
}
}  // namespace verse

module verse;

import std;

namespace verse {

int read_so_far = 0;

error::error(const std::string& what, long column) : std::runtime_error(what), column_(column) {}

std::string upper(const word& w) {
    auto out = w.letters;
    for (auto& c : out) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    return out;
}

line::line(std::string text) : text_(std::move(text)) {
    if (text_.size() > static_cast<std::size_t>(longest)) throw error("a line is too long", longest);
}

std::size_t line::words() const noexcept {
    std::size_t n = 0;
    bool within = false;
    for (const char c : text_) {
        if (c != ' ' && !within) ++n;
        within = c != ' ';
    }
    return n;
}

word line::at(std::size_t n) const {
    for (auto begin = text_.find_first_not_of(' '); begin != std::string::npos; --n) {
        const auto end = std::min(text_.find(' ', begin), text_.size());
        if (n == 0) return { text_.substr(begin, end - begin), static_cast<int>(begin) };
        begin = text_.find_first_not_of(' ', end);
    }
    throw error("no such word", static_cast<long>(text_.size()));
}

int read(std::istream& from, const std::function<bool(const line&)>& each) {
    int n = 0;
    for (std::string text; std::getline(from, text); ++n, ++read_so_far) if (!each(line(text))) break;
    return n;
}

}  // namespace verse

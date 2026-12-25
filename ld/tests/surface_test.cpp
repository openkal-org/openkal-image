// The loader's ledger (SURFACE.txt, docs/abi.md) and the two headers that state
// its operations: oki_names.h, which a loader binds them from, has every name
// the ledger ever held, because an image built before still imports it; oki.h,
// which a new image is built against, declares those that are offered.
#include <cctype>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>

import mcpplibs.mtest;

using namespace mcpplibs::mtest;

namespace {

// A file of the package, found beside this one.
std::string file(const std::string& name) {
    const std::string here = __FILE__;
    const std::string path = here.substr(0, here.find_last_of("/\\") + 1) + "../" + name;
    std::ifstream in(path, std::ios::binary);
    expect(static_cast<bool>(in)) << path + " cannot be read";
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string without_comments(const std::string& text) {
    std::string out;
    for (std::size_t at = 0; at < text.size();) {
        if (text.compare(at, 2, "/*") == 0) {
            const auto end = text.find("*/", at + 2);
            at = end == std::string::npos ? text.size() : end + 2;
            out += ' ';
        } else {
            out += text[at++];
        }
    }
    return out;
}

bool of_a_name(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// Each `oki_...' that is followed by an opening parenthesis, past `before'.
std::set<std::string> followed_by_parenthesis(const std::string& text, const std::string& before) {
    std::set<std::string> out;
    for (auto at = text.find(before + "oki_"); at != std::string::npos; at = text.find(before + "oki_", at + 1)) {
        const auto begin = at + before.size();
        if (begin > 0 && of_a_name(text[begin - 1])) continue;
        auto end = begin;
        while (end < text.size() && of_a_name(text[end])) ++end;
        const auto next = text.find_first_not_of(' ', end);
        const char ends = before.empty() ? '(' : ')';
        if (next != std::string::npos && text[next] == ends) out.insert(text.substr(begin, end - begin));
    }
    return out;
}

std::string listed(const std::set<std::string>& names) {
    std::string out;
    for (const auto& n : names) out += " " + n;
    return out;
}

UTest surface_of_the_loader{"the loader's ledger and its headers name the same operations", [] {
    std::set<std::string> every, offered;
    std::istringstream ledger(file("SURFACE.txt"));
    for (std::string line; std::getline(ledger, line);) {
        std::istringstream words(line);
        std::string name, group, first, successor;
        if (!(words >> name) || name.starts_with("#")) continue;
        words >> group >> first >> successor;
        every.insert(name);
        if (successor.empty()) offered.insert(name);
    }
    const auto bound = followed_by_parenthesis(without_comments(file("include/oki_names.h")), "NAME(");
    const auto declared = followed_by_parenthesis(without_comments(file("include/oki.h")), "");
    expect(!every.empty()) << "SURFACE.txt names nothing";
    expect(bound == every) << "SURFACE.txt:" + listed(every) + "; oki_names.h:" + listed(bound);
    expect(declared == offered) << "SURFACE.txt offers:" + listed(offered) + "; oki.h declares:" + listed(declared);
}};

}  // namespace

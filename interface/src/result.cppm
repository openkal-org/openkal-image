// What the generator is told of a library beside its headers, and what it answers:
// the parts of SPEC-014 §6.1 (mcpp) that both interfaces have in common.
export module openkal.interface.result;

import std;

export namespace okb {

// What the library's package states of its interface, where the headers do not say
// it (docs/interface.md, "What a package states").
struct settings {
    std::vector<std::string> numbers;       // `f.fd': an `int' named as a descriptor that is none
    std::map<std::string, int> words;       // a function of `...': how many words follow at most
    std::vector<std::string> lent;          // structures whose functions are called only in calls given them
    std::vector<std::string> closed;        // classes with virtual functions that no program derives from
    std::vector<std::string> thrown;        // classes that are thrown and derive from no exception of the C++ library
    std::vector<std::string> absent;        // declared, and not defined in this configuration; `*' stands for any
    std::map<std::string, std::vector<std::string>> provided;   // a source of the package -> what it defines instead
    std::string error_number;               // the function that says where the image's is, where the image has its C library itself
};

// A declaration a program cannot have through the image, on some systems or on every one.
struct absence {
    std::string name, at, why;
    std::vector<std::string> systems;       // empty: every one
};

struct written_file { std::string name, text; };

// What one leg of a package gives.
struct product {
    std::vector<written_file> files;        // under the directory of the interface
    std::vector<std::string> sources;       // of them, what a program compiles
    std::vector<std::string> modules;       // and the units of modules among them, each after those it imports
    std::vector<written_file> library;      // what becomes the library's side
    std::vector<absence> missing;
};

bool matches(std::string_view pattern, std::string_view name);

}  // namespace okb

module :private;

namespace okb {

bool matches(std::string_view pattern, std::string_view name) {
    const auto star = pattern.find('*');
    if (star == std::string_view::npos) return pattern == name;
    if (!name.starts_with(pattern.substr(0, star))) return false;
    const auto rest = pattern.substr(star + 1);
    for (auto at = star; at <= name.size(); ++at) if (matches(rest, name.substr(at))) return true;
    return false;
}

}  // namespace okb

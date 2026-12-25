// Running a compiler for the reader: a program, the words it compiles each unit
// with, and the three streams as files of a directory of the caller's.
export module openkal.interface.run;

import std;
import openkal.interface.reader;

export namespace okb {

// The compiler, its own `words' first. What it is given stands in a file it reads
// (`@file'), so that no shell takes a word apart.
compiler through_files(std::filesystem::path program, std::vector<std::string> words, std::filesystem::path scratch);

std::string text_of(const std::filesystem::path& file);

}  // namespace okb

module :private;

namespace okb {
namespace {

#if defined(_WIN32)
constexpr bool windows = true;
#else
constexpr bool windows = false;
#endif

std::string in_quotes(const std::filesystem::path& p) { return "\"" + p.string() + "\""; }

// One line for each word, as a response file has them.
std::string listed(const std::vector<std::string>& words) {
    std::string out;
    for (const auto& w : words) {
        out += '"';
        for (const char c : w) { if (c == '"' || c == '\\') out += '\\'; out += c; }
        out += "\"\n";
    }
    return out;
}

void put(const std::filesystem::path& file, std::string_view text) {
    std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
}

}  // namespace

std::string text_of(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

compiler through_files(std::filesystem::path program, std::vector<std::string> words, std::filesystem::path scratch) {
    std::filesystem::create_directories(scratch);
    return [=](const std::vector<std::string>& more, std::string_view unit) {
        auto all = words;
        all.insert(all.end(), more.begin(), more.end());
        all.push_back("-");
        put(scratch / "words", listed(all));
        put(scratch / "unit", unit);
        auto line = std::format("{} @{} < {} > {} 2> {}", in_quotes(program), in_quotes(scratch / "words"), in_quotes(scratch / "unit"), in_quotes(scratch / "out"), in_quotes(scratch / "err"));
        // cmd.exe removes one outer pair of quotes from a line that begins with one.
        if constexpr (windows) line = "\"" + line + "\"";
        const int status = std::system(line.c_str());
        return answer{ status == 0, text_of(scratch / "out"), text_of(scratch / "err") };
    };
}

}  // namespace okb

// okplug: the program a plugin runs in apart from its host (docs/plugin.md).
//
//   okplug --serve                              started by a host, which speaks to it on its standard input
//   okplug describe <file>                      what the file provides, without running any of it
//   okplug call <file> <function> [argument...] one call, of a function whose parameters are numbers or text
//
// Serving, it places the file, says what the file states, starts it where the host finds that it fits, and gives the
// image the connection to the host, which the image serves until the host ends it.
#include <openkal/abort.h>
#include <openkal/conn.h>
#include <openkal/stream.h>
#include <openkal_plugin.h>
#include <oki.h>
#include "entered.h"

import std;
import openidl;

#include "wire.h"

// It is written above openkal itself: its process is its own, so that it takes the directories its host gives it,
// whatever the loader in it says of a program that uses images (openkal, clause 10.2).
extern "C" const int openkal_process_own = 1;

namespace {

namespace wire = openkal_plugin_wire;

void print(const std::string& line) {
    const std::string text = line + "\n";
    kal_stream_write(kal_stdout(), text.data(), text.size());
}
int fail(const std::string& sentence, int status = 1) {
    const std::string text = "okplug: " + sentence + "\n";
    kal_stream_write(kal_stderr(), text.data(), text.size());
    return status;
}

// A plugin's file, placed and not started.
struct Opened {
    oki_image* image = nullptr;
    std::vector<const openkal_plugin_provided*> statements;
    std::string why;            // empty where it is a plugin
    bool another_form = false;  // and it is a plugin, or an image, of another form
};

Opened placed(const std::string& file) {
    Opened out;
    char why[1024] = {};
    if (oki_open(file.c_str(), OKI_STOPPED, &out.image, why, sizeof why) != 0) {
        out.why = why;
        return out;
    }
    const std::string name = file.substr(file.find_last_of("/\\") + 1);
    const auto* stated = static_cast<const struct openkal_plugin*>(oki_symbol(out.image, "openkal_plugin"));
    if (!stated) out.why = name + " is not a plugin: it states no interface";
    else if (stated->format != 1 || stated->size < sizeof(struct openkal_plugin))
        out.why = name + " states its interfaces in a form this program does not read";
    out.another_form = !out.why.empty();
    if (!out.why.empty()) return out;
    for (const char* at = reinterpret_cast<const char*>(stated->first); at < reinterpret_cast<const char*>(stated->end);) {
        const auto* provided = reinterpret_cast<const openkal_plugin_provided*>(at);
        if (provided->size < sizeof(openkal_plugin_provided)) break;
        out.statements.push_back(provided);
        at += provided->size;
    }
    return out;
}

int serve() {
    kal_conn first_link{};
    if (kal_conn_adopt(kal_stdin(), wire::shape, &first_link) != kal_ok)
        return fail("--serve is for a host of plugins, which starts it", 2);
    std::optional<wire::Message> boot = wire::receive(first_link);
    if (!boot || boot->kind != wire::boot || boot->handles.size() != 1 || boot->handles.front().kind != KAL_KIND_CONN)
        return fail("--serve is for a host of plugins, which starts it", 2);
    const kal_conn host{ boot->handles.front().h };
    wire::send(first_link, wire::taken, 0, 0, {});

    const Opened plugin = placed(boot->bytes);
    if (!plugin.why.empty()) {
        wire::send(host, wire::refused, plugin.another_form ? 1u : 0u, 0, plugin.why);
        return 1;
    }
    openidl::Writer stated;
    stated.number(static_cast<std::uint32_t>(plugin.statements.size()));
    for (const openkal_plugin_provided* statement : plugin.statements) {
        stated.put(std::string(statement->name));
        stated.put(std::string(statement->description));
    }
    wire::send(host, wire::stated, 0, 0, stated.bytes());

    std::optional<wire::Message> start = wire::receive(host);
    if (!start || start->kind != wire::start) return 0;   // the host does not want it
    openidl::Reader in{ start->bytes };
    const auto index = in.number<std::uint32_t>();
    const auto theirs = in.get<std::vector<std::uint32_t>>();
    in.finish();
    if (index >= plugin.statements.size()) return fail("the host asks for a statement there is not", 2);
    oki_start(plugin.image);

    openidl::Writer arguments;
    arguments.number<std::uint64_t>(host.h);
    arguments.put(theirs);
    const void* answer = nullptr;
    std::uint64_t size = 0;
    int kind = openidl_failure;
    {
        const Entered entered;
        kind = plugin.statements[index]->call(nullptr, 0, 2, arguments.bytes().data(), arguments.bytes().size(), &answer,
                                              &size);
    }
    if (kind != openidl_result || size != 1) return fail("the plugin does not serve a host");
    // A thread of the plugin's that is still in a call would run beneath the image's finalisers: the program ends
    // without them.
    if (*static_cast<const char*>(answer) == 0) kal_exit(0);
    oki_close(plugin.image);
    return 0;
}

// ---------------------------------------------------------------- the description

struct Function {
    std::uint32_t number = 0;
    std::string result, name;
    std::vector<std::string> parameters;
};

struct Description {
    std::string name;                                             // of the interface described
    std::vector<std::string> lines;                               // of its block
    std::vector<Function> functions;
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> values;   // type and field
    std::map<std::string, std::pair<std::string, std::vector<std::pair<std::string, std::string>>>> enums;
};

// `a, b<c, d>' at the commas outside the angle brackets.
std::vector<std::string> listed(std::string_view text) {
    std::vector<std::string> out;
    int depth = 0;
    std::size_t from = 0;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        if (i < text.size() && text[i] == '<') ++depth;
        if (i < text.size() && text[i] == '>') --depth;
        if (i != text.size() && (text[i] != ',' || depth != 0)) continue;
        std::string_view part = text.substr(from, i - from);
        while (part.starts_with(' ')) part.remove_prefix(1);
        if (!part.empty()) out.emplace_back(part);
        from = i + 1;
    }
    return out;
}

std::optional<Function> function_of(std::string_view line) {
    Function out;
    const std::size_t open = line.find('(');
    const std::size_t close = line.rfind(')');
    const std::size_t space = line.find(' ');
    if (open == std::string_view::npos || close == std::string_view::npos || space >= open) return std::nullopt;
    std::from_chars(line.data(), line.data() + space, out.number);
    const std::size_t name = line.rfind(' ', open);
    if (name == std::string_view::npos || name <= space) return std::nullopt;
    out.result = line.substr(space + 1, name - space - 1);
    out.name = line.substr(name + 1, open - name - 1);
    for (std::string type : listed(line.substr(open + 1, close - open - 1))) {
        if (type.starts_with("const ")) type.erase(0, 6);
        while (type.ends_with('&')) type.pop_back();
        out.parameters.push_back(std::move(type));
    }
    return out;
}

Description read(std::string_view text) {
    Description out;
    std::string kind, block;
    bool first = true, of_first = false;
    for (const auto piece : std::views::split(text, '\n')) {
        std::string_view line(piece.begin(), piece.end());
        if (line.empty()) continue;
        if (!line.starts_with("  ")) {
            const std::size_t space = line.find(' ');
            kind = line.substr(0, space);
            block = line.substr(space + 1);
            of_first = first;
            first = false;
            if (kind == "enum") {
                const std::size_t integer = block.rfind(' ');
                const std::string under = block.substr(integer + 1);
                block.resize(integer);
                out.enums[block].first = under;
            }
            if (of_first) out.name = block;
            continue;
        }
        line.remove_prefix(2);
        if (of_first) {
            out.lines.emplace_back(line);
            if (auto function = function_of(line)) out.functions.push_back(std::move(*function));
        } else if (kind == "value") {
            const std::size_t field = line.rfind(' ');
            out.values[block].emplace_back(line.substr(0, field), line.substr(field + 1));
        } else if (kind == "enum") {
            const std::size_t equals = line.find(" = ");
            out.enums[block].second.emplace_back(line.substr(0, equals), line.substr(equals + 3));
        }
    }
    return out;
}

// ---------------------------------------------------------------- the bytes of what is typed and shown

template <class T> T number_of(std::string_view word) {
    T value{};
    const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), value);
    if (error != std::errc{} || end != word.data() + word.size())
        throw std::invalid_argument(std::format("`{}' is not a number of this kind", word));
    return value;
}

// One scalar type by name: what `with' does with a value of it. False where `type' is none.
template <class With> bool scalar(const std::string& type, With&& with) {
    if (type == "std::int8_t") with(std::int8_t{});
    else if (type == "std::int16_t") with(std::int16_t{});
    else if (type == "std::int32_t") with(std::int32_t{});
    else if (type == "std::int64_t") with(std::int64_t{});
    else if (type == "std::uint8_t") with(std::uint8_t{});
    else if (type == "std::uint16_t") with(std::uint16_t{});
    else if (type == "std::uint32_t") with(std::uint32_t{});
    else if (type == "std::uint64_t") with(std::uint64_t{});
    else if (type == "float") with(float{});
    else if (type == "double") with(double{});
    else return false;
    return true;
}

void write(openidl::Writer& out, const Description& of, const std::string& type, std::string_view word) {
    if (type == "std::string") return out.put(std::string(word));
    if (type == "char" && word.size() == 1) return out.number<std::uint8_t>(static_cast<std::uint8_t>(word[0]));
    if (type == "bool") {
        if (word != "true" && word != "false") throw std::invalid_argument("a bool is `true' or `false'");
        return out.put(word == "true");
    }
    if (const auto found = of.enums.find(type); found != of.enums.end()) {
        for (const auto& [name, value] : found->second.second)
            if (name == word) return write(out, of, found->second.first, value);
        return write(out, of, found->second.first, word);
    }
    if (!scalar(type, [&](auto kind) { out.put(number_of<decltype(kind)>(word)); }))
        throw std::invalid_argument(std::format("an argument of {} is not typed on a command line", type));
}

std::string shown(openidl::Reader& in, const Description& of, const std::string& type);

// The elements of `std::vector<T>' and `std::array<T, N>', and the pairs of `std::map<K, T>'.
std::string shown_of_several(openidl::Reader& in, const Description& of, const std::string& type) {
    const std::size_t open = type.find('<');
    const std::string container = type.substr(0, open);
    const std::vector<std::string> arguments = listed(std::string_view(type).substr(open + 1, type.size() - open - 2));
    if (container == "std::optional") return in.get<bool>() ? shown(in, of, arguments.at(0)) : "none";
    const std::size_t count = container == "std::array" ? number_of<std::size_t>(arguments.at(1)) : in.length(1);
    std::string out;
    for (std::size_t i = 0; i < count; ++i) {
        out += (i == 0 ? "" : ", ") + shown(in, of, arguments.at(0));
        if (container == "std::map") out += ": " + shown(in, of, arguments.at(1));
    }
    return container == "std::map" ? "{" + out + "}" : "[" + out + "]";
}

std::string shown(openidl::Reader& in, const Description& of, const std::string& type) {
    if (type == "void") return {};
    if (type == "std::string") return in.get<std::string>();
    if (type == "bool") return in.get<bool>() ? "true" : "false";
    if (type == "char") return std::string(1, static_cast<char>(in.number<std::uint8_t>()));
    std::string out;
    if (scalar(type, [&](auto kind) { out = std::format("{}", in.get<decltype(kind)>()); })) return out;
    if (const auto found = of.enums.find(type); found != of.enums.end()) {
        const std::string value = shown(in, of, found->second.first);
        for (const auto& [name, stated] : found->second.second)
            if (stated == value) return name;
        return value;
    }
    if (const auto found = of.values.find(type); found != of.values.end()) {
        for (const auto& [field_type, field] : found->second)
            out += (out.empty() ? "" : ", ") + field + ": " + shown(in, of, field_type);
        return "{" + out + "}";
    }
    if (type.find('<') != std::string::npos) return shown_of_several(in, of, type);
    throw std::invalid_argument(std::format("a result of {} is not shown on a command line", type));
}

// A name of a file where the command is run, by its whole name: a name alone is otherwise an image of the loader's.
std::string named(std::string_view file) {
    std::error_code unknown;
    if (!std::filesystem::is_regular_file(file, unknown)) return std::string(file);
    const auto utf8 = std::filesystem::absolute(file).generic_u8string();
    return { utf8.begin(), utf8.end() };
}

int describe(const std::string& file) {
    const Opened plugin = placed(file);
    if (!plugin.why.empty()) return fail(plugin.why);
    for (const openkal_plugin_provided* statement : plugin.statements) {
        const Description of = read(statement->description);
        print(of.name);
        for (const std::string& line : of.lines) print("  " + line);
    }
    return 0;
}

// This program's side of the message form, in one process with the plugin.
class Caller final : public openidl::Side {
public:
    static std::shared_ptr<Caller> make_one() { return std::shared_ptr<Caller>(new Caller); }

protected:
    int transfer(std::uint32_t object, std::uint32_t function, const openidl::Writer& arguments,
                 std::string& answer) override {
        const Entered entered;
        return Side::transfer(object, function, arguments, answer);
    }
};

int call(const std::string& file, std::string_view name, std::span<const std::string_view> words) {
    const Opened plugin = placed(file);
    if (!plugin.why.empty()) return fail(plugin.why);
    const openkal_plugin_provided* statement = nullptr;
    Description of;
    Function function;
    for (const openkal_plugin_provided* one : plugin.statements) {
        Description described = read(one->description);
        for (const Function& candidate : described.functions)
            if (!statement && candidate.name == name && candidate.parameters.size() == words.size()) {
                statement = one;
                function = candidate;
                of = described;
            }
    }
    if (!statement) return fail(std::format("{} has no function {} of {} parameters; `okplug describe' lists them", file,
                                            name, words.size()));
    openidl::Writer arguments;
    for (std::size_t i = 0; i < words.size(); ++i) write(arguments, of, function.parameters[i], words[i]);

    oki_start(plugin.image);
    const std::shared_ptr<Caller> side = Caller::make_one();
    const openidl_side offered = side->offered();
    openidl::Writer opening;
    opening.number<std::uint64_t>(reinterpret_cast<std::uintptr_t>(offered.self));
    opening.number<std::uint64_t>(reinterpret_cast<std::uintptr_t>(offered.call));
    opening.put(std::vector<std::uint32_t>{});
    const void* answer = nullptr;
    std::uint64_t size = 0;
    int kind = openidl_failure;
    {
        const Entered entered;
        kind = statement->call(nullptr, 0, 1, opening.bytes().data(), opening.bytes().size(), &answer, &size);
    }
    if (kind != openidl_result) return fail("the plugin does not open");
    openidl::Reader opened{ answer, size };
    side->peer({ reinterpret_cast<void*>(static_cast<std::uintptr_t>(opened.get<std::uint64_t>())), statement->call });
    const std::string made = side->ask(0, 1, openidl::Writer{});
    openidl::Reader which{ made };
    const auto object = which.get<std::uint32_t>();
    const std::string result = side->ask(object, function.number, arguments);
    openidl::Reader reader{ result };
    if (const std::string text = shown(reader, of, function.result); function.result != "void") print(text);
    side->release(object);
    side->end();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const std::vector<std::string_view> words(argv + std::min(argc, 1), argv + argc);
    try {
        if (words.size() == 1 && words[0] == "--serve") return serve();
        if (words.size() == 2 && words[0] == "describe") return describe(named(words[1]));
        if (words.size() >= 3 && words[0] == "call")
            return call(named(words[1]), words[2], std::span(words).subspan(3));
    } catch (const openidl::Failed& error) {
        return fail(std::format("{}: {}", error.type(), error.what()));
    } catch (const std::exception& error) {
        return fail(error.what());
    }
    const std::string usage = "usage: okplug describe <file>\n       okplug call <file> <function> [argument...]\n";
    kal_stream_write(kal_stderr(), usage.data(), usage.size());
    return 2;
}

// `okld abi' --- the ledger of an interface that outlives a build (docs/abi.md).
//
//   okld abi list    <image>
//   okld abi check   <ledger> [<image>] [--since <earlier ledger>]
//   okld abi update  <ledger> <image> --version <x.y.z> [--group <word>] [--per-arch]
//   okld abi exports <ledger> --library <LIB> [--open] [--arch <arch>]
//
// Included by okld.cpp, whose read_file it uses. An image is read by libokld
// (okld_dynamic_symbols), never here.

namespace abi {

namespace fs = std::filesystem;

// The command line or a file cannot be read: status 2.
struct cannot { std::string why; };

struct version {
    unsigned major = 0, minor = 0, patch = 0;
    auto operator<=>(const version&) const = default;
    std::string node() const { return std::format("{}.{}", major, minor); }
};

std::optional<version> version_of(std::string_view text) {
    unsigned part[3]{};
    for (int i = 0; i < 3; ++i) {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), part[i]);
        if (error != std::errc{}) return std::nullopt;
        text.remove_prefix(static_cast<std::size_t>(end - text.data()));
        if (i < 2) {
            if (!text.starts_with('.')) return std::nullopt;
            text.remove_prefix(1);
        }
    }
    if (!text.empty()) return std::nullopt;
    return version{ part[0], part[1], part[2] };
}

// The version a node is of: what follows the last `_' of `<LIB>_<major>.<minor>'.
std::string node_of(std::string_view node) { return std::string(node.substr(node.rfind('_') + 1)); }

std::vector<std::string> words(std::string_view line) {
    std::vector<std::string> out;
    for (std::size_t at = 0; (at = line.find_first_not_of(" \t\r", at)) != std::string_view::npos;) {
        const auto end = std::min(line.find_first_of(" \t\r", at), line.size());
        out.emplace_back(line.substr(at, end - at));
        at = end;
    }
    return out;
}

std::string joined(const std::vector<std::string>& w, std::size_t n) {
    std::string s;
    for (std::size_t i = 0; i < n && i < w.size(); ++i) { if (i) s += ' '; s += w[i]; }
    return s;
}

// The lines of a file that state something: neither empty nor a comment.
struct text_line { std::size_t at; std::string text; };   // `at' counts from zero

std::vector<std::string> lines_of(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) throw cannot{ std::format("{} cannot be read", file.string()) };
    std::vector<std::string> out;
    for (std::string line; std::getline(in, line);) out.push_back(line);
    return out;
}

std::vector<text_line> statements(const std::vector<std::string>& lines) {
    std::vector<text_line> out;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto w = words(lines[i]);
        if (!w.empty() && !w[0].starts_with('#')) out.push_back({ i, joined(w, w.size()) });
    }
    return out;
}

void put_lines(const fs::path& file, const std::vector<std::string>& lines) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    for (const auto& l : lines) out << l << '\n';
    if (!out) throw cannot{ std::format("{} cannot be written", file.string()) };
}

// --- the names -------------------------------------------------------------------

struct entry {
    std::string name, group, first, successor, withdrawn;
    std::size_t line = 0;
    bool current() const { return successor.empty(); }
    std::string node() const { return version_of(first)->node(); }
    std::string text() const {
        return current() ? std::format("{} {} {}", name, group, first)
                         : std::format("{} {} {} {} {}", name, group, first, successor, withdrawn);
    }
};

struct names {
    fs::path file;
    std::vector<std::string> lines;   // as the file holds them
    std::vector<entry> entries;
    std::vector<std::string> wrong;   // lines that are no line of a ledger
};

names read_names(const fs::path& file) {
    names out{ file, lines_of(file), {}, {} };
    for (const auto& s : statements(out.lines)) {
        const auto w = words(s.text);
        const bool whole = (w.size() == 3 || w.size() == 5) && version_of(w[2]) && (w.size() == 3 || version_of(w[4]));
        if (!whole) {
            out.wrong.push_back(std::format("{}:{}: not a line of a ledger (<name> <group> <first> [<successor> <withdrawn>]): {}",
                                            file.string(), s.at + 1, s.text));
            continue;
        }
        entry e{ w[0], w[1], w[2], w.size() == 5 ? w[3] : "", w.size() == 5 ? w[4] : "", s.at };
        out.entries.push_back(std::move(e));
    }
    return out;
}

// A ledger: a file of names, or a directory that holds `names.txt' and the lists
// of facts, each of which may be of one architecture (`<list>-<arch>.txt').
struct ledger {
    fs::path where;
    bool directory = false;
    std::string arch;
    bool per_arch = false;

    fs::path file_of(std::string_view list) const {
        if (!directory) return list == "names" ? where : fs::path{};
        if (!arch.empty()) {
            auto own = where / std::format("{}-{}.txt", list, arch);
            if (per_arch || fs::exists(own)) return own;
        }
        return where / std::format("{}.txt", list);
    }
};

// Opens a ledger. One that is to be written need not be there: a name that ends
// in `.txt' is then a file of names, and any other a directory.
ledger ledger_at(const fs::path& where, std::string arch, bool per_arch, bool writing) {
    ledger out{ where, false, std::move(arch), per_arch };
    std::error_code ec;
    if (fs::is_directory(where, ec)) out.directory = true;
    else if (!fs::is_regular_file(where, ec)) {
        if (!writing) throw cannot{ std::format("{} is neither a ledger's file nor its directory", where.string()) };
        out.directory = where.extension() != ".txt";
    }
    return out;
}

names names_of(const ledger& l, bool writing) {
    const auto file = l.file_of("names");
    if (writing && !fs::exists(file)) return { file, {}, {}, {} };
    return read_names(file);
}

// What the file of names states against itself: rule 1's shape.
std::vector<std::string> names_alone(const names& n) {
    std::vector<std::string> out = n.wrong;
    std::set<std::string> current, stated, under;
    std::set<std::string> all;
    for (const auto& e : n.entries) all.insert(e.name);
    for (const auto& e : n.entries) {
        if (!stated.insert(e.text()).second) { out.push_back(std::format("{}: the line `{}' is stated twice", e.name, e.text())); continue; }
        if (e.current() && !current.insert(e.name).second) out.push_back(std::format("{}: stated twice as offered", e.name));
        if (!under.insert(e.name + " " + e.node()).second)
            out.push_back(std::format("{}: two definitions under the node of {}", e.name, e.node()));
        if (e.current()) continue;
        if (e.successor != "-" && !all.contains(e.successor))
            out.push_back(std::format("{}: its successor {} is not a name of the ledger", e.name, e.successor));
        if (*version_of(e.withdrawn) < *version_of(e.first))
            out.push_back(std::format("{}: withdrawn in {}, before it was first offered in {}", e.name, e.withdrawn, e.first));
    }
    return out;
}

// --- what an image states --------------------------------------------------------

struct offered {
    std::string name, node;   // `node' empty: under none
    bool kept = false;        // name@NODE: a new link does not find it
};

struct image_facts {
    std::string arch;
    std::vector<offered> names;
    std::set<std::string> required;   // imported other than weakly
};

image_facts image_at(const std::string& path) {
    const auto bytes = read_file(path);
    if (!bytes) throw cannot{ std::format("{} cannot be read", path) };
    okld_info info{};
    okld_why why{};
    if (okld_read(bytes->data(), bytes->size(), &info, &why) != 0) throw cannot{ std::format("{}: {}", path, why.text) };
    image_facts out;
    out.arch = info.machine == 62 ? "x86_64" : info.machine == 183 ? "aarch64" : "i686";
    const int read = okld_dynamic_symbols(
        bytes->data(), bytes->size(),
        [](const okld_symbol_entry* s, void* c) {
            auto& f = *static_cast<image_facts*>(c);
            if (!*s->name) return;
            if (!s->defined) { if (!s->weak) f.required.insert(s->name); return; }
            const std::string node = s->version ? s->version : "";
            if (node == s->name) return;   // the name a linker gives a node itself
            f.names.push_back({ s->name, node, s->hidden != 0 });
        },
        &out, &why);
    if (read != 0) throw cannot{ std::format("{}: {}", path, why.text) };
    std::ranges::sort(out.names, {}, [](const offered& o) { return std::tie(o.name, o.kept, o.node); });
    return out;
}

// The names an image offers, by name: what a new link finds, and what is kept.
struct by_name {
    std::map<std::string, std::string> found;                     // name -> node
    std::map<std::string, std::set<std::string>> kept;            // name -> nodes, as versions
};

by_name sorted_of(const image_facts& image) {
    by_name out;
    for (const auto& o : image.names)
        if (o.kept) out.kept[o.name].insert(node_of(o.node));
        else out.found.emplace(o.name, o.node);
    return out;
}

bool keeps(const by_name& image, const std::string& name, const std::string& node) {
    const auto it = image.kept.find(name);
    return it != image.kept.end() && it->second.contains(node);
}

std::vector<std::string> names_against(const names& n, const image_facts& image) {
    std::vector<std::string> out;
    const auto have = sorted_of(image);
    std::set<std::string> current;
    std::set<std::pair<std::string, std::string>> withdrawn;
    for (const auto& e : n.entries)
        if (e.current()) current.insert(e.name);
        else withdrawn.emplace(e.name, e.node());
    for (const auto& e : n.entries) {
        const auto found = have.found.find(e.name);
        if (e.current()) {
            if (found == have.found.end())
                out.push_back(std::format("{}: offered since {}, and the image does not have it", e.name, e.first));
            else if (found->second.empty())
                out.push_back(std::format("{}: offered since {}, and the image has it under no node", e.name, e.first));
            else if (node_of(found->second) != e.node())
                out.push_back(std::format("{}: offered since {}, and the image has it under {}", e.name, e.first, found->second));
            continue;
        }
        if (!keeps(have, e.name, e.node()))
            out.push_back(std::format("{}: withdrawn in {}, and the image does not answer what was built before: it keeps no {}@<LIB>_{}",
                                      e.name, e.withdrawn, e.name, e.node()));
        if (!current.contains(e.name) && found != have.found.end())
            out.push_back(std::format("{}: withdrawn in {}, and a new link still finds it", e.name, e.withdrawn));
    }
    std::set<std::string> any;
    for (const auto& e : n.entries) any.insert(e.name);
    for (const auto& o : image.names) {
        if (!o.kept && !any.contains(o.name))
            out.push_back(std::format("{}: the image offers it, and the ledger does not state it", o.name));
        if (o.kept && !withdrawn.contains({ o.name, node_of(o.node) }))
            out.push_back(std::format("{}@{}: the image keeps it, and the ledger states no withdrawal of it", o.name, o.node));
    }
    return out;
}

// What the library's image imports, within what the ledger allows it.
std::vector<std::string> requires_against(const ledger& l, const image_facts& image) {
    const auto file = l.file_of("requires");
    std::vector<std::string> out;
    if (file.empty() || !fs::exists(file)) return out;
    std::set<std::string> stated;
    for (const auto& s : statements(lines_of(file))) stated.insert(s.text);
    for (const auto& name : image.required)
        if (!stated.contains(name))
            out.push_back(std::format("{}: the image requires it, and {} does not state it", name, file.filename().string()));
    return out;
}

// --- against an earlier ledger ---------------------------------------------------

void names_since(const names& earlier, const names& now, std::vector<std::string>& out) {
    for (const auto& e : earlier.entries) {
        const entry* same = nullptr;
        const entry* named = nullptr;
        for (const auto& n : now.entries) {
            if (n.name != e.name) continue;
            named = &n;
            if (n.group == e.group && n.first == e.first) same = &n;
        }
        if (!named) out.push_back(std::format("{}: `{}' was removed", e.name, e.text()));
        else if (!same) out.push_back(std::format("{}: was `{}', and is `{}'", e.name, e.text(), named->text()));
        else if (!e.current() && (same->successor != e.successor || same->withdrawn != e.withdrawn))
            out.push_back(std::format("{}: was `{}', and is `{}'", e.name, e.text(), same->text()));
    }
}

// The first word that a list's line is known by: the type, the table, the macro.
// A type may be several words, followed by its size, its alignment and its
// fields, each `<field>@<offset>'.
std::string key_of(const std::string& list, const std::string& line) {
    auto w = words(line);
    if (!list.starts_with("layouts")) return w.front();
    while (!w.empty() && w.back().contains('@')) w.pop_back();
    return w.size() > 2 ? joined(w, w.size() - 2) : line;
}

// One list against the same file of an earlier ledger. `requires' only
// shrinks; of every other list a line stays as it was.
void list_since(const fs::path& earlier, const fs::path& now, std::vector<std::string>& out) {
    const auto list = earlier.filename().string();
    std::map<std::string, std::string> before, after;
    for (const auto& s : statements(lines_of(earlier))) before.emplace(key_of(list, s.text), s.text);
    if (fs::exists(now))
        for (const auto& s : statements(lines_of(now))) after.emplace(key_of(list, s.text), s.text);
    if (list.starts_with("requires")) {
        for (const auto& [key, line] : after)
            if (!before.contains(key)) out.push_back(std::format("{}: added to {}, where nothing is added within a major version", key, list));
        return;
    }
    for (const auto& [key, line] : before) {
        const auto it = after.find(key);
        if (it == after.end()) out.push_back(std::format("{}: `{}' was removed from {}", key, line, list));
        else if (it->second != line) out.push_back(std::format("{}: {} stated `{}', and states `{}'", key, list, line, it->second));
    }
}

std::vector<std::string> since(const ledger& earlier, const ledger& now) {
    std::vector<std::string> out;
    if (!earlier.directory || !now.directory) {
        names_since(names_of(earlier, false), names_of(now, false), out);
        return out;
    }
    std::set<std::string> files;
    for (const auto& f : fs::directory_iterator(earlier.where))
        if (f.path().extension() == ".txt") files.insert(f.path().filename().string());
    for (const auto& file : files) {
        const auto was = earlier.where / file, is = now.where / file;
        if (file == "names.txt" || file.starts_with("names-")) {
            if (fs::exists(is)) names_since(read_names(was), read_names(is), out);
            else out.push_back(std::format("{}: the file was removed", file));
        } else if (file.starts_with("layouts") || file.starts_with("tables") || file.starts_with("constants")
                   || file.starts_with("requires")) {
            list_since(was, is, out);
        }
    }
    return out;
}

// --- the command line ------------------------------------------------------------

struct command {
    std::string verb;
    std::vector<std::string> paths;
    std::map<std::string, std::string> values;
    std::set<std::string> flags;

    std::string value(const std::string& name) const {
        const auto it = values.find(name);
        return it == values.end() ? std::string() : it->second;
    }
};

constexpr std::string_view kUsage =
    "usage: okld abi list <image>\n"
    "       okld abi check <ledger> [<image>] [--since <earlier ledger>]\n"
    "       okld abi update <ledger> <image> --version <x.y.z> [--group <word>] [--per-arch]\n"
    "       okld abi exports <ledger> --library <LIB> [--open] [--arch <arch>]";

command command_of(const std::vector<std::string>& args) {
    static const std::map<std::string, std::pair<std::set<std::string>, std::set<std::string>>> takes = {
        { "list", { {}, {} } },
        { "check", { { "--since" }, {} } },
        { "update", { { "--version", "--group" }, { "--per-arch" } } },
        { "exports", { { "--library", "--arch" }, { "--open" } } },
    };
    command out;
    if (args.size() < 2 || !takes.contains(args[1])) throw cannot{ std::string(kUsage) };
    out.verb = args[1];
    const auto& [values, flags] = takes.at(out.verb);
    for (std::size_t i = 2; i < args.size(); ++i) {
        if (values.contains(args[i])) {
            if (i + 1 >= args.size()) throw cannot{ std::format("{} needs a value", args[i]) };
            out.values[args[i]] = args[i + 1];
            ++i;
        } else if (flags.contains(args[i])) {
            out.flags.insert(args[i]);
        } else if (args[i].starts_with("--")) {
            throw cannot{ std::format("`okld abi {}' takes no {}\n{}", out.verb, args[i], kUsage) };
        } else {
            out.paths.push_back(args[i]);
        }
    }
    return out;
}

int said(const std::vector<std::string>& sentences) {
    for (const auto& s : sentences) std::println("{}", s);
    return sentences.empty() ? 0 : 1;
}

// --- list ------------------------------------------------------------------------

int list(const command& c) {
    if (c.paths.size() != 1) throw cannot{ std::string(kUsage) };
    const auto image = image_at(c.paths[0]);
    std::println("# names");
    for (const auto& o : image.names)
        std::println("{}{}{}", o.name, o.node.empty() ? "" : o.kept ? "@" : "@@", o.node);
    std::println("# requires.txt");
    for (const auto& name : image.required) std::println("{}", name);
    return 0;
}

// --- check -----------------------------------------------------------------------

int check_ledger(const command& c) {
    if (c.paths.empty() || c.paths.size() > 2) throw cannot{ std::string(kUsage) };
    std::optional<image_facts> image;
    if (c.paths.size() == 2) image = image_at(c.paths[1]);
    const auto l = ledger_at(c.paths[0], image ? image->arch : "", false, false);
    const auto n = names_of(l, false);
    auto out = names_alone(n);
    if (image) {
        std::ranges::move(names_against(n, *image), std::back_inserter(out));
        std::ranges::move(requires_against(l, *image), std::back_inserter(out));
    }
    if (const auto earlier = c.value("--since"); !earlier.empty())
        std::ranges::move(since(ledger_at(earlier, l.arch, false, false), l), std::back_inserter(out));
    return said(out);
}

// --- update ----------------------------------------------------------------------

struct update_of {
    const image_facts& image;
    by_name have;
    version at;
    std::string group;
    bool first;                        // the ledger states no name yet
    std::vector<entry> added;
    std::vector<std::string> refused;

    std::string group_of(const std::string& name) const {
        return !group.empty() ? group : name.starts_with("_Z") ? "c++" : "c";
    }
    // The version a name under a node the ledger does not yet know is first
    // offered in: that of this update, which the node must be of. A ledger that
    // is begun from a library with earlier nodes takes each node's own.
    std::optional<std::string> first_of(const std::string& name, const std::string& node) {
        if (node.empty() || node_of(node) == at.node())
            return std::format("{}.{}.{}", at.major, at.minor, at.patch);
        const auto own = version_of(node_of(node) + ".0");
        if (first && own && *own < at) return node_of(node) + ".0";
        refused.push_back(std::format("{}: new under {}, and --version states {}.{}.{}", name, node, at.major, at.minor, at.patch));
        return std::nullopt;
    }
};

// What an offered name's line becomes: unchanged, or withdrawn in this version.
void update_offered(update_of& u, entry& e) {
    const auto found = u.have.found.find(e.name);
    const bool there = found != u.have.found.end();
    const auto now = std::format("{}.{}.{}", u.at.major, u.at.minor, u.at.patch);
    if (keeps(u.have, e.name, e.node())) {   // the definition of this line is kept for what was built before
        e.successor = there ? e.name : "-";
        e.withdrawn = now;
        if (!there) return;                  // else a second meaning, a new line
        if (const auto first = u.first_of(e.name, found->second)) u.added.push_back({ e.name, e.group, *first, "", "" });
    } else if (!there) {
        u.refused.push_back(std::format("{}: offered since {}, and the image does not have it: a name is not removed, "
                                        "and is withdrawn by keeping its definition as {}@<LIB>_{}",
                                        e.name, e.first, e.name, e.node()));
    } else if (!found->second.empty() && node_of(found->second) != e.node()) {
        u.refused.push_back(std::format("{}: offered since {}, and the image has it under {}", e.name, e.first, found->second));
    }
}

int update(const command& c) {
    const auto at = version_of(c.value("--version"));
    if (c.paths.size() != 2 || !at) throw cannot{ std::string(kUsage) };
    const auto image = image_at(c.paths[1]);
    const auto l = ledger_at(c.paths[0], image.arch, c.flags.contains("--per-arch"), true);
    auto n = names_of(l, true);
    const auto before = n.lines;
    if (const auto wrong = names_alone(n); !wrong.empty()) return said(wrong);
    update_of u{ image, sorted_of(image), *at, c.value("--group"), n.entries.empty(), {}, {} };
    for (const auto& e : n.entries)
        if (version_of(e.first)->major != at->major) {
            u.refused.push_back(std::format("{}: the ledger is of major version {}, and --version states {}: a new major "
                                            "version begins a ledger of its own", e.name, version_of(e.first)->major, at->major));
            return said(u.refused);
        }

    std::set<std::string> offered_names;
    std::set<std::pair<std::string, std::string>> withdrawn;
    for (auto& e : n.entries) {
        if (!e.current()) {
            withdrawn.emplace(e.name, e.node());
            if (!keeps(u.have, e.name, e.node()))
                u.refused.push_back(std::format("{}: withdrawn in {}, and the image keeps no {}@<LIB>_{}", e.name, e.withdrawn,
                                                e.name, e.node()));
            continue;
        }
        offered_names.insert(e.name);
        update_offered(u, e);
        if (!e.current()) {
            withdrawn.emplace(e.name, e.node());
            n.lines[e.line] += std::format(" {} {}", e.successor, e.withdrawn);
        }
    }
    for (const auto& [name, node] : u.have.found)
        if (!offered_names.contains(name))
            if (const auto first = u.first_of(name, node)) u.added.push_back({ name, u.group_of(name), *first, "", "" });
    // A definition kept that no line accounts for: what a library that is older
    // than its ledger already answers, and nothing a later one gains.
    for (const auto& [name, nodes] : u.have.kept)
        for (const auto& node : nodes) {
            if (withdrawn.contains({ name, node })) continue;
            const auto own = version_of(node + ".0");
            if (!u.first || !own) {
                u.refused.push_back(std::format("{}: the image keeps {}@<LIB>_{}, which the ledger never offered", name, name, node));
                continue;
            }
            u.added.push_back({ name, u.group_of(name), node + ".0", u.have.found.contains(name) ? name : "-",
                                std::format("{}.{}.{}", at->major, at->minor, at->patch) });
        }

    const auto requires_file = l.file_of("requires");
    const bool requires_new = !requires_file.empty() && !fs::exists(requires_file);
    if (!requires_new)
        for (auto& s : requires_against(l, image))
            u.refused.push_back(s + ": within a major version nothing is added to it");
    if (!u.refused.empty()) return said(u.refused);

    std::error_code ec;
    if (l.directory) fs::create_directories(l.where, ec);
    if (n.lines.empty())
        n.lines.push_back("# The names of an interface (openkal-image, docs/abi.md): <name> <group> <first> [<successor> <withdrawn>]");
    std::ranges::sort(u.added, {}, [](const entry& e) { return std::tie(e.name, e.first); });
    for (const auto& e : u.added) n.lines.push_back(e.text());
    // An unchanged library changes nothing, byte for byte.
    if (n.lines != before || !fs::exists(n.file)) put_lines(n.file, n.lines);
    if (requires_new) put_lines(requires_file, { image.required.begin(), image.required.end() });
    return 0;
}

// --- exports ---------------------------------------------------------------------

int exports(const command& c) {
    const auto library = c.value("--library");
    if (c.paths.size() != 1 || library.empty()) throw cannot{ std::string(kUsage) };
    const auto l = ledger_at(c.paths[0], c.value("--arch"), false, false);
    const auto n = names_of(l, false);
    if (const auto wrong = names_alone(n); !wrong.empty()) return said(wrong);

    std::map<std::pair<unsigned, unsigned>, std::set<std::string>> nodes;   // each with the names it offers
    std::set<std::pair<unsigned, unsigned>> kept;                           // nodes a kept definition is of
    for (const auto& e : n.entries) {
        const auto v = *version_of(e.first);
        auto& offered_under = nodes[{ v.major, v.minor }];
        if (e.current()) offered_under.insert(e.name);
        else kept.insert({ v.major, v.minor });
    }
    // ld.lld applies a node's `local: *' to the definitions kept at that node
    // as well, so the line is in the last node that keeps none, else in a node
    // of its own.
    std::optional<std::pair<unsigned, unsigned>> local;
    for (const auto& [v, under] : nodes)
        if (!kept.contains(v)) local = v;

    const bool open = c.flags.contains("--open");
    std::println("/* Written by `okld abi exports' from the ledger{}. */",
                 open ? ": the nodes alone, for the link `okld abi update' reads" : "");
    std::string previous;
    for (const auto& [v, under] : nodes) {
        const auto node = std::format("{}_{}.{}", library, v.first, v.second);
        std::println("{} {{", node);
        if (!open && !under.empty()) {
            std::println("  global:");
            for (const auto& name : under)
                if (name.find_first_of("*?[") == std::string::npos) std::println("    {};", name);
                else std::println("    \"{}\";", name);
        }
        if (!open && local == v) std::println("  local:\n    *;");
        std::println("}}{}{};", previous.empty() ? "" : " ", previous);
        previous = node;
    }
    if (!open && !local) std::println("{}_local {{\n  local:\n    *;\n}}{}{};", library, previous.empty() ? "" : " ", previous);
    return 0;
}

int run(const std::vector<std::string>& args) {
    try {
        const auto c = command_of(args);
        return c.verb == "list" ? list(c) : c.verb == "check" ? check_ledger(c) : c.verb == "update" ? update(c) : exports(c);
    } catch (const cannot& e) {
        std::println(std::cerr, "okld: {}", e.why);
    } catch (const fs::filesystem_error& e) {
        std::println(std::cerr, "okld: {}", e.what());
    }
    return 2;
}

}  // namespace abi

// What a library's image offers a program, read by libokld: its functions, and its
// objects with the bytes the file holds of them.
export module openkal.interface.image;

import std;

export namespace okb {

struct offered {
    bool function = false;
    std::size_t size = 0;
    std::string bytes;                  // an object's, where the file holds them all
    bool moved = false;                 // an address of the image is among them
    std::optional<std::string> text;    // of an object that is the address of a text: the text
};

struct image {
    std::string name;                   // the file's
    std::map<std::string, offered> offers;
    std::set<std::string> asks;         // what it imports
};

std::expected<image, std::string> image_of(const std::filesystem::path& file);

}  // namespace okb

module :private;

import openkal.ld;

namespace okb {
namespace {

struct pass {
    image out;
    std::map<okld_u64, std::string> objects;        // the first address of each object -> its name
    std::map<okld_u64, okld_u64> addresses;         // the words that take an address of the image
};

std::optional<std::string> text_at(const std::string& file, okld_u64 address) {
    okld_size left = 0;
    const auto* at = okld_bytes_at(file.data(), file.size(), address, &left);
    if (!at) return std::nullopt;
    const std::string_view held(reinterpret_cast<const char*>(at), left);
    const auto end = held.find('\0');
    return end == std::string_view::npos ? std::nullopt : std::optional(std::string(held.substr(0, end)));
}

}  // namespace

std::expected<image, std::string> image_of(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return std::unexpected(std::format("{} cannot be read", file.generic_string()));
    const std::string bytes{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    pass p;
    p.out.name = file.filename().generic_string();
    okld_why why{};
    const auto refused = [&] { return std::unexpected(std::format("{}: {}", p.out.name, why.text)); };
    const int read = okld_dynamic_symbols(bytes.data(), bytes.size(), [](const okld_symbol_entry* s, void* c) {
        auto& into = *static_cast<pass*>(c);
        if (!s->defined) { into.out.asks.insert(s->name); return; }
        if (s->hidden) return;
        offered o;
        o.function = s->kind != okld::symbol_object;
        o.size = s->size;
        if (s->data) o.bytes.assign(reinterpret_cast<const char*>(s->data), s->size);
        if (!o.function) into.objects.emplace(s->value, s->name);
        into.out.offers.emplace(s->name, std::move(o));
    }, &p, &why);
    if (read != 0) return refused();
    const int moved = okld_relocations(bytes.data(), bytes.size(), [](const okld_relocation_entry* e, void* c) {
        static_cast<pass*>(c)->addresses.emplace(e->address, e->symbol ? 0 : e->addend);
    }, &p, &why);
    if (moved != 0) return refused();
    for (const auto& [address, name] : p.objects) {
        auto& o = p.out.offers[name];
        const auto word = p.addresses.lower_bound(address);
        if (word == p.addresses.end() || word->first >= address + o.size) continue;
        o.moved = true;
        if (o.size == 8 && word->second) o.text = text_at(bytes, word->second);
    }
    return std::move(p.out);
}

}  // namespace okb

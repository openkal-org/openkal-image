// The names and the relocations of an image (okld.h), over images written here
// byte by byte: two nodes with a definition kept for images linked before
// (name@NODE), a virtual table under packed relative relocations, and the same
// image with one offset or count wrong at a time, which is an error each time
// and never a shorter list.
#include <cstring>
#include <string>
#include <vector>
#include <okld.h>

import mcpplibs.mtest;

using namespace mcpplibs::mtest;

namespace {

using u16 = unsigned short;
using u32 = unsigned int;
using u64 = unsigned long long;

// Where each part of the image lies; the file is mapped at address 0.
enum : u64 {
    at_phdr = 64,
    at_dynamic = 0x100,
    at_strings = 0x300,
    at_symbols = 0x400,
    at_hash = 0x500,
    at_versym = 0x580,
    at_verdef = 0x600,
    at_rela = 0x700,
    at_relr = 0x780,
    at_table = 0x800,
    whole = 0x900,
};

struct image {
    std::vector<unsigned char> bytes = std::vector<unsigned char>(whole, 0);
    u64 dynamic_count = 0;
    std::string strings = std::string(1, '\0');

    void put16(u64 at, u16 v) { std::memcpy(&bytes[at], &v, 2); }
    void put32(u64 at, u32 v) { std::memcpy(&bytes[at], &v, 4); }
    void put64(u64 at, u64 v) { std::memcpy(&bytes[at], &v, 8); }
    void dynamic(u64 tag, u64 value) {
        put64(at_dynamic + dynamic_count * 16, tag);
        put64(at_dynamic + dynamic_count * 16 + 8, value);
        ++dynamic_count;
    }
    u32 string(const char* s) {
        const auto at = static_cast<u32>(strings.size());
        strings += s;
        strings += '\0';
        return at;
    }
    void symbol(u32 index, const char* name, unsigned bind, unsigned type, u16 section, u64 value, u64 size) {
        const u64 at = at_symbols + index * 24;
        put32(at, string(name));
        bytes[at + 4] = static_cast<unsigned char>(bind << 4 | type);
        put16(at + 6, section);
        put64(at + 8, value);
        put64(at + 16, size);
    }
    // The dynamic entry of a tag, to make one wrong.
    void set(u64 tag, u64 value) {
        for (u64 k = 0; k < dynamic_count; ++k) {
            u64 t = 0;
            std::memcpy(&t, &bytes[at_dynamic + k * 16], 8);
            if (t == tag) put64(at_dynamic + k * 16 + 8, value);
        }
    }
};

// Names: a local one; `f' at LIB_1.1 and, for images linked before, at LIB_1.0;
// `_ZTV1C', a table of four words at LIB_1.0; `kal_exit' of another; `w', weak.
image made() {
    image m;
    auto& b = m.bytes;
    std::memcpy(&b[0], "\x7f" "ELF\x02\x01\x01", 7);
    m.put16(16, 3);                     // ET_DYN
    m.put16(18, 62);                    // x86_64
    m.put32(20, 1);
    m.put64(32, at_phdr);
    m.put16(52, 64);
    m.put16(54, 56);
    m.put16(56, 2);
    m.put32(at_phdr, 1);                // PT_LOAD, the whole file at 0
    m.put64(at_phdr + 32, whole);
    m.put64(at_phdr + 40, whole);
    m.put32(at_phdr + 56, 2);           // PT_DYNAMIC
    m.put64(at_phdr + 56 + 8, at_dynamic);
    m.put64(at_phdr + 56 + 16, at_dynamic);
    m.put64(at_phdr + 56 + 32, 0x200);

    m.symbol(1, "hidden_in_the_file", 0, 2, 1, 0x10, 4);
    m.symbol(2, "f", 1, 2, 1, 0x20, 4);
    m.symbol(3, "f", 1, 2, 1, 0x30, 4);
    m.symbol(4, "_ZTV1C", 1, 1, 1, at_table, 32);
    m.symbol(5, "kal_exit", 1, 0, 0, 0, 0);
    m.symbol(6, "w", 2, 0, 0, 0, 0);
    const u32 symbols = 7;

    m.put32(at_hash, 1);                // one bucket, a chain for each name
    m.put32(at_hash + 4, symbols);

    const u16 versions[symbols] = { 0, 0, 3, 0x8002, 2, 1, 1 };
    for (u32 k = 0; k < symbols; ++k) m.put16(at_versym + 2 * k, versions[k]);

    // The image's own name (1), then LIB_1.0 (2) and LIB_1.1 (3).
    const char* nodes[] = { "libx.okso", "LIB_1.0", "LIB_1.1" };
    for (u32 k = 0; k < 3; ++k) {
        const u64 at = at_verdef + k * 28;
        m.put16(at, 1);
        m.put16(at + 2, k == 0 ? 1 : 0);
        m.put16(at + 4, static_cast<u16>(k + 1));
        m.put16(at + 6, 1);
        m.put32(at + 12, 20);           // to its name
        m.put32(at + 16, k == 2 ? 0 : 28);
        m.put32(at + 20, m.string(nodes[k]));
    }

    // RELA: one of a name, one relative.
    m.put64(at_rela, at_table + 24);
    m.put64(at_rela + 8, (5ull << 32) | 1);      // R_X86_64_64 of kal_exit
    m.put64(at_rela + 16, 8);
    m.put64(at_rela + 24, at_table + 32);
    m.put64(at_rela + 32, 8);                    // R_X86_64_RELATIVE
    m.put64(at_rela + 40, 0x20);

    // RELR: the table's second word by its address, the third by a bit.
    m.put64(at_relr, at_table + 8);
    m.put64(at_relr + 8, 0b11);
    m.put64(at_table + 0, 0);
    m.put64(at_table + 8, 0x20);
    m.put64(at_table + 16, 0x30);

    std::memcpy(&b[at_strings], m.strings.data(), m.strings.size());
    m.dynamic(4, at_hash);
    m.dynamic(5, at_strings);
    m.dynamic(10, m.strings.size());
    m.dynamic(6, at_symbols);
    m.dynamic(7, at_rela);
    m.dynamic(8, 48);
    m.dynamic(35, 16);
    m.dynamic(36, at_relr);
    m.dynamic(0x6ffffff0, at_versym);
    m.dynamic(0x6ffffffc, at_verdef);
    m.dynamic(0x6ffffffd, 3);
    m.dynamic(0, 0);
    return m;
}

struct answer {
    int status = 0;
    std::string said, why;
};

answer names(const std::vector<unsigned char>& b) {
    answer a;
    okld_why why{};
    a.status = okld_dynamic_symbols(
        b.data(), b.size(),
        [](const okld_symbol_entry* e, void* ctx) {
            auto& out = *static_cast<std::string*>(ctx);
            out += e->name;
            if (e->version) out += std::string(e->hidden ? "@" : e->defined ? "@@" : " of ") + e->version;
            out += e->defined ? "" : " undefined";
            out += e->weak ? " weak" : "";
            out += e->kind == OKLD_SYMBOL_OBJECT ? " object " + std::to_string(e->size) + (e->data ? " held" : "") : "";
            out += ";";
        },
        &a.said, &why);
    a.why = why.text;
    return a;
}

answer relocations(const std::vector<unsigned char>& b) {
    answer a;
    okld_why why{};
    a.status = okld_relocations(
        b.data(), b.size(),
        [](const okld_relocation_entry* e, void* ctx) {
            auto& out = *static_cast<std::string*>(ctx);
            out += std::to_string(e->address) + (e->symbol ? std::string(" ") + e->symbol + "+" : " base+")
                   + std::to_string(e->addend) + ";";
        },
        &a.said, &why);
    a.why = why.text;
    return a;
}

void check(bool held, const std::string& what) { expect(held) << what; }

UTest names_of_an_image{"names of an image", [] {
    const auto m = made();
    const auto n = names(m.bytes);
    check(n.status == 0, "the names are read: " + n.why);
    check(n.said == "f@@LIB_1.1;f@LIB_1.0;_ZTV1C@@LIB_1.0 object 32 held;kal_exit undefined;w undefined weak;",
          "two nodes, a definition kept at the first, no local name: " + n.said);
}};

UTest relocations_of_an_image{"relocations of an image", [] {
    const auto m = made();
    const auto r = relocations(m.bytes);
    check(r.status == 0, "the relocations are read: " + r.why);
    check(r.said == "2072 kal_exit+8;2080 base+32;2056 base+32;2064 base+48;",
          "RELA's and the packed ones, with the words of the latter: " + r.said);
}};

UTest a_wrong_offset_is_an_error{"a wrong offset or count of an image is an error", [] {
    struct wrong {
        const char* what;
        void (*make)(image&);
        bool names, relocations;
    };
    const wrong each[] = {
        { "a count of names beyond the file", [](image& m) { m.put32(at_hash + 4, 1u << 30); }, true, true },
        { "a table of names beyond the file", [](image& m) { m.set(6, 1ull << 40); }, true, true },
        { "a dynamic table beyond the file", [](image& m) { m.put64(at_phdr + 56 + 8, 1ull << 40); }, true, true },
        { "a name beyond the strings", [](image& m) { m.put32(at_symbols + 5 * 24, 0xfffff); }, true, true },
        { "versions beyond the file", [](image& m) { m.set(0x6ffffff0, whole - 2); }, true, false },
        { "more nodes stated than there are", [](image& m) { m.set(0x6ffffffd, 4); }, true, false },
        { "a node's name beyond the strings", [](image& m) { m.put32(at_verdef + 20, 0xfffff); }, true, false },
        { "a version no node carries", [](image& m) { m.put16(at_versym + 4, 9); }, true, false },
        { "relocations longer than the file", [](image& m) { m.set(8, 24ull << 32); }, false, true },
        { "a size that is no number of relocations", [](image& m) { m.set(8, 47); }, false, true },
        { "a relocation of a name beyond the table", [](image& m) { m.put64(at_rela + 8, (70ull << 32) | 1); }, false, true },
        { "a relocation of a type no image has", [](image& m) { m.put64(at_rela + 8, (5ull << 32) | 5); }, false, true },
        { "packed relocations beyond the file", [](image& m) { m.set(36, 1ull << 40); }, false, true },
        { "a packed relocation of no word", [](image& m) { m.put64(at_relr, 1ull << 40); }, false, true },
    };
    for (const auto& w : each) {
        auto m = made();
        w.make(m);
        const auto n = names(m.bytes);
        const auto r = relocations(m.bytes);
        check(!w.names || (n.status < 0 && !n.why.empty()), std::string("the names: ") + w.what);
        check(!w.relocations || (r.status < 0 && !r.why.empty()), std::string("the relocations: ") + w.what);
    }
    const auto m = made();
    for (u64 length : { u64{0}, u64{40}, u64{at_dynamic}, u64{at_symbols + 30} }) {
        const std::vector<unsigned char> cut(m.bytes.begin(), m.bytes.begin() + static_cast<long>(length));
        check(names(cut).status < 0, "the names of " + std::to_string(length) + " bytes");
        check(relocations(cut).status < 0, "the relocations of " + std::to_string(length) + " bytes");
    }
}};

// The same image whose hash is GNU's and covers none of its names: one empty bucket, and the
// first hashed name stated as the one after the null symbol, as GNU ld states it for an image
// that exports nothing.
enum : u64 { at_gnu_hash = 0x880 };

image covering_none() {
    auto m = made();
    m.put32(at_gnu_hash, 1);            // buckets
    m.put32(at_gnu_hash + 4, 1);        // the first hashed name
    m.put32(at_gnu_hash + 8, 1);        // words of the filter
    for (u64 k = 0; k < m.dynamic_count; ++k) {
        u64 tag = 0;
        std::memcpy(&tag, &m.bytes[at_dynamic + k * 16], 8);
        if (tag == 4) {
            m.put64(at_dynamic + k * 16, 0x6ffffef5);
            m.put64(at_dynamic + k * 16 + 8, at_gnu_hash);
        }
    }
    return m;
}

UTest names_beyond_an_empty_gnu_hash{"a GNU hash that covers no name says nothing of their number", [] {
    auto m = covering_none();
    const auto r = relocations(m.bytes);
    check(r.status == 0 && r.said == "2072 kal_exit+8;2080 base+32;2056 base+32;2064 base+48;",
          "the number is one more than the largest a relocation names: " + r.why + r.said);
    // `w', the last, is named by no relocation: without a section table it is not counted.
    auto n = names(m.bytes);
    check(n.status == 0 && n.said == "f@@LIB_1.1;f@LIB_1.0;_ZTV1C@@LIB_1.0 object 32 held;kal_exit undefined;",
          "and the names up to it: " + n.why + n.said);
    // With a section table, the header of the dynamic symbols says the number.
    m.put64(40, 0x8c0);
    m.put16(58, 64);
    m.put16(60, 1);
    m.put32(0x8c0 + 4, 11);             // SHT_DYNSYM
    m.put64(0x8c0 + 16, at_symbols);
    m.put64(0x8c0 + 32, 7 * 24);
    n = names(m.bytes);
    check(n.status == 0 && n.said == "f@@LIB_1.1;f@LIB_1.0;_ZTV1C@@LIB_1.0 object 32 held;kal_exit undefined;w undefined weak;",
          "or the number its section header states: " + n.why + n.said);
    std::vector<std::string> imported;
    okld_imports(m.bytes.data(), m.bytes.size(),
                 [](const char* name, void* c) { static_cast<std::vector<std::string>*>(c)->push_back(name); }, &imported);
    check(imported == std::vector<std::string>{ "kal_exit", "w" }, "which its imports are counted by too");
}};

UTest numbers_and_types{"a name's and a relocation's numbers, as the image states them", [] {
    const auto m = made();
    std::string said;
    okld_why why{};
    int status = okld_dynamic_symbols(
        m.bytes.data(), m.bytes.size(),
        [](const okld_symbol_entry* e, void* c) {
            *static_cast<std::string*>(c) += std::to_string(e->number) + " " + std::to_string(e->type) + " "
                + std::to_string(e->binding) + " " + std::to_string(e->other) + " " + std::to_string(e->section) + " "
                + e->name + ";";
        },
        &said, &why);
    check(status == 0 && said == "2 2 1 0 1 f;3 2 1 0 1 f;4 1 1 0 1 _ZTV1C;5 0 1 0 0 kal_exit;6 0 2 0 0 w;",
          "number, type, binding, other and section: " + said);
    said.clear();
    status = okld_relocations(
        m.bytes.data(), m.bytes.size(),
        [](const okld_relocation_entry* e, void* c) {
            *static_cast<std::string*>(c) += std::to_string(e->number) + " " + std::to_string(e->type) + ";";
        },
        &said, &why);
    check(status == 0 && said == "5 1;0 8;0 8;0 8;", "of the symbol and of the relocation, a packed one relative: " + said);
}};

// What the headers state.
std::string segments_of(const std::vector<unsigned char>& b, int& status) {
    std::string said;
    okld_why why{};
    status = okld_segments(
        b.data(), b.size(),
        [](const okld_segment_entry* e, void* c) {
            *static_cast<std::string*>(c) += std::to_string(e->type) + " " + std::to_string(e->flags) + " "
                + std::to_string(e->address) + " " + std::to_string(e->offset) + " " + std::to_string(e->file_size) + " "
                + std::to_string(e->memory_size) + ";";
        },
        &said, &why);
    return status == 0 ? said : std::string(why.text);
}

std::string dynamic_of(const std::vector<unsigned char>& b, int& status) {
    std::string said;
    okld_why why{};
    status = okld_dynamic_entries(
        b.data(), b.size(),
        [](const okld_dynamic_entry* e, void* c) {
            *static_cast<std::string*>(c) += std::to_string(e->tag) + " " + std::to_string(e->value) + " @"
                + std::to_string(e->address) + (e->text ? std::string(" ") + e->text : "") + ";";
        },
        &said, &why);
    return status == 0 ? said : std::string(why.text);
}

UTest what_the_headers_state{"the segments and the dynamic entries of an image", [] {
    auto m = made();
    m.put32(at_phdr + 4, 5);
    m.put64(at_phdr + 48, 65536);
    int status = 0;
    const auto s = segments_of(m.bytes, status);
    check(status == 0 && s == "1 5 0 0 2304 2304;2 0 256 256 512 0;", "each program header: " + s);
    // A needed image and the image's own name, before the end of the table.
    --m.dynamic_count;
    const u32 needed = m.string("libn.okso"), own = m.string("libx.okso");
    std::memcpy(&m.bytes[at_strings], m.strings.data(), m.strings.size());
    m.set(10, m.strings.size());
    m.dynamic(1, needed);
    m.dynamic(14, own);
    m.dynamic(0, 0);
    const auto d = dynamic_of(m.bytes, status);
    const auto first = std::string("4 1280 @264;5 768 @280;");
    const auto last = std::string("1 ") + std::to_string(needed) + " @440 libn.okso;14 " + std::to_string(own) + " @456 libx.okso;";
    check(status == 0 && d.starts_with(first) && d.ends_with(last), "each entry, where its value stands, and its name: " + d);

    auto bad = m;
    bad.put64(at_phdr + 32, 1ull << 40);
    check(segments_of(bad.bytes, status).find("beyond the file") != std::string::npos && status < 0,
          "a segment beyond the file is an error");
    bad = m;
    bad.set(14, 1ull << 30);
    dynamic_of(bad.bytes, status);
    check(status < 0, "a name beyond the strings is an error");
    bad = m;
    bad.put64(at_phdr + 56 + 8, 1ull << 40);
    dynamic_of(bad.bytes, status);
    check(status < 0, "a dynamic table beyond the file is an error");
}};

}  // namespace

// What `okld debug-split' takes from an image (okld.h), over an image of each
// class written here: the sixty-four bit one, and i386's, whose header, program
// headers and section headers lay the same fields elsewhere.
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

enum : u64 {
    at_phdr = 64, at_note = 0x100, at_dynsym = 0x120, at_text = 0x140, segments_end = 0x200,
    at_debug = 0x200, at_symtab = 0x240, at_names = 0x280, at_sections = 0x300, whole = 0x500
};

// The names of the sections, and where each begins among them.
constexpr char names[] = "\0.dynsym\0.text\0.debug_info\0.symtab\0.shstrtab";
enum : u32 { n_dynsym = 1, n_text = 9, n_debug = 15, n_symtab = 27, n_names = 35 };

// What the image keeps: its segments, the names of its sections, and a table of
// the first section, the two a program reads, and the names.
constexpr u64 table_at = (segments_end + sizeof(names) + 7) & ~u64{7};

struct image {
    bool wide;
    std::vector<unsigned char> bytes = std::vector<unsigned char>(whole, 0);
    void put16(u64 at, u16 v) { std::memcpy(&bytes[at], &v, 2); }
    void put32(u64 at, u32 v) { std::memcpy(&bytes[at], &v, 4); }
    void put64(u64 at, u64 v) { std::memcpy(&bytes[at], &v, 8); }
    u64 entry() const { return wide ? 64 : 40; }
    // A section header: its name, type, flags (2: a program reads it), where it
    // lies and its size.
    void section(u64 table, unsigned i, u32 name, u32 type, u32 flags, u64 offset, u64 size) {
        const u64 at = table + i * entry();
        put32(at, name);
        put32(at + 4, type);
        if (wide) {
            put64(at + 8, flags); put64(at + 16, flags ? offset : 0); put64(at + 24, offset); put64(at + 32, size);
            put64(at + 48, 1);
        } else {
            put32(at + 8, flags); put32(at + 12, flags ? static_cast<u32>(offset) : 0);
            put32(at + 16, static_cast<u32>(offset)); put32(at + 20, static_cast<u32>(size));
            put32(at + 32, 1);
        }
    }
    void header(u64 table, u16 count, u16 names_index) {
        if (wide) { put64(40, table); put16(60, count); put16(62, names_index); }
        else      { put32(32, static_cast<u32>(table)); put16(48, count); put16(50, names_index); }
    }
    u64 sections_offset() const { u64 v = 0; std::memcpy(&v, &bytes[wide ? 40 : 32], wide ? 8 : 4); return v; }
};

// A PT_LOAD of the first 0x200 bytes, a PT_NOTE with a build-id of four bytes
// inside it, two sections inside it that a program reads, and after it what a
// debugger alone reads, the sections' names and their table.
image made(bool wide) {
    image m{ wide };
    std::memcpy(&m.bytes[0], wide ? "\x7f" "ELF\x02\x01\x01" : "\x7f" "ELF\x01\x01\x01", 7);
    m.put16(16, 3);                                      // ET_DYN
    m.put16(18, wide ? 62 : 3);                          // x86_64, i386
    m.put32(20, 1);
    if (wide) {
        m.put64(32, at_phdr);
        m.put16(54, 56); m.put16(56, 2); m.put16(58, 64);
        m.put32(at_phdr, 1);
        m.put64(at_phdr + 32, segments_end);
        m.put32(at_phdr + 56, 4);                        // PT_NOTE
        m.put64(at_phdr + 56 + 8, at_note);
        m.put64(at_phdr + 56 + 32, 20);
    } else {
        m.put32(28, at_phdr);
        m.put16(42, 32); m.put16(44, 2); m.put16(46, 40);
        m.put32(at_phdr, 1);
        m.put32(at_phdr + 16, segments_end);
        m.put32(at_phdr + 32, 4);                        // PT_NOTE
        m.put32(at_phdr + 32 + 4, at_note);
        m.put32(at_phdr + 32 + 16, 20);
    }
    m.put32(at_note, 4);
    m.put32(at_note + 4, 4);
    m.put32(at_note + 8, 3);                             // NT_GNU_BUILD_ID
    std::memcpy(&m.bytes[at_note + 12], "GNU", 4);
    std::memcpy(&m.bytes[at_note + 16], "\xde\xad\xbe\xef", 4);
    std::memset(&m.bytes[at_text], 0x90, 16);
    std::memset(&m.bytes[at_debug], 0x5a, 0x80);
    std::memcpy(&m.bytes[at_names], names, sizeof names);
    m.header(at_sections, 6, 5);
    m.section(at_sections, 1, n_dynsym, 11, 2, at_dynsym, 0x20);
    m.section(at_sections, 2, n_text, 1, 2, at_text, 0x40);
    m.section(at_sections, 3, n_debug, 1, 0, at_debug, 0x40);
    m.section(at_sections, 4, n_symtab, 2, 0, at_symtab, 0x40);
    m.section(at_sections, 5, n_names, 3, 0, at_names, sizeof names);
    return m;
}

// The same image with what a debugger alone reads taken from it.
image kept(bool wide) {
    const image from = made(wide);
    image m{ wide };
    m.bytes.assign(from.bytes.begin(), from.bytes.begin() + segments_end);
    m.bytes.resize(table_at + 4 * m.entry(), 0);
    std::memcpy(&m.bytes[segments_end], names, sizeof names);
    m.header(table_at, 4, 3);
    m.section(table_at, 1, n_dynsym, 11, 2, at_dynsym, 0x20);
    m.section(table_at, 2, n_text, 1, 2, at_text, 0x40);
    m.section(table_at, 3, n_names, 3, 0, segments_end, sizeof names);
    return m;
}

void check(bool held, const std::string& what) { expect(held) << what; }

UTest split_of_an_image{"the parts of an image a debugger's split takes", [] {
    for (const bool wide : { true, false }) {
        const std::string kind = wide ? "x86_64: " : "i386: ";
        const auto m = made(wide);
        okld_why why{};
        const unsigned char* id = nullptr;
        u32 n = 0;
        check(okld_build_id(m.bytes.data(), m.bytes.size(), &id, &n, &why) == 0 && n == 4 && std::memcmp(id, "\xde\xad\xbe\xef", 4) == 0,
              kind + "its build-id: " + why.text);
        const auto expected = kept(wide);
        const auto need = okld_strip_sections(m.bytes.data(), m.bytes.size(), nullptr, 0, &why);
        check(need == expected.bytes.size(), kind + "it keeps " + std::to_string(expected.bytes.size()) + " bytes, not " + std::to_string(need) + ": " + why.text);
        std::vector<unsigned char> out(need, 0xcc);
        check(okld_strip_sections(m.bytes.data(), m.bytes.size(), out.data(), need - 1, &why) == need && out[0] == 0xcc,
              kind + "nothing is written where it does not fit");
        okld_strip_sections(m.bytes.data(), m.bytes.size(), out.data(), out.size(), &why);
        check(out == expected.bytes, kind + "its segments, and the table of the sections within them");
        check(okld_build_id(out.data(), out.size(), &id, &n, &why) == 0 && n == 4, kind + "what is kept has its build-id");
        check(okld_strip_sections(out.data(), out.size(), nullptr, 0, &why) == 0 && std::string(why.text).find("split already") != std::string::npos,
              kind + "a second time is refused: " + why.text);
        auto none = made(wide);
        none.header(0, 0, 0);
        check(okld_strip_sections(none.bytes.data(), none.bytes.size(), nullptr, 0, &why) == 0 && std::string(why.text).find("split already") != std::string::npos,
              kind + "an image with no section table is split already: " + why.text);

        auto beyond = made(wide);
        if (wide) beyond.put64(at_phdr + 32, 1ull << 40);
        else      beyond.put32(at_phdr + 16, 1u << 30);
        check(okld_strip_sections(beyond.bytes.data(), beyond.bytes.size(), nullptr, 0, &why) == 0, kind + "a segment beyond the file is an error");
        auto read = made(wide);
        read.section(at_sections, 2, n_text, 1, 2, at_debug, 0x40);
        check(okld_strip_sections(read.bytes.data(), read.bytes.size(), nullptr, 0, &why) == 0 && why.text[0],
              kind + "a section a program reads outside the segments is an error");
        auto table = made(wide);
        table.header(whole - 8, 6, 5);
        check(okld_strip_sections(table.bytes.data(), table.bytes.size(), nullptr, 0, &why) == 0 && why.text[0],
              kind + "a section table beyond the file is an error");
        auto without = made(wide);
        without.put32(at_note + 8, 1);
        check(okld_build_id(without.bytes.data(), without.bytes.size(), &id, &n, &why) < 0 && why.text[0], kind + "no build-id is said");
        check(okld_strip_sections(without.bytes.data(), 40, nullptr, 0, &why) == 0, kind + "forty bytes are no image");
    }
}};

}  // namespace

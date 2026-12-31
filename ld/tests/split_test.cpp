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

// AN IMAGE A PLACEMENT CAN BE WRITTEN INTO, and that `okld check' accepts: a
// read-only and a writable segment aligned to 64 KiB, a dynamic table with one
// relative relocation, the requirements note, an empty placement note and a
// build-id, and after the segments what a debugger alone reads.
enum : u64 {
    p_notes = 0x140, p_text = 0x280, p_rela = 0x2c0, p_data = 0x300, p_word = 0x338,
    p_segments = 0x340, p_names = 0x3c0, p_sections = 0x400, p_whole = 0x540, p_high = 0x10000
};

image placeable(bool wide) {
    image m{ wide };
    m.bytes.assign(p_whole, 0);
    std::memcpy(&m.bytes[0], wide ? "\x7f" "ELF\x02\x01\x01" : "\x7f" "ELF\x01\x01\x01", 7);
    m.put16(16, 3);
    m.put16(18, wide ? 62 : 3);
    m.put32(20, 1);
    const u64 ph = 64, each = wide ? 56 : 32;
    if (wide) { m.put64(32, ph); m.put16(54, 56); m.put16(56, 4); m.put16(58, 64); }
    else      { m.put32(28, ph); m.put16(42, 32); m.put16(44, 4); m.put16(46, 40); }
    auto segment = [&](unsigned i, u32 type, u32 flags, u64 offset, u64 address, u64 filesz, u64 memsz, u64 align) {
        const u64 at = ph + i * each;
        m.put32(at, type);
        if (wide) {
            m.put32(at + 4, flags); m.put64(at + 8, offset); m.put64(at + 16, address);
            m.put64(at + 32, filesz); m.put64(at + 40, memsz); m.put64(at + 48, align);
        } else {
            m.put32(at + 4, static_cast<u32>(offset)); m.put32(at + 8, static_cast<u32>(address));
            m.put32(at + 16, static_cast<u32>(filesz)); m.put32(at + 20, static_cast<u32>(memsz));
            m.put32(at + 24, flags); m.put32(at + 28, static_cast<u32>(align));
        }
    };
    const u64 dynamic = 3 * (wide ? 16 : 8);
    segment(0, 1, 5, 0, 0, p_data, p_data, 65536);                                   // read, execute
    segment(1, 1, 6, p_data, p_high + p_data, p_segments - p_data, 0x80, 65536);     // read, write
    segment(2, 2, 6, p_data, p_high + p_data, dynamic, dynamic, 8);                  // PT_DYNAMIC
    segment(3, 4, 4, p_notes, p_notes, 36 + 228 + 20, 36 + 228 + 20, 4);             // PT_NOTE
    u64 at = p_notes;
    auto note = [&](const char* owner, u32 namesz, u32 type, u32 descsz) {
        m.put32(at, namesz); m.put32(at + 4, descsz); m.put32(at + 8, type);
        std::memcpy(&m.bytes[at + 12], owner, namesz);
        const u64 desc = at + 12 + ((namesz + 3) & ~3u);
        at = desc + descsz;
        return desc;
    };
    const u64 requirements = note("OPENKAL", 8, 1, 16);
    m.put32(requirements, 1); m.put32(requirements + 4, 1);                          // format 1.1
    note("OPENKAL", 8, 3, 16 + 8 * 24);                                             // the placement, empty
    std::memcpy(&m.bytes[note("GNU", 4, 3, 4)], "\xde\xad\xbe\xef", 4);
    std::memset(&m.bytes[p_text], 0x90, 16);
    // One relative relocation of the word in the writable segment.
    if (wide) {
        m.put64(p_rela, p_high + p_word); m.put64(p_rela + 8, 8); m.put64(p_rela + 16, p_text);
        m.put64(p_data, 7);  m.put64(p_data + 8, p_rela);
        m.put64(p_data + 16, 8); m.put64(p_data + 24, 24);
    } else {
        m.put32(p_rela, p_high + p_word); m.put32(p_rela + 4, 8); m.put32(p_rela + 8, p_text);
        m.put32(p_data, 7);  m.put32(p_data + 4, p_rela);
        m.put32(p_data + 8, 8); m.put32(p_data + 12, 12);
    }
    std::memset(&m.bytes[p_segments], 0x5a, 0x80);
    std::memcpy(&m.bytes[p_names], names, sizeof names);
    m.header(p_sections, 4, 3);
    m.section(p_sections, 1, n_text, 1, 2, p_text, 0x10);
    m.section(p_sections, 2, n_debug, 1, 0, p_segments, 0x80);
    m.section(p_sections, 3, n_names, 3, 0, p_names, sizeof names);
    return m;
}

std::vector<unsigned char> stripped(const std::vector<unsigned char>& from, okld_why& why) {
    std::vector<unsigned char> out(okld_strip_sections(from.data(), from.size(), nullptr, 0, &why));
    if (!out.empty()) okld_strip_sections(from.data(), from.size(), out.data(), out.size(), &why);
    return out;
}

std::vector<unsigned char> placed_at(const std::vector<unsigned char>& from, okld_why& why) {
    std::vector<unsigned char> out(okld_place(from.data(), from.size(), 0, nullptr, 0, &why));
    if (!out.empty()) okld_place(from.data(), from.size(), 0, out.data(), out.size(), &why);
    return out;
}

int checked(const std::vector<unsigned char>& b, std::string& said) {
    auto report = [](const char* s, void* c) { *static_cast<std::string*>(c) += std::string(s) + "; "; };
    return okld_check(b.data(), b.size(), nullptr, nullptr, report, &said)
         + okld_check_placement(b.data(), b.size(), report, &said);
}

UTest split_of_a_placed_image{"an image that was placed keeps its placement when it is split", [] {
    for (const bool wide : { true, false }) {
        const std::string kind = wide ? "x86_64: " : "i386: ";
        const auto m = placeable(wide);
        okld_why why{};
        std::string said;
        const auto placed = placed_at(m.bytes, why);
        check(!placed.empty() && checked(placed, said) == 0, kind + "it is placed: " + why.text + said);
        // A placement changes nothing the headers state.
        auto headers = [](const std::vector<unsigned char>& b) {
            std::string said;
            okld_why w{};
            okld_segments(b.data(), b.size(), [](const okld_segment_entry* e, void* c) {
                *static_cast<std::string*>(c) += std::to_string(e->address) + " " + std::to_string(e->file_size) + ";";
            }, &said, &w);
            okld_dynamic_entries(b.data(), b.size(), [](const okld_dynamic_entry* e, void* c) {
                *static_cast<std::string*>(c) += std::to_string(e->tag) + " " + std::to_string(e->value) + " "
                    + std::to_string(e->address) + ";";
            }, &said, &w);
            return said;
        };
        check(!headers(m.bytes).empty() && headers(m.bytes) == headers(placed), kind + "its headers answer the same");
        const auto split = stripped(placed, why);
        check(!split.empty() && split.size() < placed.size() + 65536, kind + "and split: " + why.text);
        check(checked(split, said) == 0, kind + "the split image passes the check: " + said);
        u64 base = 0, was = 0;
        u32 count = 0;
        check(okld_placement(split.data(), split.size(), &base, &count) == 1 && count == 1
                  && okld_placement(placed.data(), placed.size(), &was, nullptr) == 1 && base == was,
              kind + "with its placement, at the base it had");
        const unsigned char* id = nullptr;
        u32 n = 0;
        check(okld_build_id(split.data(), split.size(), &id, &n, &why) == 0 && n == 4, kind + "and its build-id");
        const unsigned char* before = nullptr;
        check(okld_build_id(placed.data(), placed.size(), &before, &n, &why) == 0 && std::memcmp(id, before, 4) == 0,
              kind + "which is the one its debug file is named by");
        check(okld_strip_sections(split.data(), split.size(), nullptr, 0, &why) == 0, kind + "a second time is refused");
        // Split first and placed after, the same bytes but for the build-id, which a split image keeps.
        auto other = placed_at(stripped(m.bytes, why), why);
        if (other.size() == split.size())
            std::memcpy(&other[static_cast<std::size_t>(id - split.data())], id, 4);
        check(other == split, kind + "as an image that was split and then placed: " + why.text);
    }
}};

}  // namespace

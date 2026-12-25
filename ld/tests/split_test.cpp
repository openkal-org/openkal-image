// What `okld debug-split' takes from an image (okld.h), over an image of each
// class written here: the sixty-four bit one, and i386's, whose header and
// program headers lay the same fields elsewhere.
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

enum : u64 { at_phdr = 64, at_note = 0x100, segments_end = 0x200, at_sections = 0x200, whole = 0x300 };

struct image {
    std::vector<unsigned char> bytes = std::vector<unsigned char>(whole, 0);
    void put16(u64 at, u16 v) { std::memcpy(&bytes[at], &v, 2); }
    void put32(u64 at, u32 v) { std::memcpy(&bytes[at], &v, 4); }
    void put64(u64 at, u64 v) { std::memcpy(&bytes[at], &v, 8); }
};

// A PT_LOAD of the first 0x200 bytes, a PT_NOTE with a build-id of four bytes
// inside it, and a section table that lies after both.
image made(bool wide) {
    image m;
    std::memcpy(&m.bytes[0], wide ? "\x7f" "ELF\x02\x01\x01" : "\x7f" "ELF\x01\x01\x01", 7);
    m.put16(16, 3);                                      // ET_DYN
    m.put16(18, wide ? 62 : 3);                          // x86_64, i386
    m.put32(20, 1);
    if (wide) {
        m.put64(32, at_phdr);
        m.put64(40, at_sections);
        m.put16(54, 56); m.put16(56, 2); m.put16(58, 64); m.put16(60, 3); m.put16(62, 2);
        m.put32(at_phdr, 1);
        m.put64(at_phdr + 32, segments_end);
        m.put32(at_phdr + 56, 4);                        // PT_NOTE
        m.put64(at_phdr + 56 + 8, at_note);
        m.put64(at_phdr + 56 + 32, 20);
    } else {
        m.put32(28, at_phdr);
        m.put32(32, at_sections);
        m.put16(42, 32); m.put16(44, 2); m.put16(46, 40); m.put16(48, 3); m.put16(50, 2);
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
    return m;
}

void check(bool held, const std::string& what) { expect(held) << what; }

UTest split_of_an_image{"the parts of an image a debugger's split takes", [] {
    for (const bool wide : { true, false }) {
        const std::string kind = wide ? "x86_64: " : "i386: ";
        auto m = made(wide);
        okld_why why{};
        const unsigned char* id = nullptr;
        u32 n = 0;
        check(okld_build_id(m.bytes.data(), m.bytes.size(), &id, &n, &why) == 0 && n == 4 && std::memcmp(id, "\xde\xad\xbe\xef", 4) == 0,
              kind + "its build-id: " + why.text);
        const auto keep = okld_strip_sections(m.bytes.data(), m.bytes.size(), &why);
        check(keep == segments_end, kind + "it keeps its segments, not " + std::to_string(keep) + " bytes: " + why.text);
        auto expected = made(wide);
        if (wide) { expected.put64(40, 0); expected.put16(60, 0); expected.put16(62, 0); }
        else      { expected.put32(32, 0); expected.put16(48, 0); expected.put16(50, 0); }
        check(m.bytes == expected.bytes, kind + "the section table is gone from its header, and nothing else changed");
        check(okld_strip_sections(m.bytes.data(), m.bytes.size(), &why) == 0 && std::string(why.text).find("split already") != std::string::npos,
              kind + "a second time is refused: " + why.text);

        auto beyond = made(wide);
        if (wide) beyond.put64(at_phdr + 32, 1ull << 40);
        else      beyond.put32(at_phdr + 16, 1u << 30);
        check(okld_strip_sections(beyond.bytes.data(), beyond.bytes.size(), &why) == 0, kind + "a segment beyond the file is an error");
        auto without = made(wide);
        without.put32(at_note + 8, 1);
        check(okld_build_id(without.bytes.data(), without.bytes.size(), &id, &n, &why) < 0 && why.text[0], kind + "no build-id is said");
        check(okld_strip_sections(without.bytes.data(), 40, &why) == 0, kind + "forty bytes are no image");
    }
}};

}  // namespace

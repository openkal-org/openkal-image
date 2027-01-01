// What `okld debug-split' takes from an image, of both classes: the build-id its
// debug file is named by, and the image without what a debugger alone reads.
#include <okld.h>
#include "../image.h"

using namespace okld;

extern "C" const char* okld_package(const void* bytes, okld_size length_, okld_u32* json_size) {
    view v;
    elf::u32 n = 0;
    if (!open(bytes, length_, v, nullptr, 0)) return nullptr;
    const auto* found = reinterpret_cast<const char*>(find_note(v, nullptr, 0xcafe1a7e /* NT_FDO_PACKAGING_METADATA */, &n, "FDO"));
    if (!found) return nullptr;
    while (n && !found[n - 1]) --n;             // it ends in a zero, and is filled up with them
    *json_size = n;
    return found;
}

namespace {

enum : elf::u32 { sht_null = 0, sht_strtab = 3, sht_nobits = 8 };
enum : elf::u64 { shf_alloc = 2 };

// A section header of either class, widened.
bool section_at(const view& v, unsigned i, elf::shdr& out) {
    if (v.wide) {
        const auto* s = v.at<elf::shdr>(v.eh->shoff + static_cast<elf::u64>(i) * sizeof(elf::shdr));
        if (!s) return false;
        out = *s;
        return true;
    }
    const auto* s = v.at<elf::shdr32>(v.eh->shoff + static_cast<elf::u64>(i) * sizeof(elf::shdr32));
    if (!s) return false;
    out = elf::shdr{ s->name, s->type, s->flags, s->addr, s->offset, s->size, s->link, s->info, s->addralign, s->entsize };
    return true;
}

void put_section(const view& v, unsigned char* at, const elf::shdr& s) {
    if (v.wide) { copy(at, &s, sizeof s); return; }
    const elf::shdr32 n{ s.name, s.type, static_cast<elf::u32>(s.flags), static_cast<elf::u32>(s.addr),
                         static_cast<elf::u32>(s.offset), static_cast<elf::u32>(s.size), s.link, s.info,
                         static_cast<elf::u32>(s.addralign), static_cast<elf::u32>(s.entsize) };
    copy(at, &n, sizeof n);
}

}  // namespace

// THE SECTIONS OF THE SEGMENTS STAY, with a table for them: a linker reads a
// shared library through its sections, and one without them gives no name its
// version and no dependency its soname. Each keeps its number, so what names a
// section by number (a symbol, a link) holds.
//
// A PLACEMENT STAYS (0.10.9): its stored segments lie behind what the ELF
// describes, so they are moved behind the new end, each at an offset congruent
// to its address, and the note says where. The base and the build-id, which the
// debug file is named by, are as they were.
extern "C" okld_u64 okld_strip_sections(const void* bytes, okld_size length_, void* out, okld_u64 cap, okld_why* why) {
    view v;
    if (!open(bytes, length_, v, why ? why->text : nullptr, why ? sizeof why->text : 0)) return 0;
    auto refuse = [&](const char* what) -> okld_u64 {
        if (why) sentence(why->text, sizeof why->text) << what;
        return 0;
    };
    if (v.eh->shoff == 0) return refuse("it has no section table: it is split already");
    const elf::u64 entry = v.wide ? sizeof(elf::shdr) : sizeof(elf::shdr32);
    const unsigned count = v.eh->shnum, names_at = v.eh->shstrndx;
    elf::shdr names{};
    if (v.eh->shentsize != entry || names_at >= count || !section_at(v, names_at, names)
        || !v.at<unsigned char>(names.offset, names.size))
        return refuse("its section table does not lie in the file");
    // What a loader reads: the headers and every segment the program headers name.
    elf::u64 end = v.eh->phoff + static_cast<elf::u64>(v.eh->phnum) * v.eh->phentsize;
    for (unsigned i = 0; i < v.eh->phnum; ++i) {
        const auto& p = v.ph[i];
        if (p.offset > v.len || p.filesz > v.len - p.offset) return refuse("a segment lies beyond the file");
        if (p.offset + p.filesz > end) end = p.offset + p.filesz;
    }
    unsigned last = 0;
    bool more = false;      // a section only a debugger reads
    for (unsigned i = 1; i < count; ++i) {
        elf::shdr s{};
        if (!section_at(v, i, s)) return refuse("its section table does not lie in the file");
        if (s.flags & shf_alloc) {
            if (s.type != sht_nobits && (s.offset > end || s.size > end - s.offset))
                return refuse("a section a program reads lies beyond its segments");
            last = i;
        } else if (s.type != sht_null && i != names_at) {
            more = true;
        }
    }
    if (!more) return refuse("it holds nothing for a debugger alone: it is split already");

    const elf::u64 table = (end + names.size + 7) & ~elf::u64{7};
    const unsigned kept = last + 2;     // 0 to the last a program reads, and the names
    const elf::u64 described = table + static_cast<elf::u64>(kept) * entry;
    // Where the stored segments of a placement go.
    placement p, moved;
    const bool placed = read_placement(v, p);
    elf::u64 need = described;
    for (elf::u32 i = 0; placed && i < p.count; ++i) {
        constexpr elf::u64 alignment = 65536;
        const elf::u64 offset = need + (p.e[i].vaddr % alignment + alignment - need % alignment) % alignment;
        moved.e[i] = { p.e[i].vaddr, offset, p.e[i].size };
        need = offset + p.e[i].size;
    }
    if (!out || cap < need) return need;

    auto* to = static_cast<unsigned char*>(out);
    copy(to, v.data, end);
    copy(to + end, v.data + names.offset, names.size);
    fill(to + end + names.size, 0, need - end - names.size);
    for (elf::u32 i = 0; placed && i < p.count; ++i) copy(to + moved.e[i].offset, v.data + p.e[i].offset, p.e[i].size);
    for (unsigned i = 1; i <= last; ++i) {
        elf::shdr s{};
        if (section_at(v, i, s) && (s.flags & shf_alloc)) put_section(v, to + table + i * entry, s);
    }
    put_section(v, to + table + (last + 1) * entry,
                elf::shdr{ names.name, sht_strtab, 0, 0, end, names.size, 0, 0, 1, 0 });
    const auto n = static_cast<elf::u16>(kept), names_now = static_cast<elf::u16>(kept - 1);
    if (v.wide) {
        copy(to + __builtin_offsetof(elf::ehdr, shoff), &table, sizeof(elf::u64));
        copy(to + __builtin_offsetof(elf::ehdr, shnum), &n, sizeof n);
        copy(to + __builtin_offsetof(elf::ehdr, shstrndx), &names_now, sizeof names_now);
    } else {
        const auto at = static_cast<elf::u32>(table);
        copy(to + __builtin_offsetof(elf::ehdr32, shoff), &at, sizeof at);
        copy(to + __builtin_offsetof(elf::ehdr32, shnum), &n, sizeof n);
        copy(to + __builtin_offsetof(elf::ehdr32, shstrndx), &names_now, sizeof names_now);
    }
    if (placed) {
        view w;
        elf::u32 size_ = 0;
        unsigned char* note = open(to, need, w, nullptr, 0) ? find_note(w, to, placement_note, &size_) : nullptr;
        if (!note) return refuse("its placement note is not where a kept segment holds it");
        for (elf::u32 i = 0; i < p.count; ++i)
            copy(note + 16 + i * sizeof(placement::entry), &moved.e[i], sizeof(placement::entry));
    }
    return need;
}

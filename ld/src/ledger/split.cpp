// What `okld debug-split' takes from an image, of both classes: the build-id its
// debug file is named by, and the image without what a debugger alone reads.
#include <okld.h>
#include "../image.h"

using namespace okld;

extern "C" int okld_build_id(const void* bytes, okld_size length_, const unsigned char** id, okld_u32* id_size,
                             okld_why* why) {
    view v;
    if (!open(bytes, length_, v, why ? why->text : nullptr, why ? sizeof why->text : 0)) return -1;
    elf::u32 n = 0;
    const auto* found = find_note(v, nullptr, 3 /* NT_GNU_BUILD_ID */, &n, "GNU");
    if (!found || n == 0) {
        if (why) sentence(why->text, sizeof why->text) << "it has no build-id (link with --build-id)";
        return -1;
    }
    *id = found;
    *id_size = n;
    return 0;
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
    const elf::u64 need = table + static_cast<elf::u64>(kept) * entry;
    if (!out || cap < need) return need;

    auto* to = static_cast<unsigned char*>(out);
    copy(to, v.data, end);
    copy(to + end, v.data + names.offset, names.size);
    fill(to + end + names.size, 0, need - end - names.size);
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
    return need;
}

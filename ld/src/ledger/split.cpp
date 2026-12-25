// What `okld debug-split' takes from an image, of both classes: the build-id its
// debug file is named by, and the image without its section table.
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

extern "C" okld_u64 okld_strip_sections(void* bytes, okld_size length_, okld_why* why) {
    view v;
    if (!open(bytes, length_, v, why ? why->text : nullptr, why ? sizeof why->text : 0)) return 0;
    auto refuse = [&](const char* what) -> okld_u64 {
        if (why) sentence(why->text, sizeof why->text) << what;
        return 0;
    };
    if (v.eh->shoff == 0) return refuse("it has no section table: it is split already");
    // What a loader reads: the headers and every segment the program headers name.
    elf::u64 end = v.eh->phoff + static_cast<elf::u64>(v.eh->phnum) * v.eh->phentsize;
    for (unsigned i = 0; i < v.eh->phnum; ++i) {
        const auto& p = v.ph[i];
        if (p.offset > v.len || p.filesz > v.len - p.offset) return refuse("a segment lies beyond the file");
        if (p.offset + p.filesz > end) end = p.offset + p.filesz;
    }
    auto* out = static_cast<unsigned char*>(bytes);
    const elf::u64 zero = 0;
    if (v.wide) {
        copy(out + __builtin_offsetof(elf::ehdr, shoff), &zero, sizeof(elf::u64));
        copy(out + __builtin_offsetof(elf::ehdr, shnum), &zero, sizeof(elf::u16));
        copy(out + __builtin_offsetof(elf::ehdr, shstrndx), &zero, sizeof(elf::u16));
    } else {
        copy(out + __builtin_offsetof(elf::ehdr32, shoff), &zero, sizeof(elf::u32));
        copy(out + __builtin_offsetof(elf::ehdr32, shnum), &zero, sizeof(elf::u16));
        copy(out + __builtin_offsetof(elf::ehdr32, shstrndx), &zero, sizeof(elf::u16));
    }
    return end;
}

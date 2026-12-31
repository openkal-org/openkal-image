// What an image's headers state (okld.h, 0.10.9): its program headers and the
// entries of its dynamic table, for a tool that carries an image elsewhere. The
// file is somebody else's, as for its names: what does not lie in it is an
// error, never a shorter list.
#include <okld.h>
#include "../image.h"

namespace {

using namespace okld;

enum : elf::i64 {
    dt_rpath = 15, dt_runpath = 29, dt_auxiliary = 0x7ffffffd, dt_filter = 0x7fffffff,
};

int refuse(okld_why* why, const char* what) {
    if (why) sentence(why->text, sizeof why->text) << what;
    return -1;
}

}  // namespace

extern "C" int okld_segments(const void* bytes, okld_size length_,
                             void (*each)(const okld_segment_entry*, void*), void* ctx, okld_why* why) {
    view v;
    char opening[256];
    if (!open(bytes, length_, v, opening, sizeof opening)) return refuse(why, opening);
    for (unsigned i = 0; i < v.eh->phnum; ++i) {
        const auto& p = v.ph[i];
        if (p.offset > v.len || p.filesz > v.len - p.offset) return refuse(why, "a segment lies beyond the file");
    }
    for (unsigned i = 0; i < v.eh->phnum; ++i) {
        const auto& p = v.ph[i];
        const okld_segment_entry e{ p.type, p.flags, p.vaddr, p.offset, p.filesz, p.memsz };
        each(&e, ctx);
    }
    return 0;
}

extern "C" int okld_dynamic_entries(const void* bytes, okld_size length_,
                                    void (*each)(const okld_dynamic_entry*, void*), void* ctx, okld_why* why) {
    view v;
    char opening[256];
    if (!open(bytes, length_, v, opening, sizeof opening)) return refuse(why, opening);
    if (!v.dynamic_ph) return 0;
    size n = 0;
    const auto* d = v.dynamic_table(n);
    if (!d) return refuse(why, "its dynamic table does not lie in the file");

    auto names_something = [](elf::i64 tag) {
        return tag == elf::dt_needed || tag == elf::dt_soname || tag == dt_rpath || tag == dt_runpath
            || tag == dt_auxiliary || tag == dt_filter;
    };
    for (size k = 0; k < n && d[k].tag != elf::dt_null; ++k)
        if (names_something(d[k].tag) && !v.string(d[k].val)) return refuse(why, "a name lies beyond its string table");
    // An entry is a tag and a value, each a word of the class.
    const elf::u64 w = v.word();
    for (size k = 0; k < n && d[k].tag != elf::dt_null; ++k) {
        const okld_dynamic_entry e{ d[k].tag, d[k].val, v.dynamic_ph->vaddr + static_cast<elf::u64>(k) * 2 * w + w,
                                    names_something(d[k].tag) ? v.string(d[k].val) : nullptr };
        each(&e, ctx);
    }
    return 0;
}

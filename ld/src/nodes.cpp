// The versions of names (SPEC 12.5): which version of a library first had each
// name it exports, and which of them an image that uses it needs.
//
// The library is linked with a list of nodes, `LIB_1.0', `LIB_1.1', and each
// name it exports belongs to one; the link of an image that uses the name
// records the node beside it. These are the symbol versions of ELF, as GNU's
// and LLVM's linkers write them. An image that needs a node the library found
// lacks is refused before any of it runs, and a name with two definitions is
// bound to the one of the image's node: what was linked with the earlier one
// keeps it.
#include <okld.h>
#include "module.h"

namespace okld {

namespace {

// Each node of a table in the file, `each(name, number, flags)' or, of those
// used, `each(file, name, number, flags)'. False where a table leaves the file.
template <class F>
bool each_defined(const view& v, F&& each) {
    const elf::u64 table = v.dynamic(elf::dt_verdef, ~0ull);
    if (table == ~0ull) return true;
    elf::u64 at = v.offset_of(table);
    for (elf::u64 k = v.dynamic(elf::dt_verdefnum); k > 0; --k) {
        const auto* d = v.at<elf::verdef>(at);
        const auto* a = d ? v.at<elf::verdaux>(at + d->aux) : nullptr;
        const char* name = a ? v.string(a->name) : nullptr;
        if (!name) return false;
        each(name, d->number, d->flags);
        if (d->next == 0) break;
        at += d->next;
    }
    return true;
}

template <class F>
bool each_used(const view& v, F&& each) {
    const elf::u64 table = v.dynamic(elf::dt_verneed, ~0ull);
    if (table == ~0ull) return true;
    elf::u64 at = v.offset_of(table);
    for (elf::u64 k = v.dynamic(elf::dt_verneednum); k > 0; --k) {
        const auto* n = v.at<elf::verneed>(at);
        const char* file = n ? v.string(n->file) : nullptr;
        if (!file) return false;
        elf::u64 one = at + n->aux;
        for (unsigned j = 0; j < n->count; ++j) {
            const auto* a = v.at<elf::vernaux>(one);
            const char* name = a ? v.string(a->name) : nullptr;
            if (!name) return false;
            each(file, name, a->number, a->flags);
            one += a->next;
        }
        if (n->next == 0) break;
        at += n->next;
    }
    return true;
}

constexpr elf::u16 number_of = 0x7fff;   // the rest of the word says the definition is kept for earlier images

const okld_module* needed_as(const okld_module* m, const char* file) {
    for (okld_size k = 1; k <= m->needed_count; ++k) {
        const okld_module* n = m->scope[k];
        if (n->soname && equal(n->soname, file)) return n;
    }
    return nullptr;
}

template <class T>
T* records(const okld_module* m, okld_size count) {
    return static_cast<T*>(m->host->alloc(count * sizeof(T), m->host->ctx));
}

}  // namespace

bool read_nodes(const view& v, okld_module* m, okld_why* why) {
    const elf::u64 versym = v.dynamic(elf::dt_versym, ~0ull);
    if (versym == ~0ull) return true;
    if (!v.at<elf::u16>(v.offset_of(versym), v.symbol_count())) {
        say(why, "the versions of its names lie beyond the file");
        return false;
    }
    m->versym = reinterpret_cast<const elf::u16*>(m->base + versym);

    okld_size defines = 0, uses = 0;
    const bool whole = each_defined(v, [&](const char*, elf::u16, elf::u16) { ++defines; })
                    && each_used(v, [&](const char*, const char*, elf::u16, elf::u16) { ++uses; });
    if (!whole) { say(why, "its table of versions lies beyond the file"); return false; }

    if (defines && !(m->defines = records<node>(m, defines))) { say(why, "no memory for the versions of its names"); return false; }
    // The names are the image's own, where it was placed.
    const char* file_strings = reinterpret_cast<const char*>(v.data + v.offset_of(v.dynamic(elf::dt_strtab)));
    each_defined(v, [&](const char* name, elf::u16 number, elf::u16 flags) {
        if (flags & elf::ver_base) return;   // the image's own name, which is no version
        m->defines[m->defines_count++] = node{ m->strtab + (name - file_strings), static_cast<elf::u16>(number & number_of) };
    });
    m->defines_room = defines;

    if (uses && !(m->uses = records<node_use>(m, uses))) { say(why, "no memory for the versions of its names"); return false; }
    m->uses_room = uses;
    bool found = true;
    each_used(v, [&](const char* file, const char* name, elf::u16 number, elf::u16 flags) {
        const okld_module* from = found ? needed_as(m, file) : nullptr;
        if (!from) return;
        const node* have = nullptr;
        for (okld_size k = 0; k < from->defines_count && !have; ++k)
            if (equal(from->defines[k].name, name)) have = &from->defines[k];
        // One that states no versions at all is taken as it is, as a library
        // built for a test is.
        const bool stated = from->defines_count != 0;
        if (stated && !have && !(flags & elf::ver_weak)) {
            found = false;
            if (!why) return;
            sentence(why->text, sizeof why->text)
                << "it needs " << name << " of " << file << ", and the one found provides up to "
                << from->defines[from->defines_count - 1].name << " (" << from->name << ")";
            return;
        }
        m->uses[m->uses_count++] = node_use{ const_cast<okld_module*>(from), static_cast<elf::u16>(number & number_of),
                                             have ? have->number : stated ? node_absent : elf::u16{ 0 } };
    });
    return found;
}

const node_use* node_of(const okld_module* m, elf::u32 symbol) {
    if (!m->versym || m->uses_count == 0) return nullptr;
    const elf::u16 number = m->versym[symbol] & number_of;
    for (okld_size k = 0; k < m->uses_count; ++k)
        if (m->uses[k].here == number) return &m->uses[k];
    return nullptr;
}

}  // namespace okld

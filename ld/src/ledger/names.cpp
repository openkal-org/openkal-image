// The names and the relocations of an image, read for a tool that compares it
// with a record of its interface (docs/abi.md). The file is somebody else's:
// every offset and count is held to its size, and one that is not ends the walk
// with an error, never with fewer entries.
//
// Of the package's feature `ledger', which the tool `okld' alone asks for: a
// program that reads images to load them holds none of it.
#include <okld.h>
#include "../image.h"

namespace {

using namespace okld;

// The number of dynamic symbols, held to the table that states it, and the
// table of symbols held to that number.
bool stated_symbol_count(const view& v, size& n, elf::u64& table) {
    // A dynamic table beyond the file reads as an absent one everywhere else.
    size entries = 0;
    if (!v.dynamic_table(entries)) return false;
    n = v.symbol_count();
    if (const auto at = v.dynamic(elf::dt_hash, ~0ull); at != ~0ull) {
        const auto h = v.offset_of(at);
        const auto* w = h == ~0ull ? nullptr : v.at<elf::u32>(h, 2);
        if (!w || !v.at<elf::u32>(h, 2ull + w[0] + w[1])) return false;
    } else {
        const auto g = v.offset_of(v.dynamic(elf::dt_gnu_hash, ~0ull));
        const auto* head = g == ~0ull ? nullptr : v.at<elf::u32>(g, 4);
        if (!head || !v.at<elf::u32>(g + 16 + static_cast<elf::u64>(head[2]) * v.word(), head[0])) return false;
        // The count ends the last chain, inside the file, where the table has one.
        const auto* buckets = v.at<elf::u32>(g + 16 + static_cast<elf::u64>(head[2]) * v.word(), head[0]);
        bool covers = false;
        for (elf::u32 i = 0; i < head[0]; ++i) if (buckets[i] >= head[1]) covers = true;
        if (covers && n > head[1]) {
            const auto chain = g + 16 + static_cast<elf::u64>(head[2]) * v.word() + static_cast<elf::u64>(head[0]) * 4;
            const auto* last = v.at<elf::u32>(chain + static_cast<elf::u64>(n - 1 - head[1]) * 4);
            if (!last || !(*last & 1)) return false;
        }
    }
    table = v.offset_of(v.dynamic(elf::dt_symtab, ~0ull));
    return table != ~0ull && n <= v.len / v.symbol_size() && v.at<unsigned char>(table, n * v.symbol_size());
}

// Each node the image states, those it defines and those it needs of another,
// `each(number, name)'. False where a table leaves the file or ends before its
// count.
template <class F>
bool each_node_name(const view& v, F&& each) {
    if (const auto table = v.dynamic(elf::dt_verdef, ~0ull); table != ~0ull) {
        elf::u64 at = v.offset_of(table);
        const elf::u64 count = v.dynamic(elf::dt_verdefnum);
        for (elf::u64 k = 0; k < count; ++k) {
            const auto* d = at == ~0ull ? nullptr : v.at<elf::verdef>(at);
            const auto* a = d ? v.at<elf::verdaux>(at + d->aux) : nullptr;
            const char* name = a ? v.string(a->name) : nullptr;
            if (!name || (d->next == 0 && k + 1 < count)) return false;
            each(static_cast<elf::u16>(d->number & 0x7fff), name);
            at += d->next;
        }
    }
    if (const auto table = v.dynamic(elf::dt_verneed, ~0ull); table != ~0ull) {
        elf::u64 at = v.offset_of(table);
        const elf::u64 count = v.dynamic(elf::dt_verneednum);
        for (elf::u64 k = 0; k < count; ++k) {
            const auto* n = at == ~0ull ? nullptr : v.at<elf::verneed>(at);
            if (!n || (n->next == 0 && k + 1 < count)) return false;
            elf::u64 one = at + n->aux;
            for (unsigned j = 0; j < n->count; ++j) {
                const auto* a = v.at<elf::vernaux>(one);
                const char* name = a ? v.string(a->name) : nullptr;
                if (!name || (a->next == 0 && j + 1u < n->count)) return false;
                each(static_cast<elf::u16>(a->number & 0x7fff), name);
                one += a->next;
            }
            at += n->next;
        }
    }
    return true;
}

int refuse(okld_why* why, const char* what) {
    if (why) sentence(why->text, sizeof why->text) << what;
    return -1;
}

}  // namespace

extern "C" int okld_dynamic_symbols(const void* bytes, okld_size length_,
                                    void (*each)(const okld_symbol_entry*, void*), void* ctx, okld_why* why) {
    view v;
    char opening[256];
    if (!open(bytes, length_, v, opening, sizeof opening)) return refuse(why, opening);
    size n = 0;
    elf::u64 table = 0;
    if (!stated_symbol_count(v, n, table)) return refuse(why, "its table of names does not lie in the file");
    const elf::u16* versym = nullptr;
    if (const auto at = v.dynamic(elf::dt_versym, ~0ull); at != ~0ull) {
        const auto off = v.offset_of(at);
        versym = off == ~0ull ? nullptr : v.at<elf::u16>(off, n);
        if (!versym) return refuse(why, "the versions of its names do not lie in the file");
    }
    if (!each_node_name(v, [](elf::u16, const char*) {})) return refuse(why, "its table of versions does not lie in the file");

    for (size k = 1; k < n; ++k) {
        elf::sym s{};
        if (!v.symbol_at(table, k, s)) return refuse(why, "its table of names does not lie in the file");
        if (elf::st_bind(s.info) == elf::stb_local || !s.name) continue;
        okld_symbol_entry e{};
        e.name = v.string(s.name);
        if (!e.name) return refuse(why, "a name lies beyond its string table");
        e.value = s.value;
        e.size = s.size;
        e.defined = s.shndx != elf::shn_undef;
        e.weak = elf::st_bind(s.info) == elf::stb_weak;
        const unsigned type = s.info & 0xf;
        e.number = static_cast<okld_u32>(k);
        e.type = type;
        e.binding = elf::st_bind(s.info);
        e.other = s.other;
        e.section = s.shndx;
        e.kind = type == 1 ? OKLD_SYMBOL_OBJECT : type == 2 || type == 10 ? OKLD_SYMBOL_FUNCTION : OKLD_SYMBOL_OTHER;
        if (versym) {
            const elf::u16 number = versym[k] & 0x7fff;
            e.hidden = e.defined && (versym[k] & 0x8000) != 0;
            if (number >= 2) {
                each_node_name(v, [&](elf::u16 of, const char* name) { if (of == number) e.version = name; });
                if (!e.version) return refuse(why, "a name carries a version the image does not state");
            }
        }
        // An object's bytes, where the file holds all of them.
        if (e.defined && e.kind == OKLD_SYMBOL_OBJECT && e.size != 0) {
            const auto off = v.offset_of(e.value);
            if (off != ~0ull && v.at<unsigned char>(off, e.size) && v.offset_of(e.value + e.size - 1) == off + e.size - 1)
                e.data = v.data + off;
        }
        each(&e, ctx);
    }
    return 0;
}

extern "C" const unsigned char* okld_bytes_at(const void* bytes, okld_size length_, okld_u64 address, okld_size* left) {
    view v;
    char opening[256];
    if (!open(bytes, length_, v, opening, sizeof opening)) return nullptr;
    for (unsigned i = 0; i < v.eh->phnum; ++i) {
        const auto& p = v.ph[i];
        if (p.type != elf::pt_load || address < p.vaddr || address - p.vaddr >= p.filesz) continue;
        const auto into = address - p.vaddr;
        *left = static_cast<okld_size>(p.filesz - into);
        return v.at<unsigned char>(p.offset + into, p.filesz - into);
    }
    return nullptr;
}

extern "C" int okld_relocations(const void* bytes, okld_size length_,
                                void (*each)(const okld_relocation_entry*, void*), void* ctx, okld_why* why) {
    view v;
    char opening[256];
    if (!open(bytes, length_, v, opening, sizeof opening)) return refuse(why, opening);
    size n = 0;
    elf::u64 symbols = 0;
    if (!stated_symbol_count(v, n, symbols)) return refuse(why, "its table of names does not lie in the file");
    if (v.dynamic(elf::dt_rel, ~0ull) != ~0ull) return refuse(why, "it uses REL relocations; an image uses RELA (SPEC 12.2)");

    const elf::u32 relative = relative_type(v), none = none_type(v);
    auto named = [&](elf::u32 type) {
        return v.eh->machine == elf::em_x86_64
                   ? type == elf::r_x86_64_64 || type == elf::r_x86_64_glob_dat || type == elf::r_x86_64_jump_slot
             : v.eh->machine == elf::em_386
                   ? type == elf::r_386_32 || type == elf::r_386_glob_dat || type == elf::r_386_jmp_slot
                   : type == elf::r_aarch64_abs64 || type == elf::r_aarch64_glob_dat || type == elf::r_aarch64_jump_slot;
    };
    auto table = [&](elf::i64 tag, elf::i64 size_tag) -> int {
        const auto at = v.dynamic(tag, ~0ull);
        if (at == ~0ull) return 0;
        const auto off = v.offset_of(at);
        const auto bytes_ = v.dynamic(size_tag);
        if (bytes_ == 0) return 0;
        if (off == ~0ull || bytes_ % v.relocation_size() != 0 || !v.at<unsigned char>(off, bytes_))
            return refuse(why, "its relocations do not lie in the file");
        for (size k = 0; k < bytes_ / v.relocation_size(); ++k) {
            const auto r = v.relocation(tag, k);
            const auto type = elf::r_type(r.info);
            okld_relocation_entry e{ r.offset, nullptr, static_cast<okld_u64>(r.addend), 0, type };
            if (type == none) continue;
            if (type != relative) {
                if (!named(type)) return refuse(why, "a relocation of a type SPEC 12.2 does not allow");
                const auto index = elf::r_sym(r.info);
                elf::sym s{};
                if (index >= n || !v.symbol_at(symbols, index, s))
                    return refuse(why, "a relocation names a symbol beyond the table");
                e.symbol = index == 0 ? "" : v.string(s.name);
                if (!e.symbol) return refuse(why, "a name lies beyond its string table");
                e.number = index;
            }
            each(&e, ctx);
        }
        return 0;
    };
    if (v.dynamic(elf::dt_jmprel, ~0ull) != ~0ull && v.dynamic(elf::dt_pltrel) != elf::dt_rela)
        return refuse(why, "its relocations of calls are not RELA (SPEC 12.2)");
    if (int r = table(elf::dt_rela, elf::dt_relasz); r != 0) return r;
    if (int r = table(elf::dt_jmprel, elf::dt_pltrelsz); r != 0) return r;

    // Packed relative relocations: the word at each address states its addend.
    const auto at = v.dynamic(elf::dt_relr, ~0ull);
    const auto bytes_ = at == ~0ull ? 0 : v.dynamic(elf::dt_relrsz);
    if (bytes_ == 0) return 0;
    const auto w = v.word();
    const auto off = v.offset_of(at);
    const auto* entries = off == ~0ull || bytes_ % w != 0 ? nullptr : v.at<unsigned char>(off, bytes_);
    if (!entries) return refuse(why, "its packed relocations do not lie in the file");
    auto give = [&](elf::u64 address) {
        const auto held = v.offset_of(address);
        const auto* word = held == ~0ull ? nullptr : v.at<unsigned char>(held, w);
        if (!word) return false;
        const okld_relocation_entry e{ address, nullptr, v.word_of(word), 0, relative };
        each(&e, ctx);
        return true;
    };
    elf::u64 next = 0;
    for (size k = 0; k < bytes_ / w; ++k) {
        const elf::u64 entry = v.word_of(entries + k * w);
        if ((entry & 1) == 0) {
            if (!give(entry)) return refuse(why, "a packed relocation is of a word the file does not hold");
            next = entry + w;
        } else {
            elf::u64 bits = entry >> 1;
            for (elf::u64 j = 0; bits; ++j, bits >>= 1)
                if ((bits & 1) && !give(next + w * j))
                    return refuse(why, "a packed relocation is of a word the file does not hold");
            next += (w * 8 - 1) * w;
        }
    }
    return 0;
}

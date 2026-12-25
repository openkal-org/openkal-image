// Loading an image (SPEC clause 12.3): what it needs first, then its place in
// memory, its bytes and its names; and the record a debugger reads of it. The
// images of the process are kept in table.cpp, the versions of names read in
// nodes.cpp.
#include <okld.h>
#include "module.h"
#include "debug_image.h"

using namespace okld;

// --- the GDB JIT interface -----------------------------------------------------
//
// A debugger sets a breakpoint on `__jit_debug_register_code' and reads the
// descriptor; each entry is an object file whose addresses are where the image
// is. gdb and lldb both read it (lldb: `settings set plugin.jit-loader.gdb.enable on').
//
// It finds the two by their names. A program of Windows exports them, since its
// own symbols lie in a file that not every debugger reads. Elsewhere what else
// makes code in the program may define them as well, LLVM's just-in-time
// compiler for one: then there is one definition, and it serves both.
#if defined(_WIN32)
#define OKLD_FOR_DEBUGGERS __declspec(dllexport)
#else
#define OKLD_FOR_DEBUGGERS __attribute__((weak))
#endif
extern "C" {
struct jit_code_entry { jit_code_entry* next; jit_code_entry* prev; const char* symfile_addr; unsigned long long symfile_size; };
struct jit_descriptor { unsigned version; unsigned action_flag; jit_code_entry* relevant_entry; jit_code_entry* first_entry; };
OKLD_FOR_DEBUGGERS extern jit_descriptor __jit_debug_descriptor;
OKLD_FOR_DEBUGGERS void __jit_debug_register_code();
[[gnu::used]] jit_descriptor __jit_debug_descriptor = { 1, 0, nullptr, nullptr };
[[gnu::noinline, gnu::used]] void __jit_debug_register_code() { __asm__ __volatile__("" ::: "memory"); }
}

namespace {

// Bytes written as data and then executed: the instruction cache must see
// them. x86-64 keeps the two coherent; AArch64 does not, and the maintenance
// is written out because no library is here to call.
//
// THE LINE SIZE IS NOT READ FROM CTR_EL0. One system traps a read of it at
// user level, and the program died of SIGILL there before its first
// instruction ran (measured on macos-arm64). The maintenance instructions
// themselves are permitted on every system this runs upon, and a stride of 32
// bytes --- below any line size an AArch64 core has --- reaches every line at
// the cost of repeating some.
//
// WINDOWS REFUSES THEM, AND MAKES THE MAINTENANCE ITSELF. Windows on ARM64
// raises EXCEPTION_ILLEGAL_INSTRUCTION for `dc cvau` at user level (measured
// on windows-11-arm: the 0.8.2 runner died at its first segment); its maintenance is
// the call FlushInstructionCache, which the host's publish makes for the part
// it publishes (openkal-windows' kal_exec_publish_part), and every maintenance
// here follows a publish of the same bytes.
void sync_instructions(unsigned char* from, unsigned char* to) {
#if defined(__aarch64__) && !defined(_WIN32)
    constexpr unsigned long long line = 32;
    const auto b = reinterpret_cast<unsigned long long>(from), e = reinterpret_cast<unsigned long long>(to);
    for (auto p = b & ~(line - 1); p < e; p += line) __asm__ __volatile__("dc cvau, %0" :: "r"(p) : "memory");
    __asm__ __volatile__("dsb ish" ::: "memory");
    for (auto p = b & ~(line - 1); p < e; p += line) __asm__ __volatile__("ic ivau, %0" :: "r"(p) : "memory");
    __asm__ __volatile__("dsb ish\n\tisb" ::: "memory");
#else
    (void)from; (void)to;
#endif
}

elf::u64 round_up(elf::u64 v, elf::u64 g) { return (v + g - 1) & ~(g - 1); }
elf::u64 round_down(elf::u64 v, elf::u64 g) { return v & ~(g - 1); }

// The alignment of an offset into a file that is mapped: openkal's
// KAL_MAP_ALIGNMENT, to which every loadable segment is aligned (SPEC 12.2).
constexpr elf::u64 file_alignment = 65536;

// The parts of the span relocations may write: the writable segments.
struct writable {
    elf::u64 from[8] = {}, to[8] = {};
    unsigned count = 0;
    bool holds(elf::u64 at, elf::u64 bytes) const {
        for (unsigned k = 0; k < count; ++k)
            if (at >= from[k] && at <= to[k] && bytes <= to[k] - at) return true;
        return false;
    }
};

elf::u32 gnu_hash(const char* s) { elf::u32 h = 5381; for (; *s; ++s) h = h * 33 + static_cast<unsigned char>(*s); return h; }
elf::u32 sysv_hash(const char* s) {
    elf::u32 h = 0;
    for (; *s; ++s) { h = (h << 4) + static_cast<unsigned char>(*s); const elf::u32 g = h & 0xf0000000u; if (g) h ^= g >> 24; h &= ~g; }
    return h;
}

// A RELA relocation of a table in the mapped image, widened from its class.
elf::rela relocation_of(const unsigned char* table, elf::u64 k, bool wide) {
    if (wide) {
        elf::rela r;
        copy(&r, table + k * sizeof(elf::rela), sizeof r);
        return r;
    }
    elf::rela32 r;
    copy(&r, table + k * sizeof(elf::rela32), sizeof r);
    return elf::rela{ r.offset, elf::r_info(r.info >> 8, r.info & 0xff), r.addend };
}

}  // namespace

namespace okld {

void say(okld_why* why, const char* a, const char* b, const char* c) {
    if (!why) return;
    sentence s(why->text, sizeof why->text);
    s << a; if (b) s << b; if (c) s << c;
}

// A symbol of a module's dynamic table, widened from its class.
elf::sym symbol_of(const okld_module* m, elf::u32 index) {
    if (m->wide) {
        elf::sym s;
        copy(&s, m->symtab + static_cast<elf::u64>(index) * sizeof(elf::sym), sizeof s);
        return s;
    }
    elf::sym32 t;
    copy(&t, m->symtab + static_cast<elf::u64>(index) * sizeof(elf::sym32), sizeof t);
    return elf::sym{ t.name, t.info, t.other, t.shndx, t.value, t.size };
}

void* lookup(const okld_module* m, const char* name, elf::u16 version, bool* weak) {
    auto defined = [&](elf::u32 index) -> void* {
        const auto s = symbol_of(m, index);
        if (s.shndx == elf::shn_undef || elf::st_bind(s.info) == elf::stb_local || !s.name) return nullptr;
        if (s.name >= m->strsz || !equal(m->strtab + s.name, name)) return nullptr;
        // The word of its version: the node's number, and whether the
        // definition is kept for earlier images alone.
        const elf::u16 of = m->versym ? m->versym[index] : elf::u16{ 1 };
        if (version ? (of & 0x7fff) != version : (of & 0x8000) != 0) return nullptr;
        if (weak) *weak = elf::st_bind(s.info) == elf::stb_weak;
        return s.shndx == elf::shn_abs ? reinterpret_cast<void*>(s.value) : m->base + s.value;
    };
    if (m->gnu_hash) {
        const elf::u32 nbuckets = m->gnu_hash[0], symoffset = m->gnu_hash[1], bloom = m->gnu_hash[2];
        const auto* buckets = m->gnu_hash + 4 + bloom * (m->wide ? 2 : 1);   // bloom words of the class
        const auto* chain = buckets + nbuckets;
        const elf::u32 h = gnu_hash(name);
        for (elf::u32 i = buckets[h % nbuckets]; i >= symoffset && i != 0; ++i) {
            const elf::u32 c = chain[i - symoffset];
            if ((c | 1) == (h | 1)) if (void* p = defined(i)) return p;
            if (c & 1) break;
        }
        return nullptr;
    }
    if (m->hash) {
        const elf::u32 nbucket = m->hash[0];
        const auto* bucket = m->hash + 2;
        const auto* chain = bucket + nbucket;
        for (elf::u32 i = bucket[sysv_hash(name) % nbucket]; i != 0; i = chain[i])
            if (void* p = defined(i)) return p;
    }
    return nullptr;
}

// --- what an image contains ------------------------------------------------------

namespace {
content build_id(const view& v) {
    content c{};
    elf::u32 n = 0;
    if (const auto* d = find_note(v, nullptr, 3, &n, "GNU")) {
        copy(&c.a, d, n < 8 ? n : 8);
        if (n > 8) copy(&c.b, d + 8, n < 16 ? n - 8 : 8);
    }
    return c;
}

// Not a digest anyone may be held to: it tells two files apart that no one made
// to look alike, at some gigabytes a second.
content digest(const unsigned char* p, size n) {
    struct [[gnu::packed, gnu::may_alias]] eight { elf::u64 w; };
    content c{ 0x9e3779b97f4a7c15ull ^ n, 0xc2b2ae3d27d4eb4full };
    auto take = [&](elf::u64 w) {
        c.a = (c.a ^ w) * 0x9fb21c651e98df25ull; c.a ^= c.a >> 32;
        c.b = (c.b + w) * 0xd6e8feb86659fd93ull; c.b ^= c.b >> 29;
    };
    for (; n >= 8; n -= 8, p += 8) take(reinterpret_cast<const eight*>(p)->w);
    elf::u64 last = 0;
    copy(&last, p, n);
    take(last);
    return c;
}
}  // namespace

content content_of(const view& v) {
    const content c = build_id(v);
    return c.known() ? c : digest(v.data, v.len);
}

void withdraw(okld_module* m) {
    if (!m->debug_entry) return;
    auto* e = static_cast<jit_code_entry*>(m->debug_entry);
    lock();
    if (e->prev) e->prev->next = e->next; else __jit_debug_descriptor.first_entry = e->next;
    if (e->next) e->next->prev = e->prev;
    __jit_debug_descriptor.relevant_entry = e;
    __jit_debug_descriptor.action_flag = 2;   // JIT_UNREGISTER_FN
    __jit_debug_register_code();
    unlock();
    m->host->free(m->debug_copy, m->debug_size, m->host->ctx);
    m->host->free(e, sizeof(jit_code_entry), m->host->ctx);
}

void discard(okld_module* m) {
    const okld_host* host = m->host;
    auto give = [&](void* p, okld_size n) { if (p) host->free(p, n, host->ctx); };
    give(m->own_phdr, static_cast<okld_size>(m->phentsize) * m->phnum);
    give(m->defines, m->defines_room * sizeof(node));
    give(m->uses, m->uses_room * sizeof(node_use));
    give(m->scope, m->scope_room * sizeof(okld_module*));
    give(m->bound, m->bound_room * sizeof(okld_module*));
    give(m->name, m->name_size);
    if (m->arena) host->release(m->arena, m->arena_size, host->ctx);
    if (m->base) host->release(m->base, m->span, host->ctx);
    give(m, sizeof *m);
}

}  // namespace okld

namespace {

// The file `okld debug-split' wrote for an image that keeps nothing for a debugger, where the
// host finds it; it is the image's, by the build-id both hold.
const void* debug_file_of(const okld_module* m, const unsigned char* bytes, okld_size n, okld_size& size) {
    const okld_host* h = m->host;
    const unsigned char *id = nullptr, *its = nullptr;
    okld_u32 length = 0, other = 0;
    if (!h->debug_file || !okld_is_split(bytes, n) || okld_build_id(bytes, n, &id, &length, nullptr) != 0) return nullptr;
    const void* file = h->debug_file(m->name, id, length, &size, h->ctx);
    if (!file) return nullptr;
    if (okld_build_id(file, size, &its, &other, nullptr) == 0 && other == length && equal(its, id, length)) return file;
    h->release_bytes(file, size, h->ctx);
    return nullptr;
}

// A debugger object retains link relocations and describes allocated sections
// at their actual addresses. The original executable bytes stay unchanged.
bool announce(okld_module* m, const unsigned char* bytes, okld_size n, okld_why* why) {
    const okld_host* h = m->host;
    if (!h->debugger) return true;
    void* copy_ = nullptr;
    okld_size size = 0, apart_size = 0;
    const void* apart = debug_file_of(m, bytes, n, apart_size);
    const bool described = debugger_image(apart ? apart : bytes, apart ? apart_size : n, reinterpret_cast<elf::u64>(m->base),
                                          h, &copy_, &size, why);
    if (apart) h->release_bytes(apart, apart_size, h->ctx);
    if (!described) return h->debugger == 2;
    auto* entry = static_cast<jit_code_entry*>(h->alloc(sizeof(jit_code_entry), h->ctx));
    if (!entry) {
        h->free(copy_, size, h->ctx);
        say(why, "no memory for the debugger registration");
        return false;
    }
    entry->symfile_addr = reinterpret_cast<const char*>(copy_);
    entry->symfile_size = size;
    entry->prev = nullptr;
    lock();
    entry->next = __jit_debug_descriptor.first_entry;
    if (entry->next) entry->next->prev = entry;
    __jit_debug_descriptor.first_entry = entry;
    __jit_debug_descriptor.relevant_entry = entry;
    __jit_debug_descriptor.action_flag = 1;   // JIT_REGISTER_FN
    __jit_debug_register_code();
    unlock();
    m->debug_entry = entry;
    m->debug_copy = copy_;
    m->debug_size = size;
    return true;
}

// Whether a relocation's symbol is one the module imports: named, and not
// defined by it.
bool imports(const okld_module* m, elf::u32 index) {
    return index != 0 && symbol_of(m, index).shndx == elf::shn_undef;
}

// THE PROGRAM'S OWN OF A NAME AN IMAGE DEFINES WEAKLY, or null. A weak definition
// says that the program may have one of its own, as it does in a link: the
// allocation functions of a run-time are defined so. The program's then serves
// every image that refers to the name, the one that defines it included.
void* programs_own(const okld_module* program, const okld_module* m, const char* name) {
    if (!program || program == m) return nullptr;
    bool weak = false;
    void* p = lookup(program, name, 0, &weak);
    return weak ? nullptr : p;
}

// WHERE A NAME AN IMAGE IMPORTS IS, or null. One that states a version is of the
// image it was linked with and of no other: what it meant there is what it
// means. Any other is the implementation's or the loader's (`resolve'), else of
// an image this one needs, the nearest first, else of those offered to all: the
// program with what it needs, and the images opened for it, of which `of' is told
// the one that has it (`find_offered'). A name the image defines itself is never
// looked for, but for a weak definition (above): no other image takes its place.
void* import_address(const okld_module* m, const okld_module* program, elf::u32 index, const char* name,
                     okld_module** of = nullptr) {
    bool weak = false;
    void* found = nullptr;
    if (const node_use* u = node_of(m, index)) {
        found = lookup(u->from, name, u->there, &weak);
    } else {
        const okld_host* host = m->host;
        if (void* p = host->resolve ? host->resolve(name, host->ctx) : nullptr) return p;
        for (okld_size k = 1; k < m->scope_count && !found; ++k) found = lookup(m->scope[k], name, 0, &weak);
        if (!found) return find_offered(name, of);
    }
    if (weak) if (void* p = programs_own(program, m, name)) return p;
    return found;
}

void unbound(const okld_module* m, elf::u32 index, const char* name, okld_why* why) {
    if (!why) return;
    sentence s(why->text, sizeof why->text);
    s << "the image imports '" << name << "', which ";
    if (const node_use* u = node_of(m, index)) s << u->from->name << " does not have";
    else s << "neither the implementation nor an image it needs provides";
}

template <class T>
T* obtained(const okld_host* host, okld_size count) {
    return static_cast<T*>(host->alloc(count * sizeof(T), host->ctx));
}

bool within(okld_module* const* list, okld_size count, const okld_module* m) {
    for (okld_size k = 0; k < count; ++k) if (list[k] == m) return true;
    return false;
}

// `of', which the caller holds and `m' took a name from, is held for `m' from here
// on: once, whatever else it takes.
bool bind_to(okld_module* m, okld_module* of) {
    if (within(m->bound, m->bound_count, of)) return okld_let_go(of) != 0;
    if (m->bound_count == m->bound_room) {
        const okld_size room = m->bound_room ? 2 * m->bound_room : 4;
        auto** wide = obtained<okld_module*>(m->host, room);
        if (!wide) { okld_release(of, m->host->call, nullptr); return false; }
        copy(wide, m->bound, m->bound_count * sizeof *wide);
        if (m->bound) m->host->free(m->bound, m->bound_room * sizeof *wide, m->host->ctx);
        m->bound = wide;
        m->bound_room = room;
    }
    m->bound[m->bound_count++] = of;
    return true;
}

// EACH RELOCATION WRITES A WRITABLE SEGMENT, or the image is refused: a
// segment that is not writable may be the file's own pages (okld_host::map),
// and a write the format does not allow (SPEC 12.2: no text relocation) is
// refused rather than made wherever its offset points.
// What a load applies: every relocation (anywhere), those naming a symbol (at
// a base, whose bytes hold the relative ones), or those naming an import (a
// snapshot, whose bytes hold what the initialisers made of the rest).
enum class applying { all, named, imports };

bool relocate(okld_module* m, const okld_module* program, const view& v, const writable& w, applying what, okld_why* why) {
    const bool placed = what != applying::all;
    const elf::u64 b = reinterpret_cast<elf::u64>(m->base);
    const elf::u16 machine = v.eh->machine;
    const elf::u64 wsz = v.word();
    auto put = [&](elf::u64 offset, elf::u64 value) { v.put_word(m->base + offset, value); };
    auto symbol_address = [&](elf::u32 index, bool& ok) -> elf::u64 {
        ok = true;
        if (index == 0) return 0;
        const auto s = symbol_of(m, index);
        const char* name = s.name < m->strsz ? m->strtab + s.name : "";
        if (s.shndx != elf::shn_undef) {
            if (elf::st_bind(s.info) == elf::stb_weak)
                if (void* p = programs_own(program, m, name)) return reinterpret_cast<elf::u64>(p);
            return s.shndx == elf::shn_abs ? s.value : b + s.value;
        }
        okld_module* of = nullptr;
        if (void* p = import_address(m, program, index, name, &of)) {
            if (!of || bind_to(m, of)) return reinterpret_cast<elf::u64>(p);
            ok = false;
            say(why, "no memory for the loader's record");
            return 0;
        }
        if (elf::st_bind(s.info) == elf::stb_weak) return 0;
        ok = false;
        unbound(m, index, name, why);
        return 0;
    };
    auto apply = [&](elf::i64 tag, elf::i64 size_tag) -> bool {
        const elf::u64 at = v.dynamic(tag, ~0ull), bytes = v.dynamic(size_tag);
        if (at == ~0ull || bytes == 0) return true;
        const unsigned char* table = m->base + at;
        for (elf::u64 k = 0; k < bytes / v.relocation_size(); ++k) {
            const elf::rela r = relocation_of(table, k, v.wide);
            const elf::u32 t = elf::r_type(r.info);
            if (t != none_type(v) && !w.holds(r.offset, wsz)) {
                say(why, "a relocation writes outside the image's writable segments (SPEC 12.2)");
                return false;
            }
            // AT ITS BASE THE RELATIVE ONES ARE ALREADY IN THE BYTES (SPEC
            // 12.3, openkal 0.23): what remains names a symbol.
            if (placed && !names_a_symbol(v, t)) continue;
            if (what == applying::imports && !imports(m, elf::r_sym(r.info))) continue;
            bool ok = true;
            const elf::u64 addend = static_cast<elf::u64>(r.addend);
            if (machine == elf::em_x86_64) {
                switch (t) {
                    case elf::r_x86_64_none: break;
                    case elf::r_x86_64_relative: put(r.offset, b + addend); break;
                    case elf::r_x86_64_64: put(r.offset, symbol_address(elf::r_sym(r.info), ok) + addend); break;
                    case elf::r_x86_64_glob_dat:
                    case elf::r_x86_64_jump_slot: put(r.offset, symbol_address(elf::r_sym(r.info), ok)); break;
                    default: say(why, "a relocation type the format does not allow (SPEC 12.2)"); return false;
                }
            } else if (machine == elf::em_386) {
                // i386 with explicit addends (-z rela): GLOB_DAT and JMP_SLOT
                // hold the symbol's address, as on x86-64.
                switch (t) {
                    case elf::r_386_none: break;
                    case elf::r_386_relative: put(r.offset, b + addend); break;
                    case elf::r_386_32: put(r.offset, symbol_address(elf::r_sym(r.info), ok) + addend); break;
                    case elf::r_386_glob_dat:
                    case elf::r_386_jmp_slot: put(r.offset, symbol_address(elf::r_sym(r.info), ok)); break;
                    default: say(why, "a relocation type the format does not allow (SPEC 12.2)"); return false;
                }
            } else {
                switch (t) {
                    case elf::r_aarch64_none: break;
                    case elf::r_aarch64_relative: put(r.offset, b + addend); break;
                    case elf::r_aarch64_abs64:
                    case elf::r_aarch64_glob_dat:
                    case elf::r_aarch64_jump_slot:
                        put(r.offset, symbol_address(elf::r_sym(r.info), ok) + addend); break;
                    default: say(why, "a relocation type the format does not allow (SPEC 12.2)"); return false;
                }
            }
            if (!ok) return false;
        }
        return true;
    };
    if (!apply(elf::dt_rela, elf::dt_relasz) || !apply(elf::dt_jmprel, elf::dt_pltrelsz)) return false;
    // DT_RELR: packed relative relocations, already in the bytes of an image
    // at its base.
    if (const elf::u64 at = v.dynamic(elf::dt_relr, ~0ull); !placed && at != ~0ull) {
        const elf::u64 bytes = v.dynamic(elf::dt_relrsz);
        const unsigned char* e = m->base + at;
        elf::u64 next = 0;   // the offset the first bit of a bitmap entry names
        bool ok = true;
        auto add = [&](elf::u64 offset) {
            ok = w.holds(offset, wsz);
            if (ok) put(offset, v.word_of(m->base + offset) + b);
        };
        // An entry is a word of the class: an address, or a bitmap of the
        // word's width less one.
        for (elf::u64 k = 0; ok && k < bytes / wsz; ++k) {
            const elf::u64 entry = v.word_of(e + k * wsz);
            if ((entry & 1) == 0) {
                add(entry);
                next = entry + wsz;
            } else {
                elf::u64 bits = entry >> 1;
                for (elf::u64 i = 0; ok && bits; ++i, bits >>= 1)
                    if (bits & 1) add(next + wsz * i);
                next += (wsz * 8 - 1) * wsz;
            }
        }
        if (!ok) {
            say(why, "a relocation writes outside the image's writable segments (SPEC 12.2)");
            return false;
        }
    }
    return true;
}

// WHERE AN IMAGE'S DATA COMES FROM WHEN IT IS AT A BASE: blocks of bytes that
// are, at their addresses, what its writable segments hold --- the stored
// segments of its placement (SPEC 12.4, type 3), in its own file, or a
// loader's prepared copy (type 5), a file of its own --- and, for a snapshot,
// the memory its initialisers obtained.
struct source {
    const unsigned char* bytes = nullptr;   // the file the blocks are in
    size                 n = 0;
    elf::u64             base = 0;
    okld_prepared_block  block[OKLD_PREPARED_MAX];
    elf::u32             count = 0;
    bool                 snapshot = false;
    elf::u64             arena = 0, arena_size = 0;
};

// The 64 KiB blocks of a writable segment a relocation naming a symbol writes:
// they are written on every start, so they are not a file's read-only pages.
struct named_blocks {
    elf::u64 first = 0;
    bool     named[1024] = {};
    elf::u64 count = 0;
};

constexpr elf::u64 block_size = 65536;

void mark_named(const view& v, elf::u64 from, elf::u64 to, named_blocks& out) {
    out.first = round_down(from, block_size);
    out.count = (round_up(to, block_size) - out.first) / block_size;
    if (out.count > 1024) out.count = 1024;
    auto mark = [&](elf::i64 tag, elf::i64 size_tag) {
        const auto n = v.relocation_count(tag, size_tag);
        const elf::u64 w = v.word();
        for (size k = 0; k < n; ++k) {
            const auto r = v.relocation(tag, k);
            if (!names_a_symbol(v, elf::r_type(r.info))) continue;
            const elf::u64 o = r.offset;
            if (o + w <= from || o >= to) continue;
            const elf::u64 a = (o > out.first ? o - out.first : 0) / block_size;
            const elf::u64 b = (o + w - 1 - out.first) / block_size;
            if (a < out.count) out.named[a] = true;
            if (b < out.count) out.named[b] = true;
        }
    };
    mark(elf::dt_rela, elf::dt_relasz);
    mark(elf::dt_jmprel, elf::dt_pltrelsz);
}

// A block's bytes into the region at `region', which begins at `at' (the
// image's base, or a snapshot's arena) and holds `span' bytes: each 64 KiB of
// it the block covers whole is the file's pages where the host can make it so
// --- written privately, or read only where it lies in the read-only-after-
// relocation range and no relocation naming a symbol writes it --- and the rest
// is copied. A run of blocks alike is one request.
void place_block(const okld_host* host, unsigned char* region, elf::u64 at, elf::u64 span,
                 const source& src, const okld_prepared_block& b, elf::u64 relro_from, elf::u64 relro_to,
                 const named_blocks& named) {
    const elf::u64 lo = b.address - at, hi = lo + b.size;   // in the region
    const elf::u64 g = host->granularity(host->ctx);
    auto how_of = [&](elf::u64 chunk) -> int {
        const elf::u64 image_lo = chunk + at - src.base;   // as an address of the image
        const bool relro = image_lo >= relro_from && image_lo + block_size <= relro_to;
        const elf::u64 k = (image_lo - named.first) / block_size;
        const bool written = image_lo < named.first || k >= named.count || named.named[k];
        return relro && !written ? 0 : OKLD_MAP_WRITE;
    };
    elf::u64 c = round_up(lo, block_size);
    // The head before the first whole block, copied.
    const elf::u64 head_end = c < hi ? c : hi;
    if (head_end > lo) copy(region + lo, src.bytes + b.offset, head_end - lo);
    while (c < hi) {
        const elf::u64 room = hi - c;
        // The tail of the block: whole to the granularity where it ends the
        // span's writable part, copied otherwise.
        elf::u64 len = room >= block_size ? block_size : 0;
        if (len == 0) {
            const elf::u64 rounded = round_up(room, g);
            len = c + rounded <= span ? rounded : 0;
        }
        bool mapped = false;
        if (len != 0 && host->map) {
            const int how = how_of(c);
            elf::u64 run = len;
            while (run % block_size == 0 && c + run + block_size <= hi && how_of(c + run) == how) run += block_size;
            if (c + run < hi && hi - (c + run) < block_size) {
                const elf::u64 tail = round_up(hi - (c + run), g);
                if (c + run + tail <= span && how_of(c + run) == how) run += tail;
            }
            // The data an image at a base starts with, read in with it where
            // the host reads everything ahead; a snapshot's is read as it is
            // touched (a start touches little of what its initialisers made).
            const int ahead = host->prefetch >= 2 && !src.snapshot ? OKLD_MAP_PREFETCH : 0;
            if (host->map(region, c, run, src.bytes, b.offset + (c - lo), how | ahead, host->ctx) == 0) {
                mapped = true;
                c += run;
            }
        }
        if (!mapped) {
            const elf::u64 n = room < block_size ? room : block_size;
            copy(region + c, src.bytes + b.offset + (c - lo), n);
            c += n;
        }
    }
}

// The pages an image states it touches when it starts (SPEC 12.4, type 4), as
// a set of the 64 KiB blocks of its file.
struct touched {
    okld_u32 ranges[2 * OKLD_TOUCH_MAX];
    okld_u32 count = 0;
    bool holds(elf::u64 file_block) const {
        for (okld_u32 i = 0; i < count; ++i)
            if (file_block >= ranges[2 * i] && file_block < static_cast<elf::u64>(ranges[2 * i]) + ranges[2 * i + 1])
                return true;
        return false;
    }
};

// A declined run is copied alone: earlier runs may already be read-only
// file mappings. Recopying the segment after a later refusal writes those
// pages (for example, when Windows refuses a final run below 64 KiB).
int map_or_copy(const okld_host* host, unsigned char* region, elf::u64 lo, elf::u64 hi,
                const void* bytes, elf::u64 from, int how) {
    if (host->map(region, lo, hi - lo, bytes, from, how, host->ctx) == 0) return 0;
    copy(region + lo, static_cast<const unsigned char*>(bytes) + from, hi - lo);
    if (how & OKLD_MAP_EXECUTE) {
        if (host->publish(region, lo, hi - lo, host->ctx) != 0) return -1;
        sync_instructions(region + lo, region + hi);
    }
    return 0;
}

// A segment that is the file's pages: in runs that are read in now and runs
// that are not, where the image states its touches and the host reads ahead.
// Runs a few blocks apart are joined: a request costs more than the pages.
int map_segment(const okld_host* host, unsigned char* region, elf::u64 lo, elf::u64 hi, const void* bytes,
                elf::u64 from, int how, const touched* t) {
    if (!t || t->count == 0) return map_or_copy(host, region, lo, hi, bytes, from, how);
    const elf::u64 blocks = (hi - lo + block_size - 1) / block_size;
    auto is_touched = [&](elf::u64 k) { return t->holds((from + k * block_size) / block_size); };
    elf::u64 k = 0;
    while (k < blocks) {
        const bool on = is_touched(k);
        elf::u64 e = k + 1;
        for (;;) {
            while (e < blocks && is_touched(e) == on) ++e;
            // A gap of at most two blocks inside a run read in is read in too.
            if (on && e < blocks) {
                elf::u64 g2 = e;
                while (g2 < blocks && !is_touched(g2) && g2 - e < 3) ++g2;
                if (g2 < blocks && g2 - e < 3 && is_touched(g2)) { e = g2; continue; }
            }
            break;
        }
        const elf::u64 a = lo + k * block_size, z = e == blocks ? hi : lo + e * block_size;
        if (map_or_copy(host, region, a, z, bytes, from + k * block_size, how | (on ? OKLD_MAP_PREFETCH : 0)) != 0)
            return -1;
        k = e;
    }
    return 0;
}

// The placement an image states, as a source in its own file.
bool placement_source(const view& v, const placement& p, const void* bytes, source& out) {
    out.bytes = static_cast<const unsigned char*>(bytes);
    out.n = v.len;
    out.base = p.base;
    out.count = 0;
    for (elf::u32 i = 0; i < p.count && out.count < OKLD_PREPARED_MAX; ++i)
        out.block[out.count++] = okld_prepared_block{ p.base + p.e[i].vaddr, p.e[i].offset, p.e[i].size };
    return true;
}

// --- one load ----------------------------------------------------------------------

// An image being loaded, until it is one of the process's: where a step fails
// it is given up whole, with its hold on what it needs and on what it was bound to.
struct attempt {
    okld_module* m = nullptr;
    attempt() = default;
    attempt(const attempt&) = delete;
    attempt& operator=(const attempt&) = delete;
    ~attempt() {
        if (!m) return;
        for (okld_size k = m->bound_count; k > 0; --k) okld_release(m->bound[k - 1], m->host->call, nullptr);
        for (okld_size k = m->needed_count; k > 0; --k) okld_release(m->scope[k], m->host->call, nullptr);
        discard(m);
    }
};

const char* last_part(const char* s) {
    const char* p = s;
    for (; *s; ++s) if (*s == '/' || *s == '\\') p = s + 1;
    return p;
}

// The images being loaded, each for the one before it.
struct loading { const char* name; const loading* before; const okld_module* image; };

// The program: the process's, or what is being loaded where it has none yet and
// what is loaded can be entered.
const okld_module* program_of(const loading& self) {
    if (const okld_module* p = okld_program()) return p;
    const loading* l = &self;
    while (l->before) l = l->before;
    return l->image->entry ? l->image : nullptr;
}

int load_image(const void* bytes, okld_size n, const char* name, const okld_host* host, const source* prepared,
               const loading* before, okld_module** out, okld_why* why);

bool make_record(attempt& a, const view& v, const char* name, const okld_host* host, okld_why* why) {
    auto* m = obtained<okld_module>(host, 1);
    if (!m) { say(why, "no memory for the loader's record"); return false; }
    fill(m, 0, sizeof *m);
    a.m = m;
    m->host = host;
    m->references = 1;
    if (!name) name = "";
    m->name_size = length(name) + 1;
    m->name = obtained<char>(host, m->name_size);
    if (!m->name) { say(why, "no memory for the loader's record"); return false; }
    copy(m->name, name, m->name_size);
    // A program is not opened a second time, so one whose link gave it no
    // identity is not read whole for one.
    m->contains = build_id(v);
    if (!m->contains.known() && v.eh->entry == 0) m->contains = content_of(v);
    return true;
}

// An image another needs: one the process holds under that name, else the file
// the host finds, which may be one it holds under another.
okld_module* needed_image(const okld_host* host, const char* need, const loading& self, okld_why* why) {
    if (okld_module* held = hold_named(need)) return held;
    for (const loading* l = &self; l; l = l->before)
        if (equal(last_part(l->name), last_part(need))) {
            say(why, "'", need, "' needs itself, through what it needs: there is no order to start them in");
            return nullptr;
        }
    okld_size size = 0;
    const void* bytes = host->find_needed ? host->find_needed(need, &size, host->ctx) : nullptr;
    if (!bytes) { say(why, "the image needs '", need, "', which is not found"); return nullptr; }
    const char* found = host->needed_name ? host->needed_name(bytes, host->ctx) : nullptr;
    okld_module* m = nullptr;
    load_image(bytes, size, found ? found : need, host, nullptr, &self, &m, why);
    if (host->release_bytes) host->release_bytes(bytes, size, host->ctx);
    return m;
}

// The scope of an image whose needs are loaded: those, then what they need,
// nearest first.
bool widen_scope(okld_module* m, okld_why* why) {
    okld_size room = m->scope_count;
    for (okld_size k = 1; k <= m->needed_count; ++k) room += m->scope[k]->scope_count - 1;
    if (room == m->scope_count) return true;
    auto** wide = obtained<okld_module*>(m->host, room);
    if (!wide) { say(why, "no memory for the loader's record"); return false; }
    okld_size count = m->scope_count;
    copy(wide, m->scope, count * sizeof *wide);
    auto add = [&](const okld_module* of) {
        for (okld_size k = 1; k <= of->needed_count; ++k)
            if (!within(wide, count, of->scope[k])) wide[count++] = of->scope[k];
    };
    for (okld_size k = 1; k < count; ++k) add(wide[k]);
    m->host->free(m->scope, m->scope_room * sizeof *wide, m->host->ctx);
    m->scope = wide;
    m->scope_room = room;
    m->scope_count = count;
    return true;
}

// WHAT THE IMAGE NEEDS, FIRST.
bool load_needed(okld_module* m, const view& v, const source* prepared, const loading& self, okld_why* why) {
    size entries = 0, count = 0;
    const auto* dyn = v.dynamic_table(entries);
    for (size k = 0; dyn && k < entries && dyn[k].tag != elf::dt_null; ++k) count += dyn[k].tag == elf::dt_needed;
    m->scope = obtained<okld_module*>(m->host, count + 1);
    if (!m->scope) { say(why, "no memory for the loader's record"); return false; }
    m->scope_room = count + 1;
    m->scope[m->scope_count++] = m;
    for (size k = 0; dyn && k < entries && dyn[k].tag != elf::dt_null; ++k) {
        if (dyn[k].tag != elf::dt_needed) continue;
        const char* need = v.string(dyn[k].val);
        if (!need) { say(why, "the name of an image it needs lies beyond the file"); return false; }
        if (prepared && prepared->snapshot) {
            say(why, "a snapshot of an image that needs '", need, "' is refused: that image would start without its own");
            return false;
        }
        okld_module* needed = needed_image(m->host, need, self, why);
        if (!needed) return false;
        if (within(m->scope, m->scope_count, needed)) { okld_release(needed, nullptr, nullptr); continue; }
        m->scope[m->scope_count++] = needed;
        ++m->needed_count;
    }
    return widen_scope(m, why);
}

// What the steps of one load share.
struct placing {
    const view&      v;
    const void*      bytes;
    okld_size        n;
    const okld_host* host;
    okld_module*     m;
    okld_why*        why;
    okld_size        g = 0;            // the environment's granularity
    placement        stated{};         // the base the image states, and the data it holds for it
    source           own{};
    const source*    src = nullptr;    // where its data comes from at a base; null: anywhere, and relocated
    writable         w{};
    bool             mapped[32] = {};  // the segments that are the file's own pages
    // The read-only-after-relocation range, whose pages an image at its base
    // need not write: those no symbol relocation writes are the file's.
    elf::u64         relro_from = 0, relro_to = 0;
};

bool reserve_span(placing& p, const source* prepared) {
    const view& v = p.v;
    const okld_host* host = p.host;
    okld_module* m = p.m;
    auto refused = [&](const char* s) { say(p.why, s); return false; };
    p.g = host->granularity(host->ctx);
    // The span, reserved once: the image's parts lie at fixed distances.
    for (unsigned k = 0; k < v.eh->phnum; ++k)
        if (v.ph[k].type == elf::pt_load && v.ph[k].vaddr + v.ph[k].memsz > m->span) m->span = v.ph[k].vaddr + v.ph[k].memsz;
    m->span = round_up(m->span, p.g);
    // AT ITS BASE WHERE THE IMAGE STATES ONE AND THE HOST CAN PLACE IT THERE
    // (SPEC 12.3, openkal 0.23): its writable segments are then the bytes it
    // stores for that base, and no relative relocation is applied. A prepared
    // copy (type 5, 0.4) brings a base of its own and the data for it, and is
    // refused rather than placed elsewhere: the bytes are for that base alone.
    // Otherwise anywhere, and every relocation is.
    if (prepared) {
        if (!host->reserve_at || prepared->base % p.g != 0) return refused("the prepared copy's base cannot be reserved here");
        m->base = static_cast<unsigned char*>(host->reserve_at(reinterpret_cast<void*>(prepared->base), m->span, host->ctx));
        if (!m->base) return refused("the prepared copy's base is not free");
        p.src = prepared;
    } else if (host->reserve_at && read_placement(v, p.stated) && p.stated.base % p.g == 0) {
        m->base = static_cast<unsigned char*>(host->reserve_at(reinterpret_cast<void*>(p.stated.base), m->span, host->ctx));
        if (m->base) { placement_source(v, p.stated, p.bytes, p.own); p.src = &p.own; }
    }
    if (!p.src) m->base = static_cast<unsigned char*>(host->reserve(m->span, host->ctx));
    if (!m->base) return refused("the address space for the image could not be reserved");
    // A SNAPSHOT'S ARENA, after the span: the memory its initialisers obtained,
    // at the addresses they were given.
    if (p.src && p.src->snapshot && p.src->arena_size != 0) {
        m->arena = static_cast<unsigned char*>(host->reserve_at(reinterpret_cast<void*>(p.src->arena), p.src->arena_size, host->ctx));
        if (!m->arena) return refused("the snapshot's arena is not free");
        m->arena_size = p.src->arena_size;
    }
    return true;
}

// A segment nothing writes that shares no granule with another is mapped, and
// what is mapped of it is `lo' to `hi' from `from' in the file.
bool file_pages(const placing& p, unsigned k, elf::u64& lo, elf::u64& hi, elf::u64& from) {
    const auto& s = p.v.ph[k];
    if (!p.host->map || k >= 32 || s.filesz != s.memsz || s.filesz == 0
        || s.vaddr % file_alignment != s.offset % file_alignment) return false;
    lo = round_down(s.vaddr, file_alignment);
    hi = round_up(s.vaddr + s.filesz, p.g);
    from = s.offset - (s.vaddr - lo);
    if (from + (hi - lo) > p.n) return false;
    for (unsigned j = 0; j < p.v.eh->phnum; ++j) {
        const auto& q = p.v.ph[j];
        if (j == k || q.type != elf::pt_load) continue;
        if (round_down(q.vaddr, p.g) < hi && lo < round_up(q.vaddr + q.memsz, p.g)) return false;
    }
    return true;
}

// Each segment is its file bytes and then zeros to its size in memory: the
// region is zero when it is returned (openkal 0.23), so the zeros are not
// written and a page of them is resident only once the program touches it.
// What lies between segments is no segment's and is not written either.
//
// A SEGMENT NOTHING WRITES IS THE FILE'S OWN PAGES where the host can make
// it so (0.3, openkal 0.21): instructions and read-only data are the file's
// bytes unchanged, and a copy of them made each program that started write
// and hold the whole of them --- 54 MB and 14 000 page faults before the
// first instruction of a language server, where a program of the
// environment pays for the pages it touches. Mapped from the alignment
// below the segment to the granule above its end, which no other segment
// shares; otherwise, and where the host declines, copied.
bool place_segments(placing& p) {
    const view& v = p.v;
    okld_module* m = p.m;
    auto refused = [&](const char* s) { say(p.why, s); return false; };
    touched t;
    if (p.host->prefetch) t.count = okld_touches(p.bytes, p.n, t.ranges, OKLD_TOUCH_MAX);
    for (unsigned k = 0; k < v.eh->phnum; ++k) {
        const auto& s = v.ph[k];
        if (s.type == elf::pt_gnu_relro) { p.relro_from = s.vaddr; p.relro_to = s.vaddr + s.memsz; }
        if (s.type != elf::pt_load) continue;
        if (s.offset + s.filesz > p.n) return refused("a segment extends beyond the file");
        if (s.filesz > s.memsz) return refused("a segment holds more of the file than its size in memory");
        elf::u64 lo = 0, hi = 0, from = 0;
        if (s.flags & elf::pf_w) {
            if (p.w.count == 8) return refused("the image has more than eight writable segments");
            p.w.from[p.w.count] = s.vaddr; p.w.to[p.w.count] = s.vaddr + s.memsz; ++p.w.count;
            // AT A BASE THE DATA IS THE SOURCE'S (place_data), not the file's bytes.
            if (p.src) continue;
        } else if (file_pages(p, k, lo, hi, from)) {
            if (map_segment(p.host, m->base, lo, hi, p.bytes, from, (s.flags & elf::pf_x) ? OKLD_MAP_EXECUTE : 0,
                            p.host->prefetch ? &t : nullptr) != 0)
                return refused("the environment refused to make a copied run of the image's instructions executable");
            p.mapped[k] = true;
            continue;
        }
        copy(m->base + s.vaddr, static_cast<const unsigned char*>(p.bytes) + s.offset, s.filesz);
    }
    return true;
}

// THE DATA OF AN IMAGE AT A BASE (0.4): each block of the source at its
// address, the file's pages written privately where the host can make them
// so (openkal 0.23, KAL_EXEC_MAP_WRITE) --- shared until the program writes
// a page, as a program of the environment's data is --- and copied where it
// cannot. A snapshot's blocks are the whole of the data and of the arena.
bool place_data(placing& p) {
    if (!p.src) return true;
    const source& src = *p.src;
    okld_module* m = p.m;
    // The blocks a relocation naming a symbol writes, over the writable
    // segments together: those are not a file's read-only pages.
    named_blocks named;
    elf::u64 lo = ~0ull, hi = 0;
    for (elf::u32 k = 0; k < p.w.count; ++k) {
        if (p.w.from[k] < lo) lo = p.w.from[k];
        if (p.w.to[k] > hi) hi = p.w.to[k];
    }
    if (p.w.count) mark_named(p.v, lo, hi, named);
    for (elf::u32 i = 0; i < src.count; ++i) {
        const okld_prepared_block& b = src.block[i];
        if (m->arena && b.address >= src.arena && b.address - src.arena < src.arena_size) {
            if (b.size <= src.arena_size - (b.address - src.arena))
                place_block(p.host, m->arena, src.arena, src.arena_size, src, b, 0, 0, named);
            continue;
        }
        if (b.address < src.base || !p.w.holds(b.address - src.base, b.size)) {
            say(p.why, "a block of the prepared data lies outside the image's writable segments");
            return false;
        }
        place_block(p.host, m->base, src.base, m->span, src, b, p.relro_from, p.relro_to, named);
    }
    return true;
}

bool record_headers(placing& p) {
    const view& v = p.v;
    okld_module* m = p.m;
    m->entry = v.eh->entry;
    m->phnum = v.eh->phnum;
    m->phentsize = v.eh->phentsize;
    const elf::u64 phbytes = static_cast<elf::u64>(m->phentsize) * m->phnum;
    for (unsigned k = 0; k < v.eh->phnum; ++k)
        if (v.ph[k].type == elf::pt_load && v.eh->phoff >= v.ph[k].offset && v.eh->phoff + phbytes <= v.ph[k].offset + v.ph[k].filesz)
            m->phdr = m->base + v.ph[k].vaddr + (v.eh->phoff - v.ph[k].offset);
    if (m->phdr) return true;
    // THE LOADER KEEPS NO POINTER INTO THE CALLER'S BYTES, which the caller may
    // release once the image is loaded: program headers no segment holds are
    // copied into the record, as the image states them.
    m->own_phdr = obtained<unsigned char>(p.host, phbytes);
    if (!m->own_phdr) { say(p.why, "no memory for the image's program headers"); return false; }
    copy(m->own_phdr, v.data + v.eh->phoff, phbytes);
    m->phdr = m->own_phdr;
    return true;
}

void record_tables(okld_module* m, const view& v) {
    m->wide = v.wide;
    m->machine = v.eh->machine;
    m->symtab = m->base + v.dynamic(elf::dt_symtab);
    m->strtab = reinterpret_cast<const char*>(m->base + v.dynamic(elf::dt_strtab));
    m->strsz = v.dynamic(elf::dt_strsz);
    if (const elf::u64 s = v.dynamic(elf::dt_soname, ~0ull); s != ~0ull && v.string(s)) m->soname = m->strtab + s;
    if (const elf::u64 h = v.dynamic(elf::dt_hash, ~0ull); h != ~0ull) m->hash = reinterpret_cast<const elf::u32*>(m->base + h);
    if (const elf::u64 h = v.dynamic(elf::dt_gnu_hash, ~0ull); h != ~0ull) m->gnu_hash = reinterpret_cast<const elf::u32*>(m->base + h);
    m->init = v.dynamic(elf::dt_init); m->fini = v.dynamic(elf::dt_fini);
    m->init_array = v.dynamic(elf::dt_init_array); m->init_arraysz = v.dynamic(elf::dt_init_arraysz);
    m->fini_array = v.dynamic(elf::dt_fini_array); m->fini_arraysz = v.dynamic(elf::dt_fini_arraysz);
    m->rela = v.dynamic(elf::dt_rela, ~0ull); m->relasz = v.dynamic(elf::dt_relasz);
    m->jmprel = v.dynamic(elf::dt_jmprel, ~0ull); m->pltrelsz = v.dynamic(elf::dt_pltrelsz);
}

// READ-ONLY AFTER RELOCATION (openkal 0.23): the addresses of functions and
// data relocation wrote, made read-only now, as a program of the
// environment's are by its loader --- for good where the image is never
// unloaded. The whole pages of the range: its first and last may share a
// page with data that is written.
void seal_relro(const placing& p) {
    if (!p.host->seal || p.relro_to <= p.relro_from) return;
    const elf::u64 lo = round_up(p.relro_from, p.g), hi = round_down(p.relro_to, p.g);
    if (hi > lo) p.host->seal(p.m->base, lo, hi - lo, p.host->permanent, p.host->ctx);
}

// Publish what executes and was copied; the rest stays writable. A segment
// that is the file's pages is executable already, and its bytes reached
// memory through the environment rather than through this loader's data
// path, so its instructions need no maintenance here either.
bool publish_code(const placing& p) {
    for (unsigned k = 0; k < p.v.eh->phnum; ++k) {
        const auto& s = p.v.ph[k];
        if (s.type != elf::pt_load || !(s.flags & elf::pf_x) || (k < 32 && p.mapped[k])) continue;
        const elf::u64 from = round_down(s.vaddr, p.g), to = round_up(s.vaddr + s.memsz, p.g);
        if (p.host->publish(p.m->base, from, to - from, p.host->ctx) != 0) {
            say(p.why, "the environment refused to make the image's instructions executable");
            return false;
        }
        sync_instructions(p.m->base + s.vaddr, p.m->base + s.vaddr + s.memsz);
    }
    return true;
}

int load_image(const void* bytes, okld_size n, const char* name, const okld_host* host, const source* prepared,
               const loading* before, okld_module** out, okld_why* why) {
    view v;
    if (!open(bytes, n, v, why ? why->text : nullptr, why ? sizeof why->text : 0)) return -1;
    if (char reason[256]; okld_check(bytes, n, nullptr, [](const char*, void*) { return 1; },
                                     [](const char* s, void* c) { auto* r = static_cast<char*>(c); if (!*r) copy(r, s, length(s) + 1 > 256 ? 255 : length(s) + 1); },
                                     (reason[0] = 0, reason)) > 0) {
        say(why, "the image does not follow the format: ", reason);
        return -1;
    }
    attempt a;
    if (!make_record(a, v, name, host, why)) return -1;
    okld_module* m = a.m;
    // THE SAME FILE IS THE SAME IMAGE, held once more; another of the same name
    // is another image beside it.
    if (okld_module* held = hold_content(m->contains)) { *out = held; return 0; }
    const char* soname = v.string(v.dynamic(elf::dt_soname, ~0ull));
    const loading self{ soname ? soname : m->name, before, m };
    placing p{ .v = v, .bytes = bytes, .n = n, .host = host, .m = m, .why = why };
    // PLACED BEFORE WHAT IT NEEDS IS LOADED: as that is bound, a program is asked
    // for the names it has its own of.
    if (!reserve_span(p, prepared) || !place_segments(p) || !place_data(p) || !record_headers(p)) return -1;
    record_tables(m, v);
    if (!load_needed(m, v, prepared, self, why)) return -1;
    // The versions of what it needs are compared before a name is bound.
    if (!read_nodes(v, m, why)) return -1;
    const applying what = !p.src ? applying::all : p.src->snapshot ? applying::imports : applying::named;
    if (!relocate(m, program_of(self), v, p.w, what, why)) return -1;
    seal_relro(p);
    // A SNAPSHOT'S INITIALISERS HAVE RUN: what they made is its data.
    if (p.src && p.src->snapshot) m->initialised = true;
    if (!publish_code(p) || !announce(m, static_cast<const unsigned char*>(bytes), n, why)) return -1;
    enter_table(m);
    a.m = nullptr;
    *out = m;
    if (host->came) host->came(m, bytes, n, host->ctx);
    return 0;
}

}  // namespace

extern "C" int okld_load(const void* bytes, okld_size n, const char* name, const okld_host* host,
                         okld_module** out, okld_why* why) {
    return load_image(bytes, n, name, host, nullptr, nullptr, out, why);
}

extern "C" int okld_load_prepared(const void* bytes, okld_size n, const char* name, const okld_host* host,
                                  const void* prepared, okld_size prepared_size, okld_module** out, okld_why* why) {
    okld_prepared_info info{};
    source src;
    if (okld_prepared(prepared, prepared_size, &info, src.block, OKLD_PREPARED_MAX) != 0
        || info.count > OKLD_PREPARED_MAX) {
        say(why, "not a prepared copy of an image (SPEC 12.4, type 5)");
        return -1;
    }
    src.bytes = static_cast<const unsigned char*>(prepared);
    src.n = prepared_size;
    src.base = info.base;
    src.count = info.count;
    src.snapshot = (info.flags & OKLD_PREPARED_SNAPSHOT) != 0;
    src.arena = info.arena;
    src.arena_size = info.arena_size;
    for (elf::u32 i = 0; i < src.count; ++i)
        if (src.block[i].offset > prepared_size || src.block[i].size > prepared_size - src.block[i].offset) {
            say(why, "a block of the prepared copy lies beyond its file");
            return -1;
        }
    return load_image(bytes, n, name, host, &src, nullptr, out, why);
}

extern "C" int okld_bound_imports(okld_module* m, int (*each)(void*, okld_u64, const char*, void*), void* ctx) {
    if (!m || !each) return 0;
    const elf::u64 tables[2][2] = { { m->rela, m->relasz }, { m->jmprel, m->pltrelsz } };
    for (const auto& t : tables) {
        if (t[0] == ~0ull) continue;
        const unsigned char* table = m->base + t[0];
        const elf::u64 entry = m->wide ? sizeof(elf::rela) : sizeof(elf::rela32);
        for (elf::u64 k = 0; k < t[1] / entry; ++k) {
            const elf::rela r = relocation_of(table, k, m->wide);
            const elf::u32 index = elf::r_sym(r.info);
            if (!imports(m, index)) continue;
            const auto sym = symbol_of(m, index);
            const char* name = sym.name < m->strsz ? m->strtab + sym.name : "";
            auto value = reinterpret_cast<elf::u64>(import_address(m, okld_program(), index, name));
            // The addend counts where the relocation adds it: every type but
            // GLOB_DAT and JUMP_SLOT of x86-64 and of i386.
            const elf::u32 type = elf::r_type(r.info);
            const bool adds = m->machine == elf::em_x86_64 ? type != elf::r_x86_64_glob_dat && type != elf::r_x86_64_jump_slot
                            : m->machine == elf::em_386    ? type != elf::r_386_glob_dat && type != elf::r_386_jmp_slot
                                                           : true;
            if (value != 0 && adds) value += static_cast<elf::u64>(r.addend);
            if (const int stop = each(m->base + r.offset, value, name, ctx)) return stop;
        }
    }
    return 0;
}

extern "C" void* okld_symbol(okld_module* m, const char* name) { return lookup(m, name); }
extern "C" void* okld_find(okld_module* m, const char* name) {
    if (!m) return find_offered(name);
    for (okld_size k = 0; k < m->scope_count; ++k)
        if (void* p = lookup(m->scope[k], name)) return p;
    return nullptr;
}
extern "C" okld_module* okld_needed(okld_module* m, okld_size index) { return index < m->needed_count ? m->scope[index + 1] : nullptr; }
extern "C" void* okld_entry(okld_module* m) { return m->entry ? m->base + m->entry : nullptr; }
extern "C" void* okld_base(okld_module* m) { return m->base; }
extern "C" const char* okld_name(okld_module* m) { return m->name; }

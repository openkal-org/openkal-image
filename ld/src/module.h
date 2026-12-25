// An image of the process, as the loader keeps it.
//
// load.cpp places an image and binds its names; table.cpp keeps the images of
// the process: who holds one, how it ends, how they are walked; nodes.cpp reads
// the versions of names.
#pragma once
#include <okld.h>
#include "image.h"

namespace okld {

// WHAT AN IMAGE CONTAINS, as a word that is equal for equal files: the identity
// its link gave it (the GNU build id, a digest of what was linked, which
// survives a strip, a seal and a placement), else a digest of its bytes. Zero:
// not known, and equal to nothing.
struct content {
    elf::u64 a, b;
    bool known() const { return (a | b) != 0; }
    bool operator==(const content& o) const { return known() && a == o.a && b == o.b; }
};
content content_of(const view& v);

// A version node an image defines, by its number in the image; and one it uses,
// by its number here and in the image that defines it (`from').
struct node     { const char* name; elf::u16 number; };
struct node_use { okld_module* from; elf::u16 here, there; };
// No definition has this number: a node the image that should define it lacks,
// which the reference may do without.
constexpr elf::u16 node_absent = 0xffff;

using enter = void (*)(void* fn, void* ctx);

}  // namespace okld

struct okld_module {
    okld_module*      next;             // the image that came after it
    okld_module*      gone;             // one that left before it, and is still in memory (table.cpp)
    const okld_host*  host;
    unsigned char*    base;
    okld::elf::u64    span;
    // A snapshot's memory, after the span.
    unsigned char*    arena;
    okld::elf::u64    arena_size;
    // The program headers as the image states them, of its class: within the
    // mapped image, or `own_phdr', a copy, when no segment holds them.
    const void*       phdr;
    unsigned char*    own_phdr;
    okld::elf::u32    phnum, phentsize;
    okld::elf::u64    entry;
    char*             name;             // as it was opened
    okld_size         name_size;
    const char*       soname;           // what an image that needs it calls it, or null
    okld::content     contains;
    // WHERE ITS NAMES ARE LOOKED FOR: itself, then what it needs in the order
    // it states them (`needed_count' of them), then what those need, nearest
    // first, each once.
    okld_module**     scope;
    okld_size         scope_count, scope_room, needed_count;
    // THE IMAGES IT TOOK A NAME FROM WITHOUT NEEDING THEM, of those offered to
    // all: held once each and started before it, as what it needs is.
    okld_module**     bound;
    okld_size         bound_count, bound_room;

    int               references;       // who holds it (table.cpp)
    bool              later;            // one of them goes when the next image is opened or closed
    const oki_ends*   ends;             // what its run-time asked to be told (oki.h)
    bool              global;           // offered to images that do not need it
    bool              initialised, finalised, ending;
    okld::elf::u64    order;            // when it was started, among the others

    // Within the mapped image, from its dynamic table, of the image's class.
    bool                    wide;
    const unsigned char*    symtab;
    const char*             strtab;
    okld::elf::u64          strsz;
    const okld::elf::u32*   hash;       // DT_HASH
    const okld::elf::u32*   gnu_hash;   // DT_GNU_HASH
    const okld::elf::u16*   versym;     // DT_VERSYM: each symbol's version, or null
    okld::elf::u64          init, fini, init_array, init_arraysz, fini_array, fini_arraysz;
    okld::node*             defines;    // the version nodes it defines, the last the newest
    okld_size               defines_count, defines_room;
    okld::node_use*         uses;       // and those it uses
    okld_size               uses_count, uses_room;
    // The relocation tables, within the mapped image (okld_bound_imports).
    okld::elf::u64          rela, relasz, jmprel, pltrelsz;
    okld::elf::u16          machine;

    void*             debug_entry;      // the GDB JIT record
    void*             debug_copy;
    okld_size         debug_size;
};

namespace okld {

// --- load.cpp -------------------------------------------------------------------

void say(okld_why* why, const char* a, const char* b = nullptr, const char* c = nullptr);
elf::sym symbol_of(const okld_module* m, elf::u32 index);
// What an image itself exports under a name: defined, and not local. With a
// `version', the number of a node in this image, the definition of that node;
// with none, the one a new image is linked with, since a definition kept for
// earlier images alone is marked so. `weak' is told whether it is a weak one.
void* lookup(const okld_module* m, const char* name, elf::u16 version = 0, bool* weak = nullptr);
// The record and all it owns, its place in memory included; not what it needs.
void discard(okld_module* m);
// The debugger is told that the image leaves.
void withdraw(okld_module* m);

// --- table.cpp ------------------------------------------------------------------

void lock();
void unlock();
void enter_table(okld_module* m);
// An image of the process that another needs by `name', or one of a content, held
// once more; or null.
okld_module* hold_named(const char* name);
okld_module* hold_content(const content& c);
// What the program and the images offered to all export under a name. `of' is told
// which of those images has it, held once more; nothing holds the program's.
void* find_offered(const char* name, okld_module** of = nullptr);

// --- nodes.cpp ------------------------------------------------------------------

// The nodes an image defines, and those it uses, each found in the image that
// defines it; false, with the reason, where one is not there.
bool read_nodes(const view& v, okld_module* m, okld_why* why);
// The node a reference of the image names, or null.
const node_use* node_of(const okld_module* m, elf::u32 symbol);

}  // namespace okld

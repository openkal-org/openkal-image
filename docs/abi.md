# The ledger: interfaces that outlive a build

An image is built once and run later, with a runner, a run-time and plugins of other versions, for someone
who cannot build it again. Whatever two of them meet by after the build is kept under one rule: **what was
built runs; what is built now sees only what is current.** The rule has one form of record, the ledger, and
one tool, `okld abi`.

| Interface | Provided by | Used by | Ledger |
|---|---|---|---|
| `kal_*` | a runner | images | openkal, `IMAGE-SURFACE.txt` |
| `oki_*` | a runner | C libraries, C++ run-times, plugin libraries | openkal-image, `ld/SURFACE.txt` |
| the C and C++ standard library | `libokrt` | images | libokrt, `abi/` |
| an interface of plugins | its package | hosts and plugins | the package, `abi/` |

## The names

One line for each name that was ever offered:

```
<name>  <group>  <first>  [<successor>  [<withdrawn>]]
```

| Field | What it states |
|---|---|
| `name` | the name, without a version |
| `group` | what it belongs to: a position of openkal's interfaces, or a word of the library's own (`c`, `c++`, `images`) |
| `first` | the version that first offered it |
| `successor` | of a name no longer offered: what replaced it, or `-` |
| `withdrawn` | the version that no longer offers it |

Lines that begin with `#` and empty lines are nothing. The order of the lines is not a statement.

1. A line is not removed, and what it states is not changed. A withdrawal adds the last two fields.
2. A withdrawn name is not in the headers, a new link does not find it, and an image that imports it is
   bound as before. What answers it is in the provider's `compat/` and calls what is current.
3. A function whose meaning changes has two definitions, each of its own node.
4. A layout, a virtual table, a constant or a convention of the compiler is not changed. What is built from now on
   may be given another beside it: the C functions that use it have two definitions by rule 3, and C++ takes another
   inline namespace, whose names are others. A change that cannot be made in this way is not made.
5. The file of a library holds all of this, and its name states no version: one file serves every image of a
   process, whatever release each was built with. Which release a file is, is in the file (`okld inspect`).

An interface of plugins that has to break with a fact is another interface, with a ledger of its own, and its
package answers the former one from `compat/`.

## A name that is no longer offered

A library of more than one version answers what was built before from its `compat/`. The answer is a
definition under the name's first node, which the run-time binds and a new link does not find. Its author
writes it under a name of its own and states the name it answers:

```c
__attribute__((visibility("default"))) int scale_1_0(int x) { return scale(x, 1); }
__asm__(".symver scale_1_0, scale@LIB_1.0, remove");
```

- The definition has default visibility; one that is hidden is not exported under any name.
- `remove` takes the spelling `scale_1_0` out of the library. A C++ name is written mangled on both sides.
- A function and a variable are kept alike.
- Where the name is given a second meaning, the current definition is written as any other definition of the
  library; the ledger then holds two lines of the name, and each definition is of its own node.

## The facts a build copies

What a header gives a build is compiled into the image, where no later version can change it. A library with
such a header keeps a list of each kind beside its names, one fact a line, sorted:

| List | One line |
|---|---|
| `layouts.txt` | `<type> <size> <align> [<field>@<offset>]...` |
| `tables.txt` | `<virtual table> <entry>...` |
| `constants.txt` | `<macro> <value>` |

A fourth list, `requires.txt`, states what the library's own image imports other than weakly, one name a
line: what a runner, or an image below the library, has to provide. Nothing is added to it.

Where a list differs between architectures it is one per architecture (`layouts-aarch64.txt`,
`requires-aarch64.txt`); where one of that name is in the directory, it is the list of an image of that
architecture. No fact of the first three is changed or removed; one that is new is added.

### Virtual tables

The tables are read from the image: one line for each table the library offers (`_ZTV...`), and every slot of
it in order. A slot that a relocation does not fill is its number (the offset to the top of the object, or
zero where there is no run-time type information). A function is written by its name and parameters without
its class (`area()const`), so a class that overrides what its base declares fills the slot with the same
entry, and a changed order, an inserted or a removed function changes the line. A destructor is `~`, the one
that also releases `~deleting`, a pure function `pure`, a deleted one `deleted`, the type information
`typeinfo`, and a thunk `thunk:` and its function. A function that the linker made of several of the same body
(`--icf`) has the names of all: the entry is the one the ledger states, where the function has that name, else that of
the table's class or of the nearest class it derives from. A function the image holds no name for is `?`, and
`check` and `update` say so where a table is to be held, rather than pass. An image that `okld debug-split`
wrote names only what it offers; the names of its hidden functions are in the debug file, and `--debug
<directory>`, the directory `debug-split` was given, reads them from `<directory>/.build-id/xx/rest.debug`.

### Layouts and constants

These are what a compiler makes of the headers, so they are measured by the compiler the command line names
after `--`, with its flags, for the architecture of the image:

```
okld abi check abi lib.okso --headers include --type std::string -- \
    clang++ -x c++ --target=x86_64-unknown-none-elf ... -std=c++23
```

`--headers` names one or more headers or directories of them (`*.h`, `*.hh`, `*.hpp`, `*.hxx`, but not those of a
directory `bits`, which other headers include). Each header is included; one that does not compile after
those before it is named on standard error and measured as far as the others include it. What is listed is:

- each struct, class, union, enumeration and type name that a named header declares, under the name a program
  uses (`struct box` in C, `shapes::square` in C++), and each type that `--type` names, which no header
  declares by itself (`std::string`, an instantiation); its size, its alignment, and each field with its
  offset, those of its bases and of a member without a name among them. A bit-field and a field whose name is
  reserved to the implementation (`__x`, `_X`) are not listed, so a type of the standard library is held to
  its size and alignment;
- each object-like macro that a named header defines, leaves defined, and that is an integer constant, but
  for names reserved to the implementation; its value, signed where the type is.

A type or a macro the ledger lists is measured again from its line, whether or not the command line names it.

## Interfaces of plugins

A package of interfaces keeps its ledger as a directory that holds `interfaces.txt`: the version it was released as,
and, for each interface a plugin provides, its description (openidl, clause 4), which is read from a plugin that
provides them without loading it.

```
okld abi update abi blur.okso --version 1.0.0     the ledger, begun from a plugin that provides the interfaces
okld abi check abi blur.okso                      what a later plugin provides, held to it
okld abi update abi blur.okso --version 2.0.0     a change that is no addition, as another major version
```

Within one major version every interface is still provided and grows at its end alone: a function after the last, which
has a default, a field after the last of its structure, an enumerator after the last. `check` writes each line that does
otherwise and ends with 1, and `update` refuses the same; a new major version takes any change. `--since <ledger>`
compares with the ledger of the release before where the two are of one major version. A directory is read as a ledger
of interfaces where it holds `interfaces.txt`, or where it does not exist yet and the image provides an interface.
What an earlier major version was released with is kept in the package's `compat/`
([plugin.md](plugin.md#an-interface-that-changes)).

## The nodes

The names of a library are linked under version nodes, `<LIB>_<major>.<minor>` of the version that first had
them, each node following the one before. The linker writes the nodes an image uses into it, so three questions
have one answer:

- a runner compares them before it runs the image;
- a package's dependencies are written from them (`xim:libokrt@>=1.4`);
- `okld inspect` states them.

A name withdrawn or given a second meaning is exported under its first node as `name@NODE`, which a new link
does not find. `kal_*` and `oki_*` have no node: they are a runner's, and `okld note` writes the version an
image needs from the ledger itself.

A link reads the nodes of a library, and its soname, through the library's sections. `okld debug-split` keeps a
section table of the sections that lie within the segments, so a library that has been split is linked against
as before. A library without one (split by an earlier `okld`, or stripped of the table by another tool) gives a
link no version and no soname, and the linker says nothing. `okld check <image> --with <library>` names each
reference that shows it:

```
okld: imports 'x' of libfoo-1.okso without its version (LIBFOO_1.0): the library was linked where its versions could not be read
```

`okld abi exports` writes the version script for `ld.lld` from the ledger. It states each node that any line
of the ledger is of, with the names offered under it; a node all of whose names are withdrawn is stated
empty, because a definition cannot be kept under a node that the script does not state. Every other name is
local. `ld.lld` applies a node's `local: *` to the definitions kept under that node too, so the line is in
the last node that keeps none, and in a node `<LIB>_local` of its own where each node keeps one. `ld.lld`
refuses a script that names what the objects do not define, so a name that is gone from the sources fails the
link.

## The tool

```
okld abi list    <image> [<measured>]                     what the image states: its names, in the forms
                                                          `name@@NODE', `name@NODE' and `name', what it
                                                          imports, and its facts
okld abi check   <ledger> [<image>] [<measured>]          the image has every name the ledger offers, and no
                 [--since <earlier ledger>]               other; it keeps every withdrawn one; it imports no
                                                          more than the ledger allows; its facts are those
                                                          listed; and nothing the earlier ledger states changed
okld abi update  <ledger> <image> [<measured>]            the ledger with what is new in the image, and what is
                 --version <x.y.z>                        withdrawn in it, as of that version
                 [--group <word>] [--per-arch]
okld abi exports <ledger> --library <LIB>                 the linker's version script
                 [--open] [--arch <arch>]

<measured>:      --headers <dir or header>... [--type <type>]... -- <compiler> <flag>...
--debug <directory>  of list, check and update: the debug files of a split image
```

Without `<measured>`, layouts and constants are neither listed, checked nor added.

A `<ledger>` is a file of names, or a directory that holds `names.txt` and the lists. `check` writes one line
for each thing that does not hold --- what it is, what was stated, what is there --- and ends with 1 where there
is any, 0 where there is none, and 2 where the command line or a file cannot be read. Without an image,
`check` reads the ledger alone: no line twice, a withdrawn name with a successor or `-`. This is the check of
`IMAGE-SURFACE.txt` and `SURFACE.txt`, whose names no image defines.

`update` changes only what rule 1 allows, and refuses the rest as `check` does. It writes nothing where the
library is unchanged. It writes the lists of facts that the directory is to have: `tables.txt` where the image
offers a table, `layouts.txt` and `constants.txt` where the headers give one. A ledger that is a file of names
holds no facts. A name of an image under no node is new as of `--version`; one that is new under a node
is of that version, except where the ledger is begun from a library that already has earlier nodes, whose
names take their node's version. A group is `c++` for a mangled name and `c` otherwise; `--group` states
another for the names it adds. A line of `requires.txt` stays when a later release no longer imports the
name. `--per-arch` writes the lists of the image's architecture beside the others.

`--arch` names the architecture whose lists `exports` reads, and `--open` writes the nodes alone, with no name
and nothing local.

## A release

A name that is new is in no script yet, so the library is linked twice:

```
okld abi exports abi --library LIB --open > open.ver     # the nodes alone
ld.lld -shared --version-script open.ver ... -o new.okso  # every name of default visibility
okld abi update abi new.okso --version 1.4.0
okld abi exports abi --library LIB > abi.ver
ld.lld -shared --version-script abi.ver ... -o lib.okso
okld abi check abi lib.okso --since <the ledger of the release before>
```

A ledger that does not exist yet is begun from a library linked with no version script.

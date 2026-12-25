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

Lines that begin with `#` and empty lines are nothing. The order of the lines is not a statement. A ledger is
of one major version: a new major version begins a ledger of its own.

1. A line is not removed, and what it states is not changed. A withdrawal adds the last two fields.
2. A withdrawn name is not in the headers, a new link does not find it, and an image that imports it is
   bound as before. What answers it is in the provider's `compat/` and calls what is current.
3. What can be answered that way does not raise the major version. A function whose meaning changes has two
   definitions, each of its own node.
4. A layout, a virtual table, a constant or a convention of the compiler cannot be answered that way: the
   major version is raised, and with it the name of the file. The earlier file is kept and offered beside it.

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
| `tables.txt` | `<virtual table> <entry>...`, each the function that fills it, in order |
| `constants.txt` | `<macro> <value>` |

A fourth list, `requires.txt`, states what the library's own image imports other than weakly, one name a
line: what a runner, or an image below the library, has to provide. Within a major version nothing is added
to it.

Where a list differs between architectures it is one per architecture (`layouts-aarch64.txt`,
`requires-aarch64.txt`); where one of that name is in the directory, it is the list of an image of that
architecture. Within a major version no fact of the first three is changed or removed; one that is new is
added.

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
okld abi list    <image>                                  what the image states: its names, in the forms
                                                          `name@@NODE', `name@NODE' and `name', and what it
                                                          imports
okld abi check   <ledger> [<image>]                       the image has every name the ledger offers, and no
                 [--since <earlier ledger>]               other; it keeps every withdrawn one; it imports no
                                                          more than the ledger allows; and nothing the earlier
                                                          ledger states changed
okld abi update  <ledger> <image> --version <x.y.z>       the ledger with what is new in the image, and what is
                 [--group <word>] [--per-arch]            withdrawn in it, as of that version
okld abi exports <ledger> --library <LIB>                 the linker's version script
                 [--open] [--arch <arch>]
```

A `<ledger>` is a file of names, or a directory that holds `names.txt` and the lists. `check` writes one line
for each thing that does not hold --- what it is, what was stated, what is there --- and ends with 1 where there
is any, 0 where there is none, and 2 where the command line or a file cannot be read. Without an image,
`check` reads the ledger alone: no line twice, a withdrawn name with a successor or `-`. This is the check of
`IMAGE-SURFACE.txt` and `SURFACE.txt`, whose names no image defines.

`update` changes only what rule 1 allows, and refuses the rest as `check` does. It writes nothing where the
library is unchanged. A name of an image under no node is new as of `--version`; one that is new under a node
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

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
3. What can be answered that way does not raise the major version. A function whose meaning changes has two
   definitions, each of its own node.
4. A layout, a virtual table, a constant or a convention of the compiler cannot be answered that way: the
   major version is raised, and with it the name of the file. The earlier file is kept and offered beside it.

## The facts a build copies

What a header gives a build is compiled into the image, where no later version can change it. A library with
such a header keeps a list of each kind beside its names, one fact a line, sorted:

| List | One line |
|---|---|
| `layouts.txt` | `<type> <size> <align> [<field>@<offset>]...` |
| `tables.txt` | `<virtual table> <entry>...`, each the function that fills it, in order |
| `constants.txt` | `<macro> <value>` |

Where they differ between architectures the list is one per architecture (`layouts-aarch64.txt`). Within a
major version no fact is changed or removed; one that is new is added.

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

## The tool

```
okld abi list    <image> [--headers <dir>...]            the facts of an image and its headers, in the forms above
okld abi check   <ledger> <image> [--headers <dir>...]   the image has every name the ledger offers, and no other;
                 [--since <earlier ledger>]              the facts hold; and nothing the earlier ledger states changed
okld abi update  <ledger> <image> --version <x.y.z>      the ledger with what is new in the image, and what is gone
                 [--headers <dir>...]                    from it, as of that version
okld abi exports <ledger> --library <LIB>                the linker's version script: the nodes and their names
```

A `<ledger>` is a file of names, or a directory that holds `names.txt` and the lists. `check` writes one line
for each thing that does not hold --- what it is, what was stated, what is there --- and ends with 1 where there
is any, 0 where there is none, and 2 where the command line or a file cannot be read. `update` changes only what
rule 1 allows, and refuses the rest as `check` does.

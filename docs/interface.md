# The interface of an image's library for programs of a system

A library published as an ok image (`lib<name>.okso`) is one file for each architecture. A program built for
openkal links it. A program of Linux, macOS or Windows cannot: its linker, its C and C++ library and, on x86-64
Windows, its calling convention are others. `openkal-interface` makes, from the library's own headers, what such a
program compiles instead: headers of the same names, and a source that passes each call on to the image.

`mcpp pack` runs it for a library package whose platform names it (mcpp SPEC-014 §6.1), and the package carries the
result. Who uses the package needs neither this program nor clang.

```toml
[platform]
interface = ["openkal-interface", "{request}"]

[platform.tools]
openkal-interface = "openkal-interface@0.10.0"
```

[`examples/interface`](../examples/interface) has a library with a declaration for each rule below, zlib and SQLite; its
program runs on every system with the same images.

## How the headers are read

By the compiler that built the library, with the words it was built with: its target, its macros, and the headers of
its C library. Nothing here parses C.

1. The preprocessor alone, over the headers with a mark in each branch of `#if`: which branches the image was built
   with.
2. The declarations, each with its place. The headers of others are compiled apart and put aside, so what is read is
   the library's own.
3. Sizes, offsets and the names the library takes from its C library (`off_t`), asked of the compiler.

## What a program is given

The library's own headers, under their own names, changed where the boundary needs it and nowhere else. Comments,
constants, macros, inline functions and default arguments are the author's.

| Of a header | What a program has |
|---|---|
| `#if` | the branch the image was built with. The guard of the file stays, and so do, in a C library, branches that ask for `__cplusplus` |
| `long`, `unsigned long`, and the system's names for them (`off_t`) | `okb_long`, `okb_ulong`: 64 bits everywhere, and the same type as written where a `long` has 64 bits |
| `wchar_t` | `okb_wchar`: 32 bits everywhere, `wchar_t` itself outside Windows |
| a header that is not of the C standard | included where the system has it |
| a declaration the program cannot have | marked `unavailable`, on the systems it holds for, with the reason |

On Windows a program that passes a `long*` of its own where the library takes one is refused by its compiler. One that
uses the library's name for the type (zlib's `uLong`), or passes values, is compiled as before.

The source defines each function under its own name. The first call of any opens the image, which the program carries
or has beside it ([a program that uses images](native.md)). It also holds the program's compiler to the sizes and offsets
of the image's structures.

## The rules of a C interface

| Declaration | A program of a system |
|---|---|
| a function | calls the image's, in the image's convention and floating-point state |
| one that takes `...` | through the function that takes a `va_list` for it (`gzprintf`, `gzvprintf`); else, where its last parameter is a format, each argument as the format says; else as so many words, where the package states how many; else it has none |
| a constant | has its value |
| a variable | reaches the image's: its name is a macro |
| a parameter that is a function | gives its own. Where the conventions differ the image is given an entry that calls it, one of sixteen for each type. Null, a number that stands for a function (`SQLITE_TRANSIENT`) and a function of an image pass as they are |
| a structure with functions in it | passes as it is where the conventions are one. On x86-64 Windows it has none, or, where the package says that the library calls them only in calls that are given the structure, they are the image's for each such call |
| `errno` | finds the number the library left, as its own system numbers that error. A call that left none leaves the program's |
| a file descriptor (an `int` called `fd`), a `FILE` | has none: they are of one side's C library |
| a structure of the C library | passes where the system lays it out alike: `struct tm` does except on Windows, others do not |
| `long double` | has none on macOS and Windows |
| a function the image does not export | has none. It is not missed where the library built for a system does not have it either |

## What a package states

In `[package.metadata.interface]` of the library's package, where the headers do not say it:

| Key | Meaning |
|---|---|
| `headers` | the headers that are the interface, where it is not all of them |
| `words = { sqlite3_config = 3 }` | after the parameters of this function follow at most so many integers and addresses |
| `lent = ["z_stream"]` | the library calls the functions in this structure only in calls that are given it |
| `numbers = ["f.fd_count"]` | an `int` that is named as a descriptor and is none |
| `absent = ["sqlite3_win32_*"]` | declared, and not defined in this configuration |
| `provided = { "src/extra.c" = ["f"] }` | a source of the package that defines these functions for programs of a system, by the interface alone |
| `errno = "f"` | the function that answers where the image's error number is, for an image that holds its C library itself |

## The answer

The files are written into the directory the request names, and `result.json` says what a program compiles, the package
that carries the images (`openkal-run`), and `missing`: each declaration a program cannot have, its place, the reason and
the systems. An interface is complete on a system for which nothing is missing. mcpp uses an image in a native program
only there.

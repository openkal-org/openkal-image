# The interface of an image's library for programs of a system

A library published as an ok image (`lib<name>.okso`) is one file for each architecture. A program built for
openkal links it. A program of Linux, macOS or Windows cannot: its linker, its C and C++ library and, on x86-64
Windows, its calling convention are others. `openkal-interface` makes, from the library's own headers or modules, what
such a program compiles instead: headers or modules of the same names, and a source that passes each call on to the image.

`mcpp pack` runs it for a library package whose platform names it (mcpp SPEC-014 §6.1), and the package carries the
result. Who uses the package needs neither this program nor clang.

```toml
[platform]
interface = ["openkal-interface", "{request}"]

[platform.tools]
openkal-interface = "openkal-interface@0.10.3"
```

[`examples/interface`](../examples/interface) has a library of C and one of C++ with a declaration for each rule below,
one whose interface is modules, zlib, SQLite and SQLiteCpp. Its programs run on every system with the same images, and
one of them is the tests SQLiteCpp has of its own.

## How the headers are read

By the compiler that built the library, with the words it was built with: its target, its macros, and the headers of
its C and C++ library. Nothing here parses C or C++.

1. The preprocessor alone, over the headers with a mark in each branch of `#if`: which branches the image was built
   with.
2. The declarations, each with its place. The headers of others are compiled apart and put aside, so what is read is
   the library's own.
3. Sizes, offsets and the names the library takes from its C library (`off_t`), asked of the compiler; and, of a library
   of C++, in which form each type of its functions crosses, if in any.

The interface is of C where a C compiler reads the headers and the image exports what they declare by its plain name,
and of C++ otherwise.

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

## The rules of a C++ interface

**An object is one object, at one address, for both sides.** In a program a class of the library has the size of the
library's, and `this` is the library's. A reference, a pointer, an element of a vector and an object returned by value
mean what they meant, and no object needs memory of its own.

| A class | In a program |
|---|---|
| whose bases and members are the same bytes on both sides | is as it is written. A constructor or a destructor that the header only declares is the library's |
| with members of the C++ library | has bytes in the place of those members, and the others as they are. The library builds, copies, moves and ends its objects, and their memory is the library's on either side |
| that is its public members, one of them of the C++ library | is each side's own, and crosses member by member |
| with virtual functions | is called through the object, whose functions are the library's. A program cannot derive from it: that is missing, unless the package says that no program does (`closed`) |
| that is an exception | derives from the program's own `std::runtime_error`, or whichever it is, so the program's handlers catch it. What else it holds lies with the library |
| that the headers define whole, and that no function of the library knows of | is the program's own |

A program derives from a class without virtual functions as from any other, and calls what is protected in it.

**What the headers define, the program's compiler makes**: inline functions, templates, default arguments, constants. A
function that uses bytes which are the library's, or that has a state of its own, is the library's instead; a template
that uses them has none.

**A value of the C++ library is each side's own**, and is made anew by the receiver within the call:

| Type | |
|---|---|
| numbers, enumerations, pointers to objects | as they are; a `long` has 64 bits on both sides |
| `basic_string`, `basic_string_view`, `filesystem::path`, `chrono::duration` | wide characters are 32 bits in the image and 16 in a program of Windows; a path has `/` between its parts |
| `vector`, `deque`, `list`, `array`, `span`, `set`, `multiset`, `map`, `multimap` and the unordered ones | element by element, or as they lie where the elements are the same bytes |
| `pair`, `tuple`, `optional` | member by member |
| `unique_ptr`, `shared_ptr` | the owner stays the side that made it, which ends the object; a `shared_ptr` that returns is the one that was given |
| `function`, and pointers to functions | called on the side they are of. On Windows and macOS there are sixteen entries for each type of a pointer to a function |
| `istream`, `ostream`, as parameters | the program's, read and written by the library, with their state |

- A result `const std::string&` is a value: the object it refers to is the library's.
- A parameter that is a reference to one that the function changes is written back when it returns.
- A library that keeps the address of the characters or the numbers it was given by `const std::string&` or
  `const std::vector<T>&` keeps the program's, valid as long as they are.

**An exception** crosses by what it is called and what it says. One of the C++ library's is thrown again as what it was,
with its message, and an error of the system or of the file system with its number and its paths. One of the library's
own is thrown as its class in the program. One the program throws in a function the library called passes the library,
which its handlers see as what it derives from, and arrives as the object that was thrown. Any other is a
`std::exception` that says what it said.

**What has no interface** is stated with its place and the reason: a parameter that is the address of an object of the
C++ library, a result that is a reference a program could change such an object by, a member of such a type that is
public, a type without a form above, a template whose definition is not in the headers, a class with a virtual base.

On Windows a `long` of the image and a `long long` are one type, and so are, on macOS too, `int64_t` and a `long long`.
Of two functions that differ by it alone, one that takes a `long` as a value takes the program's `long`, and one written
with `int64_t`, or with a pointer to a `long`, is absent there.

### Modules

A library whose interface is modules is used by modules of the same names. Each unit is read as a header is, with the
words that make it a unit blanked, and once more as a unit, for the names its functions have in the image.

- What a module exports follows the rules above. What it does not export has no name for the library's side either, so an
  exported function that uses it is the library's.
- `module :private;` and what follows is not given.
- A unit that imports `std` still does. One that a program cannot have, because the package does not publish it, is
  refused with its name.
- What a module declares is defined in that module, by a source of its own.

### The library's side

The functions of a library of C++ are called through functions of one C type, which the generator writes in C++ with the
library's own headers: `library/<name>.cpp`. It is compiled as the library is, into `lib<name>-c.okso`, which a program
opens and which holds the library or needs its image. Nothing is private to it (`-fno-access-control`), so that a
template of the headers can use what is.

## What a package states

In `[package.metadata.interface]` of the library's package, where the headers do not say it. A package of an index
writes the table in the `openkal` block of its descriptor, `openkal = { metadata = { interface = {…} } }`
(mcpp 2026.12.26.1):

| Key | Meaning |
|---|---|
| `headers` | the headers that are the interface. Without it they are all that compile one after the other as a program includes them; the others, for another system or a part of a header, are left out and named in the answer |
| `words = { sqlite3_config = 3 }` | after the parameters of this function follow at most so many integers and addresses |
| `lent = ["z_stream"]` | the library calls the functions in this structure only in calls that are given it |
| `closed = ["figure"]` | no program derives from this class with virtual functions |
| `thrown = ["closed_road"]` | this class is thrown, and derives from no exception of the C++ library |
| `numbers = ["f.fd_count"]` | an `int` that is named as a descriptor and is none |
| `absent = ["sqlite3_win32_*"]` | declared, and not defined in this configuration |
| `provided = { "src/extra.c" = ["f"] }` | a source of the package that defines these functions for programs of a system, by the interface alone |
| `errno = "f"` | the function that answers where the image's error number is, for an image that holds its C library itself |

## The answer

The files are written into the directory the request names, and `result.json` says what a program compiles --- sources,
and modules in the order in which they import one another ---, the library's side, the package that carries the images
(`openkal-run`), `missing`: each declaration a program cannot have, its place, the reason and the systems, and `left_out`:
the headers that are not in the interface, each with what the compiler said. An interface is complete on a system for
which nothing is missing. mcpp uses an image in a native program only there.

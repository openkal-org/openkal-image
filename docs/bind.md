# openkal-bind: an image's library called from a program of any system

A library can be published once, as an ok image (`lib<name>.okso`) for each architecture and a
C header. A program built for openkal links the image as it links any shared library. A
program built for Linux, macOS or Windows calls the same image through a binding that the
build plugin `mcpplibs.openkal-bind` generates from the header. The consumer depends on the
library and includes its header; it neither knows nor states which of the two it is.

## Use

The library's package states the header and the image, and calls the plugin from its
`build.mcpp`:

```toml
[package]
name    = "mathlib"
version = "0.1.0"

[targets.mathlib]
kind = "lib"

[build]
sources      = []
include_dirs = ["include"]

[target.'cfg(not(os = "openkal"))'.dependencies]
openkal-run = "0.4.3"

[build-dependencies]
openkal-bind = "0.4.3"
```

```cpp
import mcpp;
import mcpp.mcpplibs.openkal_bind;

int main() {
    return mcpp::mcpplibs::openkal_bind::bind({
        .header = "include/mathlib.h",
        .image  = "lib/{arch}/libmathlib.okso",
    });
}
```

`examples/bind/` is this library and a program that uses it.

## What the plugin does

| Target | Statement |
|---|---|
| `<arch>-openkal` | The image is linked as it is (its path on the link line) and placed beside the program. |
| any other x86-64 or AArch64 target | The plugin reads the header with clang, checks the boundary (below), and writes a C source into the build program's output directory. The source defines each function of the header under its own name. The first call opens the image through libokrun; every call is made in the image's calling convention, System V on x86-64 whatever the system's and the procedure call standard on AArch64, and in the image's floating-point state. The image is placed beside the program. |

What reads the header and writes the source is [`openkal-interface`](interface.md), which makes the interface of a
whole package for `mcpp pack`. The plugin differs in one point: the program includes the header as its author wrote it.

The header is read as the image reads it: C17, for `<arch>-unknown-none-elf`, with the
compiler's freestanding headers only (`<stdint.h>`, `<stddef.h>`, `<stdbool.h>`, ...). The
declarations of the package's own files are bound; those of the compiler's headers are not.

The image is found at run time beside the program, then in its `lib/<arch>/` and `lib/`, then
in each directory of `OKRUN_PATH` (docs/okb.md §5).

## The boundary

The plugin refuses the build, naming each declaration, its place and its reason, when the interface
cannot cross between an image and a program of the system:

| Rule | Reason |
|---|---|
| The header is C. | A C++ declaration has no convention the source can forward. clang's error is the refusal. |
| No `long`, `unsigned long`, `long double` or `wchar_t`, as written or through a typedef or a structure field of the header. | An image is LP64. A Windows program is LLP64: these types differ in size between the two sides, and the header is not changed. `int64_t`, `int32_t`, `size_t` and `intptr_t` have one size on both. |
| Functions only. | An image's variables are not reachable from the program. An interface exports a function that returns the value. |
| Every function has a prototype. One that is variadic has a function that takes a `va_list` beside it, or a format as its last named parameter. | A call with unknown arguments cannot be converted. |
| Every function is exported by the image. | Its ELF dynamic symbols are read at build time. |
| A function pointer that crosses has a prototype and is not variadic. | On x86-64 Windows the image is given a System V entry that calls the program's function: one of sixteen for each type, used again for a function that is passed again. |
| A structure that crosses holds no function pointer. | On x86-64 Windows the image would call it in its own convention. |

A refusal is the same on every system, so a library's author learns it on the one at hand.

Two rules belong to the library and are not checked:

- memory is released by the side that allocated it, so an interface creates and destroys in
  pairs;
- no exception crosses the boundary.

## Where clang comes from

clang is taken from the first of the following that is present (SPEC-007 R6.5). The plugin
records the source with `mcpp::decision`.

1. the build program's choice (`.clang`);
2. `OPENKAL_BIND_CLANG`;
3. the toolchain's C compiler, when it is clang;
4. the payload `xim:llvm@23.1.3`, declared `provision = "on-request"`, installed only when
   the plugin asks for it.

On x86-64 Windows, MSVC's compiler cannot call the System V convention and is refused; the
llvm toolchain's clang converts the call.

## Versions

| openkal-bind | Statement |
|---|---|
| 0.1.2 | This document. Released with openkal-run 0.1.2, whose library interface it calls. |
| 0.1.3 | No change of its own; released with the archive. |
| 0.1.4 | No change of its own; released with the archive, whose runner starts programs in a directory it may search but not read (openkal-linux 0.18.3). |
| 0.1.5 | No change of its own; released with the archive, whose runner maps an image or okb file rather than reading it whole, and binds `openkal.map` for images (openkal 0.18). |
| 0.1.6 | No change of its own; released with the archive, whose runner releases the file it ran once the image is loaded, and whose loader digests on the processor's SHA-256 instructions and writes each segment once. |
| 0.1.7 | No change of its own; released with the archive, whose loader also digests on ARMv8's SHA-256 instructions on Linux where the processor states them. |
| 0.1.8 | No change of its own; released with the archive, built against openkal 0.19.0 (the runner binds `kal_task_cores` and `kal_task_set_priority`), whose okb carries chunk digests the runner verifies on several contexts at once. |
| 0.2.0 | No change of its own; released with the archive, whose runner measures an image (okprof) and remembers an okb's admission. |
| 0.3.0 | No change of its own; released with the archive, whose loader maps an image's instructions and read-only data from its file where the implementation can (openkal 0.21, `kal_exec_map_part`). |
| 0.3.1 | No change of its own; released with the archive, whose runner admits a remembered okb member by its shape without reading it. |
| 0.3.2 | No change of its own; released with the archive, whose runner is built over openkal 0.22's implementations: a started program is given the system's null device at a position (`KAL_SPAWN_NULL_*`). |
| 0.5.0 | The binding format is unchanged; the runner selects OpenKal 0.24 and binds its four process-unit operations. |
| 0.5.1 | No change of its own; released with the archive, whose runner is built over openkal-macos 0.22.1 (confinement rules sized to their grants). |
| 0.5.2 | No change of its own; released with the archive, whose runner on Windows reserves a thread's stack for the image's main thread. |
| 0.5.3 | Each call is made in the image's floating-point state (SPEC 12.2) and restores the caller's after it, through `okrun_call_enter` and `okrun_call_leave`; a callback the image calls runs in the image's state. |
| 0.4.0 | No change of its own; released with the archive, whose loader places an image at the base `okld place` chose for it (openkal 0.23, `kal_exec_alloc_at`) and then applies only the relocations that name a symbol. |
| 0.4.1 | No change of its own; released with the archive, whose runner on macOS is built over openkal-macos 0.21.2 (a sleep is no longer a spin of the processor; the granularity is the same at every start). |
| 0.4.2 | No change of its own; released with the archive, whose runner on macOS is built over openkal-macos 0.21.3 (asked before the implementation's initialiser ran, it answers from the loader's record). |
| 0.4.3 | No change of its own; released with the archive, whose runner on Linux uses openkal-linux 0.24.1 and requires Landlock ABI 3 before claiming confinement of read-only grants. |
| 0.10.0 | The header is read and the source is written by `openkal-interface`. A variadic function whose `va_list` form is declared, or whose last parameter is a format, is bound; a function an image returns is one the program may call; a refusal names the place of the declaration. |
| 0.1.9 | No change of its own; released with the archive, whose runner on macOS is built over openkal-macos 0.17.1 (`kal_task_current` without a system call). |

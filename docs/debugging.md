# Debugging and measuring

A debugger and a profiler of the system know the files the system loaded. An image is not among them, so whoever
loads it tells them: `okrun` for a program that is an image, and the runner in a [program of the system](native.md)
for the images that program uses.

## What the image has to hold

The image is compiled with debug information (`-g`) and linked so that it keeps the relocations of it
(`--emit-relocs`). A build with mcpp for openkal does both in its debug profile. The information may stay in the
image, or be kept apart:

```text
okld debug-split libfoo.okso -o debug        # debug/.build-id/xx/rest.debug, named by the image's build-id
```

The image may be split before it is noted and placed, or after. It keeps the names it offers and its placement, and
nothing else a debugger reads.

## Under a debugger

An image that `okrun` runs is announced to the debugger with `--debugger`:

```text
gdb --args okrun --debugger app.oke
(gdb) set breakpoint pending on
(gdb) break ok_main
(gdb) run
```

The images of a program of the system are announced while a debugger holds the program; nothing is stated. A
breakpoint is one of the source as in any library, and the stack goes on from the image into the program:

```text
gdb --args ./app
(gdb) set breakpoint pending on
(gdb) break sums.c:sums_work
(gdb) run
Breakpoint 1, sums_work (n=4) at image/sums.c:14
(gdb) backtrace 2
#0  sums_work (n=4) at image/sums.c:14
#1  0x000000000040cf96 in image_call<long long, long long> (name=0x566549 "sums_work") at tests/program.h:51
```

LLDB takes the announcements once it is told to: `settings set plugin.jit-loader.gdb.enable on`, before `run`.

On Windows a debugger writes its breakpoints into memory of the process's own and is refused by the code of a mapped
file. A program that a debugger starts has its images in such memory (openkal-windows 0.24.8). A debugger attached
later shows the images, which `OKRUN_DEBUGGER=1` announces, and stops in them at a hardware breakpoint alone.

| Named value | What it states |
|---|---|
| `OKRUN_DEBUGGER` | `1`: announce the images, whoever runs them, and refuse one that cannot be described, with the reason; `0`: do not. Without it, `okrun` does as `--debugger` says, and a program of the system announces them, as far as each can be described, while a debugger holds it. A debugger that is to be attached later needs `1` |
| `OKRUN_DEBUG_PATH` | directories that hold `.build-id/xx/rest.debug`, separated as in `PATH`. They are looked in after the image's own directory and the program's |

The process image and a core can be read as well, without an announcement: `tools/scripts/okgdb.py` and `oklldb.py`
load the symbols of the images they find mapped from their files.

## Under the system's profiler

`OKRUN_PROF=perfmap`, for `okrun` and for a program of the system alike, writes `/tmp/perf-<pid>.map` on Linux, from
which `perf` takes the names of the functions of the images:

```text
OKRUN_PROF=perfmap perf record -- ./app
perf report
```

The names of an image whose debug information is kept apart are those of its debug file, found as above. What
`okrun` measures itself, on every system, is [`okprof`](design.md)'s.

## Where this has been verified

| System | Debugger | `okrun --debugger` | A program that uses images |
|---|---|---|---|
| Linux x86-64 | GDB 18.1 | yes, from the released packages | yes |
| Linux x86-64 | LLDB of CLion 2026.1.5.2 | yes | — |
| Linux aarch64 | GDB 15.0 | — | yes |
| macOS arm64 | LLDB 1700 | — | yes |
| Windows x86-64, MSVC's ABI | LLDB 20.1.8, with the Python 3.10 it is linked with | — | yes; the frames of a program without a PDB are addresses |
| Windows x86-64, MinGW | GDB 16.2 and 17.1 | — | yes; LLDB 20.1.8 does not find the announcements there |

`examples/native` holds the program and its tests: the source line and the variables of an image that holds its
debug information and of one whose debug file lies apart, and the profiler's names of both.

## Limits

The debugger-object builder accepts little-endian ELF64 metadata for x86-64
and AArch64, and ELF32 metadata for i386 (0.6.3). An i386 image's retained
link relocations are REL: their addend is the word at the place, which the link
has resolved, so the object holds each `R_386_32` and `R_386_PC32` word less the
symbol's value (and, for `R_386_PC32`, plus the place), and the debugger adds
its own. The image's run-time relocations (`.rela.dyn`, `.rela.plt`) are data in
the object. Embedded debug sections may use ELF zlib compression
(`SHF_COMPRESSED`); the loader expands them in the debugger object. The
executable image and its persistent compressed bytes remain unchanged.

An image containing `.debug_info` or `.debug_line` needs retained debug
relocations. Debugger mode refuses an image that lacks them. Ordinary runs
remain available. An image without source debug information can still expose
its retained defined symbols.

GNU legacy `.zdebug_*` sections, zstd-compressed debug sections and native
TLS symbols are unsupported in this debugger view. A stripped image's
debug file is found where `okld debug-split` wrote it (above); one that another
tool made is not.

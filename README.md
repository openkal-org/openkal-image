# openkal-image

The reference loader, runner and tools of the **ok format**: the openkal image format,
openkal SPEC clause 12. One image per architecture runs on every system of that
architecture that has a runner.

| Package | Target | What it is |
|---|---|---|
| `openkal-ld` | `libokld` | The format's definition. A reader of bytes, a checker, a signer (Ed25519) and a loader. Freestanding: no C library, no exceptions. Its users are libokrun, `okld`, and a C library's `dlopen`. |
| `openkal-run` | `libokrun` | The runner's core. It binds an image's names to this process's one openkal implementation, in the image's calling convention, then enters the image. |
| `openkal-tools` | `okrun`, `okld`, `okprof` | `okrun [--require-signature] [--trust <key>] [--debugger] [--prof=<what>[:dir]] [--argv0=<name>] image\|okb args...` runs an image or an okb, and `okrun --version [--format json]` states its release, the openkal version whose names it binds and the format version it loads; started under another name, `okrun` starts what that name's launch record states ([docs/names.md](docs/names.md)). `okld check \| note \| place \| touch \| debug-split \| sign \| keygen \| inspect \| note-source \| bundle \| bundle check` works on images and okbs on a build machine. `okprof record \| report \| diff` measures what an image did across openkal. The debugger scripts are in `tools/scripts`. |
| `openkal-bind` | `mcpp.mcpplibs.openkal_bind` | A build plugin. A library published as an image (`.okso`) and a C header is called from a program of Linux, macOS or Windows through a binding generated from the header ([docs/bind.md](docs/bind.md)). |

`libokld` is the loader at run time and `okld` is the tool on the build machine. They share a
root and differ in role, as `ld.so` and `ld` do.

Release 0.9.0, for openkal 0.27.3: one tag and archive for the four packages.

An image a release of `okrun` runs, every later release runs: the names openkal 0.27 replaced are
adapted onto their successors, `okld note` writes the openkal version an image needs, and a runner
older than that refuses the image before any of it runs
([Images across versions](docs/design.md#images-across-versions); [`runners.toml`](runners.toml)).

## An image, by hand

```sh
okld note-source > note.S                      # the notes (SPEC 12.4)
clang --target=x86_64-unknown-none-elf -ffreestanding -fPIC -femulated-tls -c app.c note.S
ld.lld -shared -z max-page-size=65536 -z now -z pack-relative-relocs -e ok_main -o app.oke app.o note.o
okld note app.oke && okld place app.oke && okld check app.oke
okrun app.oke arguments...
```

Through mcpp, the target `<arch>-openkal` does all of this (`examples/build-image.sh` shows it by
hand, with `-ffixed-x18` on AArch64).

## What CI asserts

Images are built once, on Linux, for x86_64 and AArch64, and the same bytes run on Linux, Windows
and macOS: arguments, thread-local storage, a callback into the image, an image another image
needs, and the signature checks (`okrun` refuses an unsigned image when one is required, a changed
byte, an untrusted key). Published images built with earlier versions of openkal run too, and the
previous release of `okrun` runs this build's images or refuses them before any of them runs.

## Documentation

- [Design notes](docs/design.md): an image and an okb, images across versions, what a start spends, measuring an image,
  when a program is asked to end, an image that starts a program, observable process units, the
  debugger and its symbols, a library from a program of any system, what CI asserts.
- [The okb format](docs/okb.md), [a name and its launch record](docs/names.md), [debugging an image](docs/debugging.md),
  [snapshots](docs/snapshot.md), [binding a library](docs/bind.md).
- The format itself: [openkal SPEC clause 12](https://github.com/openkal-org/openkal/blob/main/SPEC.md).

## License

Apache-2.0.

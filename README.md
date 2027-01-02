# openkal-image

An **ok image** is one file that runs on Linux, macOS and Windows: a program that calls only
[openkal](https://github.com/openkal-org/openkal). This repository is the format's reference loader and its tools.

```bash
okrun app.oke arguments...        # runs an image, or an okb: images of several architectures in one file
```

| Package | What it is |
|---|---|
| `openkal-tools` | `okrun`, which runs an image; `okld`, which checks, marks, signs and bundles one; `okprof`, which measures one; the last two also as images, `okld-<version>-openkal.zip` |
| `openkal-run` | `libokrun`, the runner as a library, for a program that runs images or [uses them](docs/native.md) |
| `openkal-ld` | `libokld`, the format: a reader, a checker, a signer and a loader, freestanding |
| `openkal-interface` | the interface by which programs of Linux, macOS and Windows use a library in an image, made from its headers or modules ([docs](docs/interface.md)) |
| `openkal-bind` | a build plugin: a library in an image, called from a program of any system ([docs](docs/bind.md)) |

An image that a release of `okrun` runs, every later release runs. An older one refuses an image it cannot run
before any of it runs, and says which version is needed ([images across versions](docs/design.md#images-across-versions)).

## An image by hand

mcpp's target `<arch>-openkal` builds one. By hand, with any LLVM:

```bash
okld note-source > note.S
clang --target=x86_64-unknown-none-elf -ffreestanding -fPIC -femulated-tls -mno-red-zone -c app.c note.S
ld.lld -shared -z max-page-size=65536 -z now -z pack-relative-relocs -e ok_main -o app.oke app.o note.o
okld note app.oke && okld place app.oke && okld check app.oke
```

## Images inside an environment

A program started with `KAL_SPAWN_STARTS_IMAGES` starts images as it starts programs, a shell among them. On a
system that lets no ordinary program use a namespace it makes, an administrator allows it once
(`--unprepare` takes it back):

```bash
sudo okrun --prepare
```

[Design notes](docs/design.md) | [the okb format](docs/okb.md) | [the images of a process](docs/images.md) |
[a program of the system that uses images](docs/native.md) | [plugins](docs/plugin.md) |
[interfaces that outlive a build](docs/abi.md) | [names](docs/names.md) | [debugging](docs/debugging.md) |
[snapshots](docs/snapshot.md) |
[the format itself](https://github.com/openkal-org/openkal/blob/main/SPEC.md) (SPEC clause 12). Apache-2.0.

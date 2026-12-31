# openkal.plugin: plugins of C and C++ programs

A plugin is an image (`<name>.okso`, or an okb of it for several architectures) that provides an interface. The
interface is a class of virtual functions in a module of its own, described by
[openidl](https://github.com/openlifa/openidl/blob/main/SPEC.md); the host and the plugin import the module and this
library, and nothing else is agreed between them. The same file serves a host that is an image, a program of Linux,
macOS or Windows built by GCC or clang, and a program of its own that the system holds to what it was given, where the
run-time it was built over lies beside it ([below](#providing-an-interface)).

A host is not built by cl.exe. Every name the loader binds in an image, and every function a plugin and its host call
each other by, has System V's convention on x86-64, which cl.exe cannot declare.

## Providing an interface

```cpp
import std;
import acme.filter;
import openkal.plugin;

struct Blur final : acme::Filter {
    std::string name() const override { return "blur"; }
    acme::Image apply(const acme::Image& in, double strength, acme::Log& log) override;
};
constinit openkal::plugin::provides<acme::Filter, Blur> blur;
```

The object states what the image provides and does nothing as the image starts. An image may state several, of one
interface or of different ones. A plugin is an ordinary package for openkal of `kind = "shared"` that depends on the
interface's package and on `openkal-plugin`:

```toml
[package]
name    = "blur"
version = "1.0.0"

[targets.blur]
kind = "shared"

[dependencies]
acme.filter    = { path = "../interface" }
openkal-plugin = "0.10.3"
```

```
$ mcpp build --release --target x86_64-openkal
```

The build writes two files into `target/<target>/*/bin/`: the plugin, `libblur.okso`, and the run-time of the C and C++
libraries, `libokrt.okso` (`blur.okso` below is the first of the two under the name a host is given). **The run-time
lies beside the plugin**: the build puts it there, an installed package links it, and the two files are moved
together. A plugin that is handed out as one file states

```toml
[build]
cxx_runtime = "self-contained"
```

and carries the libraries itself; it is then called by messages ([which form](#which-form-a-call-takes)).

One okb holds the plugin for several architectures, its run-time included, and opens alone. `okld`
(`xlings install okld`) writes it from the files of each architecture's build, copied here into `x86_64/` and
`aarch64/`:

```
$ okld bundle blur.okb --entry libblur.okso x86_64/libblur.okso x86_64/libokrt.okso \
                                            aarch64/libblur.okso aarch64/libokrt.okso
```

(`mcpp pack --pkg-format okb` writes the okb of a program, not of a plugin.)

## Using one

```cpp
import acme.filter;
import openkal.plugin;
namespace plugin = openkal::plugin;

auto filter = plugin::open<acme::Filter>("blur.okso");
auto image  = filter->apply(input, 0.5, log);
```

| Name | What it is |
|---|---|
| `open<I>(file, options)` | a new object of the plugin's, `std::shared_ptr<I>`; it keeps the plugin, or its program, for as long as it lives |
| `open<I>(file, place)` | the same with the place alone |
| `find<I>()` | the plugins of the interface that are installed ([below](#the-plugins-that-are-installed)), each with its file and its name |
| `mismatch` | thrown by `open`: the file provides another form of the interface, or none |
| `openidl::Failed` | an exception of the plugin's of a type that is not a standard one |
| `openidl::Ended` | the plugin's program ended |
| `buffer` | memory both sides see, `openidl::Buffer` |

**A file is opened before any of it runs.** Its description of the interface is compared with the program's own, and one
that differs is refused with the lines that do:

```
blur.okso was built for another form of this interface
  acme::Filter
    this program   3 acme::Image apply(const acme::Image&, double, acme::Log&)
    the plugin     3 acme::Image apply(const acme::Image&, float, acme::Log&)
```

What may differ is what [openidl, clause 7](https://github.com/openlifa/openidl/blob/main/SPEC.md#7-two-versions-of-an-interface)
allows: functions and fields added at the end.

## The plugins that are installed

`find<I>()` lists the `.okso` and `.okb` files of two directories, in this order, `<interface>` being the interface's
name with `.` for `::` (`plugins/acme.Filter`):

| Directory | For |
|---|---|
| `plugins/<interface>/` beside the program | what a program brings, or a user puts there |
| `$XLINGS_SUBOS_LIB/openkal/plugins/<interface>/` | what is installed into the environment |

A file lies there directly, and its name is the file's without the extension, or in a directory of the package that
installed it, and its name is the package's. A directory that is not there holds nothing. None of the files' code runs.
The run-time of a plugin's file lies at `lib/<arch>/libokrt.okso` of the directory the file is in, as an installed
package has it, and is not listed; an okb holds its own.
A file that provides no `I` of this program's forms is left out; `find<I>(&refused)` says why, a line for each.

## Where a plugin runs

| Place | A defect of the plugin | What it may use | A call |
|---|---|---|---|
| `here` | ends the host | what the host may | a function call where both sides are images over one run-time, a message of some 0.1 µs otherwise ([which form](#which-form-a-call-takes)) |
| `apart` | ends the plugin's program; the host has an exception and may open it again | the directories it was given, by agreement alone | some 10 µs |
| `confined` | the same | the directories it was given and no network, held by the system | the same |

| Option | Meaning | Unless stated |
|---|---|---|
| `where` | the place | `here` |
| `read`, `write` | directories the plugin may use, beside its own and its run-time's | none |
| `memory` | bytes the plugin's program may use | no limit |
| `processor` | processor time it may take in all | no limit |
| `call` | how long one call may take; then the program is ended and the caller has `openidl::Ended` | no limit |

```cpp
auto filter = plugin::open<acme::Filter>(file, { .where = plugin::confined, .read = { assets }, .memory = 256 << 20, .call = 2s });
```

`confined` is refused, with what is missing, where the system cannot hold a program to that: on Linux before 6.2, for one. A limit of memory or of processor time is refused where the system holds no program to it. A plugin in the
host's process is the machine's own code: the names it imports say what it uses and do not limit what it can do.
Where the host is an image, its runner starts the plugin's program, and on Linux a confined one starts only under a
runner that is linked statically, as the released one is: the libraries of a runner that loads them lie outside what
the program was given.

### A plugin in a program of its own

The program is `okplug`, which the package brings along: a program that uses `openkal-plugin` has it beside itself
(mcpp `artifacts`), and a program that is moved takes it with it. Of a program in an okb it is the image `okplug.oke` of
that okb, where none lies beside it (0.10.8). It is started by openkal alone, and what it has is

| Of the host's | In the plugin's program |
|---|---|
| directories | the plugin's own, to be read, which is its working directory; the program's own and those of `OKRUN_PATH`, to be read; the directory of images behind a link beside either ([images.md](images.md#which-image), 0.10.2), to be read; `read`, to be read; `write` |
| named values | the host's; where `confined`, those that begin with `OKRUN_` alone |
| standard output and error | what the plugin prints goes to the host's standard error |
| standard input | none: it reads an end of file |

Apart, a plugin is a file: a name with no separator is a file beside the program. Each `open` starts a program of its
own, so two objects opened from one file do not share what the plugin keeps. Calls are as concurrent as within one
process: a thread's calls go on a connection of their own, on which the calls the other side makes back in their course
come, on the same thread.

A `buffer` that crosses to another program is memory both programs map, and its bytes are not copied: it is one that
`openidl::Buffer(size)` made in a program that links openkal.plugin, or one that came from the other program. It stays
while either side has it, also where the plugin's program has ended. A plugin that shortens the memory it shares makes
the host's access to it fault: the memory of a buffer is shared with the plugin as it is written.

**An end is an exception.** A plugin's program that crashes, exits, uses more memory or processor time than it was
given, or takes longer than `call` for one call (opening it included) is ended, and the caller has `openidl::Ended`,
whose sentence says which; every later call on the objects of that program has it as well, and `open` gives a new one.
The program ends with the host, however the host ends.

What only a plugin apart needs --- openkal.process, openkal.conn and memory that two programs map --- an image imports
weakly: a plugin or a host that opens nothing apart loads where they are not provided, and `open` apart is refused
there.

By hand `okplug`, beside the program that uses `openkal-plugin`, says what a file provides, and calls it:

```
$ okplug describe blur.okso
acme::Filter
  1 std::string name() const
  2 acme::Image apply(const acme::Image&, double, acme::Log&)
$ okplug call blur.okso name
blur
```

`describe` runs nothing of the file. `call` calls the function of that name and number of parameters, whose
parameters are numbers, `bool`, `char`, text or enumerations, given as words, and writes its result.

## A plugin that is replaced

A file is the image it contains, told by the identity its link gave it ([images.md](images.md#which-image)). Opened
again while that is the same, it is the same image; rebuilt and put in its place, it is another beside the first, and
the objects of the first keep it. The state of an object does not pass to the new version: an interface
that needs it has functions to save and restore it. Windows lets no file be put over one that an image is loaded from:
there the old file is renamed aside first, as with a library of the system.

## An interface that changes

Functions and fields are added at the end, a function with a default. A change that is none of these makes another
interface: the package gets a new major version, and `okld abi check` holds it to that
([abi.md](abi.md#interfaces-of-plugins)). The package then answers for the plugins of the earlier version through the
current interface ([openidl, clause 7.1](https://github.com/openlifa/openidl/blob/main/SPEC.md#71-earlier-forms)):

| In the package | What it is |
|---|---|
| the current declarations, `acme.filter.current` | generated as any interface |
| the declarations of version 1 as they were released, `acme.filter.v1`, in `namespace acme::v1` | generated with `.declared_in = "acme::v1", .stated_as = "acme"` |
| `compat/` | a class derived from `openidl::Interface<acme::Filter>::From<acme::v1::Filter>` that writes what changed, and `openidl::Earlier<acme::Filter>`, which names it |
| the module `acme.filter` | exports the current declarations and imports `compat/` |

A host built with version 2 opens the plugins of both, `find` lists both, and a plugin's author sees the current
interface alone. What did not change is forwarded by the generated adapter; a function it cannot forward is left pure,
so a host does not build until it is written. [`examples/plugin/interface`](../examples/plugin/interface) is such a
package.

## What an image states

The image exports one object, which is data and may be read before any of the image has run
([`openkal_plugin.h`](../plugin/include/openkal_plugin.h)):

| Field of `openkal_plugin` | |
|---|---|
| `size` | the bytes of the structure |
| `format` | 1 |
| `first`, `end` | the statements, one for each `provides` |
| `runtime` | the address of the `malloc` the image uses: two images that have the same share a run-time |

| Field of a statement | |
|---|---|
| `size` | its bytes, and the distance to the next |
| `layout_count`, `layout` | the interface's layout (openidl 8) |
| `name`, `description` | the interface's name and its description (openidl 4) |
| `make` | makes an object: its address as the interface's class |
| `call` | the plugin's side of the message form, a function as openidl states it (6) |

`okld inspect <file>` states the interfaces a file provides, without loading it, one line each:
`provides      acme::Filter`.

Called with no `self`, function 2 of object 0 of `call` serves a host in another program: its arguments are a
connection to it (openkal.conn, a word of 64 bits) and the numbers of lines in common; it returns when the host ends
the connection or is no more, and answers a `bool` that is false where a call of the plugin's was still running a
second after. On that connection each side sends the other messages with openidl's header: 20 has a connection beside
it, for a chain of calls, and is answered by 22 on the connection it came by, until when its sender keeps its own hold
of what it sent; 21, from the host, ends the link.

Function 1 opens the plugin's side in one process. Its arguments are the host's side,
`self` and `call`, as two addresses of 64 bits, and a `std::vector<std::uint32_t>` of the numbers of lines in common, block
by block of the plugin's description, empty where everything is. The answer is the `self` of the calls that follow, an
address of 64 bits.

A structure grows at its end and says its size. The two and the function are the whole of what a plugin and its host
agree on beside the interface, and hold from version 1.0 of the package on.

## Which form a call takes

| | Direct | Message |
|---|---|---|
| Between | two images of one process with the same `runtime`, one description without `openidl::Buffer` and one layout; a buffer the plugin makes holds its code, which only the message form holds the image for | any other two |
| A call | the virtual function's | its arguments as bytes, through one function |
| An exception | as it was thrown | of a standard type as that type, any other as `openidl::Failed` |

The host does not choose. Except for the last line the two are the same to it. A host that is an image has the plugin's
run-time where it is built over the shared one, `[build] cxx_runtime = "toolchain-coupled"` in its `mcpp.toml`; by
default a program that loads no library is built over the static one, and its calls are messages.

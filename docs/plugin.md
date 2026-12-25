# openkal.plugin: plugins of C and C++ programs

A plugin is an image (`<name>.okso`, or an okb of it for several architectures) that provides an interface. The
interface is a class of virtual functions in a module of its own, described by
[openidl](https://github.com/openlifa/openidl/blob/main/SPEC.md); the host and the plugin import the module and this
library, and nothing else is agreed between them. The same file serves a host that is an image, a program of Linux,
macOS or Windows built by any compiler, and a program of its own that the system holds to what it was given.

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
interface's package and on `openkal-plugin`.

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
| `open<I>(file, options)` | a new object of the plugin's, `std::shared_ptr<I>`; it keeps the plugin for as long as it lives |
| `open<I>(file, place)` | the same with the place alone |
| `find<I>()` | the plugins of the interface that are installed: beside the program, in `plugins/<interface>/`, then in the environment's `lib/openkal/plugins/<interface>/`; each with its file and its name |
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

A program of Linux, macOS or Windows states in its link the two facts of [a program of the system that uses
images](native.md#what-the-program-states), `openkal_process_lent` and `okrun_program_images`, unless mcpp composes it
with images of its own. An image states neither, so they stand in a source file the manifest selects for such programs
(`examples/plugin/host`).

## Where a plugin runs

| Place | A defect of the plugin | What it may use | A call |
|---|---|---|---|
| `here` | ends the host | what the host may | a function call where both sides are images over one run-time, a message of some 0.1 µs otherwise ([which form](#which-form-a-call-takes)) |
| `apart` | ends the plugin's program; the host has an exception and may open it again | the directories it was given, by agreement alone | some 10 µs |
| `confined` | the same | the directories it was given and no network, held by the system | the same |

| Option | Meaning | Unless stated |
|---|---|---|
| `where` | the place | `here` |
| `read`, `write` | directories the plugin may use, beside its own and the run-time's | none |
| `memory` | bytes the plugin's program may use | no limit |
| `processor` | processor time it may take in all | no limit |
| `call` | how long one call may take; then the program is ended and the caller has `openidl::Ended` | no limit |

```cpp
auto filter = plugin::open<acme::Filter>(file, { .where = plugin::confined, .read = { assets }, .memory = 256 << 20, .call = 2s });
```

`confined` is refused, with what is missing, where the system cannot hold a program to that: on Windows, and on Linux
before 6.2. A plugin in the host's process is the machine's own code: the names it imports say what it uses and do not
limit what it can do.

The program a plugin runs in apart is `okplug`, which the package brings along with a program that uses it. By hand it
says what a file provides, and calls it:

```
$ okplug describe blur.okso
acme::Filter
  1 std::string name() const
  2 acme::Image apply(const acme::Image&, double, acme::Log&)
$ okplug call blur.okso name
blur
```

## A plugin that is replaced

A file is the image it contains. Opened again while it is unchanged, it is the same image; changed, it is another beside
the first, and the objects of the first keep it. The state of an object does not pass to the new version: an interface
that needs it has functions to save and restore it.

## An interface that changes

Functions and fields are added at the end, a function with a default. A change that is none of these makes another
interface: the package gets a new major version, whose `compat/` offers the plugins of the earlier one through the
current interface, and the hosts built with it open both. `okld abi check` holds a package to that (`abi.md`).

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

Called with no `self`, function 1 of object 0 of `call` opens the plugin's side. Its arguments are the host's side,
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

The host does not choose. Except for the last line the two are the same to it.

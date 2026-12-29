# A name and its launch record

Since 0.8.1 `okrun` is also a launcher. Started under a name that is not its own --- a link to
it, or a copy of it where no link can be made --- it starts what that name's **launch record**
states. A directory of programs is then one runner and a record beside each name.

```text
bin/
  clangd          -> okrun          (a link; on Windows, clangd.exe, a copy of okrun.exe)
  clangd.okrun                      (the record)
  ninja           -> okrun
  ninja.okrun
```

The same launcher was written three times above the runner before: the POSIX launcher of a
package, its Windows launcher, and xlings' door. A record says what each of them said, and
names none of them.

## Where the record is

The record of a name is the file `<name>.okrun` in the directory that holds the name. `<name>` is
the name without the suffix the system gives its programs (`.exe` on Windows). One file per name:
a writer replaces one name's record without reading or writing another's.

The directory that holds the name is found from the start itself:

| Argument zero | The directory |
|---|---|
| holds a directory (`/opt/tools/bin/clangd`, `./clangd`) | that directory, as written |
| a bare name, on Windows | the directory of the file the system started (`kal_env_image`: the copy itself) |
| a bare name, elsewhere | the first directory of `PATH` that holds the name, as the starter searched |

On Linux and macOS the implementation names the file a link resolves to, which is the runner
itself, so a bare name is found as the starter found it. A starter that searched another list
than the program's `PATH` is not followed.

Where that directory holds no record of the name and the name is a link, the name it leads to is
looked at in the same way, and the one that leads to, a link at a time (0.9.1):
`~/bin/luban -> /opt/luban/bin/luban` starts what the record in `/opt/luban/bin` states, whether
the name there is a copy of the runner or a link to it.

Where argument zero leads to no record, the record beside the file that was started is the one
(0.10.6). A starter states the file and argument zero apart, and a launcher that passes on the
command line it got gives its own name: `luban.exe` in a package, started by a launcher of that
name in another directory. The implementation names the file (`kal_env_image`), which is the copy
where the name is a copy. Under a link it is `okrun`, whose name has no record.

A name with no record is `okrun`'s own command line, exactly as before. `okrun` under its own
name never reads a record, whatever its file is called.

## The format

Text, one statement a line. A line is a word, blanks, and the rest of the line, which is the
value; the value may hold blanks. An empty line and a line that begins with `#` are nothing.

| Word | Value | Meaning |
|---|---|---|
| `image` | a path | The target is an ok image or an okb. `${arch}` in the path is this machine's architecture (`x86_64`, `aarch64`). |
| `program` | a path | The target is a program of the system. |
| `arg` | text | One argument, placed before the caller's; in the order written. |
| `set` | `NAME=value` | The target's value of `NAME`. |
| `prepend` | `NAME=value` | `value`, the system's list separator (`:`, or `;` on Windows), and the value the program had; `value` alone where it had none or an empty one. |

A record states exactly one `image` or `program`. A relative path is beneath the directory that
holds the name. The record is UTF-8 and at most 64 KiB.

```text
# clangd, an okb beside the runner's directory
image ../lib/${arch}/clangd.okb
arg --log=error
prepend PATH=/opt/llvm/bin
```

A word the runner does not know refuses the record: a start that would not do what the record
says does not happen.

## The start

| Target | How it is started |
|---|---|
| an image, no `set` or `prepend` | in this process, as `okrun --argv0=<name> <image>` runs it |
| an image with values | this runner started again with the values, as `okrun --argv0=<name> -- <image>` |
| a program of the system | started as given, with the values; its own path is its first argument (0.8.4) |

The target observes, as its arguments, its first argument, then the record's arguments, then the
caller's. An image's first argument is the name as it was started (unchanged), by which it may
answer as that name. A program of the system's is its own path, as it observes when it is started
by that path: a program that finds what it ships from its first argument (CMake its modules, a
relocatable interpreter its library) finds it beside itself, where under 0.8.1 to 0.8.3 it looked
beside the runner's link, the name's file (0.8.4).

An image starts itself again by the file of its loader and its own path (`kal_env_loader`,
`kal_env_image`). Where the name is a copy of the runner, that file is the name, and its record
states the path already: a first argument that names the record's image from a root is that path
and is not passed on (0.9.1). Under a link the loader is `okrun` itself, and nothing is left out.
An image that starts another image has its loader started as `okrun`, whatever its file is called.

**A copy that has `okrun` beside it is as a link to it** (0.9.1): the loader of its image, and of every
image started from there, is that `okrun`. An image another one started is started again by the file of
its loader as well, and a copy would take its path for a word of the caller's.

**A package holds the runner as `bin/okrun` and its names as links to it.** A system that lists
image files as programs (`KAL_SPAWN_STARTS_IMAGES`) starts the loader by the name of its file, which
has to be `okrun`'s own there. Where links are not to be had the names are copies beside `bin/okrun`.

The caller's arguments are as many as the system starts a program with (0.8.5); 0.8.1 to 0.8.4
refused a start whose vector was longer than 516.

An image observes the named values of the program that runs it, and openkal's values are those a
program was started with, so an image with values of its own is entered by a runner started with
them: one process more, only for such a record.

The start ends as its target ends. A program of the system ends with its status, or, where
something ended it, `128` and the number the environment reports. A request to end the runner
(openkal's `kal_process_stop_requested`) is passed to the program started, and the runner, which
waits for it, then ends as the request would have ended it.

## Refusals

Each is written to standard error with the record's path, and the start ends with 127:

| What | The message |
|---|---|
| the record cannot be read, or is larger than 64 KiB | `cannot be read, or is larger than 64 KiB` |
| a word the runner does not know | `has a word this runner does not know: <word>` |
| no `image` and no `program`, or two | `states no image and no program`, `states more than one image or program` |
| `set` or `prepend` without `NAME=` | `states a value that is not NAME=value: <value>` |
| the target is not there | `names a target that is not there: <path>` |
| the image could not be run | `names an image that could not be run: <the runner's reason>` |
| the program could not be started | `names a target that could not be started: <path>` |

## Who writes records

Whoever lays out the directory. A package manager that places the programs of an environment
writes a record for each name beside the link it makes, and replaces the record when the program
changes; the format holds nothing of the writer.

# The images of a process

A process has one loader: the runner that entered its program, or the one a program of the system
carries (`openkal-run`). It alone knows which images the process holds, where each lies and who uses
it. Since 0.10.0 it offers what it knows to the images themselves, as the names of
[`oki.h`](../ld/include/oki.h):

| Name | What it does | What a program knows it as |
|---|---|---|
| `oki_open`, `oki_open_bytes` | opens an image from a file, an okb or memory, and holds it | `dlopen` |
| `oki_start` | runs the initialisers of an image opened with `OKI_STOPPED` | |
| `oki_hold`, `oki_close` | one holder more, one fewer | `dlclose` |
| `oki_at_end` | asks to be told of the end of a task and of the program | a run-time |
| `oki_exit` | ends the program: its images, the last started first, then the process | `exit` |
| `oki_symbol`, `oki_find`, `oki_needed` | a name an image exports; one of it or of what it needs | `dlsym` |
| `oki_containing`, `oki_name`, `oki_base` | the image an address lies in | `dladdr` |
| `oki_each` | every image, with its program headers | `dl_iterate_phdr`, an unwinder |

They are names, not an image to link against. An image imports one as it imports a name of openkal, and a
program of the system linked with `openkal-run` calls the same functions. An image that imports one other
than weakly is refused before any of it runs by a runner that does not have it; one that may do without
imports it weakly and finds zero under an earlier runner. `okld note` and `okld inspect` state the
earliest `okrun` that has every one of them an image requires.

## Which image

**An image is what it contains.** A file whose content the process holds already is that image, held once
more, wherever the file lies and whatever it is called. A file that was replaced is another image beside
the first, even under the same name: whoever holds the first keeps it, and whoever opens the file now has
the second. The content is told by the identity the link gave the image (the GNU build id, which a strip
and a seal leave), else by a digest of its bytes.

**What an image needs is found by its soname**, first among the images of the process, in the order they
came. So a program, the images it needs and the images it opens later use one run-time between them.

| Asked for | Where it is looked for |
|---|---|
| a name with a directory | that file |
| a name alone | the images of the process; what the program carries (its okb, or the images in its own bytes); beside the program, then in `lib/<arch>/` and `lib/` there; each directory of `OKRUN_PATH` |
| what an opened image needs | the images of the process; its own okb; beside it, as above; then as a name alone |

An okb is opened as the image it names for this architecture. A signature requirement of the run holds for
every image opened in it.

**Behind a link.** `lib/<arch>/` or `lib/` beside an image may be a link to another directory: a package
manager installs a run-time once, and every package that needs it has a link there. A program that is confined
has no more than it was given, so whoever starts one gives it that directory as well (0.10.2): the runner, where
an image starts an image confined, and `openkal.plugin` for a [plugin](plugin.md#where-a-plugin-runs). Whoever
made the image's directory chose where its links lead; what is given for a link is therefore a directory that
holds images and nothing else, and a link to other files gives nothing.

## Which definition

A name an image defines is its own: no other image takes its place, whatever the order they came in. A *weak*
definition says that the program may have one of its own, as it does in a link. Where the program exports the
name other than weakly, the program's serves every image that refers to it, the one that defines it included.
A run-time defines its allocation functions so (`malloc`, `operator new`). In a
[program of the system](native.md) no image is the program, and each has what it defines.

For a name an image imports, the first of these that has it:

1. the image it was linked with, where the name has a version (below);
2. openkal, or the loader (`oki_`);
3. the images it needs, the nearest first;
4. the program, and what the program needs;
5. the images opened with `OKI_GLOBAL`, in the order they came.

A weak name found nowhere is zero, and any other refuses the image.

**The versions of names** are ELF's symbol versions, which a linker writes from a list of nodes. An image
that needs a node the library it finds does not have is refused before any of it runs:

```
okrun: app.oke: it needs LIBOKRT_1.4 of libokrt.okso, and the one found provides up to LIBOKRT_1.2 (/opt/lib/libokrt.okso)
```

A name with two definitions is bound to the one of the image's node, so what was linked with the earlier
meaning keeps it. [The ledger](abi.md) states how the nodes of a library are made.

## How long an image stays

Everything that will still use an image holds it: whoever opened it, each image that needs it or was bound to a
name it offers, a task (`kal_task_start`) until it has returned from the function of the image it was started
with, and whatever else said so with `oki_hold` --- a run-time for an exception the image threw, a library of
plugins for an object it made. The last to let go ends it: its finalisers run, it leaves the
process, and what it needed loses a holder. An image that is still held does not end because another that
needs it did.

Where the last to let go is a function of the image itself, a task it started, or a thread that Windows says is
ending, the image ends with the next one that is opened or closed, or with the program: such a call returns to
the image, and a run-time waits, as its image ends, for the tasks it started.

While `oki_each` runs, an image given to it stays in memory, whoever closes it; it is taken down when the
walk ends. Finalisers may open and close images, and the walk's own function may close the last hold.

## The end of the program

`oki_exit` ends the program as whoever holds the process ends one, and `okrun` does the same when the program
returns. The images still there end where they lie: the finalisers of each run, the last started first. In a
[program of the system](native.md) it is that program's own exit, and the images end among what it does.
`kal_exit` ends the process at once.

An image that holds a run-time asks to be told of two things it cannot see (`oki_at_end`). It names a structure of its own
with two functions, as it starts; either may be null:

| Function | When it is called | What it does |
|---|---|---|
| `task` | the calling task will use no image again | destroys the task's thread-local objects and releases what the run-time keeps for it; a task it does not know is no error |
| `program` | the program ends, before any finaliser | destroys the thread-local objects of the calling task, then runs what was registered to run at the end, the last first, whichever image registered it |

Those who asked are told in the order the finalisers run in, the last started first. What a run-time keeps of its own,
text that was written and not yet handed on, it lets go in its own finaliser: the images that need it end before it does.
A run-time ends the state of the tasks it starts itself. The others are the threads of a
[program of the system](native.md) and the tasks of another image, and whoever holds the process tells of them
as they end.

## Tasks

Every name may be called from any task. One task at a time opens, starts or ends an image; it may do so
again from the initialisers and finalisers it runs, and others wait. A name is asked, an address looked up
and a hold taken or returned without waiting for them.

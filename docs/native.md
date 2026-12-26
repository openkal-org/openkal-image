# A program of the system that uses images

A program of Linux, macOS or Windows calls a library published as an image through a
[binding](bind.md), and carries the runner as a library (`openkal-run`). The process is the program's and
not the runner's. With the feature `native` of `openkal-run` (0.10.0) it stays so, and the images take part in
its threads and in its end:

```toml
[dependencies]
openkal-run = { version = "0.10.3", features = ["native"] }
```

The feature refers to two things of the program's own C library: the end of a thread and `atexit`. `okrun`, a
program that runs an image, does not have it.

## What the program states

Whoever composes the program defines two names in it. They are facts of the link and nothing is arranged as
the program runs, so an object made before `main` may use an image already.

```cpp
#include <okrun.h>
#include <openkal/process.h>

static const okrun_image images[] = { { "libsums.okso", sums, sizeof sums } };
extern "C" const okrun_carried okrun_program_images = { images, 1 };
extern "C" const int openkal_process_lent = 1;
```

| Name | What it states |
|---|---|
| `okrun_program_images` | the images the program carries in its own bytes; of none where they lie beside it. They are found by their names, by `okrun_open_library` and by the images that need them, before any file |
| `openkal_process_lent` | the process is the program's: openkal is in the program for its images alone (openkal, clause 10.2) |

A library image built for openkal with the platform's defaults takes the run-time of the C and C++ libraries,
`libokrt.okso`: a program that composes its images itself carries it in the table too, or has it beside the program.

**A program that mcpp composes states neither.** mcpp puts the images of the library packages it uses into the program
as one block (mcpp SPEC-014 §6.1), which the feature `carried` of `openkal-run` reads; the process is the program's.

```toml
openkal-run = { version = "0.10.3", features = ["carried"] }
```

A program that carries no image and only opens them states neither as well: the feature `opened` of `openkal-run`
states both, and `openkal-plugin` asks for it unless its default features are switched off.

A program that is itself written above openkal, and keeps a process of its own while it uses images through either
feature, defines the name that stands over `openkal_process_lent` in a source of its own (openkal, clause 10.2):

```cpp
extern "C" const int openkal_process_own = 1;
```

## What holds then

| Of the program | With images |
|---|---|
| how signals and faults are treated | stays; an image that writes where nobody reads any more has the error, and no signal reaches the program |
| the directory, the named values | an image finds a name where the program works when it asks, and a named value as it is then |
| threads | any thread calls an image. A run-time keeps a record of each that has, and is told when the thread ends, after the thread-local objects of the program that may use the images have gone |
| `exit`, a return from `main` | the images end among what the program does then: after every object made later than the first of them was opened, before those made earlier. Their static objects are destroyed and what they wrote is written out |
| `exit` called in an image | is the program's own |
| `_exit`, `abort`, `std::quick_exit` | end the process at once, without the images |

A debugger that holds the program shows the images by their source, and the system's profiler names their
functions ([debugging and measuring](debugging.md)).

`okrun_call_enter` and `okrun_call_leave` stand around each call, as a binding writes them: they mark the thread
and establish the image's floating-point state (SPEC 12.2). An image's run-time takes part by
[two names](images.md#the-end-of-the-program) it exports.

## What the two sides do not share

An image has a C library of its own. As between two libraries of Windows that each carry one:

- a file descriptor and a `FILE*` of one side mean nothing to the other;
- memory is released by the side that allocated it;
- both write to the same standard output, each through a buffer of its own: through a pipe the order is that of
  the flushes;
- an exception does not cross. A binding catches it on one side and throws it again on the other.

On Windows the loader registers no unwind data with the system for the frames of an image, and the system's unwinder
cannot walk them: a `__try' around a call into an image is not reached by a fault of the image, and a debugger or a
crash dump of the system does not walk through its frames (`okgdb.py' and `oklldb.py' do). A fault ends the program
with its exception's status.

[`examples/native`](../examples/native) is such a program: its tests are these statements, run on every system.

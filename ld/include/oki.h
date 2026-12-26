/* The images of a process, and what may be done with them.
 *
 * ONE PROCESS HAS ONE LOADER: the runner that entered its program, or the one a
 * program of the system carries (openkal-run). It alone knows which images the
 * process holds, where they lie and who uses them, so whatever else needs to
 * know asks it --- a C library for `dlopen', `dladdr' and `dl_iterate_phdr', a
 * C++ run-time for the images an exception and a thread keep, a library of
 * plugins. Each of these names is bound in an image as a name of openkal is:
 * imported by name, with no image to link against and none to need.
 *
 * An image that imports one other than weakly is refused before any of it runs
 * by a loader that has none of that name; one that may do without imports it
 * weakly, and finds zero there. A name is never removed or changed (SURFACE.txt
 * states since which version of openkal-image each is); a structure grows at
 * its end, and says how much of it was filled.
 *
 * A program of the system linked with openkal-run calls the same functions. An
 * image's own are in the image's convention (openkal SPEC 12.2), which on
 * x86-64 Windows is not the program's.
 *
 * Every function may be called from any task. */
#ifndef OKI_H
#define OKI_H

#ifdef __cplusplus
extern "C" {
#endif

/* An image of this process. */
struct oki_image;

/* This architecture as a directory of images is named: what an image needs may
 * lie beside it, in `lib/<arch>/' there, or in `lib/'. */
#if defined(__x86_64__) || defined(_M_X64)
#define OKI_ARCH "x86_64"
#elif defined(__aarch64__) || defined(_M_ARM64)
#define OKI_ARCH "aarch64"
#elif defined(__i386__) || defined(_M_IX86)
#define OKI_ARCH "i686"
#endif

/* --- opening ---------------------------------------------------------------- */

/* Placed, and its names bound, but not started: `oki_start' starts it. What it
 * exports as data may be read before any of its code has run. */
#define OKI_STOPPED 1u
/* Its names are offered to the images opened after it, as the program's are. */
#define OKI_GLOBAL  2u
/* One the process holds already, and otherwise none: no file is read. */
#define OKI_HELD    4u

/* Opens an image and holds it. `name' is an absolute name of a file --- an
 * image, or an okb, of which it is this architecture's entry --- or a name with
 * no separator, which is an image the process holds under it, else one that the
 * program carries, else a file beside the program, in its `lib/<arch>/' or
 * `lib/', or in a directory of OKRUN_PATH.
 *
 * AN IMAGE IS WHAT IT CONTAINS: a file of the content the process holds is that
 * image, held once more, wherever the file lies; a file that was replaced is
 * another image beside the first. What an image needs is found by its soname
 * among those the process holds, then beside the image, then as a bare name is.
 *
 * Zero with `*out' set; or -1 with a sentence in `why', and nothing opened. */
int oki_open(const char* name, unsigned flags, struct oki_image** out,
             char* why, __SIZE_TYPE__ why_size);
/* The same of an image that lies in memory, called `name'. The bytes may be
 * released when the call returns. */
int oki_open_bytes(const void* bytes, __SIZE_TYPE__ size, const char* name, unsigned flags,
                   struct oki_image** out, char* why, __SIZE_TYPE__ why_size);
/* Runs the initialisers of an image opened with OKI_STOPPED, what it needs
 * first, each once. */
void oki_start(struct oki_image* image);

/* --- holding ----------------------------------------------------------------- */

/* AN IMAGE STAYS WHILE ANYTHING HOLDS IT: whoever opened it, an image that needs
 * it or was bound to a name of it, and whatever else said that it will still use its
 * code or its data --- a task it started, an exception it threw, an object it made. */
void oki_hold(struct oki_image* image);
/* One holder fewer. The last one ends the image: its finalisers run, it leaves
 * the process, and what it needed loses a holder. An image that closes the image
 * it runs in is returned to, so that one ends with the next that is opened or
 * closed. */
void oki_close(struct oki_image* image);

/* --- the end of a task, and of the program ------------------------------------- */

/* AN IMAGE THAT HOLDS A RUN-TIME ASKS TO BE TOLD OF TWO THINGS IT CANNOT SEE:
 * tasks the run-time did not start call into it (the threads of a program of the
 * system, the tasks another image started) and end, and the program ends by an
 * exit that is not its own. Whoever holds the process tells it. */
struct oki_ends {
    __SIZE_TYPE__ size;            /* the bytes of this structure that are filled */
    /* The calling task will use no image again: its thread-local objects are
     * destroyed and what is kept for it is released. A task the run-time knows
     * nothing of is no error. */
    void (*task)(void);
    /* The program ends: what was registered to run then runs, the last registered
     * first, whichever image registered it, after the thread-local objects of the
     * calling task. What the run-time keeps of its own --- text that was written
     * and not yet handed on --- it lets go in its own finaliser, after those of
     * the images that need it. */
    void (*program)(void);
};
/* Asked by the image `ends' lies in, as it starts, and for as long as it is
 * there; either function may be null. Those who asked are told in the order the
 * finalisers run in. */
void oki_at_end(const struct oki_ends* ends);

/* Ends the program as whoever holds the process ends one: what a run-time's
 * `exit' asks for (`kal_exit' ends it at once). Where the runner entered the
 * program, the images end and then the process. In a program of the system this
 * is that program's own exit, and the images end among what it has to do. Does
 * not return.
 *
 * THE IMAGES END where they lie: the finalisers of each that was started run,
 * the last started first. */
void oki_exit(int status);

/* --- names and addresses -------------------------------------------------------
 *
 * A null image is the program: the image the runner entered. In a program of the
 * system there is none, and what is asked of it is null. */

/* What an image itself exports under a name, or null. */
void* oki_symbol(struct oki_image* image, const char* name);
/* The same of an image and what it needs, nearest first. For a null image, of
 * the program and what it needs, then of each image opened with OKI_GLOBAL. */
void* oki_find(struct oki_image* image, const char* name);
/* The images an image needs, from zero, in the order it states them; null past
 * the last. */
struct oki_image* oki_needed(struct oki_image* image, __SIZE_TYPE__ index);
/* The image an address lies in, or null. It is not held by being asked for. */
struct oki_image* oki_containing(const void* address);
/* The name an image was opened by: a file's, where it was read from one. */
const char* oki_name(struct oki_image* image);
/* Where an image lies: what its addresses are relative to. */
void* oki_base(struct oki_image* image);

/* What `oki_each' says of an image. */
struct oki_entry {
    __SIZE_TYPE__      size;       /* the bytes of this structure the loader filled */
    struct oki_image*  image;
    void*              base;
    const void*        headers;    /* its ELF program headers */
    unsigned           count;      /* and their number */
    unsigned           flags;      /* OKI_IS_* */
    const char*        name;       /* as `oki_name' */
    unsigned long long arrived;    /* the images that have come to this process */
    unsigned long long left;       /* and gone: while both stay, so does the list */
};
/* The program: the image the runner entered. */
#define OKI_IS_PROGRAM 1u

/* Each image the process holds, the program first, then in the order they
 * came. Stops where `each' answers other than zero, and answers that. An image
 * given stays where it is until the call returns. */
int oki_each(int (*each)(const struct oki_entry* entry, void* context), void* context);

#ifdef __cplusplus
}
#endif
#endif /* OKI_H */

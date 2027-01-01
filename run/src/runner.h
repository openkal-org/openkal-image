#pragma once
#include <openkal/types.h>
#include <openkal/fs.h>
#include <openkal/process.h>
#include <openkal/prof.h>
// OKRUN_HAS_<INTERFACE> and OKRUN_COMPILED_INTERFACES (build.mcpp, 0.6).
#include "provided.inc"
struct okrun_options;   // okrun.h
struct okrun_image;
struct okld_info;       // okld.h
struct okld_module;
struct oki_image;       // oki.h

// ONE INTERFACE, TWO RUNNERS (0.6.3). This header, bindings.cpp and adapters.cpp are both
// runners'. The full runner (full/) reads images from files, keeps a cache of their placements and
// snapshots for this machine, starts itself again, and digests in parallel: it needs a file system,
// processes, contexts, random bytes and file mapping. An implementation without them --- firmware,
// a single-task system --- has the core runner (core/): an image, or an archive of images, that the
// program carries runs from memory, its code placed through openkal.exec. The C interface is the
// same; mcpp.toml selects the directory by the interfaces the implementation provides.

namespace okrun {

struct binding { const char* name; void* address; };

struct image_state {
    int                argc = 0;
    const char* const* argv = nullptr;
    const char*        name = nullptr;
    bool               carried = false;   // okrun_options::carried
    const char*        loader = nullptr;  // okrun_options::loader
    bool               starts_images = false;  // okrun_options::starts_images
    // An image was entered. Before it is (a library loaded into a program of
    // this system), its arguments and name are the program's own.
    bool               started = false;
};
image_state& state();

const binding* bindings(unsigned long& count);
// Whether the ledger this runner binds holds a name, bound or not (src/bindings.cpp).
bool ledger_holds(const char* name);
// Whether this runner has what an image requires: every name it imports other
// than weakly in the ledger, and every interface its requirements note states
// provided (SPEC 12.4, 12.5); else `why' states what it needs (src/admission.cpp).
bool admit_requirements(const void* bytes, unsigned long long size, const char* name, const okld_info& info,
                        char* why, unsigned long long cap);

// --- the images of the process (0.10, oki.h, src/images.cpp) ---------------
//
// While it is held, no other task opens, starts or ends an image.
struct exclusive {
    exclusive();
    exclusive(const exclusive&) = delete;
    exclusive& operator=(const exclusive&) = delete;
    ~exclusive();
};
// Enters an initialiser or a finaliser of an image (okld_initialise's `call').
void call_image(void* fn, void*);
// Tells whoever asked (oki.h, `oki_at_end'), the last started first: the calling
// task uses the images no more, or the program ends.
enum class ended { task, program };
void tell_ends(ended what);
// A task the runner started for an image has returned from its entry: the run-times of other images, which
// cannot see that, are told. `own' is the image the entry is of.
void task_ends(oki_image* own);
// One holder of an image fewer, where the image may not end: the last goes with the
// next image that is opened or closed.
void let_go_here(oki_image* image);
// The images end where they lie: who asked is told, then each image ends, the
// last started first. A second call finds nothing left to do.
void end_images();
// An image found by its name, or in `bytes' where they are given, held once
// more or loaded, and what `flags' ask of it done (OKI_*); null, with the reason
// in `why'. `options': null for those the process runs its images by. Each
// runner's own (full/, core/).
okld_module* open_image(const char* name, const void* bytes, unsigned long long size, const okrun_options* options,
                        unsigned flags, char* why, unsigned long long cap);
// What `flags' ask of an image that is loaded: offered to the others, started.
okld_module* opened(okld_module* m, unsigned flags);
// The loader's operations as an image is given them: all, and one by its name.
const binding* operations(unsigned long& count);
void* operation(const char* name);

// --- a program of this system that uses images (0.10, the feature `native', src/native/) ---
#if defined(MCPP_FEATURE_NATIVE)
inline constexpr bool kNative = true;
#else
inline constexpr bool kNative = false;
#endif
// What the process has to have before an image of it is started; false with the reason.
bool native_ready(char* why, unsigned long long cap);
// The calling thread uses an image: its end will be told to those who asked.
void native_call();
// Whether the system tells of this thread's end now, under a lock of its own.
bool native_may_not_wait();
// The program's own exit, which ends the images; returns where it is under way already.
void native_exit(int status);
// The bytes of an image the program carries, by its name; null where it carries none.
const void* native_image(const char* name, unsigned long long& size);
// Whether a debugger holds this process now (src/native/debugger_*.cpp).
bool native_traced();
// How images are announced to a debugger (okld_host::debugger): as the options say, else OKRUN_DEBUGGER,
// else, in such a program, as far as they can be while a debugger holds it (src/images.cpp).
int announcing(const okrun_options* options);

inline void say(char* why, unsigned long long cap, const char* s) {
    unsigned long long i = 0;
    for (; cap && s[i] && i + 1 < cap; ++i) why[i] = s[i];
    if (cap) why[i] = 0;
}

// --- a measurement, and the names of addresses (0.2, src/prof.cpp) ---------
//
// What OKRUN_PROF (or `okrun --prof') asks for, read once: `calls' binds each
// name through a counting entry, `counters' keeps the counters and phases a
// program registers (openkal.prof), `perfmap' writes /tmp/perf-<pid>.map for a
// profiler of this system; a directory after `:' receives the report.
inline constexpr unsigned long kProfiledNames = 256;
bool profile_active();
bool profile_calls();
bool profile_samples();   // `samples': this runner takes them (0.4)
bool profile_touches();   // `touch': this runner records them (0.4)
// The phases of a start (0.4, `phases'): each mark is a moment of the start ---
// admitted, loaded, a snapshot mapped, initialised, main returned --- with the
// time and the page faults so far.
void profile_phase(const char* name);
// What the runner chose at a point a resource is spent (0.4): the placement's
// data, the snapshot, what is read ahead.
void profile_note(const char* point, const char* outcome, kal_u64 bytes);
// What a measurement takes once the image is loaded and before it runs: the
// samples begun, the touches of its executable parts begun (`okld_iterate').
void profile_begin_run();
void record_call(unsigned long index, kal_u64 ns);
int  profile_counter(const char* name, kal_uintptr len, const volatile kal_u64* cell);
void profile_mark(const char* name, kal_uintptr len, int begin);
void profile_finish();
// AN IMAGE HAS COME, AND LEFT (okld_host), for the names of its addresses, which a
// measurement and openkal.debug ask for. Its bytes are at hand while the first is
// called; they are read again from `file', at `offset', or `stay' where they are.
void profile_came(okld_module* m, const void* bytes, kal_u64 size, const char* file, kal_u64 offset, bool stay);
void profile_left(okld_module* m);
kal_intptr symbolize(kal_uintptr address, char* out, kal_uintptr cap, kal_uintptr* start);
// WHAT `okld debug-split' KEPT APART FROM AN IMAGE (docs/debugging.md, src/full/run.cpp): the file named
// by the image's build-id, given to `use' where one is found --- beside the image (`name' is that of
// its file, or a name alone), beside the program, in a directory of OKRUN_DEBUG_PATH.
void with_debug_file(const void* bytes, kal_u64 size, const char* name,
                     void (*use)(const void* bytes, kal_u64 size, void* ctx), void* ctx);
// A name as openkal names things: the supplied directory that is the longest
// prefix of it, and the rest (src/run.cpp).
bool locate_path(const char* path, kal_dir& dir, const char*& rest);
// THE IMAGE'S START OF A PROGRAM (0.7.1): an image file or an okb is started
// through the loader okrun_options names, checked first as the loader checks
// it, so that a start that cannot happen is refused by its reason; any other
// file is started by the implementation as given (src/full/run.cpp). The core
// runner reads no file and starts every name as given.
int start_program(const kal_spawn* how, const char* path, kal_uintptr path_len,
                  const char** argv, const kal_uintptr* argv_lens, kal_uintptr argc,
                  const char** envp, const kal_uintptr* envp_lens, kal_uintptr envc,
                  const kal_spawn_streams* streams, kal_process* out);
// THE START BY NAME (0.8.1, docs/names.md): okrun started under a name whose
// launch record `<name>.okrun' lies in the directory holding the name starts
// what the record states. -1 where the name has no record (the command line is
// okrun's own); otherwise how the start ended: the target's end, or 127 with
// the reason written. The core runner reads no file, and no name has a record.
int start_by_name(int argc, char** argv, const ::okrun_options& options);
// `okrun --prepare' (0.9.1): the status it ends with. `self' is this program's own name.
int prepare_system(const char* self, bool back);
// openkal.space's names, each with a null address where the implementation
// does not provide the interface (src/bindings.cpp).
const binding* space_bindings(unsigned long& count);
// openkal.space's word of properties where it is bound; zero where it is not.
kal_uintptr space_props();
// The word of interfaces an image is told: the implementation's that this
// runner binds, and the loader's own (openkal.prof, openkal.debug; SPEC 12.3).
kal_u64 own_interfaces();
// An interface's properties as this runner answers an image's kal_props (openkal 0.27).
kal_uintptr interface_props(kal_u64 iface);
// THE IMPLEMENTATION'S openkal.prof AND openkal.debug, where it provides them
// (src/prof.cpp, 0.6). Elsewhere the properties are empty, a request is
// kal_err_not_supported and an address is named by the images alone.
kal_uintptr impl_prof_props();
int impl_prof_sample_begin(kal_u32 per_second);
kal_intptr impl_prof_sample_take(kal_prof_sample* out, kal_uintptr count);
int impl_prof_sample_end();
int impl_prof_touch_begin(const void* at, kal_uintptr size);
kal_intptr impl_prof_touch_take(kal_uintptr* out, kal_uintptr count);
int impl_prof_touch_end();
kal_uintptr impl_debug_props();
kal_intptr impl_debug_symbolize(kal_uintptr address, char* out, kal_uintptr cap, kal_uintptr* start);

// --- the call each task of the image waits in, when the program is asked to end (0.7, src/waits.cpp)
//
// Where the image is entered the runner takes the program's requests to end and waits for them on
// a task of its own (`watch_requests'). Each task of the image has a line, kept as it begins and
// ends (`task_begin', `task_end', bindings.cpp) and by the entry of each call that waits
// (`wait_begin', `wait_end'; build.mcpp's `waits'). A request writes the lines to the error stream
// and is then acted on as before: the program ends as the request would have ended it, unless the
// image took the requests over itself (`requests_taken', its `kal_process_stop_requested').
// The requests are taken once the image is loaded, and the runner's task returns before the
// runner ends the program (`stop_watching', 0.7.1): the program ends with the image's tasks alone.
struct task_line;
void        watch_requests();
// In a copy of the program that the image made (openkal.space): the requests are the copy's, and where the image had taken
// those of the program over (`the_image_has_the_requests') a task of the copy's waits for them.
bool        the_image_has_the_requests();
void        watch_a_copy();
void        stop_watching();
task_line*  task_begin();
void        task_end(task_line* line);
// `index' is the call's position among the bound names (surface.inc); null where nothing watches.
task_line*  wait_begin(unsigned long index);
void        wait_end(task_line* line);
const kal_u32* requests_taken();

// --- a snapshot of an image's initialisers (0.4, src/seal.cpp) ---------------
//
// The bindings while they run: memory from an arena above the image's end
// (`seal_begin'), the implementation's facts, `kSealContext' as the one
// context, and every other name a refusal, which ends the runner making the
// snapshot with the name it was asked (`seal_refused', src/run.cpp).
inline constexpr kal_uintptr kSealContext = static_cast<kal_uintptr>(0x5ea1ed0000000001ull);
[[noreturn]] void seal_refused(const char* what);
// The image a snapshot is made of: which of the loader's operations it requires.
void    seal_image(const void* bytes, unsigned long long size);
void    seal_begin(kal_u64 image_end);
// The arena's addresses, [lo, hi): all the environment gave it.
void    seal_arena(kal_u64& lo, kal_u64& hi);
void*   seal_resolve(const char* name);
// Whether a word is the address of one of the bindings above.
bool    seal_is_binding(kal_uintptr word);
// Which of a start's own answers the initialisers asked for, and what the
// implementation states of itself with those answers, as one word a snapshot
// records.
kal_u64 seal_asked();
kal_u32 environment_facts(kal_u64 asked);
// The named values the initialisers asked for, with a word of each answer, as
// bytes kept with the snapshot (`out' null: their size); and whether this start
// answers each the same.
kal_u64 seal_kept(void* out, kal_u64 cap);
bool    seal_kept_holds(const void* kept, kal_u64 size);

inline bool same(const char* a, const char* b) {
    for (;; ++a, ++b) { if (*a != *b) return false; if (!*a) return true; }
}

}  // namespace okrun

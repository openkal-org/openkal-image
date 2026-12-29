// THE START BY NAME (0.8.1, docs/names.md). okrun started under a name that is
// not its own --- a link to it, or a copy of it where a link cannot be made ---
// starts what that name's launch record states. The record is the file
// `<name>.okrun' in the directory that holds the name: one record per name, so
// that a writer replaces one name's record without touching another's.
//
// A directory of programs is then one runner and a record beside each name: a
// program the record names is an image (or an okb), run by this runner as
// `okrun --argv0=<name>' runs it, or a program of the system, started as given
// with the name as its first argument. Before 0.8.1 the same launcher was
// written three times above the runner (a package's POSIX launcher, its Windows
// launcher, xlings' door); a record says what each said, and says nothing of
// them.
//
// WHERE THE NAME IS. Argument zero, where it names a directory. Otherwise the
// starter found the name by a search: on Windows the implementation states the
// file it started (kal_env_image is the copy itself); elsewhere it states the
// file the name resolves to, which is this runner, so the directories of PATH
// are searched in order, as the starter searched them, and the first that holds
// the name is the one.
//
// A NAME THAT LEADS TO ANOTHER (0.9.1), `~/bin/luban -> /opt/luban/bin/luban',
// may have no record beside it: the name it leads to is looked at next, and the
// one that leads to, a link at a time, until one has a record or is okrun's own.
//
// A NAME OF THE STARTER'S OWN (0.10.6): argument zero is what the starter gave,
// and says nothing of the file where the two were stated apart, as by a launcher
// that passes the command line it got to the program it chose (CreateProcess,
// `exec -a'). Where argument zero leads to no record, the file the
// implementation names is looked at: a copy has its record beside it. A start
// as okrun stays one, whatever the file is called.
//
// AN IMAGE THAT STARTS ITSELF AGAIN is started by the file of its loader and
// its own path (kal_env_loader, kal_env_image). Where the name is a copy of
// this runner, that file is the name, whose record states the path already: the
// path is not a word of whoever started it, and is not passed on (0.9.1). Nor are
// the words of this runner's own command line before it, `--argv0=<name> --', by
// which the image states the name it is to have (0.10.2). An image that starts
// another has the loader started as okrun, whatever its file is called (run.cpp,
// `compose').
//
// A COPY THAT HAS OKRUN BESIDE IT IS AS A LINK TO IT (0.9.1): that file is the
// loader of the image it starts and of the images started from there. Another
// image that starts itself again would else be a word given to this name.
//
// NOTHING CHANGES WHERE THERE IS NO RECORD: a name without one is okrun's own
// command line, as before.

#include <openkal.h>
#include <okrun.h>
#include "../image_abi.h"
#include "../runner.h"

namespace okrun {

namespace {

constexpr unsigned long kName = 1024;
constexpr unsigned long kRecord = 64 * 1024;
constexpr unsigned kMostArgs = 256;
constexpr unsigned kMostEnv = 1024;

unsigned long len(const char* s) { unsigned long n = 0; while (s && s[n]) ++n; return n; }
bool sep(char c) { return c == '/' || c == '\\'; }
bool same_n(const char* a, const char* b, unsigned long n) { for (unsigned long i = 0; i < n; ++i) if (a[i] != b[i]) return false; return true; }
char low(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

void say(const char* s) { kal_stream_write(kal_stderr(), s, len(s)); }

// Text appended to a buffer of its own; `ok' is false once anything did not fit.
struct line {
    char s[kName];
    unsigned long n = 0;
    bool ok = true;
    line() { s[0] = 0; }
    void clear() { n = 0; ok = true; s[0] = 0; }
    line& add(const char* t, unsigned long k) {
        if (n + k + 1 > sizeof s) { ok = false; return *this; }
        for (unsigned long i = 0; i < k; ++i) s[n++] = t[i];
        s[n] = 0;
        return *this;
    }
    line& add(const char* t) { return add(t, len(t)); }
};

// The system's conventions (kal_env_system exists for them): its programs'
// suffix and the separator of a list of directories.
bool windows() {
    static int answer = -1;
    if (answer < 0) {
        char name[16];
        const kal_intptr n = kal_env_system(name, sizeof name);
        answer = n == 7 && same_n(name, "windows", 7) ? 1 : 0;
    }
    return answer == 1;
}

// Whether a file of that name can be opened for reading.
bool present(const char* path) {
    kal_dir dir{};
    const char* rest = nullptr;
    if (!locate_path(path, dir, rest)) return false;
    kal_file f{};
    if (kal_fs_open(dir, rest, len(rest), KAL_OPEN_READ, &f) != kal_ok) return false;
    kal_close(kal_handle{KAL_KIND_FILE, f.h});
    return true;
}

// Whether both names are one file.
bool same_file(const char* a, const char* b) {
    kal_node_info of[2];
    const char* const names[2] = { a, b };
    for (int i = 0; i < 2; ++i) {
        kal_dir dir{};
        const char* rest = nullptr;
        if (!locate_path(names[i], dir, rest)) return false;
        of[i] = {};
        of[i].self_size = sizeof of[i];
        if (kal_fs_info(dir, rest, len(rest), 0, KAL_INFO_IDENTITY, &of[i]) != kal_ok || !(of[i].present & KAL_INFO_IDENTITY)) return false;
    }
    return of[0].identity[0] == of[1].identity[0] && of[0].identity[1] == of[1].identity[1];
}

// A file's bytes, at most `cap' of them; -1 where it cannot be opened, -2 where
// it cannot be read or is larger.
long read_small(const char* path, char* out, unsigned long cap) {
    kal_dir dir{};
    const char* rest = nullptr;
    if (!locate_path(path, dir, rest)) return -1;
    kal_file f{};
    if (kal_fs_open(dir, rest, len(rest), KAL_OPEN_READ, &f) != kal_ok) return -1;
    const kal_stream s = kal_stream_of(kal_handle{KAL_KIND_FILE, f.h});
    unsigned long at = 0;
    for (;;) {
        if (at == cap) { at = cap + 1; break; }
        const kal_intptr got = kal_stream_read(s, out + at, cap - at);
        if (got < 0) { at = cap + 1; break; }
        if (got == 0) break;
        at += static_cast<unsigned long>(got);
    }
    kal_close(kal_handle{KAL_KIND_FILE, f.h});
    return at > cap ? -2 : static_cast<long>(at);
}

// The name a start was made under, without the system's suffix for programs,
// and the directory that holds it (empty: not found).
struct started {
    line name;   // `clang'
    line file;   // `clang', or `clang.exe' on Windows: the name as a file
    line dir;    // the directory holding it, as it was named (may be relative)
};

bool split(const char* argv0, started& out) {
    const unsigned long n = len(argv0);
    unsigned long base = n;
    while (base > 0 && !sep(argv0[base - 1])) --base;
    const char* file = argv0 + base;
    const unsigned long fn = n - base;
    if (fn == 0) return false;
    out.file.add(file, fn);
    unsigned long name = fn;
    if (windows() && fn > 4 && file[fn - 4] == '.' && low(file[fn - 3]) == 'e' && low(file[fn - 2]) == 'x'
        && low(file[fn - 1]) == 'e')
        name -= 4;
    out.name.add(file, name);
    if (base > 0) out.dir.add(argv0, base - 1 == 0 ? 1 : base - 1);
    return out.file.ok && out.name.ok && out.dir.ok;
}

// The runner that lies beside the file of this one; that file itself where it is
// called okrun, or where there is none.
const char* own_beside(const char* file) {
    static line at;
    if (!file) return nullptr;
    unsigned long base = len(file);
    while (base > 0 && !sep(file[base - 1])) --base;
    at.clear();
    at.add(file, base).add(windows() ? "okrun.exe" : "okrun");
    return at.ok && present(at.s) ? at.s : file;
}

// Whether the file `path' has the name of this start: it is then a copy of the
// runner, and no link to it.
bool is_file_of(const started& s, const char* path) {
    if (!path) return false;
    unsigned long base = len(path);
    while (base > 0 && !sep(path[base - 1])) --base;
    const char* file = path + base;
    if (len(file) != s.file.n) return false;
    for (unsigned long i = 0; i < s.file.n; ++i)
        if (windows() ? low(file[i]) != low(s.file.s[i]) : file[i] != s.file.s[i]) return false;
    return true;
}

// The directory of the name, where argument zero does not state one.
bool find_dir(started& s) {
    if (s.dir.n) return true;
    if (windows()) {
        // The copy that was started is the image the implementation names.
        char self[kName];
        const kal_intptr n = kal_env_image(self, sizeof self - 1);
        if (n <= 0 || n >= static_cast<kal_intptr>(sizeof self)) return false;
        unsigned long base = static_cast<unsigned long>(n);
        while (base > 0 && !sep(self[base - 1])) --base;
        if (base == 0) return false;
        s.dir.add(self, base - 1 == 0 ? 1 : base - 1);
        return s.dir.ok;
    }
    static char path[32 * 1024];
    const kal_intptr pn = kal_env_var("PATH", 4, path, sizeof path - 1);
    if (pn < 0 || pn >= static_cast<kal_intptr>(sizeof path)) return false;
    path[pn] = 0;
    const char list = windows() ? ';' : ':';
    for (const char* p = path;;) {
        const char* e = p;
        while (*e && *e != list) ++e;
        line candidate;
        // An empty entry is the working directory, as a search reads it.
        if (e == p) candidate.add(".");
        else candidate.add(p, static_cast<unsigned long>(e - p));
        line file;
        file.add(candidate.s, candidate.n).add("/").add(s.file.s, s.file.n);
        if (candidate.ok && file.ok && present(file.s)) {
            s.dir.add(candidate.s, candidate.n);
            return s.dir.ok;
        }
        if (!*e) return false;
        p = e + 1;
    }
}

bool absolute(const char* p) { return sep(p[0]) || (p[0] && p[1] == ':' && sep(p[2])); }

// What the name of this start leads to, where it is a link: read, not followed
// further, and beneath the directory of the name where it starts at no root.
bool leads_to(const started& s, line& out) {
    line at;
    at.add(s.dir.s, s.dir.n).add("/").add(s.file.s, s.file.n);
    kal_dir dir{};
    const char* rest = nullptr;
    if (!at.ok || !locate_path(at.s, dir, rest)) return false;
    static char to[kName];
    const kal_intptr n = kal_fs_link_read(dir, rest, len(rest), to, sizeof to - 1);
    if (n <= 0 || n >= static_cast<kal_intptr>(sizeof to)) return false;
    to[n] = 0;
    out.clear();
    if (!absolute(to)) out.add(s.dir.s, s.dir.n).add("/");
    out.add(to, static_cast<unsigned long>(n));
    return out.ok;
}

// A path of the record: `${arch}' is this machine's architecture, and a
// relative path is beneath the directory that holds the name.
bool resolve(const started& s, const char* value, unsigned long n, line& out) {
    if (n == 0) return false;
    if (!absolute(value)) out.add(s.dir.s, s.dir.n).add("/");
    for (unsigned long i = 0; i < n;) {
        if (i + 7 <= n && same_n(value + i, "${arch}", 7)) { out.add(okrun_arch); i += 7; continue; }
        out.add(value + i, 1);
        ++i;
    }
    return out.ok;
}

// What a record states.
struct record {
    bool image = false;
    line target;
    const char* args[kMostArgs];
    unsigned long arg_lens[kMostArgs];
    unsigned nargs = 0;
    // `set' and `prepend', each `NAME=value'; `prepend' marked.
    const char* env[kMostArgs];
    unsigned long env_lens[kMostArgs];
    bool env_prepend[kMostArgs];
    unsigned nenv = 0;
};

// Refused: the record's path and what is wrong with it.
int refuse(const line& path, const char* what, const char* detail = nullptr) {
    say("okrun: launch record "); say(path.s); say(": "); say(what);
    if (detail) { say(" "); say(detail); }
    say("\n");
    return 127;
}

// The record's lines: `image <path>' or `program <path>', then any of
// `arg <text>', `set <NAME>=<value>' and `prepend <NAME>=<value>'. A line that
// begins with `#' and an empty line are nothing. The value is the rest of the
// line after the word and the blanks that follow it, so an argument may hold
// blanks. A word this runner does not know refuses the record: a start that
// would not do what the record says does not happen.
int parse(const started& s, const line& path, char* text, unsigned long size, record& r) {
    bool target = false;
    unsigned number = 0;
    for (unsigned long at = 0; at < size;) {
        unsigned long end = at;
        while (end < size && text[end] != '\n') ++end;
        unsigned long stop = end;
        if (stop > at && text[stop - 1] == '\r') --stop;
        text[stop] = 0;
        char* l = text + at;
        at = end + 1;
        ++number;
        while (*l == ' ' || *l == '\t') ++l;
        if (!*l || *l == '#') continue;
        char* word = l;
        while (*l && *l != ' ' && *l != '\t') ++l;
        const unsigned long wn = static_cast<unsigned long>(l - word);
        while (*l == ' ' || *l == '\t') ++l;
        const char* value = l;
        const unsigned long vn = len(value);
        auto is = [&](const char* w) { return wn == len(w) && same_n(word, w, wn); };
        if (is("image") || is("program")) {
            if (target) return refuse(path, "states more than one image or program");
            r.image = is("image");
            if (!resolve(s, value, vn, r.target)) return refuse(path, "states an empty or too long target");
            target = true;
        } else if (is("arg")) {
            if (r.nargs == kMostArgs) return refuse(path, "states too many arguments");
            r.args[r.nargs] = value;
            r.arg_lens[r.nargs++] = vn;
        } else if (is("set") || is("prepend")) {
            unsigned long eq = 0;
            while (eq < vn && value[eq] != '=') ++eq;
            if (eq == 0 || eq == vn) return refuse(path, "states a value that is not NAME=value:", value);
            if (r.nenv == kMostArgs) return refuse(path, "states too many values");
            r.env[r.nenv] = value;
            r.env_lens[r.nenv] = vn;
            r.env_prepend[r.nenv++] = is("prepend");
        } else {
            word[wn] = 0;
            return refuse(path, "has a word this runner does not know:", word);
        }
    }
    if (!target) return refuse(path, "states no image and no program");
    return 0;
}

// This program's named values with the record's applied: a `set' replaces the
// value, a `prepend' puts its value and the list separator before the value
// there is (or is the value, where there is none or it is empty).
struct environment {
    const char* entries[kMostEnv];
    kal_uintptr lens[kMostEnv];
    unsigned count = 0;
    char store[128 * 1024];
    unsigned long used = 0;

    char* reserve(unsigned long n) {
        if (used + n + 1 > sizeof store) return nullptr;
        char* p = store + used;
        used += n + 1;
        p[n] = 0;
        return p;
    }
    bool add(char* p, unsigned long n) {
        if (!p || count == kMostEnv) return false;
        entries[count] = p;
        lens[count++] = n;
        return true;
    }
};

// Whether the record states a value for `name' (`n' bytes).
bool stated(const record& r, const char* name, unsigned long n) {
    for (unsigned i = 0; i < r.nenv; ++i)
        if (r.env_lens[i] > n && r.env[i][n] == '=' && same_n(r.env[i], name, n)) return true;
    return false;
}

bool compose(const record& r, environment& env) {
    const kal_uintptr names = kal_env_var_count();
    for (kal_uintptr i = 0; i < names; ++i) {
        char name[256];
        const kal_intptr nn = kal_env_var_at(i, name, sizeof name - 1);
        if (nn <= 0 || nn >= static_cast<kal_intptr>(sizeof name)) continue;
        name[nn] = 0;
        if (stated(r, name, static_cast<unsigned long>(nn))) continue;
        const kal_intptr vn = kal_env_var(name, static_cast<kal_uintptr>(nn), nullptr, 0);
        if (vn < 0) continue;
        const unsigned long total = static_cast<unsigned long>(nn + 1 + vn);
        char* p = env.reserve(total);
        if (!p) return false;
        for (kal_intptr k = 0; k < nn; ++k) p[k] = name[k];
        p[nn] = '=';
        if (kal_env_var(name, static_cast<kal_uintptr>(nn), p + nn + 1, static_cast<kal_uintptr>(vn)) != vn) return false;
        if (!env.add(p, total)) return false;
    }
    const char list = windows() ? ';' : ':';
    for (unsigned i = 0; i < r.nenv; ++i) {
        const char* e = r.env[i];
        unsigned long eq = 0;
        while (e[eq] != '=') ++eq;
        if (!r.env_prepend[i]) {
            char* p = env.reserve(r.env_lens[i]);
            if (!p) return false;
            for (unsigned long k = 0; k < r.env_lens[i]; ++k) p[k] = e[k];
            if (!env.add(p, r.env_lens[i])) return false;
            continue;
        }
        const kal_intptr vn = kal_env_var(e, eq, nullptr, 0);
        const unsigned long had = vn > 0 ? static_cast<unsigned long>(vn) : 0;
        const unsigned long total = r.env_lens[i] + (had ? 1 + had : 0);
        char* p = env.reserve(total);
        if (!p) return false;
        for (unsigned long k = 0; k < r.env_lens[i]; ++k) p[k] = e[k];
        if (had) {
            p[r.env_lens[i]] = list;
            if (kal_env_var(e, eq, p + r.env_lens[i] + 1, had) != static_cast<kal_intptr>(had)) return false;
        }
        if (!env.add(p, total)) return false;
    }
    return true;
}

// A request to end this program, passed on to the program it started: the
// program is told as this one was, and this one ends when it does.
struct passing { kal_process child; const kal_u32* word; };

void pass_requests(void* p) {
    auto* w = static_cast<passing*>(p);
    kal_u32 seen = 0;
    for (;;) {
        const kal_u32 now = __atomic_load_n(w->word, __ATOMIC_ACQUIRE);
        if (now == seen) {
            if (kal_task_wait(w->word, now, 0) != kal_ok) kal_time_sleep(10000000ull);
            continue;
        }
        seen = now;
        kal_process_terminate(w->child);
    }
}

// Starts `path' with `argv' and the composed values, waits for it, and ends as
// it ended: its status, or, where something ended it, 128 and the number the
// environment reports (as okprof record does).
int start_and_wait(const line& record_path, const char* path, const char** argv, const kal_uintptr* lens,
                   kal_uintptr argc, const environment& env) {
    kal_dir at{};
    const char* rest = nullptr;
    if (!locate_path(path, at, rest)) return refuse(record_path, "names a target beneath no directory this program was given:", path);
    line r;
    r.add(rest);
    kal_dir work{};
    char wn[8]; kal_uintptr wl = 0;
    if (kal_fs_preopen(0, &work, wn, sizeof wn, &wl) != kal_ok) work = at;
    const kal_spawn how{ at, work, nullptr, nullptr, 0, 0 };
    kal_process child{};
    const int e = kal_process_spawn(&how, r.s, r.n, argv, lens, argc, const_cast<const char**>(env.entries), env.lens,
                                    env.count, nullptr, &child);
    if (e != kal_ok) return refuse(record_path, "names a target that could not be started:", path);
    // From here a request to end reaches the program started, and this one
    // ends after it: the requests are this program's to pass on (0.17's word).
    static passing w;
    w.child = child;
    w.word = kal_process_stop_requested();
    kal_task watcher{};
    if (w.word) kal_task_start(&pass_requests, &w, &watcher);
    int status = 0, terminated = 0;
    kal_process_wait(child, &status, &terminated);
    if (w.word && __atomic_load_n(w.word, __ATOMIC_ACQUIRE) != 0) kal_process_end_as_requested();
    return terminated ? 128 + status : status;
}

}  // namespace

int start_by_name(int argc, char** argv, const okrun_options& options) {
    if (argc < 1 || !argv[0] || !argv[0][0]) return -1;
    static started s;
    static line path;
    static char text[kRecord + 1];
    // The record beside the name as it was started; -1 where there is none.
    auto beside = [&](const char* name) -> long {
        s.name.clear(); s.file.clear(); s.dir.clear(); path.clear();
        if (!split(name, s) || same(s.name.s, "okrun") || !find_dir(s)) return -1;
        path.add(s.dir.s, s.dir.n).add("/").add(s.name.s, s.name.n).add(".okrun");
        return path.ok ? read_small(path.s, text, kRecord) : -1;
    };
    long size = beside(argv[0]);
    const bool as_itself = same(s.name.s, "okrun");
    // The names it leads to, up to okrun's own.
    static line next;
    for (int i = 0; size == -1 && i < 16 && s.dir.n && !same(s.name.s, "okrun") && leads_to(s, next); ++i) size = beside(next.s);
    // The file that was started, where argument zero names another place.
    static char file[kName];
    if (size == -1 && !as_itself) {
        const kal_intptr n = kal_env_image(file, sizeof file - 1);
        if (n > 0 && n < static_cast<kal_intptr>(sizeof file)) { file[n] = 0; size = beside(file); }
    }
    if (size == -1) return -1;   // no record: okrun's own command line
    if (size < 0) return refuse(path, "cannot be read, or is larger than 64 KiB");
    static record r;
    r.image = false; r.target.clear(); r.nargs = 0; r.nenv = 0;
    if (const int e = parse(s, path, text, static_cast<unsigned long>(size), r)) return e;
    if (!present(r.target.s)) return refuse(path, "names a target that is not there:", r.target.s);

    // The image's own path, where this file is what it was told its loader is, and the name it states before it.
    const bool states = argc > 3 && same_n(argv[1], "--argv0=", 8) && same(argv[2], "--");
    const int at = states ? 3 : 1;
    const bool itself = r.image && argc > at && absolute(argv[at]) && is_file_of(s, options.loader) && same_file(argv[at], r.target.s);
    const char* const called = itself && states ? argv[1] + 8 : argv[0];
    okrun_options as_okrun = options;
    as_okrun.loader = own_beside(options.loader);

    // The vector the target observes: its first argument, the record's
    // arguments, then the caller's. An image is told the name as it was
    // started, by which it may answer as that name; a program of the system
    // its own path, as it observes when it is started by that path (0.8.4): a
    // program that finds what it ships from its first argument (CMake its
    // modules, a relocatable interpreter its library) found it beside this
    // runner's link instead.
    // The vector is as long as this start's: the caller's arguments are bounded
    // by the system alone, and it accepted them (0.8.5; an archiver given the
    // objects of a library was refused at 516). At most four words precede them,
    // and a null ends it.
    const kal_uintptr most = static_cast<kal_uintptr>(argc) + r.nargs + 5;
    auto** vec = static_cast<const char**>(kal_alloc(most * sizeof(const char*), alignof(const char*)));
    auto* vlen = static_cast<kal_uintptr*>(kal_alloc(most * sizeof(kal_uintptr), alignof(kal_uintptr)));
    if (!vec || !vlen) return refuse(path, "is started with arguments there is no memory for");
    kal_uintptr n = 0;
    auto push = [&](const char* a, unsigned long k) { vec[n] = a; vlen[n++] = k; };
    // An image with values of its own is entered by this runner started again
    // with them (an image observes the values of the program that runs it,
    // and openkal's are what the program was started with), as
    // `okrun --argv0=<name> -- <image>'.
    const bool again = r.image && r.nenv > 0;
    static line argv0_option;
    argv0_option.clear();
    if (again) {
        if (!as_okrun.loader) return refuse(path, "states values, and this runner cannot name itself to start again");
        argv0_option.add("--argv0=").add(called);
        if (!argv0_option.ok) return refuse(path, "is started under a name too long to pass on");
        push("okrun", 5);
        push(argv0_option.s, argv0_option.n);
        push("--", 2);
        push(r.target.s, r.target.n);
    } else if (r.image) {
        push(called, len(called));
    } else {
        push(r.target.s, r.target.n);
    }
    for (unsigned i = 0; i < r.nargs; ++i) push(r.args[i], r.arg_lens[i]);
    for (int i = itself ? at + 1 : 1; i < argc; ++i) push(argv[i], len(argv[i]));
    vec[n] = nullptr;

    if (r.image && !again) {
        static char why[512];
        okrun_run_file(r.target.s, static_cast<int>(n), vec, &as_okrun, why, sizeof why);
        return refuse(path, "names an image that could not be run:", why);
    }
    static environment env;
    env.count = 0; env.used = 0;
    if (!compose(r, env)) return refuse(path, "states values that, with this program's, are too many or too long");
    return start_and_wait(path, again ? as_okrun.loader : r.target.s, vec, vlen, n, env);
}

}  // namespace okrun

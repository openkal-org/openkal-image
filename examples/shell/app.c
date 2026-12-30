/* An image that has the system's shell start images (0.9.1, openkal 0.27.4, clauses 7.27 and 7.29):
 * by a name that ends in .oke and by one that does not, found by the mark `okld note' writes. Then
 * it starts an image itself, confined to one directory that does not hold it.
 *
 *   okrun shell.oke <a directory> <an image in it> [<a copy of okrun in it>]
 *
 * the image also by that copy, as a program finds one that was installed (0.10.7); writes `shell: ok' when each was run by the loader, `shell: not offered' (status 3) where the
 * environment starts no images. Started as `shell.oke within <name>', it is the confined one: it
 * writes what it finds. Started as `shell.oke nested <name> <an image in it>', confined to that and the
 * system's programs, it has the shell there start the image: a start within a start (0.10.7).
 * Started as `shell.oke outer <its file>', with the directory of that at `/var', it starts itself
 * several times at once, each with the directory at another name, and finds its own names as before (0.10.7).
 */
#include <openkal/env.h>
#include <openkal/fs.h>
#include <openkal/process.h>
#include <openkal/stream.h>
#include <openkal/task.h>
#include <openkal/types.h>
#include <openkal/version.h>

static kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }
static void say(const char* s) { kal_stream_write(kal_stdout(), s, length(s)); }
static void say_number(int n) {
    char digits[12];
    int at = sizeof digits - 1;
    unsigned v = n < 0 ? 0u - (unsigned)n : (unsigned)n;
    digits[at] = 0;
    do digits[--at] = (char)('0' + v % 10); while (v /= 10);
    if (n < 0) digits[--at] = '-';
    say(digits + at);
    say("\n");
}
static int same(const char* a, const char* b) { for (;; ++a, ++b) { if (*a != *b) return 0; if (!*a) return 1; } }

static int locate(const char* name, struct kal_dir* dir, const char** rest) {
    kal_uintptr best = 0;
    int found = 0;
    for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
        struct kal_dir d; char p[1024]; kal_uintptr len = 0, k = 0;
        if (kal_fs_preopen(i, &d, p, sizeof p, &len) != kal_ok || len == 0 || len >= sizeof p) continue;
        while (k < len && name[k] == p[k]) ++k;
        if (k != len || (p[len - 1] != '/' && name[len] && name[len] != '/') || (found && len <= best)) continue;
        best = len; found = 1; *dir = d;
    }
    if (!found) return 0;
    *rest = name + best;
    while (**rest == '/') ++*rest;
    return 1;
}
static int open_dir(const char* name, struct kal_dir* out) {
    struct kal_dir base; const char* rest;
    return locate(name, &base, &rest) && kal_fs_open_dir(base, *rest ? rest : ".", *rest ? length(rest) : 1, out) == kal_ok;
}
static char text[4096];
static const char* join(const char* a, const char* b, const char* c) {
    static kal_uintptr at = 0;
    char* const start = text + at;
    const char* const part[] = { a, b, c };
    for (int i = 0; i < 3; ++i) for (const char* s = part[i]; *s && at + 1 < sizeof text; ++s) text[at++] = *s;
    text[at++] = 0;
    return start;
}

/* Starts `program' with the words, answers its status, or a start's refusal as 1000 and more. */
static int start(struct kal_dir base, const char* program, struct kal_dir work, const char** words, kal_uintptr count,
                 kal_uintptr flags, const struct kal_preopen* grants, kal_uintptr grant_count) {
    kal_uintptr lens[8];
    for (kal_uintptr i = 0; i < count; ++i) lens[i] = length(words[i]);
    static const char* env[1] = { "PATH=/usr/bin:/bin" };
    static const kal_uintptr env_lens[1] = { 18 };
    const struct kal_spawn how = { base, work, 0, grants, grant_count, flags };
    struct kal_process p;
    const int e = kal_process_spawn(&how, program, length(program), words, lens, count, env, env_lens, 1, 0, &p);
    if (e != kal_ok) return 1000 + e;
    int status = -1, terminated = 0;
    kal_process_wait(p, &status, &terminated);
    kal_close((struct kal_handle){ KAL_KIND_PROCESS, p.h });
    return terminated ? 2000 + status : status;
}

static int within(const char* name) {
    char image[1024];
    const kal_intptr n = kal_env_image(image, sizeof image - 1);
    struct kal_dir d;
    say("within: "); say(open_dir(name, &d) ? "its directory" : "NOTHING");
    if (n > 0 && n < (kal_intptr)sizeof image) { image[n] = 0; say(", and itself at "); say(image); }
    say(open_dir("/usr", &d) ? ", and /usr\n" : "\n");
    return 9;
}

/* Whether the file is in the directory of that name, as this program finds names. */
static int holds(const char* name, const char* file) {
    struct kal_dir d;
    struct kal_node_info info = { .self_size = sizeof info };
    if (!open_dir(name, &d)) return 0;
    const int found = kal_fs_info(d, file, length(file), 0, KAL_INFO_SIZE, &info) == kal_ok;
    kal_close((struct kal_handle){ KAL_KIND_DIR, d.h });
    return found;
}
static const char* const covered[] = { "/tmp", "/run", "/dev", "/sys" };    /* none that a loader needs to start */
static struct { struct kal_dir given; const char* file; int wrong[4]; } several;
static void starts(void* which) {
    int* const wrong = which;
    const char* const name = covered[wrong - several.wrong];
    const struct kal_preopen grants[2] = { { several.given, name, length(name) }, { several.given, "/var", 4 } };    /* the second holds the image */
    const char* words[] = { "shell.oke", "holds", name, several.file };
    for (int i = 0; i < 10 && *wrong == 0; ++i) *wrong = start(several.given, several.file, several.given, words, 4, KAL_SPAWN_GRANT_NAMES | KAL_SPAWN_STARTS_IMAGES, grants, 2);
}
static int outer(const char* file) {
    several.file = file;
    if (!open_dir("/var", &several.given)) return 7;
    starts(&several.wrong[0]);    /* one after the other, and then several at once */
    if (several.wrong[0] != 0 || holds(covered[0], file)) return several.wrong[0] != 0 ? (say_number(several.wrong[0]), 3) : 2;
    struct kal_task all[4];
    for (int i = 0; i < 4; ++i) if (kal_task_start(starts, &several.wrong[i], &all[i]) != kal_ok) return 6;
    for (int i = 0; i < 4; ++i) kal_task_join(all[i]);
    for (int i = 0; i < 4; ++i) if (several.wrong[i] != 0 || holds(covered[i], file)) return several.wrong[i] != 0 ? (say_number(several.wrong[i]), 5) : 8;
    return holds("/var", file) ? 0 : 4;
}

static int nested(const char* name, const char* image) {
    struct kal_dir top, work;
    const char* sh;
    if (!open_dir(name, &work) || !locate("/bin/sh", &top, &sh)) return 7;
    const char* words[] = { "sh", "-c", join("./", image, " nested") };
    return start(top, sh, work, words, 3, 0, 0, 0);
}

__attribute__((visibility("default"))) int ok_main(void) {
    static char arg[4][1024];
    for (int i = 0; i < 4; ++i) {
        const kal_intptr n = kal_env_arg((kal_uintptr)i, arg[i], sizeof arg[i] - 1);
        arg[i][n > 0 && n < (kal_intptr)sizeof arg[i] ? n : 0] = 0;
    }
    if (same(arg[1], "within")) return within(arg[2]);
    if (same(arg[1], "nested")) return nested(arg[2], arg[3]);
    if (same(arg[1], "holds")) return holds(arg[2], arg[3]) ? 0 : 8;
    if (same(arg[1], "outer")) return outer(arg[2]);
    if (!arg[2][0]) { say("usage: shell.oke <a directory> <an image in it>\n"); return 2; }
    const kal_uintptr can = kal_props(KAL_IFACE_PROCESS);
    if (!(can & KAL_PROCESS_PROP_STARTS_IMAGES)) { say("shell: not offered\n"); return 3; }

    struct kal_dir top, work;
    const char* sh;
    if (!open_dir(arg[1], &work) || !locate("/bin/sh", &top, &sh)) { say("shell: no directory\n"); return 1; }
    const char* by_a_copy = arg[3][0] ? join("./", arg[3], join(" ./", arg[2], " five && ")) : "";
    const char* line = join(by_a_copy, "./", join(arg[2], " one two && cp ", join(arg[2], " unnamed && ./unnamed three four; s=$?; rm -f unnamed; exit $s", "")));
    const char* words[] = { "sh", "-c", line };
    const int by_shell = start(top, sh, work, words, 3, KAL_SPAWN_STARTS_IMAGES, 0, 0);

    /* Confined to a directory that does not hold the image, which finds itself all the same. */
    int alone = 9, inner = 0, names = 0;
    if (can & KAL_PROCESS_PROP_CONFINE_PROGRAMS) {
        char image[1024];
        const kal_intptr n = kal_env_image(image, sizeof image - 1);
        struct kal_dir own; const char* self;
        image[n > 0 ? n : 0] = 0;
        const struct kal_preopen grant[1] = { { work, "/given", 6 } };
        const char* again[] = { "shell.oke", "within", "/given" };
        alone = locate(image, &own, &self) ? start(own, self, work, again, 3, KAL_SPAWN_GRANT_NAMES | KAL_SPAWN_CONFINE | KAL_SPAWN_STARTS_IMAGES, grant, 1) : -1;

        struct kal_preopen system[5] = { grant[0] };
        kal_uintptr count = 1;
        static const char* const needed[] = { "/usr", "/bin", "/lib", "/lib64" };
        for (int i = 0; i < 4; ++i)
            if (open_dir(needed[i], &system[count].dir)) { system[count].name = needed[i]; system[count].len = length(needed[i]); ++count; }
        const char* deeper[] = { "shell.oke", "nested", "/given", arg[2] };
        if (alone == 9) inner = start(own, self, work, deeper, 4, KAL_SPAWN_GRANT_NAMES | KAL_SPAWN_CONFINE | KAL_SPAWN_STARTS_IMAGES, system, count);
    }
    if (can & KAL_PROCESS_PROP_GRANT_NAMES) {
        char image[1024];
        const kal_intptr n = kal_env_image(image, sizeof image - 1);
        kal_uintptr at = n > 0 ? (kal_uintptr)n : 0;
        struct kal_dir own;
        image[at] = 0;
        while (at > 0 && image[at] != '/') --at;
        image[at] = 0;    /* its directory, and behind that its file */
        const char* again[] = { "shell.oke", "outer", image + at + 1 };
        names = -1;
        if (at > 0 && open_dir(image, &own)) {
            const struct kal_preopen grant[1] = { { own, "/var", 4 } };
            names = start(own, again[2], own, again, 3, KAL_SPAWN_GRANT_NAMES | KAL_SPAWN_STARTS_IMAGES, grant, 1);
        }
        if (names != 0) { say("shell: an image did not find its own names once it had started others: "); say_number(names); }
    }
    /* A loader linked to libraries that are in no grant does not start (clause 7.27). */
    if (alone == 1000 + kal_err_not_found) say("shell: the loader needs files of its own, so nothing confined was observed\n");
    if (inner != 0) say("shell: the shell of a confined image did not start one\n");
    const int as_expected = by_shell == 0 && (alone == 9 || alone == 1000 + kal_err_not_found) && inner == 0 && names == 0;
    say(as_expected ? "shell: ok\n" : "shell: NOT as expected\n");
    return as_expected ? 0 : 1;
}

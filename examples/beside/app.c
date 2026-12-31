/* An image whose need lies behind a link, as the run-time of an installed program does (0.10.2, docs/images.md): it
 * needs liboktwice.okso (examples/needed/lib.c), and `lib/<arch>/' beside it is a link to a directory apart.
 *
 *   okrun beside.oke <a directory>
 *
 * starts itself confined to the directory, which holds neither. The confined one says `beside: 42, confined', having
 * called what it needs and seen nothing of the root. `beside: not confined here' where the system does not confine it with its grants at their names.
 *
 *   okrun beside.oke <a directory> elsewhere
 *
 * starts itself with its own directory shown at the given one, and nothing at its own name (0.10.4): it is found at the
 * name it is shown at. The root is granted at `/', after the two, as by one that leaves everything else as it is. It
 * says `beside: 42, elsewhere'.
 */
#include <openkal/env.h>
#include <openkal/fs.h>
#include <openkal/process.h>
#include <openkal/stream.h>
#include <openkal/types.h>
#include <openkal/version.h>

long twice(long);

static kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }
static int say(const char* s, int status) { kal_stream_write(kal_stdout(), s, length(s)); return status; }

/* The directory of this program's that holds `name', and what is left of the name there. */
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

__attribute__((visibility("default"))) int ok_main(void) {
    static char arg[3][1024], image[1024];
    for (int i = 0; i < 3; ++i) {
        const kal_intptr n = kal_env_arg((kal_uintptr)i, arg[i], sizeof arg[i] - 1);
        arg[i][n > 0 && n < (kal_intptr)sizeof arg[i] ? n : 0] = 0;
    }
    struct kal_dir base, given;
    const char* rest;
    if (!arg[1][0]) return say("usage: beside.oke <a directory>\n", 2);
    if (length(arg[0]) == 8 && arg[0][0] == 'c') {   /* `confined' */
        if (twice(21) != 42) return say("beside: WRONG\n", 1);
        return locate("/etc", &base, &rest) ? say("beside: 42, NOT confined\n", 1) : say("beside: 42, confined\n", 0);
    }
    if (length(arg[0]) == 9 && arg[0][0] == 'e')     /* `elsewhere' */
        return twice(21) == 42 ? say("beside: 42, elsewhere\n", 0) : say("beside: WRONG\n", 1);
    const kal_uintptr both = KAL_PROCESS_PROP_CONFINE_PROGRAMS | KAL_PROCESS_PROP_GRANT_NAMES;
    if ((kal_props(KAL_IFACE_PROCESS) & both) != both) return say("beside: not confined here\n", 3);
    if (!locate(arg[1], &base, &rest) || kal_fs_open_dir(base, *rest ? rest : ".", *rest ? length(rest) : 1, &given) != kal_ok)
        return say("beside: no directory\n", 1);
    const kal_intptr n = kal_env_image(image, sizeof image - 1);
    image[n > 0 && n < (kal_intptr)sizeof image ? n : 0] = 0;
    if (!locate(image, &base, &rest)) return say("beside: no image\n", 1);
    const int elsewhere = arg[2][0] != 0;
    const char* words[] = { elsewhere ? "elsewhere" : "confined", arg[1] };
    const kal_uintptr lens[] = { elsewhere ? 9 : 8, length(arg[1]) };
    struct kal_dir root = given, own = given;
    static char at[1024];                            /* the image's own directory, and what is in it from here */
    kal_uintptr cut = length(image);
    while (cut > 1 && image[cut - 1] != '/') --cut;
    for (kal_uintptr i = 0; i + 1 < cut; ++i) at[i] = image[i];
    const char* left;
    if (elsewhere && (!locate("/", &root, &left) || !locate(at, &own, &left)
                      || kal_fs_open_dir(own, *left ? left : ".", *left ? length(left) : 1, &own) != kal_ok)) return say("beside: no root\n", 1);
    const struct kal_preopen grant[] = { { elsewhere ? own : given, arg[1], length(arg[1]) }, { given, at, length(at) }, { root, "/", 1 } };
    const struct kal_spawn how = { base, elsewhere ? own : given, 0, grant, elsewhere ? 3 : 1, KAL_SPAWN_GRANT_NAMES | (elsewhere ? 0 : KAL_SPAWN_CONFINE) };
    struct kal_process p;
    const int e = kal_process_spawn(&how, rest, length(rest), words, lens, 2, 0, 0, 0, 0, &p);
    if (e == kal_err_not_supported) return say("beside: not confined here\n", 3);
    if (e != kal_ok) return say("beside: does not start\n", 1);
    int status = -1, terminated = 0;
    kal_process_wait(p, &status, &terminated);
    kal_close((struct kal_handle){ KAL_KIND_PROCESS, p.h });
    return terminated ? 1 : status;
}

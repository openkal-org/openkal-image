/* Every name openkal 0.27 replaced (43), called as an image built with openkal
 * 0.26.4 calls them (openkal clause 12.5): one line per name, stating what was
 * observed of it --- `ok' where it behaved as 0.26 states, the word a property
 * enquiry answered, else what went wrong. A runner that bound a name and one
 * that adapts it onto its successor print the same line.
 *
 *   okrun superseded.oke <directory>
 *       <directory> exists and is writable; what the image makes there it
 *       removes
 *   (started by itself: `child <word>' writes the word; `adopt' answers over
 *   the channel that is its input)
 *
 * Built against openkal 0.26.4's headers. openkal.channel's names (0.26.3) and
 * kal_space_props are imported weakly: a runner before 0.7.6 binds no channel,
 * and openkal.space is not provided on every system; each is then `absent'.
 */
#include <openkal/channel.h>
#include <openkal/datagram.h>
#include <openkal/debug.h>
#include <openkal/env.h>
#include <openkal/exec.h>
#include <openkal/fs.h>
#include <openkal/net.h>
#include <openkal/process.h>
#include <openkal/prof.h>
#include <openkal/random.h>
#include <openkal/region.h>
#include <openkal/secret.h>
#include <openkal/space.h>
#include <openkal/stream.h>
#include <openkal/task.h>
#include <openkal/time.h>

#pragma weak kal_space_props
#pragma weak kal_channel_pair
#pragma weak kal_channel_send
#pragma weak kal_channel_receive
#pragma weak kal_channel_close
#pragma weak kal_channel_limits
#pragma weak kal_channel_stream
#pragma weak kal_channel_adopt
#pragma weak kal_channel_listen_at
#pragma weak kal_channel_accept
#pragma weak kal_channel_connect_at
#pragma weak kal_channel_listener_close

/* The compiler may emit these for struct copies and zeroing. */
void* memcpy(void* d, const void* s, unsigned long n) {
    unsigned char* a = d; const unsigned char* b = s;
    while (n--) *a++ = *b++;
    return d;
}
void* memset(void* d, int c, unsigned long n) {
    unsigned char* a = d;
    while (n--) *a++ = (unsigned char)c;
    return d;
}

static kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }
static void say(const char* s) { kal_stream_write(kal_stdout(), s, length(s)); }
static int same(const char* a, const char* b) {
    for (;; ++a, ++b) { if (*a != *b) return 0; if (!*a) return 1; }
}
static int begins(const char* bytes, kal_intptr n, const char* word) {
    if (n != (kal_intptr)length(word)) return 0;
    for (kal_intptr i = 0; i < n; ++i) if (bytes[i] != word[i]) return 0;
    return 1;
}
static void number(kal_u64 v, unsigned base) {
    char d[24]; int n = 0;
    do { d[n++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
    char out[24]; int k = 0;
    while (n) out[k++] = d[--n];
    out[k] = 0;
    say(out);
}
static void line(const char* name, const char* result) { say(name); say(": "); say(result); say("\n"); }
/* `holds' is zero where the name did what 0.26 states, else the step that did not. */
static void result(const char* name, int failed) {
    if (!failed) { line(name, "ok"); return; }
    say(name); say(": failed at step "); number((kal_u64)failed, 10); say("\n");
}
static void word(const char* name, kal_uintptr v) { say(name); say(": 0x"); number(v, 16); say("\n"); }

/* The supplied directory whose name is the longest prefix of `name', and the
 * rest, as a program of this interface names a file by an absolute name. */
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }
static int separator(char c) { return c == '/' || c == '\\'; }
static int locate(const char* name, struct kal_dir* dir, const char** rest) {
    kal_uintptr best = 0;
    int found = 0;
    for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
        struct kal_dir d; char pname[1024]; kal_uintptr len = 0;
        if (kal_fs_preopen(i, &d, pname, sizeof pname, &len) != kal_ok || len == 0 || len >= sizeof pname) continue;
        kal_uintptr k = 0;
        while (k < len && name[k] && (lower(name[k]) == lower(pname[k]) || (separator(name[k]) && separator(pname[k])))) ++k;
        if (k != len) continue;
        if (!separator(pname[len - 1]) && name[len] && !separator(name[len])) continue;
        if (found && len <= best) continue;
        best = len; found = 1; *dir = d;
    }
    if (!found) return 0;
    *rest = name + best;
    while (separator(**rest)) ++*rest;
    if (!**rest) *rest = ".";
    return 1;
}

/* This image, started again by the name its runner states for it. */
static char self[4096];
static int start_self(const char* mode, const char* text, struct kal_stream in, struct kal_stream out,
                      struct kal_job* job, struct kal_process* p) {
    struct kal_dir dir; const char* rest = 0;
    const kal_intptr n = kal_env_image(self, sizeof self - 1);
    if (n <= 0 || n >= (kal_intptr)sizeof self - 1) return -1;
    self[n] = 0;
    if (!locate(self, &dir, &rest)) return -1;
    struct kal_spawn how = {0};
    how.base = dir;
    how.work = dir;
    how.job = job;
    const char* argv[3] = { "superseded", mode, text };
    const kal_uintptr lens[3] = { 10, length(mode), length(text) };
    const struct kal_spawn_streams streams = { in, out, kal_stderr() };
    return kal_process_spawn(&how, rest, length(rest), argv, lens, 3, 0, 0, 0, &streams, p);
}
static int ended_well(struct kal_process p) {
    int status = -1, terminated = 0;
    return kal_process_wait(p, &status, &terminated) == kal_ok && !terminated && status == 0;
}

static void properties(void) {
    word("kal_time_props", kal_time_props() & 0x7);
    word("kal_random_props", kal_random_props() & 0x3);
    word("kal_process_props", kal_process_props() & 0x1ffff);   /* bits 0 to 16: the later two are 0.26.3's */
    word("kal_task_props", kal_task_props() & 0x1f);
    word("kal_exec_props", kal_exec_props() & 0x3f);
    word("kal_net_props", kal_net_props());
    word("kal_datagram_props", kal_datagram_props() & 0x3);
    if (kal_space_props) word("kal_space_props", kal_space_props() & 0x3);
    else line("kal_space_props", "absent");
    word("kal_region_props", kal_region_props() & 0x1);
    word("kal_prof_props", kal_prof_props() & 0x3);
    word("kal_debug_props", kal_debug_props() & 0x1);
}

static void files(struct kal_dir d) {
    struct kal_file f;
    int stream = 1, close = 1;
    if (kal_fs_open(d, "file", 4, KAL_OPEN_WRITE | KAL_OPEN_CREATE | KAL_OPEN_TRUNCATE, &f) == kal_ok) {
        stream = kal_stream_write(kal_fs_stream(f), "superseded", 10) == 10 ? 0 : 2;
        kal_fs_close_file(f);
        if (!stream && kal_fs_open(d, "file", 4, KAL_OPEN_READ, &f) == kal_ok) {
            char buf[16];
            if (!begins(buf, kal_stream_read(kal_fs_stream(f), buf, sizeof buf), "superseded")) stream = 3;
            kal_fs_close_file(f);
        }
        close = kal_fs_remove(d, "file", 4) == kal_ok ? 0 : 2;
    }
    result("kal_fs_stream", stream);
    result("kal_fs_close_file", close);
    kal_fs_close_dir(d);
    line("kal_fs_close_dir", "ok");
}

/* A pipe to this image started again, whose end the caller's close of its own
 * copy lets the reader find; and the unit the start formed. */
static void programs(void) {
    struct kal_stream mine, theirs;
    struct kal_process p;
    struct kal_job job = {0};
    const int units = (kal_process_props() & KAL_PROCESS_PROP_JOB) != 0;
    int pipe = kal_process_channel(&mine, &theirs) == kal_ok ? 0 : 1;
    int closed = 1, started = 0;
    if (!pipe) {
        started = start_self("child", "pong", kal_stdin(), theirs, units ? &job : 0, &p) == kal_ok;
        kal_process_channel_close(theirs);
        char buf[16];
        kal_uintptr got = 0;
        kal_intptr n = -1;
        while (started && got < sizeof buf && (n = kal_stream_read(mine, buf + got, sizeof buf - got)) > 0)
            got += (kal_uintptr)n;
        if (!started) pipe = 2;
        else if (!begins(buf, (kal_intptr)got, "pong")) pipe = 3;
        closed = n == 0 ? 0 : 2;
        kal_process_channel_close(mine);
    }
    result("kal_process_channel", pipe);
    result("kal_process_channel_close", closed);
    if (started) {
        const int well = ended_well(p);
        kal_process_close(p);
        result("kal_process_close", well ? 0 : 2);
    } else {
        result("kal_process_close", 1);
    }
    if (!units) line("kal_process_job_close", "no unit");
    else if (!started || !job.h) result("kal_process_job_close", 1);
    else { kal_process_job_close(job); line("kal_process_job_close", "ok"); }
}

static void secrets(void) {
    struct kal_secret_store store;
    const int rc = kal_secret_open(&store);
    if (rc == kal_ok) { kal_secret_close(store); line("kal_secret_close", "ok"); return; }
    say("kal_secret_close: no store ("); number((kal_u64)rc, 10); say(")\n");
}

static struct kal_endpoint loopback(void) {
    struct kal_endpoint e = {0};
    e.addr[0] = 127; e.addr[3] = 1;
    e.addr_len = 4;
    return e;
}

/* `a' writes, `b' reads what it wrote. */
static int carried(struct kal_stream a, struct kal_stream b) {
    char buf[8];
    if (kal_stream_write(a, "ping", 4) != 4) return 0;
    return begins(buf, kal_stream_read(b, buf, 4), "ping");
}

static void network(void) {
    struct kal_net_listener l;
    struct kal_net_conn c, s;
    struct kal_endpoint any = loopback(), at = {0}, peer = {0}, local = {0};
    int listen = kal_net_listen(&any, &l);
    result("kal_net_listen", listen);
    if (listen) return;
    const int bound = kal_net_listener_local(l, &at);
    result("kal_net_listener_local", bound ? bound : at.port ? 0 : 100);
    const int connected = kal_net_connect(&at, &c);
    result("kal_net_connect", connected);
    const int accepted = connected ? 1 : kal_net_accept(l, &s);
    result("kal_net_accept", accepted);
    if (!accepted) {
        const int p = kal_net_peer(c, &peer);
        result("kal_net_peer", p ? p : peer.port == at.port && peer.addr[0] == 127 ? 0 : 100);
        const int q = kal_net_local(c, &local);
        struct kal_endpoint seen = {0};
        result("kal_net_local", q ? q : kal_net_peer(s, &seen) == kal_ok && seen.port == local.port ? 0 : 100);
        result("kal_net_stream", carried(kal_net_stream(c), kal_net_stream(s)) ? 0 : 1);
        char buf[4];
        const int shut = kal_net_shutdown(c, KAL_SHUT_WRITE);
        result("kal_net_shutdown", shut ? shut : kal_stream_read(kal_net_stream(s), buf, sizeof buf) == 0 ? 0 : 100);
        kal_net_close(c);
        kal_net_close(s);
        /* The other end of a closed connection finds its end. */
        struct kal_net_conn d, e;
        int closed = 1;
        if (kal_net_connect(&at, &d) == kal_ok && kal_net_accept(l, &e) == kal_ok) {
            kal_net_close(d);
            closed = kal_stream_read(kal_net_stream(e), buf, sizeof buf) == 0 ? 0 : 2;
            kal_net_close(e);
        }
        result("kal_net_close", closed);
    }
    kal_net_close_listener(l);
    result("kal_net_close_listener", kal_net_connect(&at, &c) == kal_ok ? 1 : 0);
}

static void named_network(struct kal_dir d) {
    struct kal_net_listener l;
    struct kal_net_conn c, s;
    const int listen = kal_net_listen_at(d, "net", 3, &l);
    result("kal_net_listen_at", listen);
    int connected = 1;
    if (!listen) {
        connected = kal_net_connect_at(d, "net", 3, &c);
        if (!connected && (connected = kal_net_accept(l, &s)) == kal_ok) {
            if (!carried(kal_net_stream(c), kal_net_stream(s))) connected = 100;
            kal_net_close(s);
            kal_net_close(c);
        }
        kal_net_close_listener(l);
        kal_fs_remove(d, "net", 3);
    }
    result("kal_net_connect_at", connected);
}

static void datagrams(void) {
    struct kal_datagram d;
    struct kal_endpoint any = loopback();
    int failed = kal_datagram_open(&any, &d) == kal_ok ? 0 : 1;
    if (!failed) kal_datagram_close(d);
    result("kal_datagram_close", failed);
}

/* One message of four bytes from `from', received by `to' with no handles. */
static int message(struct kal_channel from, struct kal_channel to, const char* text) {
    char buf[8];
    kal_uintptr len = 0, count = 1;
    if (kal_channel_send(from, text, 4, 0, 0) != kal_ok) return 0;
    if (kal_channel_receive(to, buf, sizeof buf, &len, 0, 0, &count) != kal_ok) return 0;
    return count == 0 && begins(buf, (kal_intptr)len, text);
}

static const char* const channel_names[] = {
    "kal_channel_limits", "kal_channel_pair", "kal_channel_send", "kal_channel_receive", "kal_channel_close",
    "kal_channel_stream", "kal_channel_adopt", "kal_channel_listen_at", "kal_channel_connect_at",
    "kal_channel_accept", "kal_channel_listener_close" };

static void pairs(void) {
    kal_uintptr bytes = 0, handles = 0;
    const int limits = kal_channel_limits(&bytes, &handles);
    result("kal_channel_limits", limits ? limits : bytes && handles ? 0 : 100);

    /* A pipe's writing end carried over a pair: what is written through the
     * received copy arrives, and the image knows it by 0.26's word. */
    struct kal_channel a, b;
    struct kal_stream mine, theirs;
    const int pair = kal_channel_pair(&a, &b);
    result("kal_channel_pair", pair);
    if (pair) return;
    int sent = kal_process_channel(&mine, &theirs) == kal_ok ? 0 : 1;
    int received = 1;
    if (!sent) {
        const struct kal_carried handle = { KAL_CARRY_STREAM, theirs.h };
        sent = kal_channel_send(a, "ping", 4, &handle, 1);
        char buf[8];
        struct kal_carried got[2];
        kal_uintptr len = 0, count = 0;
        received = sent ? 1 : kal_channel_receive(b, buf, sizeof buf, &len, got, 2, &count);
        if (!received) {
            if (!begins(buf, (kal_intptr)len, "ping") || count != 1) received = 100;
            else if (got[0].kind != KAL_CARRY_STREAM) received = 101;
            else {
                const struct kal_stream copy = { got[0].h };
                if (!carried(copy, mine)) received = 102;
                kal_process_channel_close(copy);
            }
        }
        kal_process_channel_close(theirs);
        kal_process_channel_close(mine);
    }
    result("kal_channel_send", sent);
    result("kal_channel_receive", received);
    /* The other end finds a closed channel. */
    kal_channel_close(a);
    char buf[8];
    kal_uintptr len = 0, count = 0;
    result("kal_channel_close",
           kal_channel_receive(b, buf, sizeof buf, &len, 0, 0, &count) == kal_err_closed ? 0 : 1);
    kal_channel_close(b);
}

/* A channel's stream handed to a program, which adopts it as a channel again. */
static void adopted(void) {
    struct kal_channel a, b;
    struct kal_process p;
    int stream = 1, adopt = 1;
    if (kal_channel_pair(&a, &b) == kal_ok) {
        const struct kal_stream theirs = kal_channel_stream(b);
        stream = start_self("adopt", "-", theirs, kal_stdout(), 0, &p);
        kal_channel_close(b);
        if (!stream) {
            char buf[8];
            kal_uintptr len = 0, count = 0;
            adopt = kal_channel_receive(a, buf, sizeof buf, &len, 0, 0, &count) == kal_ok
                            && begins(buf, (kal_intptr)len, "done") ? 0 : 2;
            if (!ended_well(p)) adopt = 3;
            kal_process_close(p);
        }
        kal_channel_close(a);
    }
    result("kal_channel_stream", stream);
    result("kal_channel_adopt", adopt);
}

static void named_channel(struct kal_dir d) {
    struct kal_channel_listener l;
    struct kal_channel c, s;
    const int listen = kal_channel_listen_at(d, "channel", 7, &l);
    result("kal_channel_listen_at", listen);
    int connected = 1, accepted = 1, closed = 1;
    if (!listen) {
        connected = kal_channel_connect_at(d, "channel", 7, &c);
        accepted = connected ? 1 : kal_channel_accept(l, &s);
        if (!accepted) {
            if (!message(c, s, "ping") || !message(s, c, "pong")) accepted = 100;
            kal_channel_close(s);
            kal_channel_close(c);
        }
        kal_channel_listener_close(l);
        closed = kal_channel_connect_at(d, "channel", 7, &c) == kal_ok ? 2 : 0;
        kal_fs_remove(d, "channel", 7);
    }
    result("kal_channel_connect_at", connected);
    result("kal_channel_accept", accepted);
    result("kal_channel_listener_close", closed);
}

static void channels(struct kal_dir d) {
    if (!kal_channel_pair) {
        for (unsigned i = 0; i < sizeof channel_names / sizeof channel_names[0]; ++i) line(channel_names[i], "absent");
        return;
    }
    pairs();
    adopted();
    named_channel(d);
}

__attribute__((visibility("default"))) int ok_main(void) {
    static char args[2][4096];
    const kal_uintptr argc = kal_env_arg_count();
    for (kal_uintptr i = 1; i < argc && i < 3; ++i) {
        const kal_intptr n = kal_env_arg(i, args[i - 1], sizeof args[0] - 1);
        if (n < 0 || n >= (kal_intptr)sizeof args[0] - 1) return 2;
        args[i - 1][n] = 0;
    }
    if (same(args[0], "child")) { say(args[1]); return 0; }
    if (same(args[0], "adopt")) {
        struct kal_channel c;
        if (!kal_channel_adopt || kal_channel_adopt(kal_stdin(), &c) != kal_ok) return 3;
        return kal_channel_send(c, "done", 4, 0, 0) == kal_ok ? 0 : 4;
    }

    struct kal_dir base, dir;
    const char* rest = 0;
    if (argc < 2 || !locate(args[0], &base, &rest)
        || kal_fs_open_dir(base, rest, length(rest), &dir) != kal_ok) {
        say("superseded: name a writable directory\n");
        return 2;
    }
    properties();
    programs();
    secrets();
    network();
    named_network(dir);
    datagrams();
    channels(dir);
    files(dir);   /* last: it closes the directory */
    say("superseded: done\n");
    return 0;
}

/* What an image started by name observes (0.8.1, docs/names.md): the name it
 * was started under, its arguments and one named value, each on a line; it
 * then ends with the status its last argument states, when that is a number.
 *
 *   okrun launch.oke a b 7
 *       `argv0 launch.oke', `arg a', `arg b', `arg 7', `value <OKRUN_LAUNCH or none>'
 *       (status 7)
 */
typedef unsigned long kal_uintptr;
typedef long kal_intptr;
struct kal_stream { kal_uintptr h; };

struct kal_stream kal_stdout(void);
kal_intptr kal_stream_write(struct kal_stream, const void*, kal_uintptr);
kal_uintptr kal_env_arg_count(void);
kal_intptr kal_env_arg(kal_uintptr, char*, kal_uintptr);
kal_intptr kal_env_var(const char*, kal_uintptr, char*, kal_uintptr);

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

static void put(const char* s, kal_uintptr n) { kal_stream_write(kal_stdout(), s, n); }
static kal_uintptr length(const char* s) { kal_uintptr n = 0; while (s[n]) ++n; return n; }

__attribute__((visibility("default"))) int ok_main(void) {
    char buf[1024];
    int status = 0;
    const kal_uintptr argc = kal_env_arg_count();
    for (kal_uintptr i = 0; i < argc; ++i) {
        const kal_intptr n = kal_env_arg(i, buf, sizeof buf);
        if (n < 0 || n > (kal_intptr)sizeof buf) continue;
        const char* word = i == 0 ? "argv0 " : "arg ";
        put(word, length(word));
        put(buf, (kal_uintptr)n);
        put("\n", 1);
        if (i + 1 == argc && i > 0) {
            int v = 0, digits = 0;
            for (kal_intptr k = 0; k < n; ++k) {
                if (buf[k] < '0' || buf[k] > '9') { digits = 0; break; }
                v = v * 10 + (buf[k] - '0');
                ++digits;
            }
            if (digits) status = v;
        }
    }
    const kal_intptr vn = kal_env_var("OKRUN_LAUNCH", 12, buf, sizeof buf);
    put("value ", 6);
    if (vn < 0 || vn > (kal_intptr)sizeof buf) put("none", 4);
    else put(buf, (kal_uintptr)vn);
    put("\n", 1);
    return status;
}

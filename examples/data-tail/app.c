/* Data that ends inside a page, and zeros behind it (0.10.5).
 *
 * The writable data crosses a multiple of 64 KiB, so that a loader with the
 * file's pages at hand maps them, and the last of them is filled in part. What
 * follows it in memory is zero whatever follows it in the file: nothing, other
 * bytes, or the next member of an okb. */
typedef unsigned long kal_uintptr;
typedef long kal_intptr;
struct kal_stream { kal_uintptr h; };
struct kal_stream kal_stdout(void);
kal_intptr kal_stream_write(struct kal_stream, const void*, kal_uintptr);

static unsigned char data[65536 + 4123] = {42, [65536 + 4122] = 17};
static unsigned char zeros[2 * 65536];

__attribute__((visibility("default"))) int ok_main(void) {
    volatile unsigned char* d = data;
    const volatile unsigned char* z = zeros;
    unsigned sum = 0, other = 0;
    for (unsigned i = 0; i < sizeof data; ++i) sum += d[i];
    for (unsigned i = 0; i < sizeof zeros; ++i) other |= z[i];
    d[0] = 0;
    static const char good[] = "data tail: zeros behind the data\n", bad[] = "data tail: OTHER BYTES behind the data\n";
    if (sum != 59 || other) { kal_stream_write(kal_stdout(), bad, sizeof bad - 1); return 1; }
    kal_stream_write(kal_stdout(), good, sizeof good - 1);
    return 0;
}

/* What an engine that composes such a program writes: the images it carries, and that its process
 * is the program's own (docs/native.md). */
#include <okrun.h>
#include <openkal/process.h>

static const unsigned char rows[] = {
#embed "../images/librows.okso"
};
static const unsigned char z[] = {
#embed "../images/libz.okso"
};
static const unsigned char sqlite3[] = {
#embed "../images/libsqlite3.okso"
};
static const unsigned char atlas[] = {
#embed "../images/libatlas-c.okso"
};
static const unsigned char verse[] = {
#embed "../images/libverse-c.okso"
};
static const unsigned char saying[] = {
#embed "../images/libsaying-c.okso"
};
/* The run-time each of them needs (openkal-platform 0.34). */
static const unsigned char okrt[] = {
#embed "../images/libokrt.okso"
};
static const struct okrun_image images[] = {
    { "librows.okso", rows, sizeof rows },
    { "libz.okso", z, sizeof z },
    { "libsqlite3.okso", sqlite3, sizeof sqlite3 },
    { "libatlas-c.okso", atlas, sizeof atlas },
    { "libverse-c.okso", verse, sizeof verse },
    { "libsaying-c.okso", saying, sizeof saying },
    { "libokrt.okso", okrt, sizeof okrt },
};
const struct okrun_carried okrun_program_images = { images, sizeof images / sizeof images[0] };
const int openkal_process_lent = 1;

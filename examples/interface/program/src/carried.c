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
static const struct okrun_image images[] = { { "librows.okso", rows, sizeof rows }, { "libz.okso", z, sizeof z }, { "libsqlite3.okso", sqlite3, sizeof sqlite3 } };
const struct okrun_carried okrun_program_images = { images, 3 };
const int openkal_process_lent = 1;

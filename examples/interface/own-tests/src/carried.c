/* What an engine that composes such a program writes (../program/src/carried.c). */
#include <okrun.h>
#include <openkal/process.h>

static const unsigned char sqlitecpp[] = {
#embed "../images/libsqlitecpp-c.okso"
};
static const struct okrun_image images[] = { { "libsqlitecpp-c.okso", sqlitecpp, sizeof sqlitecpp } };
const struct okrun_carried okrun_program_images = { images, 1 };
const int openkal_process_lent = 1;

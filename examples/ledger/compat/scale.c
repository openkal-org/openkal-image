/* `shapes_scale' was offered by 1.0 and is not since 1.1. It is kept under its
 * first node: a program built against 1.0 is bound to it, and a new link does
 * not find it (docs/abi.md). */
#include <shapes.h>

__attribute__((visibility("default"))) void scale_1_0(struct shapes_box* box, int times) {
    box->width *= times;
    box->height *= times;
}
__asm__(".symver scale_1_0, shapes_scale@LIBSHAPES_1.0, remove");

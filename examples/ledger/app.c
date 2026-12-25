/* A program built against 1.0, which is run with a later library. */
#include <shapes.h>

__attribute__((visibility("default"))) int ok_main(void) {
    struct shapes_box box = shapes_unit;
    shapes_scale(&box, 3);
    shapes_report(&box);
    return shapes_area(&box) == 9 ? 0 : 1;
}

/* The C half of the library. It needs of a runner what `shapes_report' writes
 * with, and nothing else. */
#include <shapes.h>

typedef __SIZE_TYPE__ kal_uintptr;
struct kal_stream { kal_uintptr h; };
struct kal_stream kal_stdout(void);
long kal_stream_write(struct kal_stream, const void*, kal_uintptr);
_Noreturn void kal_exit(int);

const struct shapes_box shapes_unit = { .width = 1, .height = 1 };

int shapes_area(const struct shapes_box* box) {
#ifdef CHANGE_NEEDS
    if (box->width < 0) kal_exit(SHAPES_MARGIN);
#endif
    return box->width * box->height;
}

void shapes_grow(struct shapes_box* box, int by) {
    box->width += by;
    box->height += by;
}

void shapes_report(const struct shapes_box* box) {
    char line[] = "shapes: a box of 0 by 0\n";
    line[17] = (char)('0' + box->width % 10);
    line[22] = (char)('0' + box->height % 10);
    kal_stream_write(kal_stdout(), line, sizeof line - 1);
}

#ifdef SHAPES_1_0
void shapes_scale(struct shapes_box* box, int times) {
    box->width *= times;
    box->height *= times;
}
#elif !defined(CHANGE_NAME)
int shapes_perimeter(const struct shapes_box* box) { return SHAPES_MARGIN * (box->width + box->height); }
#endif

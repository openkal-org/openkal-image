/* The C++ half: two classes, whose virtual tables a program that derives from
 * one of them holds a copy of. */
#include <shapes.h>

namespace shapes {
int shape::area() const { return width * height; }
int shape::sides() const { return 0; }
int square::sides() const { return SHAPES_SIDES; }
#ifdef CHANGE_OVERRIDE
int square::area() const { return width * width; }
#endif

namespace { const square one{}; }
const shape& unit_square() { return one; }
}  // namespace shapes

/* A small library for the ledger (docs/abi.md), in C and C++ behind one header.
 * With -DSHAPES_1_0 it is the release 1.0; without, the release 1.1, which adds
 * a function and no longer offers `shapes_scale' (compat/scale.c answers what
 * was built before). Each CHANGE_* macro makes one change, which the ledger's
 * check names (tools/tests/ledger.py). */
#ifndef SHAPES_H
#define SHAPES_H

#define SHAPES_API __attribute__((visibility("default")))

#define SHAPES_SIDES 4
#ifdef CHANGE_CONSTANT
#define SHAPES_MARGIN 3
#else
#define SHAPES_MARGIN 2
#endif

struct shapes_box {
    int x;
    int y;
#ifdef CHANGE_FIELD
    int depth;
#endif
    int width;
    int height;
};

#ifdef __cplusplus
extern "C" {
#endif

SHAPES_API int shapes_area(const struct shapes_box* box);
SHAPES_API void shapes_grow(struct shapes_box* box, int by);
SHAPES_API void shapes_report(const struct shapes_box* box);
#ifdef SHAPES_1_0
SHAPES_API void shapes_scale(struct shapes_box* box, int times);
#else
SHAPES_API int shapes_perimeter(const struct shapes_box* box);
#endif
SHAPES_API extern const struct shapes_box shapes_unit;

#ifdef __cplusplus
}

namespace shapes {
class SHAPES_API shape {
public:
#ifdef CHANGE_TABLE
    virtual int sides() const;
    virtual int area() const;
#elif defined(CHANGE_UNNAMED)
    virtual int area() const;
    __attribute__((visibility("hidden"))) virtual int sides() const;
#else
    virtual int area() const;
    virtual int sides() const;
#endif
    int width = 1;
    int height = 1;
};

class SHAPES_API square : public shape {
public:
    int sides() const override;
#ifdef CHANGE_OVERRIDE
    int area() const override;    /* the class's own definition of an entry it had: no change */
#endif
};
SHAPES_API const shape& unit_square();

/* A template, which no header declares a layout of: the ledger lists the
 * instantiations a program is built with (`--type'). */
template <class T> struct span_of {
    T* first;
    unsigned long count;
};
}
#endif

#endif /* SHAPES_H */

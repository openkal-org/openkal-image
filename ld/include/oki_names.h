/* Each name of oki.h, for whoever binds them: a loader, which must have them all,
 * and a checker of images. SURFACE.txt states since when each is. */
#ifndef OKI_NAMES_H
#define OKI_NAMES_H
#define OKI_NAMES(NAME)                                                        \
    NAME(oki_open) NAME(oki_open_bytes) NAME(oki_start)                        \
    NAME(oki_hold) NAME(oki_close) NAME(oki_exit)                              \
    NAME(oki_symbol) NAME(oki_find) NAME(oki_needed)                           \
    NAME(oki_containing) NAME(oki_name) NAME(oki_base) NAME(oki_each)
#endif /* OKI_NAMES_H */

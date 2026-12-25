/* What a plugin's image states of the interfaces it provides (docs/plugin.md): data, read by a host before any of
 * the image has run. A structure grows at its end and says its size; what is here does not change. */
#ifndef OPENKAL_PLUGIN_H
#define OPENKAL_PLUGIN_H

#include <openidl.h>

#ifdef __cplusplus
extern "C" {
#endif

/* One interface, and the class that implements it. */
struct openkal_plugin_provided {
    uint32_t        size;               /* the bytes of this structure, and the distance to the next */
    uint32_t        layout_count;
    const char*     name;               /* the interface's */
    const char*     description;        /* and its identity (openidl 4) */
    const uint32_t* layout;             /* sizes and offsets, as openidl 8 lists them */
    /* A new object, as the address of its interface: for a host over the same run-time. */
    void*         (*make)(void);
    /* The plugin's side for any other host. With no `self', function 1 of object 0 opens it, and function 2 serves a
     * host in another program over a connection. */
    openidl_call*   call;
};

struct openkal_plugin {
    uint32_t size;
    uint32_t format;                    /* 1 */
    const struct openkal_plugin_provided* first;
    const struct openkal_plugin_provided* end;
    const void* runtime;                /* the `malloc' this image uses */
};

/* The name an image exports. */
extern const struct openkal_plugin openkal_plugin;

#ifdef __cplusplus
}
#endif
#endif /* OPENKAL_PLUGIN_H */

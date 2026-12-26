/* Linux and BSD: X11 (also works under XWayland). libX11 is loaded at run
 * time so the mod has no hard dependency on it. Pure Wayland gives apps no
 * global cursor position, so cursor_init fails there. */
#include "cursor.h"

#include <X11/Xlib.h>
#include <dlfcn.h>
#include <stdio.h>

typedef Display* (*XOpenDisplayFn)(const char*);
typedef Bool (*XQueryPointerFn)(Display*, Window, Window*, Window*, int*, int*, int*, int*,
                                unsigned int*);
typedef int (*XWarpPointerFn)(Display*, Window, Window, int, int, unsigned int, unsigned int,
                              int, int);
typedef int (*XFlushFn)(Display*);

static Display* g_display;
static Window g_root;
static XQueryPointerFn g_query;
static XWarpPointerFn g_warp;
static XFlushFn g_flush;

int cursor_init(void)
{
    void* x11 = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
    if (!x11)
        x11 = dlopen("libX11.so", RTLD_NOW | RTLD_LOCAL);
    if (!x11) {
        fprintf(stderr, "[pullback] libX11 not found; pull strength disabled\n");
        return 0;
    }
    XOpenDisplayFn open_display = (XOpenDisplayFn)dlsym(x11, "XOpenDisplay");
    g_query = (XQueryPointerFn)dlsym(x11, "XQueryPointer");
    g_warp = (XWarpPointerFn)dlsym(x11, "XWarpPointer");
    g_flush = (XFlushFn)dlsym(x11, "XFlush");
    g_display = open_display && g_query && g_warp && g_flush ? open_display(NULL) : NULL;
    if (!g_display) {
        fprintf(stderr, "[pullback] no X11 display (pure Wayland?); pull strength disabled\n");
        return 0;
    }
    g_root = DefaultRootWindow(g_display);
    return 1;
}

int cursor_get(cursor_point* out)
{
    if (!g_display)
        return 0;
    Window root, child;
    int rx, ry, wx, wy;
    unsigned int mask;
    if (!g_query(g_display, g_root, &root, &child, &rx, &ry, &wx, &wy, &mask))
        return 0;
    out->x = rx;
    out->y = ry;
    return 1;
}

void cursor_warp(cursor_point p)
{
    if (!g_display)
        return;
    g_warp(g_display, None, g_root, 0, 0, 0, 0, (int)(p.x + 0.5), (int)(p.y + 0.5));
    g_flush(g_display);
}

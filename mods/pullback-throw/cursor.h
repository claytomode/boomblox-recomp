/*
 * System cursor access for the pull-back throw: read the cursor position and
 * move it back, in screen points (top-left origin, y grows down; on Windows
 * pixels are scaled by the display DPI so a pull feels the same everywhere).
 */
#ifndef PULLBACK_CURSOR_H
#define PULLBACK_CURSOR_H

typedef struct cursor_point {
    double x, y;
} cursor_point;

/* Returns 0 when the cursor cannot be read on this system (e.g. pure Wayland);
 * the throw then falls back to the strength of a plain click. */
int cursor_init(void);
int cursor_get(cursor_point* out);
void cursor_warp(cursor_point p);

#endif

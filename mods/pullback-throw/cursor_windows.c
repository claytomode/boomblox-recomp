/* Windows: user32 cursor functions. Positions are physical pixels; they are
 * divided by the system DPI scale so the pull distance matches macOS points. */
#include "cursor.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static double g_scale = 1.0;

int cursor_init(void)
{
    /* GetDpiForSystem needs Windows 10 1607; look it up so older systems
     * still load the mod (at 96 DPI scaling). */
    typedef UINT(WINAPI * GetDpiForSystemFn)(void);
    HMODULE user32 = GetModuleHandleA("user32.dll");
    GetDpiForSystemFn get_dpi =
        user32 ? (GetDpiForSystemFn)(void*)GetProcAddress(user32, "GetDpiForSystem") : NULL;
    UINT dpi = get_dpi ? get_dpi() : 96;
    g_scale = dpi ? (double)dpi / 96.0 : 1.0;
    return 1;
}

int cursor_get(cursor_point* out)
{
    POINT p;
    if (!GetCursorPos(&p))
        return 0;
    out->x = (double)p.x / g_scale;
    out->y = (double)p.y / g_scale;
    return 1;
}

void cursor_warp(cursor_point p)
{
    SetCursorPos((int)(p.x * g_scale + 0.5), (int)(p.y * g_scale + 0.5));
}

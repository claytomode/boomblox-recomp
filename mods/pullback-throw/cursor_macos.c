/* macOS: Quartz event services. Reading the position and warping the cursor
 * need no extra permission. */
#include "cursor.h"

#include <ApplicationServices/ApplicationServices.h>

int cursor_init(void)
{
    return 1;
}

int cursor_get(cursor_point* out)
{
    CGEventRef event = CGEventCreate(NULL);
    if (!event)
        return 0;
    CGPoint p = CGEventGetLocation(event);
    CFRelease(event);
    out->x = p.x;
    out->y = p.y;
    return 1;
}

void cursor_warp(cursor_point p)
{
    CGWarpMouseCursorPosition(CGPointMake(p.x, p.y));
    /* A warp otherwise mutes mouse input for a quarter second. */
    CGAssociateMouseAndMouseCursorPosition(true);
}

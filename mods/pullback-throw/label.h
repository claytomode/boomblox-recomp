/* Grade label in the game's font, for the strength meter. */
#ifndef PULLBACK_LABEL_H
#define PULLBACK_LABEL_H

#include "moderngekko/mod_abi.h"

/* Loads the font and strings from the disc files and uploads the atlases.
 * Returns 0 if they are missing; the meter then draws without a label. */
int label_init(const ModernGekkoOverlayApi* overlay);
void label_shutdown(void);

/* Draws the grade's name with its right edge at right_x and its baseline at
 * baseline_y. size is the font size in pixels (the game uses 30 at 480
 * lines); pop scales it for the release animation. Colors are 0xAABBGGRR. */
void label_draw(const ModernGekkoOverlayApi* overlay, int grade, float right_x, float baseline_y,
                float size, uint32_t fill, double alpha, double pop);

#endif

/*
 * pull.h: the pullback-throw mod's pure maths, with no game or OS calls, so
 * tests/unit can compile and check exactly the code the mod ships.
 */
#ifndef PULLBACK_PULL_H
#define PULLBACK_PULL_H

#include <math.h>

/* Speed is flat below 20% (the game's min_percent_light), so the pull maps
 * onto 20%..100%. Never go below the game's min_strength_percent_to_fire
 * (6%), so a plain click still throws. */
#define PCT_MIN 0.2
#define PCT_MAX 1.0

/* Strength percent for a pull distance. With fixed_pct >= 0 (test mode) the
 * pull is ignored: the strength ramps from PCT_MIN to fixed_pct over
 * ramp_frames held frames, or is fixed_pct at once if ramp_frames <= 0. */
static inline double pull_to_pct(double pull_points, double full_pull,
                                 double fixed_pct, int ramp_frames,
                                 int held_frames)
{
    if (fixed_pct >= 0.0) {
        if (ramp_frames <= 0 || held_frames >= ramp_frames)
            return fixed_pct;
        double t = (double)held_frames / (double)ramp_frames;
        return PCT_MIN + (fixed_pct - PCT_MIN) * t;
    }
    double u = pull_points / full_pull;
    if (u < 0.0)
        u = 0.0;
    if (u > 1.0)
        u = 1.0;
    return PCT_MIN + (PCT_MAX - PCT_MIN) * u;
}

/* One frame of pull tracking. (dx, dy) is the cursor's offset from the
 * anchor, in screen points (y grows downward). Positions can be fractional
 * while warps land on whole points, so only whole-point moves count; smaller
 * moves stay pending until they add up. Returns 1 if the move was counted
 * (the caller then warps the cursor back to the anchor), 0 if it is pending.
 * Pushing up takes power back off; the pull stays within 0..full_pull. */
static inline int pull_step(double* pull, double dx, double dy,
                            double full_pull)
{
    if (fabs(dy) < 1.0 && fabs(dx) < 1.0)
        return 0;
    *pull += dy;
    if (*pull < 0.0)
        *pull = 0.0;
    if (*pull > full_pull)
        *pull = full_pull;
    return 1;
}

#endif

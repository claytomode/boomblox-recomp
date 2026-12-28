/*
 * pullback-throw: click, pull the mouse back to charge, release to throw.
 *
 * Boom Blox computes a throw from Wii Remote accelerometer motion. This mod
 * supplies the strength directly instead (see docs/throw-mod-design.md):
 *
 *   - ThrowStrengthTracker::GetPercent (patched): the strength percent used
 *     by the release handler for the fire check, speed, grade and rumble.
 *   - ThrowProcessor::IsValidThrow (patched): the "was this a real swing"
 *     check.
 *   - ThrowProjectileTool::OnActivatePressed / Held / Released (entry hooks,
 *     observe only): record where the mouse was at the press, track the pull,
 *     latch the final strength.
 *
 * A press and release still come from the emulated A button, so the game's
 * own target lock, cancel, grades, tutorial checks, sounds and rumble are
 * untouched. Addresses, layouts and accessors come from mods/sdk/boomblox.h
 * (RBKE69 revision 0).
 *
 * Environment variables:
 *   BOOMBLOX_PULL_FULL   pull distance in screen points for full power (250)
 *   BOOMBLOX_PULL_FIXED  force a strength percent 0..1 (testing)
 *   BOOMBLOX_PULL_LOG    set to 1 to log presses, throws, grades and meter
 *                        state changes to stderr
 *   BOOMBLOX_PULL_CTL    with BOOMBLOX_PULL_FIXED: a file holding a strength
 *                        0..1, read at every press, so a test can vary the
 *                        strength between throws without restarting
 */
#include "boomblox.h"
#include "cursor.h"
#include "meter.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Speed is flat below 20% (the game's min_percent_light), so the pull maps
 * onto 20%..100%. Never go below the game's min_strength_percent_to_fire
 * (6%), so a plain click still throws. */
#define PCT_MIN 0.2
#define PCT_MAX 1.0

static double g_full_pull = 250.0;
static double g_fixed_pct = -1.0;
static const char* g_ctl_path; /* test mode: per-press strength file */
static int g_ramp_frames = 0;  /* test mode: frames to reach g_fixed_pct */
static int g_held_frames = 0;  /* frames the current press has been held */
static int g_log = 0;

static int g_active = 0;      /* a press is being tracked */
static int g_latched = 0;     /* release happened; serve g_pct to the game */
static int g_have_cursor = 0; /* the system cursor can be read and moved */
static cursor_point g_anchor; /* cursor at the press, in screen points */
static double g_pull = 0;     /* accumulated downward pull, in points */
static double g_pct = PCT_MIN;
static BBThrowTool g_tool;    /* the throw tool, for the grade log */
static int g_served = 0;      /* the game asked for the strength: it fired */

/* Pressing B while charging makes the game drop the throw on release. */
static int b_held(CPUState* state, BBThrowTool tool)
{
    return (bb_tool_buttons(state, bb_throw_tool_base(tool)) & BB_WPAD_BUTTON_B) != 0;
}

static cursor_point cursor(void)
{
    cursor_point p = g_anchor;
    if (g_have_cursor)
        cursor_get(&p);
    return p;
}

/* While charging, the cursor is held at the press point: each frame the
 * movement since the last frame is added to the pull and the cursor is put
 * back. The game's pointer never leaves the target, so nothing jumps when
 * the ball is released. Pushing up takes power back off. */
static void track_pull(void)
{
    if (g_fixed_pct >= 0.0 || !g_have_cursor)
        return; /* test mode never touches the real cursor */
    cursor_point p = cursor();
    double dy = p.y - g_anchor.y;
    /* Positions can be fractional while warps land on whole points; count
     * only whole-point moves so rounding cannot drain the pull. Smaller
     * moves stay pending (the cursor is left where it is) until they add
     * up. */
    if (fabs(dy) < 1.0 && fabs(p.x - g_anchor.x) < 1.0)
        return;
    g_pull += dy;
    if (g_pull < 0.0)
        g_pull = 0.0;
    if (g_pull > g_full_pull)
        g_pull = g_full_pull;
    if (p.x != g_anchor.x || p.y != g_anchor.y)
        cursor_warp(g_anchor);
}

static double pull_to_pct(double pull_points)
{
    if (g_fixed_pct >= 0.0) {
        if (g_ramp_frames <= 0 || g_held_frames >= g_ramp_frames)
            return g_fixed_pct;
        double t = (double)g_held_frames / (double)g_ramp_frames;
        return PCT_MIN + (g_fixed_pct - PCT_MIN) * t;
    }
    double u = pull_points / g_full_pull;
    if (u < 0.0)
        u = 0.0;
    if (u > 1.0)
        u = 1.0;
    return PCT_MIN + (PCT_MAX - PCT_MIN) * u;
}

/* --- observe-only hooks ------------------------------------------------- */

static void on_press(CPUState* state)
{
    (void)state;
    g_active = 1;
    g_latched = 0;
    g_anchor = cursor();
    /* Warps land on whole points: anchor on one so the cursor returns to
     * exactly the press position. */
    g_anchor.x = floor(g_anchor.x + 0.5);
    g_anchor.y = floor(g_anchor.y + 0.5);
    if (g_ctl_path && g_fixed_pct >= 0.0) {
        FILE* f = fopen(g_ctl_path, "r");
        double v;
        if (f) {
            if (fscanf(f, "%lf", &v) == 1 && v >= 0.0 && v <= 1.0)
                g_fixed_pct = v;
            fclose(f);
        }
    }
    g_pull = 0.0;
    g_held_frames = 0;
    g_pct = pull_to_pct(0.0);
    /* The meter appears on the first held frame (on_held), not here: the
     * game also runs this on presses that are not throws, such as
     * detonating a bomb in flight. */
    if (g_log)
        fprintf(stderr, "[pullback] press at %.0f,%.0f pct=%.3f\n", g_anchor.x, g_anchor.y,
                g_fixed_pct);
}

static void on_held(CPUState* state)
{
    if (!g_active)
        return;
    BBThrowTool tool = BB_ARG(BBThrowTool, state, 0);
    if (b_held(state, tool)) {
        /* B pressed while charging: the game will not throw. */
        g_active = 0;
        meter_cancel();
        if (g_log)
            fprintf(stderr, "[pullback] cancelled with B\n");
        return;
    }
    g_held_frames++;
    track_pull();
    g_pct = pull_to_pct(g_pull);
    meter_charge(g_pct);
}

static void on_release(CPUState* state)
{
    /* r4 is the cancel flag. The game also calls this with cancel set every
     * frame the button is up; a cancelled throw never fires. */
    int cancelled = moderngekko_mod_arg_u32(state, 1) != 0;
    g_tool = BB_ARG(BBThrowTool, state, 0);
    if (cancelled) {
        g_latched = 0;
        g_active = 0;
        meter_cancel();
        return;
    }
    if (g_active) {
        track_pull();
        g_pct = pull_to_pct(g_pull);
        g_latched = 1;
        g_served = 0;
    }
    g_active = 0;
    if (g_log)
        fprintf(stderr, "[pullback] release pct=%.3f tool=%08x\n", g_pct, g_tool.addr);
}

/* Return hook: show the grade the game gave the throw (0 light .. 3
 * perfect), or drop the meter if the game never asked for the strength,
 * which means it did not throw (cancelled with B, or blocked by the game). */
static void on_release_return(CPUState* state)
{
    if (!g_latched || !g_tool.addr)
        return;
    if (!g_served) {
        meter_cancel();
        if (g_log)
            fprintf(stderr, "[pullback] no throw\n");
        return;
    }
    int grade = bb_throw_tool_grade(state, g_tool);
    meter_release(g_pct, grade);
    if (g_log)
        fprintf(stderr, "[pullback] grade=%d\n", grade);
}

/* --- replacements ------------------------------------------------------- */

static void get_percent(CPUState* state)
{
    if (g_latched) {
        g_served = 1;
        bb_return_f32(state, g_pct);
        return;
    }
    /* Not ours: the game's own clamp(clamped / divisor, 0, 1). */
    bb_return_f32(state, bb_tracker_percent(state, BB_ARG(BBTracker, state, 0)));
}

static void is_valid_throw(CPUState* state)
{
    if (g_latched) {
        moderngekko_mod_return_u32(state, 1u);
        return;
    }
    /* Not ours: the game's own |last z| >= min_throw_cent_threshold. */
    int valid = bb_processor_is_valid(state, BB_ARG(BBProcessor, state, 0), BB_ARG(BBThrowParams, state, 1));
    moderngekko_mod_return_u32(state, valid ? 1u : 0u);
}

/* --- descriptor --------------------------------------------------------- */

static void on_unload(void)
{
    meter_shutdown();
}

static void on_load(const ModernGekkoModHostApi* api)
{
    meter_init(api);
    g_have_cursor = cursor_init();
    const char* full = getenv("BOOMBLOX_PULL_FULL");
    const char* fixed = getenv("BOOMBLOX_PULL_FIXED");
    const char* log = getenv("BOOMBLOX_PULL_LOG");
    const char* ramp = getenv("BOOMBLOX_PULL_RAMP");
    if (full && atof(full) > 0.0)
        g_full_pull = atof(full);
    if (fixed)
        g_fixed_pct = atof(fixed);
    g_log = log && log[0] == '1';
    meter_set_log(g_log);
    g_ctl_path = getenv("BOOMBLOX_PULL_CTL");
    if (ramp)
        g_ramp_frames = atoi(ramp);
    fprintf(stderr, "[pullback] loaded: full pull %.0f pt%s\n", g_full_pull,
            g_fixed_pct >= 0.0 ? ", fixed strength (testing)" : "");
}

static const ModernGekkoModPatch patches[] = {
    RECOMP_PATCH(BB_FN_TRACKER_GET_PERCENT, get_percent),
    RECOMP_PATCH(BB_FN_PROCESSOR_IS_VALID, is_valid_throw),
};

static const ModernGekkoModHook hooks[] = {
    RECOMP_HOOK(BB_FN_THROWTOOL_ON_PRESSED, on_press),
    RECOMP_HOOK(BB_FN_THROWTOOL_ON_HELD, on_held),
    RECOMP_HOOK(BB_FN_THROWTOOL_ON_RELEASED, on_release),
    RECOMP_HOOK_RETURN(BB_FN_THROWTOOL_ON_RELEASED, on_release_return),
};

static const ModernGekkoModDesc descriptor = {
    MODERNGEKKO_MOD_ABI_VERSION,
    MODERNGEKKO_CPU_ABI_VERSION,
    sizeof(CPUState),
    BB_GAME_ID,
    "pullback_throw",
    "0.1.0",
    "Pull-back throw",
    0, 0u,
    patches, (uint32_t)(sizeof patches / sizeof patches[0]),
    hooks, (uint32_t)(sizeof hooks / sizeof hooks[0]),
    0, 0u,
    0, 0u,
    0, 0u,
    0, 0u,
    on_load,
    on_unload,
};

MODERNGEKKO_MOD_EXPORT const ModernGekkoModDesc* moderngekko_get_mod(void)
{
    return &descriptor;
}

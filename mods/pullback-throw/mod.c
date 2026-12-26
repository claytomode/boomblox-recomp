/*
 * pullback-throw: click, pull the mouse back to charge, release to throw.
 *
 * Boom Blox computes a throw from Wii Remote accelerometer motion. This mod
 * supplies the strength directly instead (see docs/throw-mod-design.md):
 *
 *   - 0x8015A6A8 GetPercent (patched): the strength percent used by the
 *     release handler for the fire check, speed, grade and rumble.
 *   - 0x80158ACC IsValidThrow (patched): the "was this a real swing" check.
 *   - 0x80159370 OnActivatePressed, 0x8015969C Held, 0x80159920 Released
 *     (entry hooks, observe only): record where the mouse was at the press,
 *     track the pull, latch the final strength.
 *
 * A press and release still come from the emulated A button, so the game's
 * own target lock, cancel, grades, tutorial checks, sounds and rumble are
 * untouched. Addresses are for RBKE69 revision 0.
 *
 * Environment variables:
 *   BOOMBLOX_PULL_FULL   pull distance in screen points for full power (250)
 *   BOOMBLOX_PULL_FIXED  force a strength percent 0..1 (testing)
 *   BOOMBLOX_PULL_LOG    set to 1 to log presses, throws and grades to stderr
 */
#include "moderngekko/mod_abi.h"
#include "meter.h"

#include <ApplicationServices/ApplicationServices.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ADDR_GET_PERCENT 0x8015A6A8u
#define ADDR_IS_VALID_THROW 0x80158ACCu
#define ADDR_ON_PRESS 0x80159370u
#define ADDR_ON_HELD 0x8015969Cu
#define ADDR_ON_RELEASE 0x80159920u

/* Speed is flat below 20% (the game's min_percent_light), so the pull maps
 * onto 20%..100%. Never go below the game's min_strength_percent_to_fire
 * (6%), so a plain click still throws. */
#define PCT_MIN 0.2
#define PCT_MAX 1.0

static double g_full_pull = 250.0;
static double g_fixed_pct = -1.0;
static int g_log = 0;

static int g_active = 0;      /* a press is being tracked */
static int g_latched = 0;     /* release happened; serve g_pct to the game */
static CGPoint g_anchor;      /* cursor at the press, in screen points */
static double g_pull = 0;     /* accumulated downward pull, in points */
static double g_pct = PCT_MIN;
static uint32_t g_tool = 0;   /* the throw tool, for the grade log */

static CGPoint cursor(void)
{
    CGPoint p = g_anchor;
    CGEventRef event = CGEventCreate(NULL);
    if (event) {
        p = CGEventGetLocation(event); /* origin top-left, y grows down */
        CFRelease(event);
    }
    return p;
}

/* While charging, the cursor is held at the press point: each frame the
 * movement since the last frame is added to the pull and the cursor is put
 * back. The game's pointer never leaves the target, so nothing jumps when
 * the ball is released. Pushing up takes power back off. */
static void track_pull(void)
{
    if (g_fixed_pct >= 0.0)
        return; /* test mode: never touch the real cursor */
    CGPoint p = cursor();
    g_pull += p.y - g_anchor.y;
    if (g_pull < 0.0)
        g_pull = 0.0;
    if (g_pull > g_full_pull)
        g_pull = g_full_pull;
    if (p.x != g_anchor.x || p.y != g_anchor.y) {
        CGWarpMouseCursorPosition(g_anchor);
        /* A warp otherwise mutes mouse input for a quarter second. */
        CGAssociateMouseAndMouseCursorPosition(true);
    }
}

static double pull_to_pct(double pull_points)
{
    if (g_fixed_pct >= 0.0)
        return g_fixed_pct;
    double u = pull_points / g_full_pull;
    if (u < 0.0)
        u = 0.0;
    if (u > 1.0)
        u = 1.0;
    return PCT_MIN + (PCT_MAX - PCT_MIN) * u;
}

static float read_f32(CPUState* state, uint32_t address)
{
    uint32_t bits = (uint32_t)moderngekko_mod_read(state, address, 4);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static void return_f32(CPUState* state, double value)
{
    float single = (float)value; /* the game returns a single in f1 */
    state->fpr[1] = single;
    state->ps1[1] = single;
    state->pc = state->lr;
}

/* --- observe-only hooks ------------------------------------------------- */

static void on_press(CPUState* state)
{
    (void)state;
    g_active = 1;
    g_latched = 0;
    g_anchor = cursor();
    g_pull = 0.0;
    g_pct = pull_to_pct(0.0);
    meter_charge(g_pct);
    if (g_log)
        fprintf(stderr, "[pullback] press at %.0f,%.0f\n", g_anchor.x, g_anchor.y);
}

static void on_held(CPUState* state)
{
    (void)state;
    if (g_active) {
        track_pull();
        g_pct = pull_to_pct(g_pull);
        meter_charge(g_pct);
    }
}

static void on_release(CPUState* state)
{
    /* r4 is the cancel flag. The game also calls this with cancel set every
     * frame the button is up; a cancelled throw never fires. */
    int cancelled = moderngekko_mod_arg_u32(state, 1) != 0;
    g_tool = moderngekko_mod_arg_u32(state, 0);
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
        meter_release(g_pct, -1);
    }
    g_active = 0;
    if (g_log)
        fprintf(stderr, "[pullback] release pct=%.3f\n", g_pct);
}

/* Return hook: log the grade the game gave the throw, 0 light .. 3 perfect. */
static void on_release_return(CPUState* state)
{
    if (!g_latched || !g_tool)
        return;
    int grade = (int)moderngekko_mod_read(state, g_tool + 0x2FCu, 4);
    meter_release(g_pct, grade);
    if (g_log)
        fprintf(stderr, "[pullback] grade=%d\n", grade);
}

/* --- replacements ------------------------------------------------------- */

static void get_percent(CPUState* state)
{
    if (g_latched) {
        return_f32(state, g_pct);
        return;
    }
    /* Original: clamp(tracker[+8] / tracker[+0xC], 0, 1). */
    uint32_t tracker = moderngekko_mod_arg_u32(state, 0);
    double value = (double)read_f32(state, tracker + 8u) / (double)read_f32(state, tracker + 0xCu);
    if (!(value <= 1.0))
        value = value > 1.0 ? 1.0 : value; /* keeps NaN as the game would */
    if (value < 0.0)
        value = 0.0;
    return_f32(state, value);
}

static void is_valid_throw(CPUState* state)
{
    if (g_latched) {
        moderngekko_mod_return_u32(state, 1u);
        return;
    }
    /* Original: fabs(sample z at r3+0x68) >= params->min_throw_cent_threshold. */
    uint32_t tracker = moderngekko_mod_arg_u32(state, 0);
    uint32_t params = moderngekko_mod_arg_u32(state, 1);
    float z = fabsf(read_f32(state, tracker + 0x68u));
    moderngekko_mod_return_u32(state, z >= read_f32(state, params + 8u) ? 1u : 0u);
}

/* --- descriptor --------------------------------------------------------- */

static void on_unload(void)
{
    meter_shutdown();
}

static void on_load(const ModernGekkoModHostApi* api)
{
    meter_init(api);
    const char* full = getenv("BOOMBLOX_PULL_FULL");
    const char* fixed = getenv("BOOMBLOX_PULL_FIXED");
    const char* log = getenv("BOOMBLOX_PULL_LOG");
    if (full && atof(full) > 0.0)
        g_full_pull = atof(full);
    if (fixed)
        g_fixed_pct = atof(fixed);
    g_log = log && log[0] == '1';
    fprintf(stderr, "[pullback] loaded: full pull %.0f pt%s\n", g_full_pull,
            g_fixed_pct >= 0.0 ? ", fixed strength (testing)" : "");
}

static const ModernGekkoModPatch patches[] = {
    RECOMP_PATCH(ADDR_GET_PERCENT, get_percent),
    RECOMP_PATCH(ADDR_IS_VALID_THROW, is_valid_throw),
};

static const ModernGekkoModHook hooks[] = {
    RECOMP_HOOK(ADDR_ON_PRESS, on_press),
    RECOMP_HOOK(ADDR_ON_HELD, on_held),
    RECOMP_HOOK(ADDR_ON_RELEASE, on_release),
    RECOMP_HOOK_RETURN(ADDR_ON_RELEASE, on_release_return),
};

static const ModernGekkoModDesc descriptor = {
    MODERNGEKKO_MOD_ABI_VERSION,
    MODERNGEKKO_CPU_ABI_VERSION,
    sizeof(CPUState),
    "RBKE69",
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

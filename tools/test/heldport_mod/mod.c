/* ThrowProjectileTool::OnActivateHeld (0x8015969C) ported from the byte-matched
 * decomp (decomp/src/tools/throwtool.cpp) to a mod patch that calls the game's own
 * functions through the guest-call API. It proves the path from matched C++ to a
 * running replacement; it changes nothing in play. Not installed for players: run it
 * with tools/test/heldport_test.sh, which runs the throw tests with it installed.
 *
 * The matched C++:
 *
 *     const SwingParams* swing = GetThrowParams()->GetSwing();
 *     FeedSamples();
 *     SwingState* state = m_processor->GetPreviousState();
 *     ThrowProcessor* result = m_processor->GetResult();
 *     if (state->GetPhase() == 2)
 *         m_tracker.Set(0.0f, swing->maxThrowStrength, swing->clampMinPercent,
 *                       swing->clampMaxPercent);
 *     else
 *         m_tracker.Update(state->GetStrength(), swing->maxThrowStrength,
 *                          swing->clampMinPercent, swing->clampMaxPercent, true);
 *     m_tracker.Record(result);
 *     UpdateEffect();
 */
#include <stdio.h>

#include "boomblox.h"

/* Callees, from decomp/names/tools.txt (all byte-matched). */
#define FN_GET_THROW_PARAMS   0x80159238u /* ThrowProjectileTool::GetThrowParams */
#define FN_GET_SWING          0x80159234u /* ThrowParams::GetSwing */
#define FN_GET_PREV_STATE     0x80159774u /* ThrowProcessor::GetPreviousState */
#define FN_GET_RESULT         0x80159770u /* ThrowProcessor::GetResult */
#define FN_GET_PHASE          0x80159768u /* SwingState::GetPhase */
#define FN_GET_STRENGTH       0x80157F24u /* SwingState::GetStrength -> f1 */
#define FN_TRACKER_SET        0x8015A674u /* ThrowStrengthTracker::Set(f1-f4) */
#define FN_TRACKER_RECORD     0x8015A6D4u /* ThrowStrengthTracker::Record(ThrowProcessor*) */
#define FN_UPDATE_EFFECT      0x80159EC8u /* ThrowProjectileTool::UpdateEffect */
#define SWING_MAX_STRENGTH    0x14        /* SwingParams fields (floats) */
#define SWING_CLAMP_MIN       0x18
#define SWING_CLAMP_MAX       0x1C

static unsigned g_calls, g_failed_calls;

static void on_held(CPUState* s)
{
    const uint32_t self = s->gpr[3];
    bb_call_failed = 0;

    const uint32_t params = bb_call1(s, FN_GET_THROW_PARAMS, self);
    const uint32_t swing = bb_call1(s, FN_GET_SWING, params);
    bb_call1(s, BB_FN_THROWTOOL_FEED, self);
    const uint32_t state = bb_call1(s, FN_GET_PREV_STATE, bb_u32(s, self + BB_THROWTOOL_PROCESSOR));
    const uint32_t result = bb_call1(s, FN_GET_RESULT, bb_u32(s, self + BB_THROWTOOL_PROCESSOR));
    const int32_t phase = (int32_t)bb_call1(s, FN_GET_PHASE, state);

    const float max_strength = bb_f32(s, swing + SWING_MAX_STRENGTH);
    const float clamp_min = bb_f32(s, swing + SWING_CLAMP_MIN);
    const float clamp_max = bb_f32(s, swing + SWING_CLAMP_MAX);
    const uint32_t tracker = self + BB_THROWTOOL_TRACKER;
    if (phase == 2) {
        bb_set_farg(s, 0, 0.0);
        bb_set_farg(s, 1, max_strength);
        bb_set_farg(s, 2, clamp_min);
        bb_set_farg(s, 3, clamp_max);
        bb_call1(s, FN_TRACKER_SET, tracker);
    } else {
        bb_call1(s, FN_GET_STRENGTH, state);        /* f1 = strength, the first argument */
        bb_set_farg(s, 1, max_strength);
        bb_set_farg(s, 2, clamp_min);
        bb_set_farg(s, 3, clamp_max);
        bb_call2(s, BB_FN_TRACKER_UPDATE, tracker, 1u);
    }
    bb_call2(s, FN_TRACKER_RECORD, tracker, result);
    bb_call1(s, FN_UPDATE_EFFECT, self);

    ++g_calls;
    if (bb_call_failed)
        ++g_failed_calls;
    if (g_calls == 1 || g_calls % 120 == 0)
        fprintf(stderr, "[heldport] OnActivateHeld ran %u times, %u with a failed call\n",
                g_calls, g_failed_calls);
    s->pc = s->lr;                                  /* return like the original */
}

static void on_load(const ModernGekkoModHostApi* api)
{
    bb_init(api);
    fprintf(stderr, "[heldport] loaded, call_guest %s\n", bb_can_call() ? "available" : "missing");
}

static const ModernGekkoModPatch patches[] = {
    RECOMP_PATCH(BB_FN_THROWTOOL_ON_HELD, on_held),
};

static const ModernGekkoModDesc descriptor = {
    MODERNGEKKO_MOD_ABI_VERSION,
    MODERNGEKKO_CPU_ABI_VERSION,
    sizeof(CPUState),
    BB_GAME_ID,
    "heldport_test",
    "0.1.0",
    "OnActivateHeld port (test)",
    0, 0u,
    patches, (uint32_t)(sizeof patches / sizeof patches[0]),
    0, 0u,
    0, 0u,
    0, 0u,
    0, 0u,
    0, 0u,
    on_load,
    0,
};

MODERNGEKKO_MOD_EXPORT const ModernGekkoModDesc* moderngekko_get_mod(void)
{
    return &descriptor;
}

/* Test mod for the guest-call API (host ABI 3). Not installed for players: run it
 * with tools/test/guestcall_test.py.
 *
 * After the game has run a few hundred ticks, an entry hook on Game_Tick calls game
 * functions through the host and checks the results against guest memory:
 *   1. GetRefreshHz         a leaf, float result
 *   2. GetTickSeconds       a leaf, float result; patched by this mod (see 4)
 *   3. GetTickMs            calls GetTickSeconds: a nested call through the patch
 *   4. the GetTickSeconds patch forwards to the original with bb_call_original on
 *      every call the game makes, so normal play exercises call-the-original too;
 *      during the test it returns 0.5 instead, which GetTickMs must see (500 ms)
 *   5. BlockArchetype::HasFlag on a fake archetype written to the stack
 *   6. a return hook on GetRefreshHz runs when a mod calls it
 *   7. with MSR.FP cleared, GetRefreshHz (native, starts with lfs) raises
 *      FP-unavailable; the game's handler runs inside the call and it still returns
 *   8. a patch that calls the original and then changes the result, with a return
 *      hook on the same function: the hook sees the patched result
 *   9. guest time advances during calls that run interpreted code
 *  10. a call into an endless loop (`b .` written below the stack) is abandoned
 *      and every register comes back as before
 * Each result is printed as "[guestcall] PASS|FAIL ..."; the last line is
 * "[guestcall] done N/M". */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "boomblox.h"

static int g_ticks;
static int g_testing;
static unsigned g_original_calls;
static unsigned g_pass, g_total;
static unsigned g_return_hook_runs;
static int g_watch_return;
static int g_override;            /* GetTickSeconds patch: original, then 123 */
static int g_watch_tick_return;
static double g_tick_return_seen;

static void check(int ok, const char* what, double got, double want)
{
    ++g_total;
    g_pass += ok ? 1u : 0u;
    fprintf(stderr, "[guestcall] %s %s: got %g, want %g\n", ok ? "PASS" : "FAIL", what, got, want);
}

static int near(double a, double b) { return fabs(a - b) <= 1e-4 * (fabs(b) + 1.0); }

/* Return hook on GetRefreshHz (counted only while the test watches). */
static void refresh_returned(CPUState* s)
{
    (void)s;
    if (g_watch_return)
        ++g_return_hook_runs;
}

/* Return hook on GetTickSeconds. */
static void tick_returned(CPUState* s)
{
    if (g_watch_tick_return)
        g_tick_return_seen = s->fpr[1];
}

/* Patch on GetTickSeconds. */
static void tick_seconds(CPUState* s)
{
    if (g_testing) {
        bb_return_f32(s, 0.5);
        return;
    }
    ++g_original_calls;
    bb_call_original(s, BB_FN_GET_TICK_SECONDS);   /* leaves the result in f1 */
    if (g_override) {
        bb_return_f32(s, 123.0);
        return;
    }
    s->pc = s->lr;
}

static void run_tests(CPUState* s)
{
    const double hz = bb_f32(s, BB_G_REFRESH_HZ);
    bb_call_failed = 0;

    g_watch_return = 1;
    bb_call(s, BB_FN_GET_REFRESH_HZ);
    g_watch_return = 0;
    check(!bb_call_failed && near(bb_result_f32(s), hz), "GetRefreshHz == g_refreshHz",
          bb_result_f32(s), hz);
    check(g_return_hook_runs == 1, "the return hook on GetRefreshHz ran once",
          g_return_hook_runs, 1);

    bb_call(s, BB_FN_GET_TICK_SECONDS);
    check(!bb_call_failed && near(bb_result_f32(s), 1.0 / hz),
          "GetTickSeconds through the patch, forwarding to the original", bb_result_f32(s),
          1.0 / hz);

    bb_call(s, BB_FN_GET_TICK_MS);
    check(!bb_call_failed && near(bb_result_f32(s), 1000.0 / hz), "GetTickMs (nested call)",
          bb_result_f32(s), 1000.0 / hz);

    g_testing = 1;
    bb_call(s, BB_FN_GET_TICK_MS);
    g_testing = 0;
    check(!bb_call_failed && near(bb_result_f32(s), 500.0),
          "GetTickMs sees the patched GetTickSeconds", bb_result_f32(s), 500.0);

    g_testing = 1;
    bb_call_original(s, BB_FN_GET_TICK_SECONDS);
    g_testing = 0;
    check(!bb_call_failed && near(bb_result_f32(s), 1.0 / hz),
          "bb_call_original skips the patch", bb_result_f32(s), 1.0 / hz);

    /* A fake 0x3C-byte archetype below the stack pointer (the hook restores all
     * registers afterwards; memory below r1 is free). flags at +0x20. */
    const uint32_t arch = (s->gpr[1] - 0x400u) & ~0xFu;
    bb_set_u32(s, arch + BB_ARCH_FLAGS, BB_BLOCK_FLAG_IMMOBILE | BB_BLOCK_FLAG_SKINNY);
    s->gpr[1] = arch - 0x100u;                      /* callee frames go below it */
    uint32_t r = bb_call2(s, BB_FN_ARCHETYPE_HAS_FLAG, arch, BB_BLOCK_FLAG_IMMOBILE);
    check(!bb_call_failed && (r & 0xFF) == 1, "HasFlag(IMMOBILE) on a set flag", r & 0xFF, 1);
    r = bb_call2(s, BB_FN_ARCHETYPE_HAS_FLAG, arch, BB_BLOCK_FLAG_TRANSPARENT);
    check(!bb_call_failed && (r & 0xFF) == 0, "HasFlag(TRANSPARENT) on a clear flag", r & 0xFF, 0);

    /* 7: FP unavailable inside the call. */
    const uint32_t msr = s->msr;
    s->msr &= ~0x2000u;                             /* MSR.FP */
    bb_call(s, BB_FN_GET_REFRESH_HZ);
    check(!bb_call_failed && near(bb_result_f32(s), hz),
          "GetRefreshHz with MSR.FP clear (exception handled inside the call)",
          bb_result_f32(s), hz);
    s->msr = msr;

    /* 8: return hook vs a patch that calls the original. */
    g_override = 1;
    g_watch_tick_return = 1;
    g_tick_return_seen = 0;
    bb_call(s, BB_FN_GET_TICK_SECONDS);
    g_watch_tick_return = 0;
    g_override = 0;
    check(!bb_call_failed && near(bb_result_f32(s), 123.0), "patched result after the original",
          bb_result_f32(s), 123.0);
    check(near(g_tick_return_seen, 123.0), "return hook sees the patched result",
          g_tick_return_seen, 123.0);

    /* 9: time moves during interpreted calls (the GetTickSeconds patch makes its
     * original run in the interpreter). */
    const uint64_t t0 = s->timebase;
    for (int i = 0; i < 50; ++i)
        bb_call(s, BB_FN_GET_TICK_MS);
    check(!bb_call_failed && s->timebase > t0, "timebase advances across 50 calls",
          (double)(s->timebase - t0), 1);

    /* 10: abandoned call. */
    const uint32_t loop = (s->gpr[1] - 0x800u) & ~0xFu;
    bb_set_u32(s, loop, 0x48000000u);              /* b . */
    CPUState before = *s;
    const int failed_before = bb_call_failed;
    bb_call(s, loop);
    const int abandoned = bb_call_failed && !failed_before;
    bb_call_failed = failed_before;
    int same = memcmp(before.gpr, s->gpr, sizeof s->gpr) == 0 && before.lr == s->lr &&
               before.pc == s->pc && before.msr == s->msr && before.cr == s->cr &&
               before.ctr == s->ctr && memcmp(before.fpr, s->fpr, sizeof s->fpr) == 0;
    check(abandoned && same, "endless loop abandoned, registers restored", abandoned + same, 2);

    check(g_original_calls > 0, "the game's own GetTickSeconds calls reached the original",
          g_original_calls, 1);
    fprintf(stderr, "[guestcall] done %u/%u\n", g_pass, g_total);
}

/* Entry hook on Game_Tick: the host restores every register afterwards. */
static void on_tick(CPUState* s)
{
    if (++g_ticks == 300)
        run_tests(s);
}

static void on_load(const ModernGekkoModHostApi* api)
{
    bb_init(api);
    fprintf(stderr, "[guestcall] loaded, host ABI %u, call_guest %s\n", api->abi_version,
            bb_can_call() ? "available" : "missing");
}

static const ModernGekkoModPatch patches[] = {
    RECOMP_PATCH(BB_FN_GET_TICK_SECONDS, tick_seconds),
};

static const ModernGekkoModHook hooks[] = {
    RECOMP_HOOK(BB_FN_GAME_TICK, on_tick),
    RECOMP_HOOK_RETURN(BB_FN_GET_REFRESH_HZ, refresh_returned),
    RECOMP_HOOK_RETURN(BB_FN_GET_TICK_SECONDS, tick_returned),
};

static const ModernGekkoModDesc descriptor = {
    MODERNGEKKO_MOD_ABI_VERSION,
    MODERNGEKKO_CPU_ABI_VERSION,
    sizeof(CPUState),
    BB_GAME_ID,
    "guestcall_test",
    "0.1.0",
    "Guest-call API test",
    0, 0u,
    patches, (uint32_t)(sizeof patches / sizeof patches[0]),
    hooks, (uint32_t)(sizeof hooks / sizeof hooks[0]),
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

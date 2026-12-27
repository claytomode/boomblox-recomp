/*
 * Strength meter: a chunky vertical gauge at the right of the game image that
 * fills as the mouse is pulled back, in the game's grade colors, with the
 * grade name above it. After a throw it holds the result briefly and fades.
 *
 * Hooks run on the CPU thread and drawing on the video thread, so the shared
 * state is a few atomics.
 */
#include "meter.h"
#include "label.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* C11 atomics where the compiler has them. MSVC's C mode lacks them without
 * an experimental flag; aligned 32/64-bit loads and stores are atomic on the
 * platforms the runtime supports, and the meter tolerates a stale frame. */
#if defined(_MSC_VER) && !defined(__clang__)
#define ATOMIC(t) volatile t
#define atomic_load(p) (*(p))
#define atomic_store(p, v) (*(p) = (v))
static int atomic_compare_exchange_strong(volatile int* p, int* expected, int desired)
{
    if (*p != *expected) {
        *expected = *p;
        return 0;
    }
    *p = desired;
    return 1;
}
static int atomic_exchange(volatile int* p, int v)
{
    int old = *p;
    *p = v;
    return old;
}
#else
#include <stdatomic.h>
#define ATOMIC(t) _Atomic t
#endif

/* The game's grade bands (min percent for medium, heavy, perfect) and the
 * colors its tutorial uses for light, medium, heavy and perfect throws. */
static const double kBands[3] = {0.265, 0.435, 0.70};
static const uint8_t kGradeRGB[4][3] = {
    {0x20, 0x85, 0xCD}, {0xFF, 0xBE, 0x00}, {0xFF, 0x80, 0x00}, {0xFF, 0x00, 0x00}};

#define HOLD_SECONDS 0.9
#define FADE_SECONDS 0.35

enum { STATE_HIDDEN, STATE_CHARGING, STATE_RESULT };

static const ModernGekkoOverlayApi* g_overlay;
static ATOMIC(int) g_state = STATE_HIDDEN;
static ATOMIC(int) g_grade = 0;
static ATOMIC(uint64_t) g_pct_bits;     /* double */
static ATOMIC(uint64_t) g_release_ns;
static ATOMIC(uint64_t) g_charge_ns;    /* last meter_charge */
static int g_log;                       /* log state changes (tests) */

void meter_set_log(int on)
{
    g_log = on;
}

/* Tests read these lines to check what the meter showed. */
static void log_state(const char* what, int grade)
{
    if (!g_log)
        return;
    if (grade >= 0)
        fprintf(stderr, "[meter] %s grade=%d\n", what, grade);
    else
        fprintf(stderr, "[meter] %s\n", what);
}

/* A charging meter that stops getting updates (a press the game never
 * follows with a hold or release, like detonating a bomb in flight) hides
 * itself after this long. */
#define STALE_SECONDS 0.25

static uint64_t now_ns(void)
{
    /* C11 timespec_get works on macOS, Linux and Windows. Wall time is fine
     * for a one-second animation. */
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void store_pct(double pct)
{
    uint64_t bits;
    memcpy(&bits, &pct, sizeof bits);
    atomic_store(&g_pct_bits, bits);
}

static double load_pct(void)
{
    uint64_t bits = atomic_load(&g_pct_bits);
    double pct;
    memcpy(&pct, &bits, sizeof pct);
    return pct;
}

static int grade_of(double pct)
{
    int grade = 0;
    while (grade < 3 && pct >= kBands[grade])
        grade++;
    return grade;
}

void meter_charge(double pct)
{
    store_pct(pct);
    atomic_store(&g_grade, grade_of(pct));
    atomic_store(&g_charge_ns, now_ns());
    if (atomic_exchange(&g_state, STATE_CHARGING) != STATE_CHARGING)
        log_state("charging", -1);
}

void meter_release(double pct, int grade)
{
    store_pct(pct);
    atomic_store(&g_grade, grade >= 0 && grade <= 3 ? grade : grade_of(pct));
    atomic_store(&g_release_ns, now_ns());
    atomic_store(&g_state, STATE_RESULT);
    log_state("result", atomic_load(&g_grade));
}

void meter_cancel(void)
{
    int expected = STATE_CHARGING;
    if (atomic_compare_exchange_strong(&g_state, &expected, STATE_HIDDEN))
        log_state("hidden: cancelled", -1);
}

/* --- drawing -------------------------------------------------------------- */

static uint32_t rgba(uint8_t r, uint8_t g, uint8_t b, double a)
{
    if (a < 0.0)
        a = 0.0;
    if (a > 1.0)
        a = 1.0;
    return (uint32_t)r | (uint32_t)g << 8 | (uint32_t)b << 16 | (uint32_t)lround(a * 255.0) << 24;
}

static uint32_t grade_color(int grade, double light, double alpha)
{
    /* light > 0 mixes toward white, < 0 toward black. */
    double c[3];
    for (int i = 0; i < 3; i++) {
        double v = kGradeRGB[grade][i];
        c[i] = light >= 0 ? v + (255.0 - v) * light : v * (1.0 + light);
    }
    return rgba((uint8_t)c[0], (uint8_t)c[1], (uint8_t)c[2], alpha);
}

static void draw(void* user_data, const ModernGekkoOverlayFrame* frame)
{
    (void)user_data;
    const ModernGekkoOverlayApi* o = g_overlay;
    int state = atomic_load(&g_state);
    if (state == STATE_HIDDEN || frame->height <= 0.0f)
        return;

    double alpha = 1.0, pop = 0.0;
    if (state == STATE_CHARGING &&
        (double)(now_ns() - atomic_load(&g_charge_ns)) / 1e9 > STALE_SECONDS) {
        int expected = STATE_CHARGING;
        if (atomic_compare_exchange_strong(&g_state, &expected, STATE_HIDDEN))
            log_state("hidden: stale", -1);
        return;
    }
    if (state == STATE_RESULT) {
        double t = (double)(now_ns() - atomic_load(&g_release_ns)) / 1e9;
        if (t > HOLD_SECONDS + FADE_SECONDS) {
            int expected = STATE_RESULT;
            if (atomic_compare_exchange_strong(&g_state, &expected, STATE_HIDDEN))
                log_state("hidden: faded", -1);
            return;
        }
        if (t > HOLD_SECONDS)
            alpha = 1.0 - (t - HOLD_SECONDS) / FADE_SECONDS;
        if (t < 0.25)
            pop = 1.0 - t / 0.25; /* label pops in and settles */
    }

    const double pct = load_pct();
    const int grade = atomic_load(&g_grade);

    /* One unit is one line of the Wii's 480-line picture. */
    const float u = frame->height / 480.0f;
    const float w = 30.0f * u, h = 200.0f * u;
    const float x1 = frame->x + frame->width - 34.0f * u, x0 = x1 - w;
    const float y0 = frame->y + frame->height * 0.5f - h * 0.38f, y1 = y0 + h;
    const float rim = 4.0f * u, round_outer = 13.0f * u, round_inner = round_outer - rim;

    /* Drop shadow, white rim, navy body, darker track. */
    o->rect_filled(x0 + 3 * u, y0 + 4 * u, x1 + 3 * u, y1 + 4 * u, rgba(0, 0, 0, 0.35 * alpha),
                   round_outer);
    const float edge = 2.0f * u; /* black edge, like the HUD's outlined text */
    o->rect_filled(x0 - edge, y0 - edge, x1 + edge, y1 + edge, rgba(0, 0, 0, alpha),
                   round_outer + edge);
    o->rect_filled(x0, y0, x1, y1, rgba(0xFF, 0xFF, 0xFF, alpha), round_outer);
    o->rect_filled(x0 + rim, y0 + rim, x1 - rim, y1 - rim, rgba(0x1B, 0x3A, 0x6B, alpha),
                   round_inner);
    const float tx0 = x0 + rim + 3 * u, tx1 = x1 - rim - 3 * u;
    const float ty0 = y0 + rim + 3 * u, ty1 = y1 - rim - 3 * u;
    o->rect_filled(tx0, ty0, tx1, ty1, rgba(0x0E, 0x22, 0x44, alpha), round_inner - 3 * u);

    /* Fill from the bottom, in the current grade's color with a glossy strip. */
    const float track_h = ty1 - ty0;
    float fill_top = ty1 - (float)(pct < 0 ? 0 : pct > 1 ? 1 : pct) * track_h;
    if (ty1 - fill_top < 2 * (round_inner - 3 * u))
        fill_top = ty1 - 2 * (round_inner - 3 * u); /* keep the rounded cap whole */
    const double flash = state == STATE_RESULT ? pop * 0.6 : 0.0;
    o->rect_filled(tx0, fill_top, tx1, ty1, grade_color(grade, flash, alpha), round_inner - 3 * u);
    o->rect_filled(tx0 + 3 * u, fill_top + 3 * u, tx0 + (tx1 - tx0) * 0.38f, ty1 - 3 * u,
                   rgba(0xFF, 0xFF, 0xFF, 0.30 * alpha), (round_inner - 3 * u) * 0.6f);

    /* Notches at the grade bands. */
    for (int i = 0; i < 3; i++) {
        float y = ty1 - (float)kBands[i] * track_h;
        o->rect_filled(x0 + rim * 0.5f, y - 1.2f * u, x0 + rim + 7 * u, y + 1.2f * u,
                       rgba(0xFF, 0xFF, 0xFF, alpha), 1.0f * u);
        o->rect_filled(x1 - rim - 7 * u, y - 1.2f * u, x1 - rim * 0.5f, y + 1.2f * u,
                       rgba(0xFF, 0xFF, 0xFF, alpha), 1.0f * u);
    }

    /* Grade name above the gauge, right-aligned so long names stay on screen. */
    label_draw(o, grade, x1 + edge, y0 - 10 * u, 30.0f * u, grade_color(grade, 0, alpha), alpha,
               1.0 + 0.25 * pop);
}

void meter_init(const ModernGekkoModHostApi* api)
{
    if (!api || api->abi_version < 2u || !api->overlay)
        return;
    g_overlay = api->overlay;
    label_init(g_overlay);
    g_overlay->set_draw_callback(draw, &g_overlay);
}

void meter_shutdown(void)
{
    if (g_overlay)
        g_overlay->set_draw_callback(0, &g_overlay);
    g_overlay = 0;
    label_shutdown();
}

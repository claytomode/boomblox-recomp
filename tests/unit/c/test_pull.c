/* mods/pullback-throw/pull.h: pull distance to strength, and pull tracking. */
#include "check.h"
#include "pull.h"

static void test_pull_to_pct(void)
{
    /* Normal play: 0..full pull maps linearly onto PCT_MIN..PCT_MAX. */
    CHECK_NEAR(pull_to_pct(0.0, 250.0, -1.0, 0, 0), PCT_MIN);
    CHECK_NEAR(pull_to_pct(125.0, 250.0, -1.0, 0, 0), 0.6);
    CHECK_NEAR(pull_to_pct(250.0, 250.0, -1.0, 0, 0), PCT_MAX);
    CHECK_NEAR(pull_to_pct(-10.0, 250.0, -1.0, 0, 0), PCT_MIN);   /* clamped */
    CHECK_NEAR(pull_to_pct(1000.0, 250.0, -1.0, 0, 0), PCT_MAX);  /* clamped */
    CHECK_NEAR(pull_to_pct(50.0, 100.0, -1.0, 0, 0), 0.6);        /* other full pull */
    /* Held frames and the ramp only matter in test mode. */
    CHECK_NEAR(pull_to_pct(0.0, 250.0, -1.0, 10, 5), PCT_MIN);

    /* Test mode: a fixed strength, reached at once... */
    CHECK_NEAR(pull_to_pct(0.0, 250.0, 0.7, 0, 0), 0.7);
    CHECK_NEAR(pull_to_pct(250.0, 250.0, 0.7, 0, 0), 0.7);        /* pull ignored */
    CHECK_NEAR(pull_to_pct(0.0, 250.0, 0.0, 0, 0), 0.0);          /* 0 is a valid fixed value */
    /* ...or ramped from PCT_MIN over ramp_frames held frames. */
    CHECK_NEAR(pull_to_pct(0.0, 250.0, 0.7, 10, 0), PCT_MIN);
    CHECK_NEAR(pull_to_pct(0.0, 250.0, 0.7, 10, 5), 0.45);
    CHECK_NEAR(pull_to_pct(0.0, 250.0, 0.7, 10, 10), 0.7);
    CHECK_NEAR(pull_to_pct(0.0, 250.0, 0.7, 10, 30), 0.7);
    CHECK_NEAR(pull_to_pct(0.0, 250.0, 0.7, -5, 0), 0.7);         /* negative ramp: none */
}

static void test_pull_step(void)
{
    double pull = 0.0;
    /* Sub-point moves stay pending: nothing counted, cursor left alone. */
    CHECK(pull_step(&pull, 0.5, 0.5, 250.0) == 0 && pull == 0.0);
    CHECK(pull_step(&pull, 0.0, 0.99, 250.0) == 0 && pull == 0.0);
    CHECK(pull_step(&pull, -0.99, -0.99, 250.0) == 0 && pull == 0.0);
    /* A whole-point move on either axis counts the whole dy. */
    CHECK(pull_step(&pull, 1.0, 0.5, 250.0) == 1);
    CHECK_NEAR(pull, 0.5);
    CHECK(pull_step(&pull, 0.0, 10.0, 250.0) == 1);
    CHECK_NEAR(pull, 10.5);
    CHECK(pull_step(&pull, 0.0, 1.5, 250.0) == 1);
    CHECK_NEAR(pull, 12.0);
    /* Pushing up takes power off, never below 0. */
    CHECK(pull_step(&pull, 0.0, -5.0, 250.0) == 1);
    CHECK_NEAR(pull, 7.0);
    CHECK(pull_step(&pull, 0.0, -50.0, 250.0) == 1);
    CHECK_NEAR(pull, 0.0);
    /* Pulling past full stops at full. */
    CHECK(pull_step(&pull, 0.0, 400.0, 250.0) == 1);
    CHECK_NEAR(pull, 250.0);
    CHECK(pull_step(&pull, 0.0, 3.0, 250.0) == 1);
    CHECK_NEAR(pull, 250.0);
    /* Sideways moves count but add nothing. */
    CHECK(pull_step(&pull, 30.0, 0.0, 250.0) == 1);
    CHECK_NEAR(pull, 250.0);
}

static void test_full_charge_sequence(void)
{
    /* A steady pull of 5 points a frame reaches full strength after 50 frames. */
    double pull = 0.0;
    int frames = 0;
    while (pull_to_pct(pull, 250.0, -1.0, 0, 0) < PCT_MAX && frames < 1000) {
        pull_step(&pull, 0.0, 5.0, 250.0);
        frames++;
    }
    CHECK(frames == 50);
}

int main(void)
{
    test_pull_to_pct();
    test_pull_step();
    test_full_charge_sequence();
    return check_report();
}

/* Minimal test helpers for the C unit tests (tests/unit/test_c.py builds them). */
#ifndef TESTS_CHECK_H
#define TESTS_CHECK_H

#include <math.h>
#include <stdio.h>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        g_checks++;                                                            \
        if (!(cond)) {                                                         \
            g_failures++;                                                      \
            fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__,   \
                    #cond);                                                    \
        }                                                                      \
    } while (0)

#define CHECK_NEAR(a, b)                                                       \
    do {                                                                       \
        double a_ = (a), b_ = (b);                                             \
        g_checks++;                                                            \
        if (!(fabs(a_ - b_) < 1e-9)) {                                         \
            g_failures++;                                                      \
            fprintf(stderr, "%s:%d: %s = %.12g, expected %.12g\n", __FILE__,   \
                    __LINE__, #a, a_, b_);                                     \
        }                                                                      \
    } while (0)

static int check_report(void)
{
    printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}

#endif

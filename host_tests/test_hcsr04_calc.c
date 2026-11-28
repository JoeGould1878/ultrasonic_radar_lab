/**
 * @file test_hcsr04_calc.c
 * @brief Host tests for hcsr04_echo_to_cm and hcsr04_range_status (I1).
 *        Written by Claude (Anthropic) for Joe Gould.
 */
#include <math.h>
#include <stdint.h>
#include "hcsr04.h"
#include "test_util.h"

#define MIN_CM 3.0f     /* APP_US_MIN_RANGE_CM */
#define MAX_CM 150.0f   /* APP_US_MAX_RANGE_CM */

static void test_echo_to_cm(void)
{
    printf("echo_to_cm: datasheet us/58, temperature, limits\n");
    CHECK_NEAR(hcsr04_echo_to_cm(0, 20.0f), 0.0, 1e-9);
    /* Datasheet: cm = us / 58. At 20 C the exact value is us / 58.24 (0.4 % apart). */
    CHECK_NEAR(hcsr04_echo_to_cm(5800, 20.0f), 100.0, 0.5);
    CHECK_NEAR(hcsr04_echo_to_cm(58, 20.0f), 1.0, 0.01);
    CHECK_NEAR(hcsr04_echo_to_cm(8700, 20.0f), 8700.0 / 58.0, 8700.0 / 58.0 * 0.005);
    /* exact value for the formula in hcsr04.h: 2 * 100 cm / 343.42 m/s = 5824 us */
    CHECK_NEAR(hcsr04_echo_to_cm(5824, 20.0f), 100.0, 0.05);
    /* 0.17 % per degree: 30 C is c = 349.48 m/s */
    CHECK_NEAR(hcsr04_echo_to_cm(5824, 30.0f), 5824 * 349.48 * 5e-5, 0.01);
    CHECK(hcsr04_echo_to_cm(5824, 30.0f) > hcsr04_echo_to_cm(5824, 20.0f));
    CHECK(hcsr04_echo_to_cm(5824, 0.0f) < hcsr04_echo_to_cm(5824, 20.0f));
    /* the timeout: APP_US_TIMEOUT_US 10000 us is ~172 cm (header comment: ~170 cm) */
    CHECK_NEAR(hcsr04_echo_to_cm(10000, 20.0f), 171.7, 0.1);
    /* NaN / infinite temperature falls back to 20 C */
    CHECK_NEAR(hcsr04_echo_to_cm(5824, NAN), hcsr04_echo_to_cm(5824, 20.0f), 1e-6);
    CHECK_NEAR(hcsr04_echo_to_cm(5824, INFINITY), hcsr04_echo_to_cm(5824, 20.0f), 1e-6);
    CHECK_NEAR(hcsr04_echo_to_cm(5824, -INFINITY), hcsr04_echo_to_cm(5824, 20.0f), 1e-6);
    /* the largest echo stays finite and positive */
    float big = hcsr04_echo_to_cm(UINT32_MAX, 20.0f);
    CHECK(isfinite(big) && big > 0.0f);
    /* monotonic in echo_us */
    float prev = -1.0f;
    int mono = 1;
    for (uint32_t us = 0; us <= 12000; us += 7) {
        float d = hcsr04_echo_to_cm(us, 20.0f);
        if (d < prev) mono = 0;
        prev = d;
    }
    CHECK(mono);
}

static void test_range(void)
{
    printf("range_status: [MIN, MAX] inclusive, else NO_ECHO\n");
    CHECK(hcsr04_range_status(MIN_CM, MIN_CM, MAX_CM) == READING_OK);        /* lower limit */
    CHECK(hcsr04_range_status(MAX_CM, MIN_CM, MAX_CM) == READING_OK);        /* upper limit */
    CHECK(hcsr04_range_status(50.0f, MIN_CM, MAX_CM) == READING_OK);
    CHECK(hcsr04_range_status(nextafterf(MIN_CM, 0.0f), MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(nextafterf(MAX_CM, 1e9f), MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(0.0f, MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(2.0f, MIN_CM, MAX_CM) == READING_NO_ECHO);     /* datasheet minimum */
    CHECK(hcsr04_range_status(-1.0f, MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(151.0f, MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(171.7f, MIN_CM, MAX_CM) == READING_NO_ECHO);   /* the timeout margin */
    CHECK(hcsr04_range_status(1e9f, MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(NAN, MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(INFINITY, MIN_CM, MAX_CM) == READING_NO_ECHO);
    CHECK(hcsr04_range_status(-INFINITY, MIN_CM, MAX_CM) == READING_NO_ECHO);
    /* never FAILED or NONE */
    int only_two = 1;
    for (float d = -5.0f; d < 300.0f; d += 0.37f) {
        reading_status_t s = hcsr04_range_status(d, MIN_CM, MAX_CM);
        if (s != READING_OK && s != READING_NO_ECHO) only_two = 0;
        if ((s == READING_OK) != (d >= MIN_CM && d <= MAX_CM)) only_two = 0;
    }
    CHECK(only_two);
}

static void test_together(void)
{
    printf("echo -> status: the two functions as hcsr04_ping() will use them\n");
    CHECK(hcsr04_range_status(hcsr04_echo_to_cm(100, 20.0f), MIN_CM, MAX_CM) == READING_NO_ECHO);   /* 1.7 cm */
    CHECK(hcsr04_range_status(hcsr04_echo_to_cm(175, 20.0f), MIN_CM, MAX_CM) == READING_OK);        /* 3.0 cm */
    CHECK(hcsr04_range_status(hcsr04_echo_to_cm(3000, 20.0f), MIN_CM, MAX_CM) == READING_OK);       /* 51 cm */
    CHECK(hcsr04_range_status(hcsr04_echo_to_cm(8730, 20.0f), MIN_CM, MAX_CM) == READING_OK);        /* 149.9 cm */
    CHECK(hcsr04_range_status(hcsr04_echo_to_cm(8740, 20.0f), MIN_CM, MAX_CM) == READING_NO_ECHO);  /* 150.1 cm */
    CHECK(hcsr04_range_status(hcsr04_echo_to_cm(9500, 20.0f), MIN_CM, MAX_CM) == READING_NO_ECHO);  /* 163 cm */
}

int main(void)
{
    printf("test_hcsr04_calc\n");
    test_echo_to_cm();
    test_range();
    test_together();
    return TEST_RESULT();
}

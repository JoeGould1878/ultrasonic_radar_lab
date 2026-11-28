/**
 * @file test_servo_calc.c
 * @brief Host tests for servo_deg_to_us (I1). Written by Claude (Anthropic) for Joe Gould.
 */
#include <math.h>
#include "servo.h"
#include "test_util.h"

static void test_default(void)
{
    printf("deg_to_us: APP_SERVO_MIN/MAX_US 500..2400\n");
    const servo_cfg_t c = {.gpio = 14, .min_us = 500, .max_us = 2400};
    CHECK(servo_deg_to_us(&c, 0.0f) == 500);
    CHECK(servo_deg_to_us(&c, 180.0f) == 2400);
    CHECK(servo_deg_to_us(&c, 90.0f) == 1450);
    CHECK(servo_deg_to_us(&c, 15.0f) == 658);        /* 500 + 15 * 1900 / 180 = 658.3 */
    CHECK(servo_deg_to_us(&c, 165.0f) == 2242);      /* 2241.7 */
    CHECK(servo_deg_to_us(&c, 1.0f) == 511);         /* 510.6 */
    /* rounds to nearest, not down: 500 + 0.05 * 1900 / 180 = 500.53 */
    CHECK(servo_deg_to_us(&c, 0.05f) == 501);
    CHECK(servo_deg_to_us(&c, 0.02f) == 500);        /* 500.2 */
    /* out of range clamps to the limits */
    CHECK(servo_deg_to_us(&c, -0.001f) == 500);
    CHECK(servo_deg_to_us(&c, -45.0f) == 500);
    CHECK(servo_deg_to_us(&c, -INFINITY) == 500);
    CHECK(servo_deg_to_us(&c, 180.001f) == 2400);
    CHECK(servo_deg_to_us(&c, 270.0f) == 2400);
    CHECK(servo_deg_to_us(&c, INFINITY) == 2400);
    CHECK(servo_deg_to_us(&c, 1e30f) == 2400);
    /* NaN goes to the middle */
    CHECK(servo_deg_to_us(&c, NAN) == 1450);
}

static void test_other_cal(void)
{
    printf("deg_to_us: other calibrations, monotonic, always inside min..max\n");
    const servo_cfg_t a = {.gpio = 14, .min_us = 544, .max_us = 2400};   /* a typical Arduino-style SG90 */
    CHECK(servo_deg_to_us(&a, 0.0f) == 544);
    CHECK(servo_deg_to_us(&a, 180.0f) == 2400);
    CHECK(servo_deg_to_us(&a, 90.0f) == 1472);
    const servo_cfg_t r = {.gpio = 14, .min_us = 2400, .max_us = 500};   /* reversed mounting */
    CHECK(servo_deg_to_us(&r, 0.0f) == 2400);
    CHECK(servo_deg_to_us(&r, 180.0f) == 500);
    CHECK(servo_deg_to_us(&r, 90.0f) == 1450);

    const servo_cfg_t c = {.gpio = 14, .min_us = 500, .max_us = 2400};
    int prev = 0, mono = 1, inside = 1;
    for (float d = -10.0f; d <= 190.0f; d += 0.25f) {
        int us = servo_deg_to_us(&c, d);
        if (us < prev) mono = 0;
        if (us < 500 || us > 2400) inside = 0;
        prev = us;
    }
    CHECK(mono);
    CHECK(inside);
}

static void test_duty(void)
{
    printf("us_to_duty: 50 Hz, 14 bits (20 000 us = 16 384 counts)\n");
    CHECK(servo_us_to_duty(0) == 0);
    CHECK(servo_us_to_duty(20000) == 16384);
    CHECK(servo_us_to_duty(1500) == 1229);              /* 1228.8 */
    CHECK(servo_us_to_duty(500) == 410);                /* 409.6 */
    CHECK(servo_us_to_duty(2400) == 1966);              /* 1966.08 */
    CHECK(servo_us_to_duty(-5) == 0);
    CHECK(servo_us_to_duty(25000) == 16384);
    int prev = 0, mono = 1;
    for (int us = 0; us <= 20000; us += 3) {
        int d = (int)servo_us_to_duty(us);
        if (d < prev) mono = 0;
        prev = d;
    }
    CHECK(mono);
    /* one count is 1.22 us: a 1 us step moves the duty by 0 or 1 */
    CHECK(servo_us_to_duty(1501) - servo_us_to_duty(1500) <= 1);
}

int main(void)
{
    printf("test_servo_calc\n");
    test_duty();
    test_default();
    test_other_cal();
    return TEST_RESULT();
}

/**
 * @file servo_calc.c
 * @brief Servo pure maths: angle -> pulse width.
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none (linear map between the two calibrated pulses).
 *
 * Pure (no IDF code) so host_tests/test_servo_calc.c can build it; servo.c needs
 * LEDC and cannot. See hcsr04_calc.c for the esp_err.h stub.
 */
#include "servo.h"

#include <math.h>

int servo_deg_to_us(const servo_cfg_t *cfg, float deg)
{
    if (isnan(deg)) {
        deg = 90.0f;               /* a NaN angle is a bug upstream: go to the middle, off the end stops */
    }
    if (deg < 0.0f) {
        deg = 0.0f;                /* servo_set_deg() clamps to 0..180 (servo.h) */
    } else if (deg > 180.0f) {
        deg = 180.0f;
    }
    const float us = (float)cfg->min_us + deg * (float)(cfg->max_us - cfg->min_us) / 180.0f;
    return (int)lroundf(us);
}

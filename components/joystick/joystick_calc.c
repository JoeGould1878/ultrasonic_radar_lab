/**
 * @file joystick_calc.c
 * @brief Joystick pure maths: raw ADC counts -> -1..+1 with a dead zone.
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none.
 *
 * Pure (no IDF code) so host_tests/test_joystick_calc.c can build it; joystick.c
 * needs the ADC and cannot. See hcsr04_calc.c for the esp_err.h stub.
 *
 * Rules:
 *  - The two sides are scaled separately: below the centre by `centre` counts,
 *    above it by `full_scale - centre`, so a stick whose rest point is not at
 *    mid-scale still reaches -1 and +1 (header: "centre measured at start-up").
 *  - Dead zone: |x| <= deadzone gives exactly 0; outside it the rest is rescaled
 *    to 0..1 ((|x| - dz) / (1 - dz)), so there is no jump at the edge.
 *  - Out-of-range raw values are clamped to -1..+1.
 *  - A side with no room (centre at 0 or full_scale), full_scale <= 0 or
 *    deadzone >= 1 gives 0. A NaN or negative deadzone is read as 0.
 */
#include "joystick.h"

#include <math.h>

float joystick_normalise(int raw, int centre, int full_scale, float deadzone)
{
    if (full_scale <= 0) {
        return 0.0f;
    }
    if (!(deadzone > 0.0f)) {      /* NaN or negative */
        deadzone = 0.0f;
    }
    if (deadzone >= 1.0f) {
        return 0.0f;
    }
    const long d = (long)raw - (long)centre;
    if (d == 0) {
        return 0.0f;
    }
    const long span = (d > 0) ? (long)full_scale - (long)centre : (long)centre;
    if (span <= 0) {
        return 0.0f;
    }
    float x = (float)d / (float)span;
    if (x > 1.0f) {
        x = 1.0f;
    } else if (x < -1.0f) {
        x = -1.0f;
    }
    const float a = fabsf(x);
    if (a <= deadzone) {
        return 0.0f;
    }
    const float r = (a - deadzone) / (1.0f - deadzone);
    return (x < 0.0f) ? -r : r;
}

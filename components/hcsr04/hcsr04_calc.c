/**
 * @file hcsr04_calc.c
 * @brief HC-SR04 pure maths: echo time -> cm, and the range -> status rule.
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: HC-SR04 datasheet (distance = echo_us / 58 cm at ~20 C);
 *   speed of sound 331.3 + 0.606 T m/s (the formula in hcsr04.h / app_config.h).
 *
 * Why a separate pure file (I1, Joe 28/11): hcsr04.c needs ESP-IDF (GPIO, timer),
 * so it cannot be built on the laptop. These two functions use only the C standard
 * library; host_tests/test_hcsr04_calc.c builds this file alone (the header's
 * esp_err.h is replaced by host_tests/stubs/esp_err.h there).
 */
#include "hcsr04.h"

#include <math.h>

#define DEFAULT_TEMP_C 20.0f   /* used when temp_c is NaN / infinite: the datasheet's 1/58 case */

float hcsr04_echo_to_cm(uint32_t echo_us, float temp_c)
{
    if (!isfinite(temp_c)) {
        temp_c = DEFAULT_TEMP_C;
    }
    const float c_m_per_s = 331.3f + 0.606f * temp_c;
    /* the echo is the round trip: cm = us * 1e-6 s * c m/s * 100 cm/m / 2 */
    return (float)echo_us * c_m_per_s * 5e-5f;
}

reading_status_t hcsr04_range_status(float dist_cm, float min_cm, float max_cm)
{
    /* NaN fails both comparisons below, so it is NO_ECHO too. */
    if (dist_cm >= min_cm && dist_cm <= max_cm) {
        return READING_OK;
    }
    return READING_NO_ECHO;
}

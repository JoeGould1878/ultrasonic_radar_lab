/**
 * @file hcsr04.h
 * @brief HC-SR04 ultrasonic rangefinder: one ping -> distance + status.
 *
 * Design and interface: Joe Gould, drafted with Claude (Anthropic)
 *
 * Timing: 10 µs TRIG pulse; the module sends 8 cycles at 40 kHz and raises
 * ECHO for the round-trip time. distance = echo_us * c / 2, with c from the
 * air temperature (331.3 + 0.606·T m/s; ~0.17 % per °C).
 *
 * D-ECHO (decided 28/11, Joe): GPIO interrupt on BOTH edges of ECHO, timestamps
 * from esp_timer_get_time() (1 µs). The ISR only records the two timestamps (and
 * wakes the waiting task on the falling edge); nothing else, no logging. The
 * calling task blocks on a task notification, it never busy-waits like Arduino
 * pulseIn(), so the scan task stays responsive. The only busy wait is the 10 µs
 * TRIG pulse itself.
 *
 * UNTESTED ON HARDWARE (28/11, kit not here yet): B2 (bringup/02_hcsr04) is the
 * first run. Timing numbers marked MEASURE below are datasheet guesses until then.
 *
 * ECHO is 5 V on the classic module: divider to 3.3 V (see app_config.h).
 */
#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "scan_map.h"   /* reading_status_t */

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int      trig_gpio;
    int      echo_gpio;
    uint32_t timeout_us;     /**< echo pulse longer than this = NO_ECHO (APP_US_TIMEOUT_US) */
    float    temp_c;         /**< for the speed of sound (APP_US_TEMP_C) */
    /* Range limits for hcsr04_range_status(), added 28/11: a component cannot
     * include main/app_config.h, so the caller passes APP_US_MIN/MAX_RANGE_CM. */
    float    min_cm;
    float    max_cm;
} hcsr04_cfg_t;

/** Timing rules of hcsr04_ping() (MEASURE: B2 replaces these guesses).
 *  All times are measured from the ISR timestamps, never from when the task wakes. */
#define HCSR04_RISE_TIMEOUT_US   2000  /**< ECHO must rise within this long after the end of the TRIG pulse */
#define HCSR04_BUSY_WAIT_US     45000  /**< ECHO already high at the start of a ping: wait this long for it to fall
                                            (the module holds a no-target pulse for ~38 ms) */

typedef struct {
    reading_status_t status; /**< OK / NO_ECHO / FAILED */
    uint32_t         echo_us;
    float            dist_cm;
} hcsr04_result_t;

esp_err_t hcsr04_init(const hcsr04_cfg_t *cfg);

/** Fire one ping and wait (blocking the calling task only, not spinning)
 *  for the result. Caller enforces the >= 60 ms gap between pings. Not
 *  thread-safe: only scan_task (or one bring-up task) calls it (D-OWN).
 *  Returns ESP_OK whenever it produced a status (also NO_ECHO and FAILED);
 *  ESP_ERR_INVALID_STATE before hcsr04_init(), ESP_ERR_INVALID_ARG for NULL.
 *
 *  Rules, in this order (echo_us = falling minus rising timestamp):
 *   1. ECHO high when the ping starts: wait up to HCSR04_BUSY_WAIT_US for it to
 *      fall (the previous no-target pulse can still be running). Still high ->
 *      FAILED, "stuck high"; no TRIG is sent.
 *   2. Send the 10 µs TRIG pulse.
 *   3. No rising edge within HCSR04_RISE_TIMEOUT_US of the end of the TRIG pulse
 *      -> FAILED, "echo never started" (sensor unplugged, TRIG/ECHO wiring).
 *   4. Rising edge but no falling edge within timeout_us of it, or a pulse
 *      that ends after more than timeout_us -> NO_ECHO (nothing within range).
 *      Stuck-high is found by rule 1 on the next ping, so a stuck line shows as
 *      one NO_ECHO and then FAILED on every ping after it.
 *   5. Pulse of at most timeout_us -> dist_cm = hcsr04_echo_to_cm(echo_us, temp_c);
 *      status = hcsr04_range_status(dist_cm, min_cm, max_cm): OK inside
 *      [APP_US_MIN_RANGE_CM, APP_US_MAX_RANGE_CM], else NO_ECHO (Joe 28/11).
 *      APP_US_TIMEOUT_US (~170 cm) is deliberately longer than the 150 cm range,
 *      as margin: an echo between the two is still timed, then reported as NO_ECHO.
 *  result: echo_us = the pulse width when both edges were seen, else 0;
 *  dist_cm = valid only if OK, else 0. The call returns as soon as the echo
 *  falls, or after about timeout_us + HCSR04_RISE_TIMEOUT_US (rounded up to
 *  RTOS ticks) when it does not. The module itself holds a no-target pulse for
 *  ~38 ms, so the next ping must wait out the 60 ms gap (rule 1 covers it if not). */
esp_err_t hcsr04_ping(hcsr04_result_t *out);

/** Pure helper (hcsr04_calc.c), testable on the laptop: echo time -> cm at
 *  temp_c, c = 331.3 + 0.606 * temp_c m/s. At 20 C this is echo_us / 58.2, the
 *  datasheet's "us / 58". A NaN or infinite temp_c is read as 20 C. */
float hcsr04_echo_to_cm(uint32_t echo_us, float temp_c);

/** Pure helper (hcsr04_calc.c), added 28/11 (I1) so the range rule above is code
 *  that can be tested, not only a comment: READING_OK if dist_cm is inside
 *  [min_cm, max_cm] (both inclusive), else READING_NO_ECHO. NaN is NO_ECHO.
 *  hcsr04_ping() calls it with APP_US_MIN_RANGE_CM / APP_US_MAX_RANGE_CM. It does
 *  not return READING_FAILED: that comes from the echo edges, not the distance. */
reading_status_t hcsr04_range_status(float dist_cm, float min_cm, float max_cm);

#ifdef __cplusplus
}
#endif

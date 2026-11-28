/**
 * @file servo.h
 * @brief Hobby servo (SG90) on LEDC PWM, 50 Hz, angle in degrees.
 *
 * Design and interface: Joe Gould, drafted with Claude (Anthropic)
 *
 * The SG90 has no position feedback: the code only knows the angle it
 * COMMANDED. That is why scan_task waits a settle time after each step
 * before pinging, and why angle accuracy is measured in Operate (test T-ANG).
 *
 * Implementation (servo.c, 28/11): LEDC low-speed timer 0 / channel 0 at 50 Hz,
 * 14-bit duty (period 20 000 µs = 16 384 counts, 1.22 µs per count). UNTESTED ON
 * HARDWARE (kit not here yet): B1 (bringup/01_servo) is the first run.
 */
#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int gpio;
    int min_us;     /**< pulse width for 0°   (calibrated at bring-up B1) */
    int max_us;     /**< pulse width for 180° */
} servo_cfg_t;

esp_err_t servo_init(const servo_cfg_t *cfg);

/** Command an angle 0–180° (clamped; NaN = 90°, see servo_deg_to_us). Returns at
 *  once: it does not wait for the horn to arrive (scan_task settles). Starts the
 *  pulses again if servo_release() stopped them. ESP_ERR_INVALID_STATE before
 *  servo_init(). Not thread-safe: only scan_task calls it (D-OWN). */
esp_err_t servo_set_deg(float deg);

/** Command a raw pulse width in µs, for the calibration in bring-up B1 (find the
 *  pulses that give 0° and 180° with a protractor, then set APP_SERVO_MIN/MAX_US).
 *  Added 28/11: servo_set_deg() clamps to the configured min_us..max_us, so it
 *  cannot reach the pulses being searched for. Accepts SERVO_RAW_MIN_US..
 *  SERVO_RAW_MAX_US (a wider range than any SG90 should be driven to, but the
 *  end-stops of YOUR servo are what is being measured); ESP_ERR_INVALID_ARG
 *  outside it. Not used by the firmware. */
#define SERVO_RAW_MIN_US  400
#define SERVO_RAW_MAX_US 2700
esp_err_t servo_set_us(int us);

/** Stop sending pulses: servo goes limp, stops buzzing, saves power.
 *  servo_set_deg() re-enables the pulses (Joe 28/11), so resuming needs no
 *  separate call. */
esp_err_t servo_release(void);

/** Pure helper (servo_calc.c), testable on the laptop: pulse width in µs -> LEDC
 *  duty counts at 50 Hz and 14 bits, duty = round(us * 16384 / 20000), us clamped
 *  to 0..20000 (so 0..16384). */
uint32_t servo_us_to_duty(int us);

/** Pure helper (servo_calc.c), testable on the laptop: angle -> pulse width in µs,
 *  linear from min_us (0°) to max_us (180°), rounded to the nearest µs. The angle
 *  is clamped to 0..180; NaN is read as 90°. */
int servo_deg_to_us(const servo_cfg_t *cfg, float deg);

#ifdef __cplusplus
}
#endif

/**
 * @file joystick.h
 * @brief 2-axis analogue joystick (two pots) on ADC1, normalised to -1..+1.
 *
 * Design and interface: Joe Gould, drafted with Claude (Anthropic)
 *
 * Power the module from 3.3 V so the pot outputs stay inside the ADC range.
 * The centre is measured at start-up (sticks rarely rest at exactly mid-scale),
 * and a dead-zone stops the servo creeping when the stick is let go.
 * The push switch is read by the shared `button` component.
 *
 * Implementation (joystick.c, 28/11): ADC1 oneshot, 12 bit, 12 dB attenuation
 * (0..~3.1 V, so a pot on 3.3 V stays in range), each reading is the average of
 * JOYSTICK_SAMPLES conversions. ADC1 only: ADC2 is shared with Wi-Fi (the web
 * page, X1), so a pin that is not on ADC1 is refused. UNTESTED ON HARDWARE
 * (28/11, kit not here yet): B3 (bringup/03_joystick) is the first run.
 * Sign: x grows to the right and y upward ONLY if the module is wired that way;
 * B3 checks, and scan_task_set_stick() assumes positive x = larger angle.
 * B3 (3 Dec): on our module x grows to the right; since 0 deg is on the right,
 * input_task flips it with APP_JOY_X_SIGN (-1) before scan_task_set_stick().
 */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define JOYSTICK_FULL_SCALE 4095   /**< largest raw count (12 bit) */
#define JOYSTICK_SAMPLES       4   /**< conversions averaged per reading and axis */

typedef struct {
    int   gpio_x;
    int   gpio_y;
    float deadzone;      /**< 0..1 of full scale */
} joystick_cfg_t;

typedef struct {
    float x, y;          /**< -1..+1 after centre, dead-zone and rescale */
    int   raw_x, raw_y;  /**< ADC counts, for the bring-up log */
} joystick_state_t;

/** Configure ADC and measure the resting centre (don't touch the stick). */
esp_err_t joystick_init(const joystick_cfg_t *cfg);

/** One reading of both axes (blocks for a few tens of µs per sample).
 *  ESP_ERR_INVALID_STATE before joystick_init(). */
esp_err_t joystick_read(joystick_state_t *out);

/** The resting counts measured by joystick_init() (average of 16 samples),
 *  added 28/11 so bring-up B3 can log the centre it normalises around. */
esp_err_t joystick_centre(int *raw_x, int *raw_y);

/** Pure helper (joystick_calc.c), testable on the laptop: raw ADC counts -> -1..+1.
 *  centre = the resting count measured at start-up, full_scale = the largest count
 *  (4095 at 12 bits). Each side of the centre is scaled on its own, |x| <= deadzone
 *  gives 0 and the rest is rescaled to 0..1; raw outside 0..full_scale is clamped.
 *  Rules in joystick_calc.c. */
float joystick_normalise(int raw, int centre, int full_scale, float deadzone);

#ifdef __cplusplus
}
#endif

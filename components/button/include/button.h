/**
 * @file button.h
 * @brief Debounced push button on one GPIO (to GND, internal pull-up).
 *
 * Design and interface: Joe Gould, drafted with Claude (Anthropic)
 *
 * Polled, not interrupt-driven: the input task calls button_poll() every
 * ~10 ms. A press is reported once on release as SHORT or LONG.
 *
 * Time-based debounce: the raw level must stay the same for debounce_ms before it
 * counts (APP_BUTTON_DEBOUNCE_MS); a LONG press is one held for long_press_ms or
 * more (APP_JOY_LONG_PRESS_MS), measured between the debounced press and release.
 * The logic is button_step() (button_calc.c, pure, host-tested); button_poll()
 * only reads the pin. Known limit: a button already held at boot is read as a
 * press, so releasing it gives one SHORT / LONG event.
 *
 * STATUS in this project: UNTESTED ON HARDWARE (28/11). The logic was run on
 * hardware in MC2; here it is split (button_step) and host-tested, and the
 * first run is bring-up B3 (bringup/03_joystick).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BUTTON_EVT_NONE = 0,
    BUTTON_EVT_SHORT,
    BUTTON_EVT_LONG,
} button_evt_t;

typedef struct {
    int      gpio;
    uint32_t debounce_ms;     /**< e.g. 30 */
    uint32_t long_press_ms;   /**< e.g. 800 */
} button_cfg_t;

typedef struct {
    button_cfg_t cfg;
    bool     stable_pressed;  /**< debounced state */
    bool     last_raw;
    uint32_t last_change_ms;
    uint32_t pressed_at_ms;
} button_t;

/** Configure the GPIO as input with pull-up and reset the state. */
esp_err_t button_init(button_t *b, const button_cfg_t *cfg);

/** The debounce and press-length logic on its own: raw_pressed = the pin read
 *  low. Pure (button_calc.c), so it is host-tested. Returns an event at most
 *  once per press, on release. now_ms may wrap (unsigned arithmetic). */
button_evt_t button_step(button_t *b, bool raw_pressed, uint32_t now_ms);

/** Read the pin and run the debounce. Returns an event at most once per press. */
button_evt_t button_poll(button_t *b, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

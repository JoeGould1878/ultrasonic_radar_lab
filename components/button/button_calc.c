/**
 * @file button_calc.c
 * @brief Button debounce and press length — pure logic (no ESP-IDF code).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design and interface;
 *   the logic is unchanged from button.c as run on hardware in MC2.
 * Credits / sources used: none adapted (time-based debounce: the raw level
 *   must stay the same for debounce_ms before it counts).
 *
 * Pure so host_tests/test_button_calc.c can build it; button.c needs the GPIO
 * driver. See hcsr04_calc.c for the esp_err.h stub.
 */
#include "button.h"

button_evt_t button_step(button_t *b, bool raw, uint32_t now_ms)
{
    if (raw != b->last_raw) {
        b->last_raw = raw;
        b->last_change_ms = now_ms;
        return BUTTON_EVT_NONE;
    }
    if (raw == b->stable_pressed || now_ms - b->last_change_ms < b->cfg.debounce_ms) {
        return BUTTON_EVT_NONE;
    }

    b->stable_pressed = raw;
    if (raw) {
        b->pressed_at_ms = now_ms;
        return BUTTON_EVT_NONE;
    }
    /* released: report once, by how long it was held */
    return (now_ms - b->pressed_at_ms >= b->cfg.long_press_ms) ? BUTTON_EVT_LONG : BUTTON_EVT_SHORT;
}

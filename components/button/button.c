/**
 * @file button.c
 * @brief Debounced button — implementation.
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design and interface;
 *   reviewed and tested on hardware by Joe Gould (MC2)
 * STATUS here: untested on hardware in this project (28/11). The debounce logic
 *   moved unchanged into button_step() (button_calc.c, host-tested); this file
 *   only sets up the pin and reads it.
 * Credits / sources used: none adapted (time-based debounce: the raw level
 *   must stay the same for debounce_ms before it counts).
 */
#include "button.h"
#include "driver/gpio.h"
#include "esp_check.h"

static const char *TAG = "button";

esp_err_t button_init(button_t *b, const button_cfg_t *cfg)
{
    ESP_RETURN_ON_FALSE(b && cfg, ESP_ERR_INVALID_ARG, TAG, "null arg");
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << cfg->gpio,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&io), TAG, "gpio_config %d", cfg->gpio);
    b->cfg = *cfg;
    b->stable_pressed = false;
    b->last_raw = false;
    b->last_change_ms = 0;
    b->pressed_at_ms = 0;
    return ESP_OK;
}

button_evt_t button_poll(button_t *b, uint32_t now_ms)
{
    return button_step(b, gpio_get_level(b->cfg.gpio) == 0, now_ms);   /* pressed = pulled to GND */
}

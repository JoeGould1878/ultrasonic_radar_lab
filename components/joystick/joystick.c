/**
 * @file joystick.c
 * @brief Joystick driver: two pots on ADC1 (oneshot), centre measured at start.
 *
 * STATUS: UNTESTED ON HARDWARE (28/11, kit not here yet). Builds clean; first
 * real run is bring-up B3 (bringup/03_joystick).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: ESP-IDF v6.1 ADC oneshot driver (esp_adc/adc_oneshot.h);
 *   no code copied. The maths is joystick_normalise() in joystick_calc.c.
 *
 * Choices:
 *  - Pins come from the GPIO numbers through adc_oneshot_io_to_channel(), so a
 *    pin change in app_config.h needs no change here. Both must be on ADC1.
 *  - 12 bit, ADC_ATTEN_DB_12: full scale ~3.1 V on the ESP32-S3, enough for a
 *    pot on the 3.3 V rail. No calibration (adc_cali): the maths only needs
 *    ratios to the measured centre, not volts.
 *  - Each reading averages JOYSTICK_SAMPLES conversions to take the worst noise
 *    off the dead zone edge; the centre averages 16.
 */
#include "joystick.h"

#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"

#define CENTRE_SAMPLES 16

static const char *TAG = "joystick";

static adc_oneshot_unit_handle_t s_adc;
static adc_channel_t s_chan_x, s_chan_y;
static int s_centre_x, s_centre_y;
static float s_deadzone;
static bool s_ready;

static esp_err_t sample(adc_channel_t ch, int n, int *avg)
{
    int sum = 0;
    for (int i = 0; i < n; i++) {
        int raw = 0;
        esp_err_t err = adc_oneshot_read(s_adc, ch, &raw);
        if (err != ESP_OK) {
            return err;
        }
        sum += raw;
    }
    *avg = (sum + n / 2) / n;
    return ESP_OK;
}

static esp_err_t channel_of(int gpio, adc_channel_t *ch)
{
    adc_unit_t unit;
    esp_err_t err = adc_oneshot_io_to_channel(gpio, &unit, ch);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "GPIO %d is not an ADC pin", gpio);
        return err;
    }
    if (unit != ADC_UNIT_1) {
        ESP_LOGE(TAG, "GPIO %d is on ADC2 (shared with Wi-Fi): use an ADC1 pin", gpio);
        return ESP_ERR_INVALID_ARG;
    }
    return ESP_OK;
}

esp_err_t joystick_init(const joystick_cfg_t *cfg)
{
    if (cfg == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = channel_of(cfg->gpio_x, &s_chan_x);
    if (err == ESP_OK) {
        err = channel_of(cfg->gpio_y, &s_chan_y);
    }
    if (err != ESP_OK) {
        return err;
    }
    const adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1, .ulp_mode = ADC_ULP_MODE_DISABLE};
    err = adc_oneshot_new_unit(&unit, &s_adc);
    if (err != ESP_OK) {
        return err;
    }
    const adc_oneshot_chan_cfg_t ch = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    err = adc_oneshot_config_channel(s_adc, s_chan_x, &ch);
    if (err == ESP_OK) {
        err = adc_oneshot_config_channel(s_adc, s_chan_y, &ch);
    }
    if (err == ESP_OK) {
        err = sample(s_chan_x, CENTRE_SAMPLES, &s_centre_x);
    }
    if (err == ESP_OK) {
        err = sample(s_chan_y, CENTRE_SAMPLES, &s_centre_y);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ADC setup: %s", esp_err_to_name(err));
        return err;
    }
    s_deadzone = cfg->deadzone;
    s_ready = true;
    ESP_LOGI(TAG, "centre x=%d y=%d (counts of %d)", s_centre_x, s_centre_y, JOYSTICK_FULL_SCALE);
    return ESP_OK;
}

esp_err_t joystick_read(joystick_state_t *out)
{
    if (out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = sample(s_chan_x, JOYSTICK_SAMPLES, &out->raw_x);
    if (err == ESP_OK) {
        err = sample(s_chan_y, JOYSTICK_SAMPLES, &out->raw_y);
    }
    if (err != ESP_OK) {
        return err;
    }
    out->x = joystick_normalise(out->raw_x, s_centre_x, JOYSTICK_FULL_SCALE, s_deadzone);
    out->y = joystick_normalise(out->raw_y, s_centre_y, JOYSTICK_FULL_SCALE, s_deadzone);
    return ESP_OK;
}

esp_err_t joystick_centre(int *raw_x, int *raw_y)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    if (raw_x) {
        *raw_x = s_centre_x;
    }
    if (raw_y) {
        *raw_y = s_centre_y;
    }
    return ESP_OK;
}

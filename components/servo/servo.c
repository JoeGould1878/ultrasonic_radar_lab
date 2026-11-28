/**
 * @file servo.c
 * @brief Servo driver (SG90 on LEDC PWM, 50 Hz, 14-bit duty).
 *
 * STATUS: UNTESTED ON HARDWARE (28/11, kit not here yet). Builds clean; first
 * real run is bring-up B1 (bringup/01_servo).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: ESP-IDF v6.1 LEDC driver API (driver/ledc.h); no code copied.
 *
 * Choices:
 *  - LEDC low-speed mode, timer 0, channel 0 (the only mode on the ESP32-S3),
 *    LEDC_AUTO_CLK. 50 Hz x 2^14 = 819 kHz is well inside what the divider can do.
 *    14 bits: 1.22 µs per count, 0.1° of horn travel is ~1 µs, so the duty
 *    resolution is not what limits the angle accuracy (the SG90's deadband is).
 *  - After init the duty is 0 (output held low): no pulses, the servo is limp
 *    until the first servo_set_deg(), so power-up does not slam it somewhere.
 *  - servo_release(): ledc_stop(idle level 0) stops the pulses and holds the pin
 *    low. servo_set_deg() / servo_set_us() use ledc_set_duty() + ledc_update_duty(),
 *    and ledc_update_duty() re-enables the output (checked in ESP-IDF v6.1
 *    ledc.c: _ledc_update_duty() sets sig_out_en), so resuming needs no extra call.
 *  - Not thread-safe (ledc_set_duty / update_duty): only scan_task calls it (D-OWN);
 *    bring-up projects call it from one task.
 */
#include "servo.h"

#include <math.h>
#include "driver/ledc.h"
#include "esp_log.h"

#define SERVO_MODE     LEDC_LOW_SPEED_MODE
#define SERVO_TIMER    LEDC_TIMER_0
#define SERVO_CHANNEL  LEDC_CHANNEL_0
#define SERVO_FREQ_HZ  50
#define SERVO_BITS     LEDC_TIMER_14_BIT

static const char *TAG = "servo";
static servo_cfg_t s_cfg;
static bool s_ready;

esp_err_t servo_init(const servo_cfg_t *cfg)
{
    if (cfg == NULL || cfg->min_us < SERVO_RAW_MIN_US || cfg->max_us > SERVO_RAW_MAX_US ||
        cfg->min_us == cfg->max_us) {
        return ESP_ERR_INVALID_ARG;
    }
    const ledc_timer_config_t timer = {
        .speed_mode = SERVO_MODE,
        .duty_resolution = SERVO_BITS,
        .timer_num = SERVO_TIMER,
        .freq_hz = SERVO_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t err = ledc_timer_config(&timer);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_timer_config: %s", esp_err_to_name(err));
        return err;
    }
    const ledc_channel_config_t ch = {
        .gpio_num = cfg->gpio,
        .speed_mode = SERVO_MODE,
        .channel = SERVO_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = SERVO_TIMER,
        .duty = 0,
        .hpoint = 0,
    };
    err = ledc_channel_config(&ch);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc_channel_config: %s", esp_err_to_name(err));
        return err;
    }
    s_cfg = *cfg;
    s_ready = true;
    return ESP_OK;
}

static esp_err_t set_us(int us)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = ledc_set_duty(SERVO_MODE, SERVO_CHANNEL, servo_us_to_duty(us));
    if (err != ESP_OK) {
        return err;
    }
    return ledc_update_duty(SERVO_MODE, SERVO_CHANNEL);   /* also re-enables the output after servo_release() */
}

esp_err_t servo_set_deg(float deg)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    return set_us(servo_deg_to_us(&s_cfg, deg));
}

esp_err_t servo_set_us(int us)
{
    if (us < SERVO_RAW_MIN_US || us > SERVO_RAW_MAX_US) {
        return ESP_ERR_INVALID_ARG;
    }
    return set_us(us);
}

esp_err_t servo_release(void)
{
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    return ledc_stop(SERVO_MODE, SERVO_CHANNEL, 0);
}

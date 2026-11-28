/**
 * @file hcsr04.c
 * @brief Ultrasonic driver: GPIO interrupt on both ECHO edges + esp_timer
 *        timestamps (D-ECHO). The rules are in hcsr04.h.
 *
 * STATUS: UNTESTED ON HARDWARE (28/11, kit not here yet). Builds clean; first
 * real run is bring-up B2 (bringup/02_hcsr04).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: ESP-IDF v6.1 GPIO ISR service, esp_timer and FreeRTOS
 * task notifications; HC-SR04 datasheet for the timing; no code copied.
 *
 * Choices:
 *  - The ISR (IRAM) does only this: read the level, take an esp_timer_get_time()
 *    timestamp, store it, and on the falling edge give the task one notification.
 *    No logging, no float, no heap. It is IRAM-safe except gpio_get_level(), which
 *    lives in flash (CONFIG_GPIO_CTRL_FUNC_IN_IRAM is off): fine while nothing
 *    disables the flash cache (no flash writes in this firmware).
 *  - The three timestamps are 64-bit and the ISR can fire while the task reads
 *    them, so both sides take one spinlock for a few instructions.
 *  - Judging uses the ISR timestamps only, never the time the task woke up, so
 *    the RTOS tick (10 ms at 100 Hz) does not matter: the wait is rounded UP to
 *    ticks and the result is computed from the timestamps afterwards.
 *  - ECHO gets the internal pull-down, so an unplugged sensor reads low (never
 *    rises -> FAILED) instead of floating; 45 kOhm in parallel with the 2 kOhm
 *    of the divider changes nothing.
 */
#include "hcsr04.h"

#include <stdbool.h>
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "hcsr04";

static hcsr04_cfg_t s_cfg;
static bool s_ready;
static TaskHandle_t s_waiter;

/* Written by the ISR, read by hcsr04_ping() under s_mux. */
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static int64_t s_rise_us, s_fall_us;
static bool s_have_rise, s_have_fall;

static void IRAM_ATTR echo_isr(void *arg)
{
    (void)arg;
    const int level = gpio_get_level((gpio_num_t)s_cfg.echo_gpio);
    const int64_t now = esp_timer_get_time();
    BaseType_t woken = pdFALSE;
    portENTER_CRITICAL_ISR(&s_mux);
    if (level) {
        if (!s_have_rise) {
            s_rise_us = now;
            s_have_rise = true;
        }
    } else if (s_have_rise && !s_have_fall) {
        s_fall_us = now;
        s_have_fall = true;
        if (s_waiter != NULL) {
            vTaskNotifyGiveFromISR(s_waiter, &woken);
        }
    }
    portEXIT_CRITICAL_ISR(&s_mux);
    if (woken) {
        portYIELD_FROM_ISR();
    }
}

esp_err_t hcsr04_init(const hcsr04_cfg_t *cfg)
{
    if (cfg == NULL || cfg->timeout_us == 0 || !(cfg->max_cm > cfg->min_cm)) {
        return ESP_ERR_INVALID_ARG;
    }
    s_cfg = *cfg;

    const gpio_config_t trig = {
        .pin_bit_mask = 1ULL << cfg->trig_gpio,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&trig);
    if (err != ESP_OK) {
        return err;
    }
    gpio_set_level((gpio_num_t)cfg->trig_gpio, 0);

    const gpio_config_t echo = {
        .pin_bit_mask = 1ULL << cfg->echo_gpio,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    err = gpio_config(&echo);
    if (err != ESP_OK) {
        return err;
    }
    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {   /* INVALID_STATE: already installed */
        ESP_LOGE(TAG, "gpio_install_isr_service: %s", esp_err_to_name(err));
        return err;
    }
    err = gpio_isr_handler_add((gpio_num_t)cfg->echo_gpio, echo_isr, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_isr_handler_add: %s", esp_err_to_name(err));
        return err;
    }
    s_ready = true;
    return ESP_OK;
}

static void clear_edges(void)
{
    portENTER_CRITICAL(&s_mux);
    s_have_rise = s_have_fall = false;
    s_rise_us = s_fall_us = 0;
    portEXIT_CRITICAL(&s_mux);
}

/* Wait for the falling-edge notification, at most us microseconds rounded up to ticks. */
static void wait_fall(uint32_t us)
{
    const TickType_t ticks = pdMS_TO_TICKS((us + 999U) / 1000U) + 1;
    (void)ulTaskNotifyTake(pdTRUE, ticks);
}

esp_err_t hcsr04_ping(hcsr04_result_t *out)
{
    if (out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!s_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    out->status = READING_FAILED;
    out->echo_us = 0;
    out->dist_cm = 0.0f;
    const gpio_num_t trig = (gpio_num_t)s_cfg.trig_gpio;
    const gpio_num_t echo = (gpio_num_t)s_cfg.echo_gpio;

    s_waiter = xTaskGetCurrentTaskHandle();
    (void)ulTaskNotifyTake(pdTRUE, 0);                 /* drop a stale notification */

    /* Rule 1: ECHO already high = the previous no-target pulse still running, or stuck.
     * Mark a rise as already seen so the ISR, which only reports a falling edge after a
     * rise, notifies us when it ends. If the pin falls before we wait, the notification
     * is already pending (or the second level check below sees it low): no lost wake-up. */
    if (gpio_get_level(echo)) {
        clear_edges();
        portENTER_CRITICAL(&s_mux);
        s_have_rise = true;                            /* treat it as already risen */
        s_rise_us = esp_timer_get_time();
        portEXIT_CRITICAL(&s_mux);
        if (gpio_get_level(echo)) {                    /* still high: wait for its fall */
            wait_fall(HCSR04_BUSY_WAIT_US);
        }
        if (gpio_get_level(echo)) {
            s_waiter = NULL;
            return ESP_OK;                             /* stuck high: FAILED, no TRIG sent */
        }
    }

    /* Rule 2: the 10 us TRIG pulse (the only busy wait). */
    clear_edges();
    (void)ulTaskNotifyTake(pdTRUE, 0);
    gpio_set_level(trig, 1);
    esp_rom_delay_us(10);
    gpio_set_level(trig, 0);
    const int64_t trig_end_us = esp_timer_get_time();

    /* The echo falls, or we give up a little after the longest pulse we accept. */
    wait_fall(s_cfg.timeout_us + HCSR04_RISE_TIMEOUT_US);

    portENTER_CRITICAL(&s_mux);
    const bool have_rise = s_have_rise, have_fall = s_have_fall;
    const int64_t rise = s_rise_us, fall = s_fall_us;
    portEXIT_CRITICAL(&s_mux);
    s_waiter = NULL;

    if (!have_rise || (rise - trig_end_us) > HCSR04_RISE_TIMEOUT_US) {
        out->status = READING_FAILED;                  /* rule 3: never started */
        return ESP_OK;
    }
    if (!have_fall) {
        out->status = READING_NO_ECHO;                 /* rule 4: still high after timeout_us */
        return ESP_OK;
    }
    const int64_t width = fall - rise;
    out->echo_us = (uint32_t)(width < 0 ? 0 : width);
    if (width > (int64_t)s_cfg.timeout_us) {
        out->status = READING_NO_ECHO;                 /* rule 4: ended too late */
        return ESP_OK;
    }
    out->dist_cm = hcsr04_echo_to_cm(out->echo_us, s_cfg.temp_c);   /* rule 5 */
    out->status = hcsr04_range_status(out->dist_cm, s_cfg.min_cm, s_cfg.max_cm);
    if (out->status != READING_OK) {
        out->dist_cm = 0.0f;
    }
    return ESP_OK;
}

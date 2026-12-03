/**
 * @file input_task.c
 * @brief Joystick + push switch -> mode events and the stick x for scan_task
 *        (I8). UNTESTED ON HARDWARE (28/11, kit not here yet): built only.
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none.
 *
 * Follows docs/diagrams/flow-input-task.svg box for box ("[...]" = the box).
 * D-OWN: touches only joystick and button; reaches scan_task only through
 * scan_task_post_event() and scan_task_set_stick(); never calls mode_fsm or
 * serial_out. The debounce / SHORT / LONG logic is button_step() (host-tested).
 *
 * Choices the chart leaves to the code:
 *  - joystick_init() runs in main.c (start-up order); button_init() here, since
 *    the button state belongs to this task.
 *  - joystick_read() failing (only before joystick_init succeeded) gives x = 0,
 *    so a broken joystick holds the servo instead of moving it.
 *  - now_ms = esp_timer_get_time() / 1000, the same clock as scan_task.
 */
#include "input_task.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "app_config.h"
#include "button.h"
#include "joystick.h"
#include "scan_task.h"

static const char *TAG = "input";

static button_t s_btn;
static bool s_started;

static void input_task(void *arg)
{
    (void)arg;
    for (;;) {                                           /* connector A */
        joystick_state_t js = {0};
        if (joystick_read(&js) != ESP_OK) {              /* [joystick_read(&js)] */
            js.x = 0.0f;
        }
        const uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000);
        const button_evt_t evt = button_poll(&s_btn, now_ms);   /* [evt = button_poll] */
        if (evt == BUTTON_EVT_SHORT) {                   /* [evt == BUTTON_EVT_SHORT?] */
            scan_task_post_event(MODE_EVT_NEXT);
        } else if (evt == BUTTON_EVT_LONG) {             /* [evt == BUTTON_EVT_LONG?] */
            scan_task_post_event(MODE_EVT_PAUSE_TOGGLE);
        }
        scan_task_set_stick(APP_JOY_X_SIGN * js.x);      /* [scan_task_set_stick(APP_JOY_X_SIGN * js.x)] */
        vTaskDelay(pdMS_TO_TICKS(APP_INPUT_POLL_MS));    /* [vTaskDelay(APP_INPUT_POLL_MS)] */
    }
}

esp_err_t input_task_start(void)
{
    if (s_started) {
        return ESP_ERR_INVALID_STATE;
    }
    const button_cfg_t bcfg = {
        .gpio = APP_PIN_JOY_SW,
        .debounce_ms = APP_BUTTON_DEBOUNCE_MS,
        .long_press_ms = APP_JOY_LONG_PRESS_MS,
    };
    esp_err_t err = button_init(&s_btn, &bcfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "button_init: %s", esp_err_to_name(err));
        return err;
    }
    if (xTaskCreatePinnedToCore(input_task, "input_task", APP_INPUT_TASK_STACK, NULL,
                                APP_INPUT_TASK_PRIO, NULL, APP_INPUT_TASK_CORE) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    s_started = true;
    return ESP_OK;
}

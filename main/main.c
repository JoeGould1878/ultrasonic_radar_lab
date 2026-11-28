/**
 * @file main.c
 * @brief Start-up order only (I10). UNTESTED ON HARDWARE (28/11, kit not here
 *        yet): built only.
 *
 * Design: Joe Gould, drafted with Claude (Anthropic)
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none.
 *
 * Order (PLAN.md I10, block-firmware diagram):
 *   1. servo_init -> park at APP_SERVO_PARK_DEG  (servo moves first, so power
 *   2. hcsr04_init                                  dips happen before the sensor starts)
 *   3. joystick_init (stick at rest -> centre measured)
 *   4. scan_task_start (owns mode_fsm and serial_out, D-OWN; it sends the
 *      start-up M line itself), then input_task_start (posts events to
 *      scan_task, so the queue must exist first).
 *
 * A driver that fails to start is logged and start-up carries on: a dead sensor
 * then shows as FAILED readings and the FAULT flag on the viewer (I10, T-FAULT)
 * instead of a board that silently reboots; a dead joystick gives x = 0. Only a
 * task that cannot be created stops the program (nothing works without it).
 * main.c never calls serial_out (D-OWN, Joe 28/11).
 */
#include "esp_err.h"
#include "esp_log.h"

#include "app_config.h"
#include "hcsr04.h"
#include "input_task.h"
#include "joystick.h"
#include "scan_task.h"
#include "servo.h"

static const char *TAG = "radar";

static void check(const char *what, esp_err_t err)
{
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "%s failed: %s (carrying on; see main.c)", what, esp_err_to_name(err));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "start-up (untested on hardware)");

    const servo_cfg_t servo_cfg = {
        .gpio = APP_PIN_SERVO,
        .min_us = APP_SERVO_MIN_US,
        .max_us = APP_SERVO_MAX_US,
    };
    check("servo_init", servo_init(&servo_cfg));
    check("servo park", servo_set_deg(APP_SERVO_PARK_DEG));

    const hcsr04_cfg_t us_cfg = {
        .trig_gpio = APP_PIN_US_TRIG,
        .echo_gpio = APP_PIN_US_ECHO,
        .timeout_us = APP_US_TIMEOUT_US,
        .temp_c = APP_US_TEMP_C,
        .min_cm = APP_US_MIN_RANGE_CM,
        .max_cm = APP_US_MAX_RANGE_CM,
    };
    check("hcsr04_init", hcsr04_init(&us_cfg));

    const joystick_cfg_t joy_cfg = {
        .gpio_x = APP_PIN_JOY_X,
        .gpio_y = APP_PIN_JOY_Y,
        .deadzone = APP_JOY_DEADZONE,
    };
    check("joystick_init", joystick_init(&joy_cfg));

    ESP_ERROR_CHECK(scan_task_start());
    ESP_ERROR_CHECK(input_task_start());
    ESP_LOGI(TAG, "scan_task and input_task running");
}

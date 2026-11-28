/**
 * @file servo_main.c
 * @brief Bring-up B1: servo. Slow sweep, pulse <-> angle calibration against a
 *        protractor, and a marked 2 deg step for timing it on video.
 *
 * STATUS: UNTESTED ON HARDWARE (28/11, kit not here yet). See README.md.
 * Implementation: Claude (Anthropic), for Joe Gould. Credits: none adapted.
 *
 * The servo stays limp (no pulses) until the first command, so power-up cannot
 * slam it into an end-stop. Commands (type a line + Enter in `idf.py monitor`):
 *   sweep        0 -> 180 -> 0 in 1 deg steps every SWEEP_STEP_MS, one S line per step
 *   a <deg>      servo_set_deg(deg)      (uses the CURRENT APP_SERVO_MIN/MAX_US)
 *   u <us>       raw pulse width, SERVO_RAW_MIN_US..SERVO_RAW_MAX_US (400..2700)
 *   + / -        raw pulse +10 / -10 us from the last one;  . / ,  = +1 / -1 us
 *   mark0        note the current pulse as "0 deg" (protractor says 0)
 *   mark180      note the current pulse as "180 deg"; prints the two APP_ values
 *   t <deg>      timed 2 deg step: 5 x (deg -> deg+2 -> deg), LED on during each move
 *   r            servo_release(): stop the pulses (the horn goes limp)
 *   h            help
 */
#include <stdio.h>
#include <stdlib.h>
#include "app_config.h"
#include "bringup_io.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "servo.h"

#define SWEEP_STEP_MS 50     /* 1 deg per 50 ms = 9 s for 0 -> 180 */
#define LED_GPIO       2     /* on-board LED (CLAUDE: not used by the radar): the video marker */
#define LED_MOVE_MS  300
#define T_SETTLE_MS 1000

static int s_us = -1;        /* last raw pulse commanded, -1 = none yet */
static int s_mark0 = -1, s_mark180 = -1;

static void report(const char *what, float deg, int us)
{
    printf("%s,%lu,%.1f,%d\n", what, (unsigned long)bringup_ms(), (double)deg, us);
}

static void go_deg(float deg)
{
    int us = servo_deg_to_us(&(servo_cfg_t){.gpio = APP_PIN_SERVO, .min_us = APP_SERVO_MIN_US,
                                            .max_us = APP_SERVO_MAX_US}, deg);
    esp_err_t e = servo_set_deg(deg);
    s_us = us;
    if (e != ESP_OK) {
        printf("# servo_set_deg failed: %s\n", esp_err_to_name(e));
    }
    report("A", deg, us);
}

static void go_us(int us)
{
    esp_err_t e = servo_set_us(us);
    if (e != ESP_OK) {
        printf("# servo_set_us(%d) refused: %s (allowed %d..%d)\n", us, esp_err_to_name(e),
               SERVO_RAW_MIN_US, SERVO_RAW_MAX_US);
        return;
    }
    s_us = us;
    report("U", -1.0f, us);
}

static void sweep(void)
{
    printf("# sweep 0 -> 180 -> 0, %d ms per degree; S,t_ms,deg,us\n", SWEEP_STEP_MS);
    for (int k = 0; k <= 360; k++) {
        const int deg = (k <= 180) ? k : 360 - k;
        go_deg((float)deg);
        vTaskDelay(pdMS_TO_TICKS(SWEEP_STEP_MS));
    }
    printf("# sweep done, holding 0 deg\n");
}

static void timed_step(float deg)
{
    printf("# timed step: %.1f -> %.1f -> %.1f, 5 times. LED (GPIO %d) is ON from the command until %d ms later.\n"
           "# Film the horn and the LED (240 fps): time from LED on to the horn stopping = step + settle.\n"
           "# T,t_us,from_deg,to_deg   (t_us = esp_timer at the command)\n",
           (double)deg, (double)deg + 2.0, (double)deg, LED_GPIO, LED_MOVE_MS);
    go_deg(deg);
    vTaskDelay(pdMS_TO_TICKS(T_SETTLE_MS));
    for (int i = 0; i < 10; i++) {
        const float from = (i % 2 == 0) ? deg : deg + 2.0f;
        const float to = (i % 2 == 0) ? deg + 2.0f : deg;
        gpio_set_level(LED_GPIO, 1);
        printf("T,%lld,%.1f,%.1f\n", (long long)esp_timer_get_time(), (double)from, (double)to);
        servo_set_deg(to);
        vTaskDelay(pdMS_TO_TICKS(LED_MOVE_MS));
        gpio_set_level(LED_GPIO, 0);
        vTaskDelay(pdMS_TO_TICKS(T_SETTLE_MS - LED_MOVE_MS));
    }
    printf("# timed step done\n");
}

static void help(void)
{
    printf("# commands: sweep | a <deg> | u <us> | + - . , | mark0 | mark180 | t <deg> | r | h\n"
           "# lines: A,t_ms,deg,us (angle) U,t_ms,-1.0,us (raw) S,... (sweep) T,t_us,from,to (timed step)\n");
}

static void handle(const char *line)
{
    float f;
    int i;
    if (strcmp(line, "sweep") == 0) {
        sweep();
    } else if (sscanf(line, "a %f", &f) == 1) {
        go_deg(f);
    } else if (sscanf(line, "u %d", &i) == 1) {
        go_us(i);
    } else if (strcmp(line, "+") == 0 || strcmp(line, "-") == 0 || strcmp(line, ".") == 0 || strcmp(line, ",") == 0) {
        const int step = (line[0] == '+' || line[0] == '-') ? 10 : 1;
        const int sign = (line[0] == '+' || line[0] == '.') ? 1 : -1;
        go_us((s_us < 0 ? 1500 : s_us) + sign * step);
    } else if (strcmp(line, "mark0") == 0 || strcmp(line, "mark180") == 0) {
        if (s_us < 0) {
            printf("# no pulse commanded yet\n");
            return;
        }
        if (line[4] == '0') {
            s_mark0 = s_us;
        } else {
            s_mark180 = s_us;
        }
        printf("# MARK %s deg = %d us\n", line[4] == '0' ? "0" : "180", s_us);
        if (s_mark0 >= 0 && s_mark180 >= 0) {
            printf("# CALIBRATION: APP_SERVO_MIN_US %d, APP_SERVO_MAX_US %d  (now in app_config.h: %d, %d)\n",
                   s_mark0, s_mark180, APP_SERVO_MIN_US, APP_SERVO_MAX_US);
        }
    } else if (sscanf(line, "t %f", &f) == 1) {
        timed_step(f);
    } else if (strcmp(line, "r") == 0) {
        printf("# servo_release: %s\n", esp_err_to_name(servo_release()));
    } else if (line[0] != '\0') {
        help();
    }
}

void app_main(void)
{
    bringup_banner("B1 servo", "pulse <-> angle, step time");
    printf("# GPIO %d, APP_SERVO_MIN_US %d, APP_SERVO_MAX_US %d, 50 Hz LEDC 14-bit\n", APP_PIN_SERVO,
           APP_SERVO_MIN_US, APP_SERVO_MAX_US);
    const gpio_config_t led = {.pin_bit_mask = 1ULL << LED_GPIO, .mode = GPIO_MODE_OUTPUT};
    gpio_config(&led);
    gpio_set_level(LED_GPIO, 0);

    const servo_cfg_t cfg = {.gpio = APP_PIN_SERVO, .min_us = APP_SERVO_MIN_US, .max_us = APP_SERVO_MAX_US};
    const esp_err_t e = servo_init(&cfg);
    if (e != ESP_OK) {
        printf("# servo_init FAILED: %s\n", esp_err_to_name(e));
        return;
    }
    printf("# servo ready, NO pulses yet (limp). Type h for the commands.\n");
    help();

    char line[64];
    for (;;) {
        if (bringup_line_poll(line, sizeof line)) {
            handle(line);
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

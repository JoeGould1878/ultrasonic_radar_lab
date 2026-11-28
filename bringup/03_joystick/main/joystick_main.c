/**
 * @file joystick_main.c
 * @brief Bring-up B3: joystick. Raw counts, normalised x / y, the press switch
 *        (every raw edge, so bounce is visible) and SHORT / LONG events.
 *
 * STATUS: UNTESTED ON HARDWARE (28/11, kit not here yet). See README.md.
 * Implementation: Claude (Anthropic), for Joe Gould. Credits: none adapted.
 *
 * Lines:
 *   J,<t_ms>,<raw_x>,<raw_y>,<x>,<y>      every 50 ms (x, y: -1..+1, 3 decimals)
 *   R,<t_us>,<level>                      every raw change of the switch pin (0 = pressed),
 *                                         read every 1 ms: bounce shows as several R lines
 *   B,<t_ms>,DOWN|UP|SHORT|LONG           debounced press / release; SHORT / LONG on release
 *   S,<t_ms>,<minx>,<maxx>,<miny>,<maxy>  running min / max of the raw counts, once a second
 *   # ...                                 centre, summaries
 * Commands (a line + Enter in `idf.py monitor`):
 *   r   reset the running min / max (then push the stick to each corner and read S)
 *   d   centre drift: 200 readings (10 s) at rest; prints min / max / mean per axis
 *   c   print the centre measured at start-up
 *   h   help
 * Keep the stick at rest during power-up: the centre is measured then.
 */
#include <stdio.h>
#include "app_config.h"
#include "bringup_io.h"
#include "button.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "joystick.h"

#define PRINT_MS 50
#define DRIFT_N 200

static int s_minx, s_maxx, s_miny, s_maxy;

static void reset_minmax(void)
{
    s_minx = s_miny = 1 << 20;
    s_maxx = s_maxy = -1;
}

static void centre(void)
{
    int cx, cy;
    if (joystick_centre(&cx, &cy) == ESP_OK) {
        printf("# centre at start-up: x %d, y %d (of %d); half-scale would be %d\n", cx, cy,
               JOYSTICK_FULL_SCALE, JOYSTICK_FULL_SCALE / 2);
    }
}

static void drift(void)
{
    printf("# drift: keep the stick at rest, %d readings every %d ms\n", DRIFT_N, PRINT_MS);
    int lx = 1 << 20, hx = -1, ly = 1 << 20, hy = -1;
    long sx = 0, sy = 0;
    for (int i = 0; i < DRIFT_N; i++) {
        joystick_state_t js;
        if (joystick_read(&js) != ESP_OK) {
            printf("# joystick_read failed\n");
            return;
        }
        lx = js.raw_x < lx ? js.raw_x : lx;
        hx = js.raw_x > hx ? js.raw_x : hx;
        ly = js.raw_y < ly ? js.raw_y : ly;
        hy = js.raw_y > hy ? js.raw_y : hy;
        sx += js.raw_x;
        sy += js.raw_y;
        vTaskDelay(pdMS_TO_TICKS(PRINT_MS));
    }
    printf("# DRIFT x: min %d max %d mean %.1f (spread %d counts); y: min %d max %d mean %.1f (spread %d counts)\n",
           lx, hx, (double)sx / DRIFT_N, hx - lx, ly, hy, (double)sy / DRIFT_N, hy - ly);
    printf("# the dead zone (APP_JOY_DEADZONE %.2f = about %d counts either side) should be wider than this spread\n",
           (double)APP_JOY_DEADZONE, (int)(APP_JOY_DEADZONE * JOYSTICK_FULL_SCALE / 2));
}

static void help(void)
{
    printf("# commands: r (reset min/max) | d (centre drift, 10 s) | c (centre) | h\n"
           "# lines: J,t_ms,raw_x,raw_y,x,y  R,t_us,level (raw switch edges)  B,t_ms,DOWN|UP|SHORT|LONG  S,t_ms,minx,maxx,miny,maxy\n"
           "# GPIO X %d, Y %d, SW %d; dead zone %.2f; long press %d ms; debounce %d ms\n", APP_PIN_JOY_X,
           APP_PIN_JOY_Y, APP_PIN_JOY_SW, (double)APP_JOY_DEADZONE, APP_JOY_LONG_PRESS_MS, APP_BUTTON_DEBOUNCE_MS);
}

void app_main(void)
{
    bringup_banner("B3 joystick", "raw counts, dead zone, switch");
    const joystick_cfg_t jcfg = {.gpio_x = APP_PIN_JOY_X, .gpio_y = APP_PIN_JOY_Y, .deadzone = APP_JOY_DEADZONE};
    esp_err_t e = joystick_init(&jcfg);
    if (e != ESP_OK) {
        printf("# joystick_init FAILED: %s\n", esp_err_to_name(e));
        return;
    }
    button_t btn;
    const button_cfg_t bcfg = {.gpio = APP_PIN_JOY_SW, .debounce_ms = APP_BUTTON_DEBOUNCE_MS,
                               .long_press_ms = APP_JOY_LONG_PRESS_MS};
    e = button_init(&btn, &bcfg);
    if (e != ESP_OK) {
        printf("# button_init FAILED: %s\n", esp_err_to_name(e));
        return;
    }
    reset_minmax();
    centre();
    help();

    int last_level = gpio_get_level(APP_PIN_JOY_SW);
    bool last_stable = false;
    uint32_t next_print = bringup_ms(), next_minmax = bringup_ms() + 1000;
    char line[64];
    for (;;) {
        const uint32_t now = bringup_ms();

        const int level = gpio_get_level(APP_PIN_JOY_SW);          /* every raw edge, bounce included */
        if (level != last_level) {
            printf("R,%lld,%d\n", (long long)esp_timer_get_time(), level);
            last_level = level;
        }
        static uint32_t last_poll;                                  /* the button logic runs at ~APP_INPUT_POLL_MS */
        if (now - last_poll >= APP_INPUT_POLL_MS) {
            last_poll = now;
            const button_evt_t ev = button_poll(&btn, now);
            if (btn.stable_pressed != last_stable) {
                last_stable = btn.stable_pressed;
                printf("B,%lu,%s\n", (unsigned long)now, last_stable ? "DOWN" : "UP");
            }
            if (ev != BUTTON_EVT_NONE) {
                printf("B,%lu,%s\n", (unsigned long)now, ev == BUTTON_EVT_LONG ? "LONG" : "SHORT");
            }
        }
        if (now >= next_print) {
            next_print = now + PRINT_MS;
            joystick_state_t js;
            if (joystick_read(&js) == ESP_OK) {
                printf("J,%lu,%d,%d,%.3f,%.3f\n", (unsigned long)now, js.raw_x, js.raw_y, (double)js.x, (double)js.y);
                s_minx = js.raw_x < s_minx ? js.raw_x : s_minx;
                s_maxx = js.raw_x > s_maxx ? js.raw_x : s_maxx;
                s_miny = js.raw_y < s_miny ? js.raw_y : s_miny;
                s_maxy = js.raw_y > s_maxy ? js.raw_y : s_maxy;
            } else {
                printf("# joystick_read failed\n");
            }
        }
        if (now >= next_minmax) {
            next_minmax = now + 1000;
            printf("S,%lu,%d,%d,%d,%d\n", (unsigned long)now, s_minx, s_maxx, s_miny, s_maxy);
        }
        if (bringup_line_poll(line, sizeof line)) {
            if (line[0] == 'r') {
                reset_minmax();
                printf("# min / max reset\n");
            } else if (line[0] == 'd') {
                drift();
            } else if (line[0] == 'c') {
                centre();
            } else {
                help();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

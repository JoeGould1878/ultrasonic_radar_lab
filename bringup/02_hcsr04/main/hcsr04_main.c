/**
 * @file hcsr04_main.c
 * @brief Bring-up B2: HC-SR04. Pings at a fixed spot every APP_US_PING_GAP_MS and
 *        prints echo_us, cm and status; 10 labelled pings per tape distance.
 *
 * STATUS: UNTESTED ON HARDWARE (28/11, kit not here yet). See README.md.
 * Implementation: Claude (Anthropic), for Joe Gould. Credits: none adapted.
 *
 * Lines (D-PROTO-NULL style: "-" instead of a number when there is no distance):
 *   P,<t_ms>,<echo_us>,<cm>,<status>             free-running ping
 *   D,<t_ms>,<tape_cm>,<i>,<echo_us>,<cm>,<status>   i-th of the 10 pings at a tape distance
 *   # <tape_cm> cm: n_ok ... mean ... sd ...     summary after each batch
 * status = OK | NOECHO | FAIL (the protocol's names). echo_us is the raw pulse
 * width, so the analysis can redo cm at any temperature.
 * Commands (a line + Enter in `idf.py monitor`):
 *   m <cm>   10 pings labelled with the tape distance <cm>, then summary
 *   <Enter>  the same again at the last distance
 *   f        free-run on / off  (off = quiet until the next m)
 *   h        help
 */
#include <math.h>
#include <stdio.h>
#include "app_config.h"
#include "bringup_io.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hcsr04.h"

#define BATCH 10

static bool s_free = true;
static float s_tape = -1.0f;

static const char *name(reading_status_t s)
{
    return s == READING_OK ? "OK" : s == READING_NO_ECHO ? "NOECHO" : "FAIL";
}

/* One ping, then wait out the rest of APP_US_PING_GAP_MS (hcsr04_ping returns early on an echo). */
static hcsr04_result_t ping_gap(void)
{
    const int64_t t0 = esp_timer_get_time();
    hcsr04_result_t r = {0};
    const esp_err_t e = hcsr04_ping(&r);
    if (e != ESP_OK) {
        printf("# hcsr04_ping error: %s\n", esp_err_to_name(e));
        r.status = READING_FAILED;
    }
    const int64_t used_ms = (esp_timer_get_time() - t0) / 1000;
    if (used_ms < APP_US_PING_GAP_MS) {
        vTaskDelay(pdMS_TO_TICKS(APP_US_PING_GAP_MS - used_ms));
    }
    return r;
}

static void print_cm(char *out, size_t n, const hcsr04_result_t *r)
{
    if (r->status == READING_OK) {
        snprintf(out, n, "%.1f", (double)r->dist_cm);
    } else {
        snprintf(out, n, "-");
    }
}

static void batch(float tape)
{
    s_tape = tape;
    printf("# %d pings at %.1f cm (tape). D,t_ms,tape_cm,i,echo_us,cm,status\n", BATCH, (double)tape);
    int n_ok = 0, n_noecho = 0, n_fail = 0;
    double sum = 0.0, sum2 = 0.0, lo = 1e9, hi = -1e9;
    for (int i = 1; i <= BATCH; i++) {
        const hcsr04_result_t r = ping_gap();
        char cm[16];
        print_cm(cm, sizeof cm, &r);
        printf("D,%lu,%.1f,%d,%lu,%s,%s\n", (unsigned long)bringup_ms(), (double)tape, i,
               (unsigned long)r.echo_us, cm, name(r.status));
        if (r.status == READING_OK) {
            n_ok++;
            sum += r.dist_cm;
            sum2 += (double)r.dist_cm * r.dist_cm;
            lo = fmin(lo, r.dist_cm);
            hi = fmax(hi, r.dist_cm);
        } else if (r.status == READING_NO_ECHO) {
            n_noecho++;
        } else {
            n_fail++;
        }
    }
    if (n_ok > 0) {
        const double mean = sum / n_ok;
        const double var = n_ok > 1 ? (sum2 - n_ok * mean * mean) / (n_ok - 1) : 0.0;
        printf("# %.1f cm: n_ok %d, noecho %d, fail %d; cm mean %.2f (error %+.2f), min %.1f, max %.1f, sd %.2f\n",
               (double)tape, n_ok, n_noecho, n_fail, mean, mean - tape, lo, hi, sqrt(var > 0 ? var : 0));
    } else {
        printf("# %.1f cm: n_ok 0, noecho %d, fail %d\n", (double)tape, n_noecho, n_fail);
    }
}

static void help(void)
{
    printf("# commands: m <cm> (10 pings at tape distance) | Enter (repeat) | f (free-run on/off) | h\n"
           "# free-run lines P,t_ms,echo_us,cm,status every %d ms; GPIO TRIG %d, ECHO %d\n",
           APP_US_PING_GAP_MS, APP_PIN_US_TRIG, APP_PIN_US_ECHO);
}

void app_main(void)
{
    bringup_banner("B2 hcsr04", "echo_us / cm vs tape measure");
    printf("# range %d..%d cm, timeout %d us, temp %d C (APP_US_*)\n", APP_US_MIN_RANGE_CM, APP_US_MAX_RANGE_CM,
           APP_US_TIMEOUT_US, APP_US_TEMP_C);
    const hcsr04_cfg_t cfg = {
        .trig_gpio = APP_PIN_US_TRIG,
        .echo_gpio = APP_PIN_US_ECHO,
        .timeout_us = APP_US_TIMEOUT_US,
        .temp_c = (float)APP_US_TEMP_C,
        .min_cm = (float)APP_US_MIN_RANGE_CM,
        .max_cm = (float)APP_US_MAX_RANGE_CM,
    };
    const esp_err_t e = hcsr04_init(&cfg);
    if (e != ESP_OK) {
        printf("# hcsr04_init FAILED: %s\n", esp_err_to_name(e));
        return;
    }
    help();

    char line[64];
    for (;;) {
        if (bringup_line_poll(line, sizeof line)) {
            float cm;
            if (sscanf(line, "m %f", &cm) == 1) {
                batch(cm);
            } else if (line[0] == '\0') {
                if (s_tape >= 0.0f) {
                    batch(s_tape);
                } else {
                    printf("# no distance yet: m <cm>\n");
                }
            } else if (line[0] == 'f') {
                s_free = !s_free;
                printf("# free-run %s\n", s_free ? "on" : "off");
            } else {
                help();
            }
            continue;
        }
        if (s_free) {
            const hcsr04_result_t r = ping_gap();
            char cm[16];
            print_cm(cm, sizeof cm, &r);
            printf("P,%lu,%lu,%s,%s\n", (unsigned long)bringup_ms(), (unsigned long)r.echo_us, cm, name(r.status));
        } else {
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
}

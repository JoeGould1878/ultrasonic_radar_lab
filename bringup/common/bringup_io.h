/**
 * @file bringup_io.h
 * @brief Small helpers shared by the bring-up projects (bringup/0N_*): a banner,
 *        the reset reason, a millisecond clock and a NON-BLOCKING command-line
 *        reader on stdin, so a project can keep pinging / sweeping while it
 *        waits for a typed command.
 *
 * STATUS: UNTESTED ON HARDWARE (28/11, kit not here yet).
 * Implementation: Claude (Anthropic), for Joe Gould. Credits: none adapted.
 *
 * Log format used by all three projects, so one script can read them:
 *   # text            comment / banner / summary (ignore when parsing)
 *   <L>,<t_ms>,...    one data line, L = a letter that names the line type
 * t_ms is esp_timer_get_time() / 1000 (ms since boot). Save a run with the PLAN
 * command:  idf.py -p /dev/ttyACM0 monitor | tee docs/evidence/logs/<date>_<test>.txt
 *
 * Input: stdin is read with read(0, ...). With the default console (no UART
 * driver installed) that returns at once with 0 or -1 when no key is waiting; it
 * is polled, never blocks. A line ends at '\n' or '\r'. The typed line is echoed
 * back as "# cmd: ..." so the command is in the log next to its results.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "esp_system.h"
#include "esp_timer.h"

static inline uint32_t bringup_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static inline const char *bringup_reset_reason(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_SW:        return "software reset";
    case ESP_RST_PANIC:     return "PANIC";
    case ESP_RST_INT_WDT:   return "interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "task watchdog";
    case ESP_RST_WDT:       return "watchdog";
    case ESP_RST_BROWNOUT:  return "BROWN-OUT (supply dipped: check the servo power and capacitor)";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    case ESP_RST_EXT:       return "external pin";
    default:                return "other";
    }
}

static inline void bringup_banner(const char *name, const char *what)
{
    printf("\n# ==== %s: %s ====\n", name, what);
    printf("# UNTESTED ON HARDWARE until the first run is saved to docs/evidence/logs/\n");
    printf("# reset reason: %s\n", bringup_reset_reason());
}

/** Poll stdin. Returns true once a complete line is in line[] (NUL-terminated,
 *  without the line end, possibly empty for a bare Enter). */
static inline bool bringup_line_poll(char *line, size_t cap)
{
    static char buf[64];
    static size_t n;
    char c;
    while (read(0, &c, 1) == 1) {
        if (c == '\n' || c == '\r') {
            if (n == 0 && c == '\n') {
                continue;               /* the LF of a CR LF pair */
            }
            buf[n] = '\0';
            n = 0;
            strncpy(line, buf, cap - 1);
            line[cap - 1] = '\0';
            printf("# cmd: %s\n", line);
            return true;
        }
        if (n + 1 < sizeof buf) {
            buf[n++] = c;
        }
    }
    return false;
}

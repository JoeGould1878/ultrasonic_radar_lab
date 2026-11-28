/**
 * @file scan_calc.c
 * @brief scan_task's pure arithmetic (see scan_calc.h). UNTESTED ON HARDWARE
 *        (host-tested only, host_tests/test_scan_calc.c).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none (standard C only).
 */
#include "scan_calc.h"

#include <math.h>

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

float scan_calc_stick(float x)
{
    if (isnan(x)) {
        return 0.0f;
    }
    return clampf(x, -1.0f, 1.0f);
}

float scan_calc_manual_target(int rate_mode, float x, float angle_deg, uint32_t dt_ms,
                              float rate_deg_per_s, float min_deg, float max_deg)
{
    if (min_deg > max_deg) {
        float t = min_deg;
        min_deg = max_deg;
        max_deg = t;
    }
    const float mid = 0.5f * (min_deg + max_deg);
    x = scan_calc_stick(x);
    if (!isfinite(angle_deg)) {
        angle_deg = mid;
    }
    float target;
    if (rate_mode) {
        target = angle_deg + x * rate_deg_per_s * ((float)dt_ms / 1000.0f);
    } else {
        target = mid + x * 0.5f * (max_deg - min_deg);
    }
    if (isnan(target)) {          /* e.g. a NaN rate: hold the angle */
        target = angle_deg;
    }
    return clampf(target, min_deg, max_deg);
}

int64_t scan_calc_gap_wait_us(int64_t now_us, int64_t last_ping_us, uint32_t gap_ms)
{
    if (last_ping_us < 0) {
        return 0;
    }
    const int64_t gap_us = (int64_t)gap_ms * 1000;
    if (now_us < last_ping_us) {
        return gap_us;
    }
    const int64_t left = last_ping_us + gap_us - now_us;
    return left > 0 ? left : 0;
}

mode_evt_t scan_calc_fault_step(scan_fault_runs_t *r, reading_status_t status, uint32_t run_len)
{
    if (run_len == 0) {
        run_len = 1;
    }
    if (status == READING_FAILED) {
        if (r->failed_run < UINT32_MAX) {
            r->failed_run++;
        }
        r->ok_run = 0;
        return r->failed_run >= run_len ? MODE_EVT_SENSOR_FAULT : MODE_EVT_NONE;
    }
    r->failed_run = 0;
    if (r->ok_run < UINT32_MAX) {
        r->ok_run++;
    }
    return r->ok_run >= run_len ? MODE_EVT_SENSOR_OK : MODE_EVT_NONE;
}

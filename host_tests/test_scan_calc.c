/**
 * @file test_scan_calc.c
 * @brief Laptop tests for main/scan_calc.c (scan_task's pure arithmetic).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 */
#include <math.h>
#include <stdint.h>
#include "test_util.h"
#include "scan_calc.h"
#include "../main/app_config.h"

static void test_stick(void)
{
    CHECK(scan_calc_stick(0.25f) == 0.25f);
    CHECK(scan_calc_stick(-1.0f) == -1.0f);
    CHECK(scan_calc_stick(1.5f) == 1.0f);
    CHECK(scan_calc_stick(-7.0f) == -1.0f);
    CHECK(scan_calc_stick(NAN) == 0.0f);
    CHECK(scan_calc_stick(INFINITY) == 1.0f);
    CHECK(scan_calc_stick(-INFINITY) == -1.0f);
}

static void test_rate(void)
{
    const float lo = APP_SWEEP_MIN_DEG, hi = APP_SWEEP_MAX_DEG;
    /* released stick holds the angle, whatever dt */
    CHECK_NEAR(scan_calc_manual_target(1, 0.0f, 77.0f, 60, 90.0f, lo, hi), 77.0f, 1e-5);
    CHECK_NEAR(scan_calc_manual_target(1, 0.0f, 77.0f, 100000, 90.0f, lo, hi), 77.0f, 1e-5);
    /* full right for one ping gap = exactly APP_MANUAL_MAX_STEP_DEG (the derived limit) */
    CHECK_NEAR(scan_calc_manual_target(1, 1.0f, 90.0f, APP_US_PING_GAP_MS, APP_JOY_RATE_DEG_PER_S, lo, hi)
               - 90.0f, APP_MANUAL_MAX_STEP_DEG, 1e-4);
    /* positive x = larger angle (scan_task.h); half left for 100 ms at 90 deg/s = -4.5 */
    CHECK_NEAR(scan_calc_manual_target(1, -0.5f, 90.0f, 100, 90.0f, lo, hi), 85.5f, 1e-4);
    /* clamped to the arc at both ends */
    CHECK(scan_calc_manual_target(1, 1.0f, 164.0f, 60, 90.0f, lo, hi) == hi);
    CHECK(scan_calc_manual_target(1, -1.0f, 16.0f, 60, 90.0f, lo, hi) == lo);
    /* long dt (after a pause) only clamps; the step limit is sweep_plan_next's job */
    CHECK(scan_calc_manual_target(1, 1.0f, 90.0f, 10000, 90.0f, lo, hi) == hi);
    /* bad inputs: NaN stick = hold, NaN angle = arc middle, NaN rate = hold */
    CHECK_NEAR(scan_calc_manual_target(1, NAN, 40.0f, 60, 90.0f, lo, hi), 40.0f, 1e-5);
    CHECK_NEAR(scan_calc_manual_target(1, 0.0f, NAN, 60, 90.0f, lo, hi), 90.0f, 1e-5);
    CHECK_NEAR(scan_calc_manual_target(1, 1.0f, 40.0f, 60, NAN, lo, hi), 40.0f, 1e-5);
    /* stick beyond 1 is clamped before it is used */
    CHECK_NEAR(scan_calc_manual_target(1, 3.0f, 90.0f, 60, 90.0f, lo, hi), 95.4f, 1e-4);
}

static void test_position(void)
{
    const float lo = 15.0f, hi = 165.0f;
    CHECK_NEAR(scan_calc_manual_target(0, 0.0f, 20.0f, 60, 90.0f, lo, hi), 90.0f, 1e-5);
    CHECK_NEAR(scan_calc_manual_target(0, 1.0f, 20.0f, 60, 90.0f, lo, hi), 165.0f, 1e-5);
    CHECK_NEAR(scan_calc_manual_target(0, -1.0f, 20.0f, 60, 90.0f, lo, hi), 15.0f, 1e-5);
    CHECK_NEAR(scan_calc_manual_target(0, 0.5f, 20.0f, 60, 90.0f, lo, hi), 127.5f, 1e-5);
    /* angle and dt are ignored in position mode */
    CHECK_NEAR(scan_calc_manual_target(0, 0.5f, 150.0f, 9999, 90.0f, lo, hi), 127.5f, 1e-5);
    /* swapped limits behave the same */
    CHECK_NEAR(scan_calc_manual_target(0, 1.0f, 20.0f, 60, 90.0f, hi, lo), 165.0f, 1e-5);
}

static void test_gap(void)
{
    const uint32_t g = APP_US_PING_GAP_MS;
    CHECK(scan_calc_gap_wait_us(5000000, -1, g) == 0);              /* first ping: no wait */
    CHECK(scan_calc_gap_wait_us(1000000, 1000000, g) == (int64_t)g * 1000);
    /* move + settle took 25 ms: 35 ms left, so the gap is from the ping start */
    CHECK(scan_calc_gap_wait_us(1025000, 1000000, g) == (int64_t)(g - 25) * 1000);
    CHECK(scan_calc_gap_wait_us(1000000 + g * 1000 - 1, 1000000, g) == 1);
    CHECK(scan_calc_gap_wait_us(1000000 + g * 1000, 1000000, g) == 0);
    CHECK(scan_calc_gap_wait_us(1000000 + g * 1000 + 30000, 1000000, g) == 0);  /* already late */
    CHECK(scan_calc_gap_wait_us(999000, 1000000, g) == (int64_t)g * 1000);       /* clock behind */
    CHECK(scan_calc_gap_wait_us(0, 0, g) == (int64_t)g * 1000);                  /* ping at t = 0 */
    /* large times (esp_timer is int64 us since boot): no overflow after 30 days */
    const int64_t d30 = 30LL * 24 * 3600 * 1000000;
    CHECK(scan_calc_gap_wait_us(d30 + 10000, d30, g) == (int64_t)(g - 10) * 1000);
}

static void test_fault(void)
{
    const uint32_t n = APP_FAULT_FAILED_RUN;
    scan_fault_runs_t r = {0, 0};
    /* n-1 FAILED: nothing; the n-th: FAULT; and again on each further FAILED */
    for (uint32_t i = 1; i < n; i++) {
        CHECK(scan_calc_fault_step(&r, READING_FAILED, n) == MODE_EVT_NONE);
    }
    CHECK(scan_calc_fault_step(&r, READING_FAILED, n) == MODE_EVT_SENSOR_FAULT);
    CHECK(scan_calc_fault_step(&r, READING_FAILED, n) == MODE_EVT_SENSOR_FAULT);
    CHECK(r.ok_run == 0 && r.failed_run == n + 1);
    /* NO_ECHO and OK both count as non-FAILED */
    for (uint32_t i = 1; i < n; i++) {
        CHECK(scan_calc_fault_step(&r, (i & 1) ? READING_NO_ECHO : READING_OK, n) == MODE_EVT_NONE);
    }
    CHECK(r.failed_run == 0);
    CHECK(scan_calc_fault_step(&r, READING_OK, n) == MODE_EVT_SENSOR_OK);
    /* an interrupted run starts again: FAILED, OK, FAILED ... never reaches n */
    scan_fault_runs_t a = {0, 0};
    int faults = 0, oks = 0;
    for (int i = 0; i < 100; i++) {
        mode_evt_t e = scan_calc_fault_step(&a, (i & 1) ? READING_OK : READING_FAILED, n);
        faults += e == MODE_EVT_SENSOR_FAULT;
        oks += e == MODE_EVT_SENSOR_OK;
    }
    CHECK(faults == 0 && (n > 1 ? oks == 0 : 1));
    /* saturation, run_len 0 -> 1 */
    scan_fault_runs_t s = {UINT32_MAX, 0};
    CHECK(scan_calc_fault_step(&s, READING_FAILED, n) == MODE_EVT_SENSOR_FAULT);
    CHECK(s.failed_run == UINT32_MAX);
    scan_fault_runs_t z = {0, 0};
    CHECK(scan_calc_fault_step(&z, READING_FAILED, 0) == MODE_EVT_SENSOR_FAULT);
    CHECK(scan_calc_fault_step(&z, READING_NO_ECHO, 0) == MODE_EVT_SENSOR_OK);
    /* the unplugged-sensor story from hcsr04.h: one NO_ECHO then FAILED every ping */
    scan_fault_runs_t u = {0, 0};
    reading_status_t seq[] = {READING_OK, READING_NO_ECHO, READING_FAILED, READING_FAILED, READING_FAILED};
    mode_evt_t last = MODE_EVT_NONE;
    int first_fault = -1;
    for (int i = 0; i < 5; i++) {
        last = scan_calc_fault_step(&u, seq[i], 3);
        if (last == MODE_EVT_SENSOR_FAULT && first_fault < 0) first_fault = i;
    }
    CHECK(first_fault == 4);
}

int main(void)
{
    printf("test_scan_calc\n");
    test_stick();
    test_rate();
    test_position();
    test_gap();
    test_fault();
    return TEST_RESULT();
}

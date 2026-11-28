/**
 * @file scan_calc.h
 * @brief scan_task's pure arithmetic: stick clean-up, the D-JOY stick -> angle
 *        map, the ping-gap wait and the sensor-fault run counter. Pure C
 *        (standard library + mode_fsm.h / scan_map.h types), so it is host-tested
 *        (host_tests/test_scan_calc.c), like the I1 *_calc.c helpers.
 *
 * Design: Joe Gould, drafted with Claude (Anthropic), I-phase 28/11.
 *
 * Why a separate file (new header, 28/11): scan_task.c needs FreeRTOS and the
 * drivers, so it cannot run on the laptop; these are the parts of its flowchart
 * (flow-scan-task-1/2) that are arithmetic and can be wrong in ways a test finds
 * (sign, clamping, wrap, off-by-one in a run count). It lives in main/ (not
 * components/) because only scan_task uses it. UNTESTED ON HARDWARE.
 */
#pragma once

#include <stdint.h>
#include "mode_fsm.h"
#include "scan_map.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The stick value scan_task_set_stick() stores: clamped to [-1, 1]; NaN -> 0
 *  (no motion). +/-inf clamp to +/-1. */
float scan_calc_stick(float x);

/** D-JOY map (scan_task.h "Stick -> angle", flow-scan-task-1 box "target_deg"):
 *   rate_mode != 0 (APP_JOY_MODE_RATE 1): angle_deg + x * rate_deg_per_s * dt_ms / 1000
 *   rate_mode == 0 (position):            the arc middle + x * half the arc
 *  x goes through scan_calc_stick() first. The result is clamped to
 *  [min_deg, max_deg]; a non-finite angle_deg is read as the arc middle.
 *  The per-ping step limit is NOT applied here: sweep_plan_next() does that with
 *  APP_MANUAL_MAX_STEP_DEG, so a long dt (e.g. after a pause) cannot jump. */
float scan_calc_manual_target(int rate_mode, float x, float angle_deg, uint32_t dt_ms,
                              float rate_deg_per_s, float min_deg, float max_deg);

/** Ping gap (D-GAP, flow-scan-task-1 box "wait out the ping gap"): microseconds
 *  still to wait so the next ping starts at least gap_ms after the START of the
 *  last one. last_ping_us < 0 means no ping yet (0). Never more than gap_ms
 *  (if the clock reads earlier than last_ping_us, the full gap). */
int64_t scan_calc_gap_wait_us(int64_t now_us, int64_t last_ping_us, uint32_t gap_ms);

/** Fault run counters (flow-scan-task-2, Joe 28/11). */
typedef struct {
    uint32_t failed_run;   /**< READING_FAILED in a row */
    uint32_t ok_run;       /**< non-FAILED in a row */
} scan_fault_runs_t;

/** One reading through the flow-scan-task-2 fault boxes:
 *   FAILED:     failed_run++, ok_run = 0;  failed_run >= run_len -> MODE_EVT_SENSOR_FAULT
 *   otherwise:  failed_run = 0, ok_run++;  ok_run >= run_len     -> MODE_EVT_SENSOR_OK
 *  else MODE_EVT_NONE. The event repeats on every reading past run_len (as the
 *  chart draws it); mode_fsm_handle() makes the repeats no-ops. Counters
 *  saturate instead of wrapping. run_len 0 is treated as 1. */
mode_evt_t scan_calc_fault_step(scan_fault_runs_t *r, reading_status_t status, uint32_t run_len);

#ifdef __cplusplus
}
#endif

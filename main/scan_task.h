/**
 * @file scan_task.h
 * @brief Owns the servo, the ultrasonic sensor, mode_fsm and ALL serial output
 *        (D-OWN). One M line at start-up, then one loop: drain the event queue
 *        (mode_fsm_handle, M line on any change) -> ask the plan for the next
 *        angle -> move -> settle -> wait out the ping gap -> ping -> store in
 *        scan_map -> R line (and T line in LOCK) -> fault counting.
 *        While paused it sends an M line every APP_PAUSE_HEARTBEAT_MS (heartbeat).
 *
 * Design: Joe Gould, drafted with Claude (Anthropic)
 *
 * Proposed (D-ANGLE-TAG, to confirm with S1/T-MATCH): the reading is tagged with the angle the servo was commanded to BEFORE the
 * ping (after settling) — fixes the angle/reading mismatch in the previous
 * prototype, where the servo kept moving every 20 ms but pinged every 50 ms.
 * In MODE_LOCK it also runs lock_loop (target_track); in MODE_MANUAL it takes
 * the stick position from input_task and turns it into a servo angle itself.
 *
 * D-OWN: scan_task is the only caller of mode_fsm and serial_out. input_task
 * and scan_task would both have fed mode_fsm (press events vs SENSOR_FAULT/OK)
 * and both could write serial; one owner needs no shared FSM state and no mutex.
 *
 * Decisions from the flowchart review (Joe, 28/11):
 *  - Plans: scan_task owns one sweep_plan_t for SWEEP and MANUAL; lock_loop owns
 *    its own (inside lock_loop_t). A mode change starts the new plan from the
 *    current servo angle (Joe 28/11, I-phase): each plan only remembers its OWN
 *    last angle, and every press crosses plans, so the plan is re-initialised at
 *    the servo's angle (sweep_plan_init / lock_loop_init), not just switched.
 *    Only a MODE change does this; pause/resume and fault changes keep the plan
 *    (and a lock).
 *  - Ping gap (Joe 28/11, I-phase): waited out after the settle, just before the
 *    ping, so the move and settle fall inside APP_US_PING_GAP_MS as S1 models it
 *    (at the loop end they would add ~25 ms per ping and break SC4).
 *  - Start-up M line: sent by scan_task before its loop (D-OWN: main.c never
 *    calls serial_out).
 *  - MANUAL starts from the current servo angle.
 *  - Stick -> angle (D-JOY, Joe 28/11): input_task cannot read the servo angle and
 *    D-OWN gives scan_task all motion, so input_task hands over only the stick
 *    (scan_task_set_stick) and scan_task does the mapping, once per ping:
 *      rate control (APP_JOY_MODE_RATE 1): the next angle is the CURRENT servo
 *        angle + x * APP_JOY_RATE_DEG_PER_S * (time since the last ping), the step
 *        limited to +/- APP_MANUAL_MAX_STEP_DEG; so a released stick holds the angle.
 *      position control (APP_JOY_MODE_RATE 0): x = -1..+1 maps onto the arc
 *        APP_SWEEP_MIN_DEG..APP_SWEEP_MAX_DEG (0 = middle), the step limited the same.
 *    Either way the result is clamped to the arc. Positive x = larger angle
 *    (assumed; B3 confirms which way the stick is wired).
 *  - Fault: APP_FAULT_FAILED_RUN FAILED readings in a row -> MODE_EVT_SENSOR_FAULT;
 *    the same number of non-FAILED readings in a row -> MODE_EVT_SENSOR_OK.
 *  - Pause: servo_release() once on entering pause; M line every
 *    APP_PAUSE_HEARTBEAT_MS; the loop sleeps APP_PAUSE_POLL_MS between event checks.
 *  - T lines (serial_out.h): at every pass end and on every tracker state change,
 *    not every ping.
 *  - scan_map_expire() gets APP_EXPIRE_MS.
 */
#pragma once
#include "esp_err.h"
#include "app_types.h"

esp_err_t scan_task_start(void);

/** Post a mode event (input_task: MODE_EVT_NEXT / MODE_EVT_PAUSE_TOGGLE).
 *  Non-blocking, safe from any task. Goes into a FreeRTOS queue of length
 *  APP_INPUT_EVT_QUEUE_LEN. When it is full the event is dropped: a counter is
 *  incremented and ESP_LOGW says so. scan_task drains the queue at the top of
 *  each loop. */
void scan_task_post_event(mode_evt_t evt);

/** Joystick stick position for MODE_MANUAL: x in [-1, 1] AFTER the dead zone
 *  (joystick_read() already applied APP_JOY_DEADZONE), -1 = full left. input_task
 *  calls this on every poll, whatever the mode (it never sees the mode, D-OWN);
 *  scan_task ignores it outside MODE_MANUAL and does the D-JOY mapping to an angle
 *  (see the "Stick -> angle" note above). x is a C11 _Atomic float, so no mutex is
 *  needed; a value outside [-1, 1] is clamped and NaN is read as 0 (no motion). */
void scan_task_set_stick(float x);

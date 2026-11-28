/**
 * @file input_task.h
 * @brief Polls the joystick and its push switch every APP_INPUT_POLL_MS.
 *        Short press -> next mode; long press -> pause/resume;
 *        stick X -> scan_task_set_stick() on every poll; scan_task turns it into a
 *        servo angle in MANUAL (rate or position control, D-JOY).
 *
 * D-OWN: it posts MODE_EVT_NEXT / MODE_EVT_PAUSE_TOGGLE with
 * scan_task_post_event() and the stick position (x, -1..+1 after the dead zone)
 * with scan_task_set_stick(). It never reads the servo angle (it cannot: only
 * scan_task touches the servo), so the D-JOY mapping is in scan_task. It never
 * calls mode_fsm or serial_out.
 *
 * Design: Joe Gould, drafted with Claude (Anthropic)
 */
#pragma once
#include "esp_err.h"

esp_err_t input_task_start(void);

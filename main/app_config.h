/**
 * @file app_config.h
 * @brief Pins, timings and thresholds — the single place every number lives.
 *
 * Design: Joe Gould, drafted with Claude (Anthropic)
 *
 * Marks:
 *   PROPOSED  — chosen on paper, confirm at bring-up (kit arrives week 2)
 *   MEASURE   — set from a test in docs/LAB_TESTS.md; add a decision-log line
 *   SIM       — first value comes from a simulation in sim/; re-check on hardware
 *
 * Board: Freenove ESP32-S3-WROOM, camera ribbon unplugged (frees GPIO 4–18).
 * Never use 35/36/37 (PSRAM), 19/20 (USB), 0/3/45/46 (strapping), 2 (on-board LED).
 */
#pragma once

/* ---------------------------------------------------------------- pins ---- */

/* HC-SR04 at 5 V. ECHO is a 5 V output: 1 kΩ series + 2 kΩ to GND -> 3.3 V.
 * (If the kit has the HC-SR04P / 3.3 V version, power it at 3.3 V, no divider.) */
#define APP_PIN_US_TRIG          21   /* PROPOSED */
#define APP_PIN_US_ECHO           9   /* PROPOSED, via divider; was 47 (DESIGN.txt R14) */

/* SG90 servo signal (LEDC PWM, 50 Hz). Servo power from 5 V with a
 * 470–1000 µF capacitor at the servo; common ground with the ESP32. */
#define APP_PIN_SERVO            14   /* PROPOSED */

/* Joystick module powered from 3.3 V (NOT 5 V: the pots would exceed the ADC range). */
#define APP_PIN_JOY_X             4   /* PROPOSED, ADC1_CH3 */
#define APP_PIN_JOY_Y             5   /* PROPOSED, ADC1_CH4 */
#define APP_PIN_JOY_SW            6   /* PROPOSED, to GND when pressed, pull-up */

/* No on-device screen: the display is the PC view over USB, then a web page
 * (D-DISPLAY), so no screen pins. */

/* --------------------------------------------------------------- servo ---- */

#define APP_SERVO_MIN_US        500   /* MEASURE: pulse for 0°   (bring-up B1) */
#define APP_SERVO_MAX_US       2400   /* MEASURE: pulse for 180° (bring-up B1) */
#define APP_SERVO_SPEED_MS_PER_DEG  2 /* MEASURE: SG90 datasheet ~0.1 s / 60° at 4.8 V */
#define APP_SERVO_SETTLE_MS      20   /* SIM + MEASURE: wait after a step before pinging */
/* Where main.c parks the servo at start-up and where scan_task's plans start:
 * the middle of the arc, so the first move is short. */
#define APP_SERVO_PARK_DEG       90   /* PROPOSED */

/* --------------------------------------------------------------- sweep ---- */

#define APP_SWEEP_MIN_DEG        15   /* PROPOSED: avoid the servo end-stops */
#define APP_SWEEP_MAX_DEG       165   /* PROPOSED */
/* 2 deg: 4.5 s per 150 deg pass at a 60 ms gap (SC4 <= 5 s), 7 readings per
 * thin target (4 if the useful beam is only 8 deg). 1 deg misses SC4. D-STEP. */
/* Changing the step or start angle: check the scan_map bin layout (test_scan_map grid guard). */
#define APP_SWEEP_STEP_DEG        2   /* SIM S1 (s1_summary.txt); re-check at I7 */

/* ----------------------------------------------------------- ultrasonic ---- */

#define APP_US_MAX_RANGE_CM     150   /* PROPOSED: success criterion C-RANGE */
#define APP_US_MIN_RANGE_CM       3   /* datasheet ~2 cm */
/* Datasheet recommends >= 60 ms between pings (late echoes look like near
 * objects). S1: 60 ms already meets SC4, and echoes from up to 10.3 m cannot
 * land in the next ping. Fallback 40 ms ONLY if all three hold: I7 shows the
 * pass is over 5 s, B2 and T-XTALK show no ghosts or cross-talk, and the
 * CONCEIVE stakeholder row ("ping gap >= 60 ms") is changed to match. D-GAP. */
#define APP_US_PING_GAP_MS       60   /* SIM S1 (s1_summary.txt); re-check at I7 */
#define APP_US_TEMP_C            20   /* speed of sound = 331.3 + 0.606*T m/s; MEASURE lab temp */
/* Echo timeout follows from max range: 2 * 1.5 m / 343 m/s ≈ 8.7 ms (+ margin) */
#define APP_US_TIMEOUT_US     10000

/* ------------------------------------------------------------ lock-on ---- */

#define APP_LOCK_DIST_TOL_CM      8   /* SIM: neighbouring bins are "the same object" */
#define APP_LOCK_MIN_BINS         2   /* SIM: object must span >= this many bins */
#define APP_LOCK_CONFIRM_SWEEPS   2   /* SIM: seen this many sweeps running before locking */
#define APP_LOCK_SECTOR_HALF_DEG 15   /* SIM: narrow sweep ± around the target */
#define APP_LOCK_LOST_PINGS       9   /* SIM S3 (s3_summary.txt); was 6. No echo near target this many times -> lost */
#define APP_LOCK_RESWEEP_S        0   /* SIM S3 (s3_summary.txt SC8 SPEED); 0 = no resweep while locked (Joe 27/11, SC8 option 2); was 10 */
/* Bridge up to this many non-OK bins inside a cluster (S2: one dropout split a
 * smear, worst bearing error 6 deg). S3: worst 3 deg with 1, two dowels still
 * resolved from 20 deg apart (D-BRIDGE). */
#define APP_LOCK_BRIDGE_BINS      1   /* SIM S3 (s3_summary.txt); was 0 */
/* Extra max bin age for the tracker (lock_loop age_slack_ms, D-AGESLACK, Joe 28/11):
 * real pings are not all exactly 60 ms, and without margin one slow ping ages the
 * previous pass's turnaround bin out. One ping period of margin. */
#define APP_LOCK_AGE_SLACK_MS    60   /* PROPOSED; MEASURE at I7 from the real ping-period spread */

/* ------------------------------------------------------------ joystick ---- */

#define APP_JOY_DEADZONE        0.10f /* MEASURE: fraction of full scale */
/* Stick direction (D-JOYSIGN, 3 Dec). B3: pushing right raises raw x; B1: 0 deg
 * is on the right (180 -> 0 turns clockwise seen from above), as the display
 * draws it. scan_task_set_stick() takes "positive = larger angle" (leftward), so
 * input_task multiplies x by -1: stick right turns the sensor right.
 * Evidence: docs/evidence/logs/2026-12-03_B3_joystick.txt, 2026-12-03_B1_servo_run2.txt */
#define APP_JOY_X_SIGN        (-1.0f) /* MEASURE (B1 + B3, 3 Dec): +1 or -1 only */
#define APP_JOY_MODE_RATE         1   /* D-JOY: 1 = rate control, 0 = position control */
#define APP_JOY_RATE_DEG_PER_S   90   /* MEASURE: full-stick slew speed (rate control) */
#define APP_JOY_LONG_PRESS_MS   800
#define APP_BUTTON_DEBOUNCE_MS   30   /* PROPOSED: the raw level must hold this long (B3 checks for bounce) */
/* Largest step MANUAL asks sweep_plan_next() for per ping: the full-stick slew
 * speed times the ping gap (5.4 deg). Derived, not a tunable: change the two it uses. */
#define APP_MANUAL_MAX_STEP_DEG  (APP_JOY_RATE_DEG_PER_S * APP_US_PING_GAP_MS / 1000.0f)

/* ------------------------------------------------------------- display ---- */

/* No firmware display code (D-DISPLAY): drawing constants live in tools/radar_draw.py. */
/* The bounce sweep revisits the end bins only every 2 passes (the middle every
 * pass), so a fade over 2 passes would reach zero just as they are refreshed.
 * With 3: 67 % brightness when redrawn in the middle, 33 % at the ends.
 * O2 judges whether this meets SC6 ("older than one pass visibly faded"). D-FADE. */
#define APP_FADE_SWEEPS           3   /* SIM S1 (s1_summary.txt); was 2 */
/* Max age for scan_map_expire(), in passes. Must be > 2 passes or real objects
 * at the arc ends are forgotten before they are re-measured. Removed objects
 * still go within 2 passes (SC5): the re-ping replaces them, not the expiry. */
#define APP_EXPIRE_SWEEPS         3   /* SIM S1 (s1_summary.txt) */
/* The same in ms: scan_task passes this to scan_map_expire(). 4500 ms = the S1
 * pass time (150 deg at 2 deg, 60 ms gap), so 3 passes = 13.5 s, the same value
 * tools/radar_model.py uses in the viewer. Change both if the step or gap change. */
#define APP_EXPIRE_MS            (APP_EXPIRE_SWEEPS * 4500)   /* PROPOSED */
#define APP_STALE_MS           1500   /* no new reading for this long -> "STALE" banner */

/* ------------------------------------------------------------- tasks ---- */

/* scan_task above input_task: the ping timing (settle, 60 ms gap) matters more
 * than a 10 ms joystick poll being a few ms late. Both well below the ESP-IDF
 * system tasks (esp_timer 22, Wi-Fi 23 later) and above idle / app_main (1). */
#define APP_SCAN_TASK_PRIO        6   /* PROPOSED */
#define APP_INPUT_TASK_PRIO       5   /* PROPOSED */
/* Stack in BYTES (ESP-IDF). scan_task keeps the map, plans and FSM in static
 * storage, not on the stack; its deepest calls are ESP_LOGx (vprintf, ~2 KB) and
 * serial_out (128-byte line + snprintf). MEASURE: uxTaskGetStackHighWaterMark at I5. */
#define APP_SCAN_TASK_STACK    4096   /* PROPOSED */
/* Core 1 (the APP core): core 0 runs the Wi-Fi / lwIP tasks once the web page
 * (X1) exists, so they cannot delay the settle and the ping gap. */
#define APP_SCAN_TASK_CORE        1   /* PROPOSED */
/* input_task: joystick_read (ADC oneshot) + button_poll, and ESP_LOGW when an
 * event is dropped (scan_task_post_event runs in this task) -> vprintf ~2 KB. */
#define APP_INPUT_TASK_STACK   3072   /* PROPOSED; MEASURE with the high-water mark at I8 */
/* Core 1 too, kept off the Wi-Fi core (X1). It is below scan_task, which only
 * busy-waits < 1 ms per 60 ms ping, so the 10 ms poll is barely delayed. */
#define APP_INPUT_TASK_CORE       1   /* PROPOSED */
#define APP_INPUT_POLL_MS        10
/* Events input_task can have queued for scan_task (D-OWN). Presses are >= 100 ms
 * apart after debounce and scan_task drains every ping (~60 ms), so 4 is ample;
 * a full queue drops the event and counts it. */
#define APP_INPUT_EVT_QUEUE_LEN   4   /* PROPOSED */
/* While paused (D-OWN): scan_task sends an M line this often so the viewer shows
 * PAUSED instead of a dead link, and polls its event queue this often. */
#define APP_PAUSE_HEARTBEAT_MS 1000   /* PROPOSED */
#define APP_PAUSE_POLL_MS        50   /* PROPOSED */
/* Sensor fault (Joe 28/11; T-FAULT sets the final value): this many FAILED
 * readings in a row -> MODE_EVT_SENSOR_FAULT; this many non-FAILED in a row ->
 * MODE_EVT_SENSOR_OK. */
#define APP_FAULT_FAILED_RUN      3   /* PROPOSED */

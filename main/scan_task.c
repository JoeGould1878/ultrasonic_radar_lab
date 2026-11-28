/**
 * @file scan_task.c
 * @brief The scanner loop (I5 SWEEP, I8 MANUAL, I9 LOCK, I10 fault/pause).
 *        UNTESTED ON HARDWARE (28/11, kit not here yet): built only.
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none.
 *
 * Follows docs/diagrams/flow-scan-task-1.svg and flow-scan-task-2.svg box for
 * box; the comments "[1: ...]" / "[2: ...]" name the box on sheet 1 / 2. The
 * arithmetic is in scan_calc.c (host-tested).
 *
 * D-OWN: this task is the only caller of mode_fsm, serial_out, servo and hcsr04.
 * input_task reaches it only through scan_task_post_event() (FreeRTOS queue) and
 * scan_task_set_stick() (C11 _Atomic float).
 *
 * Choices the charts leave to the code (none changes the flow):
 *  - Time: esp_timer_get_time() (us since boot); t_ms in the lines = us / 1000.
 *  - Gap wait: whole ms with vTaskDelay (1 kHz tick, never past the deadline),
 *    the last < 1 ms busy-waited with esp_rom_delay_us, so one ping to the next
 *    is 60.0 ms, not 60-61 ms (lock_loop's max bin age is 76 x 60 ms; at 61 ms a
 *    pass would take 75 x 61 = 4575 ms and the previous turnaround bin would drop out).
 *  - hcsr04_ping() returning an error (only before hcsr04_init succeeded) counts
 *    as READING_FAILED: the sensor is not working, so the fault path shows it.
 *  - lock_loop ping_period_ms = APP_US_PING_GAP_MS: with the wait before the ping,
 *    the gap IS the ping period (as S1 and lock_sim assume). I7 checks it.
 *  - Map bins = APP_SWEEP_STEP_DEG wide (scan_map.h).
 */
#include "scan_task.h"

#include <stdatomic.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"

#include "app_config.h"
#include "hcsr04.h"
#include "lock_loop.h"
#include "mode_fsm.h"
#include "scan_calc.h"
#include "scan_map.h"
#include "serial_out.h"
#include "servo.h"
#include "sweep_plan.h"

#if CONFIG_FREERTOS_HZ != 1000
#error "scan_task's settle and ping-gap timing assume a 1 kHz tick (sdkconfig.defaults)"
#endif
_Static_assert(__atomic_always_lock_free(sizeof(float), 0), "_Atomic float must be lock-free");

static const char *TAG = "scan";

/* Shared with input_task (the only shared state, D-OWN). */
static QueueHandle_t s_evt_q;
static _Atomic float s_stick;
static _Atomic uint32_t s_evt_dropped;

/* Owned by scan_task; static so the ~3 KB map is not on the task stack. */
static mode_fsm_t      s_fsm;
static sweep_cfg_t     s_sweep_cfg;
static sweep_plan_t    s_plan;      /* SWEEP and MANUAL */
static lock_loop_cfg_t s_ll_cfg;
static lock_loop_t     s_ll;        /* LOCK: has its own plan */
static scan_map_t      s_map;

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

/* [1: serial_out_mode ... M line] (start-up, change, heartbeat) */
static void send_mode(uint32_t *last_m_ms)
{
    const uint32_t t = now_ms();
    serial_out_mode(t, s_fsm.mode, s_fsm.paused, s_fsm.fault);
    *last_m_ms = t;
}

/* [1: new plan from the current angle] */
static void new_plan(float angle)
{
    switch (s_fsm.mode) {
    case MODE_SWEEP:
        sweep_plan_init(&s_plan, &s_sweep_cfg, angle);
        sweep_plan_full(&s_plan);
        break;
    case MODE_LOCK:
        lock_loop_init(&s_ll, &s_ll_cfg, angle);
        break;
    case MODE_MANUAL:
        sweep_plan_init(&s_plan, &s_sweep_cfg, angle);
        sweep_plan_manual(&s_plan, angle);
        break;
    default:
        break;
    }
}

/* [1: wait out the ping gap] until last t_ping + APP_US_PING_GAP_MS */
static void wait_ping_gap(int64_t t_ping_us)
{
    int64_t w;
    while ((w = scan_calc_gap_wait_us(esp_timer_get_time(), t_ping_us, APP_US_PING_GAP_MS)) > 0) {
        if (w >= 1000) {
            vTaskDelay(pdMS_TO_TICKS((uint32_t)(w / 1000)));   /* rounds down: never past the deadline */
        } else {
            esp_rom_delay_us((uint32_t)w);
        }
    }
}

static void scan_task(void *arg)
{
    (void)arg;
    float angle = APP_SERVO_PARK_DEG;      /* main.c parked the servo here */
    app_mode_t prev_mode = s_fsm.mode;
    bool was_paused = false;
    uint32_t last_m_ms = 0;
    int64_t t_ping_us = -1;                /* no ping yet */
    track_state_t prev_st = TRACK_SEARCHING;
    scan_fault_runs_t runs = {0, 0};

    send_mode(&last_m_ms);                 /* [1: start-up M] */

    for (;;) {                             /* connector A */
        /* [1: event waiting in the event queue?] */
        mode_evt_t evt;
        if (xQueueReceive(s_evt_q, &evt, 0) == pdTRUE) {
            if (mode_fsm_handle(&s_fsm, evt)) {          /* [1: changed?] */
                send_mode(&last_m_ms);                   /* [1: M line] */
                if (s_fsm.mode != prev_mode) {           /* [1: fsm.mode != prev_mode?] */
                    new_plan(angle);
                    prev_mode = s_fsm.mode;
                }
            }
            continue;                                    /* -> A */
        }

        /* [1: fsm.paused?] */
        if (s_fsm.paused) {
            if (!was_paused) {                           /* [1: just entered pause?] */
                servo_release();
                was_paused = true;
            }
            if (now_ms() - last_m_ms >= APP_PAUSE_HEARTBEAT_MS) {
                send_mode(&last_m_ms);                   /* [1: M line, heartbeat] */
            }
            vTaskDelay(pdMS_TO_TICKS(APP_PAUSE_POLL_MS));
            continue;                                    /* -> A */
        }
        was_paused = false;

        /* [1: aim] */
        if (s_fsm.mode == MODE_LOCK) {
            angle = lock_loop_next_angle(&s_ll);
        } else if (s_fsm.mode == MODE_MANUAL) {
            const uint32_t dt_ms = (t_ping_us < 0) ? 0
                                 : (uint32_t)((esp_timer_get_time() - t_ping_us) / 1000);
            const float target_deg = scan_calc_manual_target(
                APP_JOY_MODE_RATE, atomic_load(&s_stick), angle, dt_ms,
                (float)APP_JOY_RATE_DEG_PER_S, APP_SWEEP_MIN_DEG, APP_SWEEP_MAX_DEG);
            sweep_plan_manual(&s_plan, target_deg);
            angle = sweep_plan_next(&s_plan, APP_MANUAL_MAX_STEP_DEG);
        } else {
            angle = sweep_plan_next(&s_plan, APP_SWEEP_STEP_DEG);
        }

        servo_set_deg(angle);                            /* [1: move] */
        vTaskDelay(pdMS_TO_TICKS(APP_SERVO_SETTLE_MS));  /* [1: settle] */
        wait_ping_gap(t_ping_us);                        /* [1: wait out the ping gap] */

        t_ping_us = esp_timer_get_time();                /* [1: t_ping = now; hcsr04_ping] */
        hcsr04_result_t res = {.status = READING_FAILED, .echo_us = 0, .dist_cm = 0.0f};
        if (hcsr04_ping(&res) != ESP_OK) {
            res.status = READING_FAILED;
        }

        /* [1: FAILED? / NO_ECHO? / READING_OK: dist_cm = res.dist_cm] */
        const float dist_cm = (res.status == READING_OK) ? res.dist_cm : 0.0f;
        const reading_t r = {                            /* [1: r = reading_t{...}] */
            .t_ms = (uint32_t)(t_ping_us / 1000),
            .angle_deg = angle,
            .dist_cm = dist_cm,
            .status = res.status,
            .mode = s_fsm.mode,
        };

        /* ---- sheet 2 */
        const uint32_t t_ms = now_ms();
        scan_map_update(&s_map, r.angle_deg, r.dist_cm, r.status, r.t_ms);
        scan_map_expire(&s_map, t_ms, APP_EXPIRE_MS);
        serial_out_reading(&r);                          /* [2: R line] */

        if (s_fsm.mode == MODE_LOCK) {                   /* [2: fsm.mode == MODE_LOCK?] */
            const track_state_t st = lock_loop_on_reading(&s_ll, &s_map, t_ms, r.angle_deg,
                                                          r.dist_cm, r.status);
            if (st != prev_st || lock_loop_pass_done(&s_ll)) {
                serial_out_track(t_ms, lock_loop_track(&s_ll));   /* [2: T line] */
                prev_st = st;
            }
        }

        /* [2: fault boxes] FAILED / non-FAILED runs -> SENSOR_FAULT / SENSOR_OK */
        const mode_evt_t fevt = scan_calc_fault_step(&runs, r.status, APP_FAULT_FAILED_RUN);
        if (fevt != MODE_EVT_NONE && mode_fsm_handle(&s_fsm, fevt)) {   /* [2: changed?] */
            send_mode(&last_m_ms);                       /* [2: M line] */
        }
        /* -> A (sheet 1) */
    }
}

esp_err_t scan_task_start(void)
{
    if (s_evt_q != NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    mode_fsm_init(&s_fsm);
    s_sweep_cfg = (sweep_cfg_t){
        .min_deg = APP_SWEEP_MIN_DEG,
        .max_deg = APP_SWEEP_MAX_DEG,
        .step_deg = APP_SWEEP_STEP_DEG,
    };
    sweep_plan_init(&s_plan, &s_sweep_cfg, APP_SERVO_PARK_DEG);
    sweep_plan_full(&s_plan);
    s_ll_cfg = (lock_loop_cfg_t){
        .sweep = s_sweep_cfg,
        .track = {
            .dist_tol_cm = APP_LOCK_DIST_TOL_CM,
            .min_bins = APP_LOCK_MIN_BINS,
            .confirm_sweeps = APP_LOCK_CONFIRM_SWEEPS,
            .lost_pings = APP_LOCK_LOST_PINGS,
            .max_range_cm = APP_US_MAX_RANGE_CM,
            .arc_min_deg = APP_SWEEP_MIN_DEG,
            .arc_max_deg = APP_SWEEP_MAX_DEG,
            .bridge_gap_bins = APP_LOCK_BRIDGE_BINS,
            .gate_deg = 0.0f,                    /* 0 -> sector_half_deg (lock_loop.h), as lock_sim */
        },
        .sector_half_deg = APP_LOCK_SECTOR_HALF_DEG,
        .resweep_ms = APP_LOCK_RESWEEP_S * 1000u,
        .ping_period_ms = APP_US_PING_GAP_MS,
        .age_slack_ms = APP_LOCK_AGE_SLACK_MS,
    };
    lock_loop_init(&s_ll, &s_ll_cfg, APP_SERVO_PARK_DEG);
    scan_map_init(&s_map, APP_SWEEP_STEP_DEG);
    atomic_store(&s_stick, 0.0f);
    atomic_store(&s_evt_dropped, 0);

    s_evt_q = xQueueCreate(APP_INPUT_EVT_QUEUE_LEN, sizeof(mode_evt_t));
    if (s_evt_q == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreatePinnedToCore(scan_task, "scan_task", APP_SCAN_TASK_STACK, NULL,
                                APP_SCAN_TASK_PRIO, NULL, APP_SCAN_TASK_CORE) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void scan_task_post_event(mode_evt_t evt)
{
    if (s_evt_q == NULL || xQueueSend(s_evt_q, &evt, 0) != pdTRUE) {
        const uint32_t n = atomic_fetch_add(&s_evt_dropped, 1) + 1;
        ESP_LOGW(TAG, "event %d dropped (queue full or not started), %lu dropped so far",
                 (int)evt, (unsigned long)n);
    }
}

void scan_task_set_stick(float x)
{
    atomic_store(&s_stick, scan_calc_stick(x));
}

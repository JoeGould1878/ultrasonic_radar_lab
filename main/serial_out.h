/**
 * @file serial_out.h
 * @brief One text line per ping on the USB serial port, for the PC viewer
 *        (tools/radar_view.py) and for logging evidence.
 *
 *   R,<t_ms>,<mode>,<angle_deg>,<dist_cm>,<status>      one reading
 *   M,<t_ms>,<mode>,<paused>,<fault>                     mode change
 *   T,<t_ms>,<state>,<centre_deg>,<left>,<right>,<dist>,<edge> lock-on state
 *
 * status = OK | NOECHO | FAIL. Format is fixed in docs/PLAN.md — change
 * both ends together.
 *
 * dist_cm (D-PROTO-NULL): OK -> 1 decimal place, e.g. "52.3"; NOECHO and
 * FAIL -> "-", never a number, so a reader can't draw a fake 0 cm object.
 *
 * T line: edge = 0|1 (D-EDGE: bearing is low confidence at an arc end). While
 * SEARCHING, centre/left/right/dist are "-" and edge is 0.
 * While paused, scan_task sends an M line every APP_PAUSE_HEARTBEAT_MS (1 s,
 * heartbeat), so a viewer can tell PAUSED from a dead link.
 * T lines (Joe 28/11): sent at every pass end and on every tracker state change,
 * not on every ping.
 *
 * D-OWN: call only from scan_task; each line is written with a single call,
 * so lines never interleave and no mutex is needed.
 *
 * The text is made by components/proto_fmt (pure, host-tested). A line it cannot
 * make (NaN, angle outside 0..180, CAND / LOCK without a target, ...) is not
 * written and serial_out_dropped() goes up (added 28/11, I3: otherwise the loss
 * would be silent; scan_task can log it at the end of a test run).
 *
 * Design: Joe Gould, drafted with Claude (Anthropic)
 */
#pragma once
#include "app_types.h"
#include "target_track.h"

void serial_out_reading(const reading_t *r);
void serial_out_mode(uint32_t t_ms, app_mode_t mode, bool paused, bool fault);
void serial_out_track(uint32_t t_ms, const target_track_t *t);

/** Lines refused by proto_fmt since boot (never written). Should stay 0. */
uint32_t serial_out_dropped(void);

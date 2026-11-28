/**
 * @file proto_fmt.h
 * @brief The R / M / T serial lines as pure functions: values in, one text line
 *        out. Pure C (standard library + scan_map / target_track / mode_fsm
 *        headers), so every line type is host-tested and the same bytes are
 *        parsed by tools/radar_model.py in the round-trip test.
 *
 * Design: Joe Gould, drafted with Claude (Anthropic), I3 28/11.
 *
 * Why a component (not code inside serial_out.c): serial_out.c needs the
 * console and cannot be built on the laptop; the protocol (docs/PLAN.md,
 * "Serial protocol") is the contract between firmware, viewer and simulator, so
 * the formatting is what has to be tested. serial_out.c only calls these and
 * writes the result with one call.
 *
 * Rules (PLAN, serial protocol):
 *   R,<t_ms>,<mode>,<angle_deg>,<dist_cm>,<status>\n   angle 1 decimal; dist 1
 *       decimal for OK, "-" for NOECHO and FAIL (D-PROTO-NULL), never a number
 *   M,<t_ms>,<mode>,<paused 0/1>,<fault 0/1>\n
 *   T,<t_ms>,<state>,<centre>,<left>,<right>,<dist>,<edge>\n   1 decimal;
 *       state SEARCH | CAND | LOCK; SEARCH: the four numbers are "-" and edge 0
 *
 * Every function returns the number of characters written, INCLUDING the final
 * '\n' and not counting the terminating NUL (written too, if it fits), so the
 * caller can write buf[0..n) with a single call. It returns 0, and leaves buf
 * holding an empty string, when no valid line can be made: buf too small (cap
 * less than the line + NUL), a NaN / infinite number, an angle outside 0..180,
 * a negative OK distance, a mode or status that is not one of the protocol's,
 * or a CAND / LOCK track without a valid target. A line that would not parse
 * is never produced. Output is locale-independent only if the caller has not
 * called setlocale() (true in this firmware and in the tests).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "mode_fsm.h"
#include "scan_map.h"
#include "target_track.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Buffer size that always fits any line: the longest is a T line with a
 *  10-digit t_ms and four numbers (a dist up to 3.4e38 has 40 characters). */
#define PROTO_FMT_MAX_LINE 128

size_t proto_fmt_reading(char *buf, size_t cap, uint32_t t_ms, app_mode_t mode,
                         float angle_deg, float dist_cm, reading_status_t status);

size_t proto_fmt_mode(char *buf, size_t cap, uint32_t t_ms, app_mode_t mode,
                      bool paused, bool fault);

size_t proto_fmt_track(char *buf, size_t cap, uint32_t t_ms, const target_track_t *t);

#ifdef __cplusplus
}
#endif

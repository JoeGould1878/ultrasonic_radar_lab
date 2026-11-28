/**
 * @file proto_sample.c
 * @brief Writes a sample of every serial line type to stdout, made by proto_fmt,
 *        for the round-trip test tools/test_proto_roundtrip.py (I3).
 *        Written by Claude (Anthropic) for Joe Gould.
 *
 * Not a test by itself: it exits 1 only if proto_fmt refuses a line it should
 * make. The Python side parses every line with tools/radar_model.py and checks
 * 0 bad lines and the values (the numbers below are repeated there, on purpose:
 * two independent copies of the same expectation).
 *
 * Sample order (the Python test relies on it): 3 modes x 3 statuses x 8 angles of
 * R lines, then the M lines, then the T lines.
 */
#include <stdio.h>
#include <string.h>
#include "proto_fmt.h"

static int refused;

static void emit(size_t n, const char *line)
{
    if (n == 0) {
        refused++;
        return;
    }
    fwrite(line, 1, n, stdout);
}

int main(void)
{
    char b[PROTO_FMT_MAX_LINE];
    static const float angles[8] = {0.0f, 15.0f, 17.0f, 90.0f, 92.5f, 163.0f, 165.0f, 180.0f};
    uint32_t t = 1000;

    for (int m = 0; m < MODE_COUNT; m++) {
        for (int s = READING_OK; s <= READING_FAILED; s++) {
            for (int i = 0; i < 8; i++) {
                const float d = 3.0f + 18.5f * (float)i;          /* 3.0 ... 132.5 */
                emit(proto_fmt_reading(b, sizeof b, t, (app_mode_t)m, angles[i], d, (reading_status_t)s), b);
                t += 60;
            }
        }
    }
    emit(proto_fmt_reading(b, sizeof b, 4294967295u, MODE_SWEEP, 90.0f, 150.0f, READING_OK), b);

    for (int m = 0; m < MODE_COUNT; m++) {
        for (int p = 0; p < 2; p++) {
            for (int f = 0; f < 2; f++) {
                emit(proto_fmt_mode(b, sizeof b, t, (app_mode_t)m, p, f), b);
                t += 1000;
            }
        }
    }

    target_track_t tr;
    memset(&tr, 0, sizeof tr);
    tr.state = TRACK_SEARCHING;
    emit(proto_fmt_track(b, sizeof b, 5230, &tr), b);
    tr.state = TRACK_CANDIDATE;
    tr.target = (track_cluster_t){.valid = true, .centre_deg = 90.0f, .left_deg = 82.0f, .right_deg = 98.0f,
                                  .dist_cm = 52.3f, .n_bins = 8, .edge = false};
    emit(proto_fmt_track(b, sizeof b, 9000, &tr), b);
    tr.state = TRACK_LOCKED;
    emit(proto_fmt_track(b, sizeof b, 13500, &tr), b);
    tr.target.centre_deg = 17.0f;                                 /* D-EDGE */
    tr.target.left_deg = 15.0f;
    tr.target.right_deg = 19.0f;
    tr.target.edge = true;
    emit(proto_fmt_track(b, sizeof b, 18000, &tr), b);
    tr.state = TRACK_SEARCHING;
    emit(proto_fmt_track(b, sizeof b, 22500, &tr), b);

    /* a log line in between, as ESP_LOG would write: the viewer must ignore it */
    printf("I (1234) scan_task: not a protocol line\n");
    fflush(stdout);
    if (refused) {
        fprintf(stderr, "proto_sample: proto_fmt refused %d line(s)\n", refused);
        return 1;
    }
    return 0;
}

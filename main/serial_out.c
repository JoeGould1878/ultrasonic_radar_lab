/**
 * @file serial_out.c
 * @brief R / M / T lines on the USB serial port (I3, 28/11).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none.
 *
 * The text of every line comes from components/proto_fmt (pure, host-tested,
 * parsed back by tools/radar_model.py in the round-trip test). This file only
 * writes it: ONE fwrite() of the whole line to stdout, which takes the stdio lock
 * for the whole call, so lines never interleave with each other or with an
 * ESP_LOG line (a log line is a whole line too), and no mutex is needed (D-OWN:
 * only scan_task calls this anyway). Then fflush(), so a line leaves at once
 * whatever the console's buffering.
 * A line proto_fmt refuses (NaN, angle outside 0..180, ...) is not written, a
 * counter goes up and serial_out_dropped() reports it: a line the viewer would
 * count as bad is better missing than malformed.
 */
#include "serial_out.h"

#include <stdio.h>
#include "proto_fmt.h"

static uint32_t s_dropped;

static void write_line(const char *line, size_t n)
{
    if (n == 0) {
        s_dropped++;
        return;
    }
    fwrite(line, 1, n, stdout);
    fflush(stdout);
}

void serial_out_reading(const reading_t *r)
{
    char line[PROTO_FMT_MAX_LINE];
    write_line(line, proto_fmt_reading(line, sizeof line, r->t_ms, r->mode, r->angle_deg,
                                       r->dist_cm, r->status));
}

void serial_out_mode(uint32_t t_ms, app_mode_t mode, bool paused, bool fault)
{
    char line[PROTO_FMT_MAX_LINE];
    write_line(line, proto_fmt_mode(line, sizeof line, t_ms, mode, paused, fault));
}

void serial_out_track(uint32_t t_ms, const target_track_t *t)
{
    char line[PROTO_FMT_MAX_LINE];
    write_line(line, proto_fmt_track(line, sizeof line, t_ms, t));
}

uint32_t serial_out_dropped(void)
{
    return s_dropped;
}

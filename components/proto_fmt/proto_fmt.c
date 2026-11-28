/**
 * @file proto_fmt.c
 * @brief R / M / T line formatting — implementation (I3, 28/11).
 *
 * Implementation: Claude (Anthropic), to Joe Gould's design; reviewed by Joe Gould.
 * Credits / sources used: none (snprintf from the C standard library).
 *
 * Every function builds the line with ONE snprintf into the caller's buffer and
 * checks the return value against cap, so a truncated line is never returned.
 * Names come from mode_fsm_name() (modes) and the tables here (track states,
 * statuses), spelled as in docs/PLAN.md.
 */
#include "proto_fmt.h"

#include <math.h>
#include <stdio.h>

static size_t finish(char *buf, size_t cap, int n)
{
    if (n < 0 || (size_t)n >= cap) {
        buf[0] = '\0';
        return 0;
    }
    return (size_t)n;
}

static bool angle_ok(float a)
{
    return isfinite(a) && a >= 0.0f && a <= 180.0f;
}

static bool mode_ok(app_mode_t m)
{
    return (unsigned)m < (unsigned)MODE_COUNT;
}

size_t proto_fmt_reading(char *buf, size_t cap, uint32_t t_ms, app_mode_t mode,
                         float angle_deg, float dist_cm, reading_status_t status)
{
    if (cap == 0) {
        return 0;
    }
    buf[0] = '\0';
    if (!mode_ok(mode) || !angle_ok(angle_deg)) {
        return 0;
    }
    const char *name = mode_fsm_name(mode);
    switch (status) {
    case READING_OK:
        if (!isfinite(dist_cm) || dist_cm < 0.0f) {
            return 0;
        }
        return finish(buf, cap, snprintf(buf, cap, "R,%lu,%s,%.1f,%.1f,OK\n",
                                         (unsigned long)t_ms, name, (double)angle_deg, (double)dist_cm));
    case READING_NO_ECHO:   /* D-PROTO-NULL: dist_cm is "-", whatever the caller passed */
        return finish(buf, cap, snprintf(buf, cap, "R,%lu,%s,%.1f,-,NOECHO\n",
                                         (unsigned long)t_ms, name, (double)angle_deg));
    case READING_FAILED:
        return finish(buf, cap, snprintf(buf, cap, "R,%lu,%s,%.1f,-,FAIL\n",
                                         (unsigned long)t_ms, name, (double)angle_deg));
    default:                /* READING_NONE is not a measurement: no line */
        return 0;
    }
}

size_t proto_fmt_mode(char *buf, size_t cap, uint32_t t_ms, app_mode_t mode,
                      bool paused, bool fault)
{
    if (cap == 0) {
        return 0;
    }
    buf[0] = '\0';
    if (!mode_ok(mode)) {
        return 0;
    }
    return finish(buf, cap, snprintf(buf, cap, "M,%lu,%s,%d,%d\n", (unsigned long)t_ms,
                                     mode_fsm_name(mode), paused ? 1 : 0, fault ? 1 : 0));
}

size_t proto_fmt_track(char *buf, size_t cap, uint32_t t_ms, const target_track_t *t)
{
    if (cap == 0) {
        return 0;
    }
    buf[0] = '\0';
    if (t == NULL) {
        return 0;
    }
    if (t->state == TRACK_SEARCHING) {   /* no target: "-" in the four numbers, edge 0 */
        return finish(buf, cap, snprintf(buf, cap, "T,%lu,SEARCH,-,-,-,-,0\n", (unsigned long)t_ms));
    }
    if (t->state != TRACK_CANDIDATE && t->state != TRACK_LOCKED) {
        return 0;
    }
    const track_cluster_t *c = &t->target;
    if (!c->valid || !angle_ok(c->centre_deg) || !angle_ok(c->left_deg) || !angle_ok(c->right_deg) ||
        !isfinite(c->dist_cm) || c->dist_cm < 0.0f) {
        return 0;
    }
    return finish(buf, cap, snprintf(buf, cap, "T,%lu,%s,%.1f,%.1f,%.1f,%.1f,%d\n", (unsigned long)t_ms,
                                     t->state == TRACK_LOCKED ? "LOCK" : "CAND", (double)c->centre_deg,
                                     (double)c->left_deg, (double)c->right_deg, (double)c->dist_cm,
                                     c->edge ? 1 : 0));
}

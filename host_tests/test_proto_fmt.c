/**
 * @file test_proto_fmt.c
 * @brief Host tests for proto_fmt (I3): every line type of the PLAN protocol,
 *        byte for byte. Written by Claude (Anthropic) for Joe Gould.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "proto_fmt.h"
#include "test_util.h"

#define LINE_IS(n, s) (strcmp(buf, (s)) == 0 && (n) == strlen(s))

static char buf[PROTO_FMT_MAX_LINE];

static target_track_t track(track_state_t st, float c, float l, float r, float d, bool edge, bool valid)
{
    target_track_t t;
    memset(&t, 0, sizeof t);
    t.state = st;
    t.target = (track_cluster_t){.valid = valid, .centre_deg = c, .left_deg = l, .right_deg = r,
                                 .dist_cm = d, .n_bins = 4, .edge = edge};
    return t;
}

static void test_reading(void)
{
    printf("R line: 1 decimal, '-' for NOECHO and FAIL (D-PROTO-NULL)\n");
    size_t n;
    n = proto_fmt_reading(buf, sizeof buf, 1234, MODE_SWEEP, 90.0f, 52.3f, READING_OK);
    CHECK(LINE_IS(n, "R,1234,SWEEP,90.0,52.3,OK\n"));            /* the PLAN example */
    n = proto_fmt_reading(buf, sizeof buf, 1294, MODE_SWEEP, 92.0f, 0.0f, READING_NO_ECHO);
    CHECK(LINE_IS(n, "R,1294,SWEEP,92.0,-,NOECHO\n"));           /* the PLAN example */
    n = proto_fmt_reading(buf, sizeof buf, 1354, MODE_LOCK, 94.0f, 0.0f, READING_FAILED);
    CHECK(LINE_IS(n, "R,1354,LOCK,94.0,-,FAIL\n"));
    n = proto_fmt_reading(buf, sizeof buf, 5, MODE_MANUAL, 15.0f, 150.0f, READING_OK);
    CHECK(LINE_IS(n, "R,5,MANUAL,15.0,150.0,OK\n"));
    /* whatever dist the caller has in a NOECHO / FAIL reading, no number is sent */
    n = proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 10.0f, 99.9f, READING_NO_ECHO);
    CHECK(LINE_IS(n, "R,1,SWEEP,10.0,-,NOECHO\n"));
    n = proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 10.0f, NAN, READING_FAILED);
    CHECK(LINE_IS(n, "R,1,SWEEP,10.0,-,FAIL\n"));
    n = proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 10.0f, -1.0f, READING_NO_ECHO);
    CHECK(LINE_IS(n, "R,1,SWEEP,10.0,-,NOECHO\n"));
    /* 1 decimal place, rounded; 0 and the limits */
    n = proto_fmt_reading(buf, sizeof buf, 0, MODE_SWEEP, 0.0f, 0.0f, READING_OK);
    CHECK(LINE_IS(n, "R,0,SWEEP,0.0,0.0,OK\n"));                 /* an OK reading at 0.0 is still a number */
    n = proto_fmt_reading(buf, sizeof buf, 0, MODE_SWEEP, 180.0f, 3.0f, READING_OK);
    CHECK(LINE_IS(n, "R,0,SWEEP,180.0,3.0,OK\n"));
    n = proto_fmt_reading(buf, sizeof buf, 0, MODE_SWEEP, 17.0f, 52.34f, READING_OK);
    CHECK(LINE_IS(n, "R,0,SWEEP,17.0,52.3,OK\n"));
    n = proto_fmt_reading(buf, sizeof buf, 0, MODE_SWEEP, 17.0f, 52.36f, READING_OK);
    CHECK(LINE_IS(n, "R,0,SWEEP,17.0,52.4,OK\n"));
    n = proto_fmt_reading(buf, sizeof buf, 0, MODE_SWEEP, 17.04f, 5.0f, READING_OK);
    CHECK(LINE_IS(n, "R,0,SWEEP,17.0,5.0,OK\n"));
    n = proto_fmt_reading(buf, sizeof buf, UINT32_MAX, MODE_SWEEP, 90.5f, 1.0f, READING_OK);
    CHECK(LINE_IS(n, "R,4294967295,SWEEP,90.5,1.0,OK\n"));       /* t_ms wraps at 49 days: still 10 digits */
    n = proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 90.0f, 1e30f, READING_OK);
    CHECK(n > 0 && n < PROTO_FMT_MAX_LINE);                      /* the worst-case dist still fits */

    printf("R line: refused (0, empty string), never a malformed line\n");
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 90.0f, NAN, READING_OK) == 0 && buf[0] == '\0');
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 90.0f, INFINITY, READING_OK) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 90.0f, -0.5f, READING_OK) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, NAN, 10.0f, READING_OK) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, -0.1f, 10.0f, READING_OK) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 180.1f, 10.0f, READING_OK) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, INFINITY, 10.0f, READING_NO_ECHO) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_COUNT, 90.0f, 10.0f, READING_OK) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, (app_mode_t)-1, 90.0f, 10.0f, READING_OK) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 90.0f, 10.0f, READING_NONE) == 0);
    CHECK(proto_fmt_reading(buf, sizeof buf, 1, MODE_SWEEP, 90.0f, 10.0f, (reading_status_t)9) == 0);
}

static void test_mode(void)
{
    printf("M line: every mode x paused x fault\n");
    static const char *names[] = {"SWEEP", "LOCK", "MANUAL"};
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int p = 0; p < 2; p++) {
            for (int f = 0; f < 2; f++) {
                char want[64];
                snprintf(want, sizeof want, "M,777,%s,%d,%d\n", names[m], p, f);
                size_t n = proto_fmt_mode(buf, sizeof buf, 777, (app_mode_t)m, p, f);
                CHECK(LINE_IS(n, want));
            }
        }
    }
    size_t n = proto_fmt_mode(buf, sizeof buf, 0, MODE_SWEEP, false, false);
    CHECK(LINE_IS(n, "M,0,SWEEP,0,0\n"));
    n = proto_fmt_mode(buf, sizeof buf, UINT32_MAX, MODE_LOCK, true, true);
    CHECK(LINE_IS(n, "M,4294967295,LOCK,1,1\n"));
    n = proto_fmt_mode(buf, sizeof buf, 1000, MODE_MANUAL, true, false);
    CHECK(LINE_IS(n, "M,1000,MANUAL,1,0\n"));                    /* the pause heartbeat */
    CHECK(proto_fmt_mode(buf, sizeof buf, 1, MODE_COUNT, false, false) == 0 && buf[0] == '\0');
    CHECK(proto_fmt_mode(buf, sizeof buf, 1, (app_mode_t)-3, false, false) == 0);
}

static void test_track(void)
{
    printf("T line: SEARCH '-', CAND / LOCK numbers, edge\n");
    size_t n;
    target_track_t t = track(TRACK_SEARCHING, 0, 0, 0, 0, false, false);
    n = proto_fmt_track(buf, sizeof buf, 5230, &t);
    CHECK(LINE_IS(n, "T,5230,SEARCH,-,-,-,-,0\n"));              /* the PLAN example */
    /* SEARCH ignores whatever is left in the target: still '-' and edge 0 */
    t = track(TRACK_SEARCHING, 90.0f, 80.0f, 100.0f, 50.0f, true, true);
    n = proto_fmt_track(buf, sizeof buf, 5230, &t);
    CHECK(LINE_IS(n, "T,5230,SEARCH,-,-,-,-,0\n"));
    t = track(TRACK_SEARCHING, NAN, NAN, NAN, NAN, false, false);
    n = proto_fmt_track(buf, sizeof buf, 1, &t);
    CHECK(LINE_IS(n, "T,1,SEARCH,-,-,-,-,0\n"));

    t = track(TRACK_CANDIDATE, 90.0f, 82.0f, 98.0f, 52.3f, false, true);
    n = proto_fmt_track(buf, sizeof buf, 9000, &t);
    CHECK(LINE_IS(n, "T,9000,CAND,90.0,82.0,98.0,52.3,0\n"));
    t = track(TRACK_LOCKED, 91.5f, 85.0f, 98.0f, 40.0f, false, true);
    n = proto_fmt_track(buf, sizeof buf, 12000, &t);
    CHECK(LINE_IS(n, "T,12000,LOCK,91.5,85.0,98.0,40.0,0\n"));
    t = track(TRACK_LOCKED, 17.0f, 15.0f, 19.0f, 60.0f, true, true);   /* D-EDGE */
    n = proto_fmt_track(buf, sizeof buf, 12060, &t);
    CHECK(LINE_IS(n, "T,12060,LOCK,17.0,15.0,19.0,60.0,1\n"));
    t = track(TRACK_CANDIDATE, 163.0f, 161.0f, 165.0f, 60.0f, true, true);
    n = proto_fmt_track(buf, sizeof buf, 12060, &t);
    CHECK(LINE_IS(n, "T,12060,CAND,163.0,161.0,165.0,60.0,1\n"));
    t = track(TRACK_LOCKED, 0.0f, 0.0f, 180.0f, 0.0f, false, true);    /* limits */
    n = proto_fmt_track(buf, sizeof buf, UINT32_MAX, &t);
    CHECK(LINE_IS(n, "T,4294967295,LOCK,0.0,0.0,180.0,0.0,0\n"));
    t = track(TRACK_LOCKED, 90.04f, 80.06f, 99.96f, 52.25f, false, true);   /* 1 decimal, rounded */
    n = proto_fmt_track(buf, sizeof buf, 1, &t);
    CHECK(n > 0 && strncmp(buf, "T,1,LOCK,90.0,80.1,100.0,", 25) == 0);
    t = track(TRACK_LOCKED, 90.0f, 80.0f, 100.0f, 1e30f, false, true);
    n = proto_fmt_track(buf, sizeof buf, UINT32_MAX, &t);
    CHECK(n > 0 && n < PROTO_FMT_MAX_LINE);                      /* worst-case length fits */

    printf("T line: refused\n");
    CHECK(proto_fmt_track(buf, sizeof buf, 1, NULL) == 0 && buf[0] == '\0');
    t = track(TRACK_LOCKED, 90.0f, 80.0f, 100.0f, 50.0f, false, false);      /* not valid */
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0 && buf[0] == '\0');
    t = track(TRACK_CANDIDATE, 90.0f, 80.0f, 100.0f, 50.0f, false, false);
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0);
    t = track(TRACK_LOCKED, NAN, 80.0f, 100.0f, 50.0f, false, true);
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0);
    t = track(TRACK_LOCKED, 90.0f, INFINITY, 100.0f, 50.0f, false, true);
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0);
    t = track(TRACK_LOCKED, 90.0f, 80.0f, 181.0f, 50.0f, false, true);
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0);
    t = track(TRACK_LOCKED, 90.0f, 80.0f, 100.0f, NAN, false, true);
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0);
    t = track(TRACK_LOCKED, 90.0f, 80.0f, 100.0f, -5.0f, false, true);
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0);
    t = track((track_state_t)7, 90.0f, 80.0f, 100.0f, 50.0f, false, true);
    CHECK(proto_fmt_track(buf, sizeof buf, 1, &t) == 0);
}

static void test_buffer(void)
{
    printf("buffer: exact fit, one short, none\n");
    const char *line = "R,1234,SWEEP,90.0,52.3,OK\n";
    const size_t len = strlen(line);                             /* 26 */
    char small[64];
    memset(small, 'x', sizeof small);
    size_t n = proto_fmt_reading(small, len + 1, 1234, MODE_SWEEP, 90.0f, 52.3f, READING_OK);
    CHECK(n == len && strcmp(small, line) == 0);                 /* fits exactly, NUL included */
    n = proto_fmt_reading(small, len, 1234, MODE_SWEEP, 90.0f, 52.3f, READING_OK);
    CHECK(n == 0 && small[0] == '\0');                           /* never a truncated line */
    CHECK(proto_fmt_reading(small, 1, 1234, MODE_SWEEP, 90.0f, 52.3f, READING_OK) == 0 && small[0] == '\0');
    small[0] = 'x';
    CHECK(proto_fmt_reading(small, 0, 1234, MODE_SWEEP, 90.0f, 52.3f, READING_OK) == 0 && small[0] == 'x');
    CHECK(proto_fmt_mode(small, 0, 1, MODE_SWEEP, false, false) == 0);
    CHECK(proto_fmt_track(small, 0, 1, NULL) == 0);
    CHECK(proto_fmt_mode(small, 14, 0, MODE_SWEEP, false, false) == 0);   /* "M,0,SWEEP,0,0\n" is 14 + NUL */
    CHECK(proto_fmt_mode(small, 15, 0, MODE_SWEEP, false, false) == 14);
    target_track_t t = track(TRACK_SEARCHING, 0, 0, 0, 0, false, false);
    CHECK(proto_fmt_track(small, 23, 5230, &t) == 0);                     /* 23 chars + NUL needed */
    CHECK(proto_fmt_track(small, 25, 5230, &t) == 24);
}

static void test_one_line(void)
{
    printf("every line: one line, ends in '\\n', only printable characters, fits PROTO_FMT_MAX_LINE\n");
    int ok = 1;
    for (int m = 0; m < MODE_COUNT; m++) {
        for (int s = READING_OK; s <= READING_FAILED; s++) {
            for (float a = 0.0f; a <= 180.0f; a += 7.3f) {
                size_t n = proto_fmt_reading(buf, sizeof buf, 123456u * (unsigned)m, (app_mode_t)m, a, 3.0f + a / 2.0f,
                                             (reading_status_t)s);
                if (n == 0 || buf[n - 1] != '\n' || strlen(buf) != n || strchr(buf, '\n') != buf + n - 1) ok = 0;
                for (size_t i = 0; i + 1 < n; i++) if (buf[i] < 0x20 || buf[i] > 0x7e) ok = 0;
            }
        }
    }
    CHECK(ok);
}

int main(void)
{
    printf("test_proto_fmt\n");
    test_reading();
    test_mode();
    test_track();
    test_buffer();
    test_one_line();
    return TEST_RESULT();
}

/**
 * @file test_button_calc.c
 * @brief Host tests for button_step (debounce, SHORT / LONG). Written by Claude
 *        (Anthropic) for Joe Gould. Debounce 30 ms, long press 800 ms, polled every 10 ms.
 */
#include <stdint.h>
#include <string.h>
#include "button.h"
#include "test_util.h"

#define DEB 30u
#define LONG 800u

static button_t b;
static uint32_t now;

static void reset(uint32_t start)
{
    memset(&b, 0, sizeof b);
    b.cfg = (button_cfg_t){.gpio = 6, .debounce_ms = DEB, .long_press_ms = LONG};
    now = start;
}

/* Hold the raw level for ms (polled every 10 ms); return the events seen. */
static int hold(bool level, uint32_t ms, button_evt_t *last)
{
    int events = 0;
    for (uint32_t t = 0; t < ms; t += 10) {
        now += 10;
        button_evt_t e = button_step(&b, level, now);
        if (e != BUTTON_EVT_NONE) {
            events++;
            *last = e;
        }
    }
    return events;
}

static void test_short_long(void)
{
    printf("short and long press, reported once on release\n");
    button_evt_t e = BUTTON_EVT_NONE;
    reset(1000);
    CHECK(hold(false, 100, &e) == 0);
    CHECK(hold(true, 200, &e) == 0);                 /* nothing while held */
    CHECK(hold(false, 100, &e) == 1 && e == BUTTON_EVT_SHORT);
    CHECK(hold(false, 500, &e) == 0);                /* once only */

    reset(1000);
    hold(true, 1000, &e);
    CHECK(hold(false, 100, &e) == 1 && e == BUTTON_EVT_LONG);

    /* the boundary: held (press counted after debounce) for exactly LONG ms is LONG, one poll less is SHORT */
    reset(0);
    hold(true, DEB + 10, &e);                        /* debounced press at t = 40 (first poll 10, change seen 10, stable at 40) */
    uint32_t pressed_at = b.pressed_at_ms;
    CHECK(b.stable_pressed);
    now = pressed_at + LONG - 10;
    CHECK(button_step(&b, false, now) == BUTTON_EVT_NONE);          /* release seen: starts the debounce */
    now += DEB;
    e = button_step(&b, false, now);
    CHECK(e == BUTTON_EVT_LONG);                     /* debounce delay counts toward the hold: LONG */
}

static void test_bounce(void)
{
    printf("bounce shorter than the debounce time is ignored\n");
    button_evt_t e = BUTTON_EVT_NONE;
    reset(0);
    int events = 0;
    /* press with 3 bounces of 10 ms, then a clean hold, then release with bounces */
    bool seq[] = {1, 0, 1, 0, 1, 0, 1};
    for (size_t i = 0; i < sizeof seq; i++) { now += 10; events += button_step(&b, seq[i], now) != BUTTON_EVT_NONE; }
    CHECK(events == 0);
    events = hold(true, 100, &e);
    CHECK(events == 0 && b.stable_pressed);
    bool rel[] = {0, 1, 0, 1, 0};
    for (size_t i = 0; i < sizeof rel; i++) { now += 10; events += button_step(&b, rel[i], now) != BUTTON_EVT_NONE; }
    CHECK(events == 0 && b.stable_pressed);          /* still pressed: the glitches did not release it */
    events = hold(false, 100, &e);
    CHECK(events == 1 && e == BUTTON_EVT_SHORT);

    /* a glitch shorter than the debounce on an idle button gives nothing */
    reset(0);
    events = 0;
    events += hold(true, 20, &e);
    events += hold(false, 200, &e);
    CHECK(events == 0 && !b.stable_pressed);
}

static void test_two_presses_and_wrap(void)
{
    printf("two presses in a row; millisecond counter wrap\n");
    button_evt_t e = BUTTON_EVT_NONE;
    reset(0);
    hold(true, 100, &e);
    CHECK(hold(false, 100, &e) == 1 && e == BUTTON_EVT_SHORT);
    hold(true, 1000, &e);
    CHECK(hold(false, 100, &e) == 1 && e == BUTTON_EVT_LONG);
    hold(true, 100, &e);
    CHECK(hold(false, 100, &e) == 1 && e == BUTTON_EVT_SHORT);

    reset(UINT32_MAX - 150u);                        /* wraps during the press */
    hold(false, 50, &e);
    hold(true, 300, &e);
    CHECK(hold(false, 100, &e) == 1 && e == BUTTON_EVT_SHORT);
    reset(UINT32_MAX - 500u);
    hold(true, 1200, &e);
    CHECK(hold(false, 100, &e) == 1 && e == BUTTON_EVT_LONG);
}

static void test_zero_debounce(void)
{
    printf("debounce 0: the second poll with the same level counts\n");
    button_evt_t e = BUTTON_EVT_NONE;
    reset(0);
    b.cfg.debounce_ms = 0;
    CHECK(button_step(&b, true, 10) == BUTTON_EVT_NONE);   /* change seen */
    CHECK(button_step(&b, true, 20) == BUTTON_EVT_NONE);   /* press counted */
    CHECK(b.stable_pressed);
    CHECK(button_step(&b, false, 30) == BUTTON_EVT_NONE);
    e = button_step(&b, false, 40);
    CHECK(e == BUTTON_EVT_SHORT);
}

int main(void)
{
    printf("test_button_calc\n");
    test_short_long();
    test_bounce();
    test_two_presses_and_wrap();
    test_zero_debounce();
    return TEST_RESULT();
}

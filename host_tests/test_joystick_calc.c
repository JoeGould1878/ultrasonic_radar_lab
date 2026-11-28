/**
 * @file test_joystick_calc.c
 * @brief Host tests for joystick_normalise (I1). Written by Claude (Anthropic) for Joe Gould.
 *        12-bit ADC: full scale 4095, a centre near 2048, APP_JOY_DEADZONE 0.10.
 */
#include <limits.h>
#include <math.h>
#include "joystick.h"
#include "test_util.h"

#define FS 4095
#define DZ 0.10f

static void test_centre_and_limits(void)
{
    printf("normalise: centre, limits, out of range\n");
    CHECK_NEAR(joystick_normalise(2048, 2048, FS, DZ), 0.0, 0);
    CHECK_NEAR(joystick_normalise(0, 2048, FS, DZ), -1.0, 1e-6);
    CHECK_NEAR(joystick_normalise(FS, 2048, FS, DZ), 1.0, 1e-6);
    CHECK_NEAR(joystick_normalise(-500, 2048, FS, DZ), -1.0, 0);     /* clamped */
    CHECK_NEAR(joystick_normalise(5000, 2048, FS, DZ), 1.0, 0);
    CHECK_NEAR(joystick_normalise(INT_MAX, 2048, FS, DZ), 1.0, 0);
    CHECK_NEAR(joystick_normalise(INT_MIN, 2048, FS, DZ), -1.0, 0);
    /* a centre that is not at mid-scale still reaches both ends */
    CHECK_NEAR(joystick_normalise(0, 1900, FS, DZ), -1.0, 1e-6);
    CHECK_NEAR(joystick_normalise(FS, 1900, FS, DZ), 1.0, 1e-6);
    CHECK_NEAR(joystick_normalise(1900, 1900, FS, DZ), 0.0, 0);
    CHECK_NEAR(joystick_normalise(2100, 2100, FS, DZ), 0.0, 0);
}

static void test_deadzone(void)
{
    printf("normalise: dead zone and rescale\n");
    /* centre 2000: positive span 2095, negative span 2000. */
    const int c = 2000;
    CHECK_NEAR(joystick_normalise(c + 209, c, FS, DZ), 0.0, 0);      /* 0.0998 < dz */
    CHECK_NEAR(joystick_normalise(c - 200, c, FS, DZ), 0.0, 0);      /* exactly dz: 0 */
    CHECK(joystick_normalise(c + 210, c, FS, DZ) > 0.0f);            /* 0.1002 > dz */
    CHECK(joystick_normalise(c - 201, c, FS, DZ) < 0.0f);
    /* no jump at the edge: just outside the dead zone is just above 0 */
    CHECK(joystick_normalise(c + 211, c, FS, DZ) < 0.01f);
    /* half way between dz and full: (0.55 - 0.1) / 0.9 = 0.5 */
    CHECK_NEAR(joystick_normalise(c - 1100, c, FS, DZ), -0.5, 1e-5);
    CHECK_NEAR(joystick_normalise((int)(c + 0.55 * 2095 + 0.5), c, FS, DZ), 0.5, 1e-3);
    /* deadzone 0: no dead zone, one count moves it */
    CHECK(joystick_normalise(c + 1, c, FS, 0.0f) > 0.0f);
    CHECK(joystick_normalise(c - 1, c, FS, 0.0f) < 0.0f);
    CHECK_NEAR(joystick_normalise(c + 1, c, FS, 0.0f), 1.0 / 2095.0, 1e-9);
    /* odd deadzones */
    CHECK_NEAR(joystick_normalise(FS, c, FS, 1.0f), 0.0, 0);         /* all dead */
    CHECK_NEAR(joystick_normalise(FS, c, FS, 5.0f), 0.0, 0);
    CHECK_NEAR(joystick_normalise(FS, c, FS, NAN), 1.0, 1e-6);       /* NaN = 0 */
    CHECK_NEAR(joystick_normalise(FS, c, FS, -0.5f), 1.0, 1e-6);     /* negative = 0 */
    CHECK_NEAR(joystick_normalise(FS, c, FS, 0.99f), 1.0, 1e-5);
}

static void test_odd_inputs(void)
{
    printf("normalise: odd centres and scales\n");
    CHECK_NEAR(joystick_normalise(100, 0, FS, DZ), 0.0, 0);          /* centre at 0: no room below... */
    CHECK_NEAR(joystick_normalise(FS, 0, FS, DZ), 1.0, 1e-6);        /* ...and the whole range above */
    CHECK_NEAR(joystick_normalise(0, FS, FS, DZ), -1.0, 1e-6);       /* centre at the top: the whole range below */
    CHECK_NEAR(joystick_normalise(-1, 0, FS, DZ), 0.0, 0);           /* no room below a centre of 0 */
    CHECK_NEAR(joystick_normalise(FS + 5, FS, FS, DZ), 0.0, 0);      /* no room above a centre of FS */
    CHECK_NEAR(joystick_normalise(100, 2048, 0, DZ), 0.0, 0);        /* bad full scale */
    CHECK_NEAR(joystick_normalise(100, 2048, -4, DZ), 0.0, 0);
    /* centre below 0 (bad calibration): span above is FS + 10 = 4105; (2010/4105 - 0.1) / 0.9 */
    CHECK_NEAR(joystick_normalise(2000, -10, FS, DZ), (2010.0 / 4105.0 - 0.1) / 0.9, 1e-5);
    CHECK_NEAR(joystick_normalise(5100, 5000, FS, DZ), 0.0, 0);      /* centre above full scale: no room above */
    CHECK_NEAR(joystick_normalise(0, 5000, FS, DZ), -1.0, 1e-6);
    CHECK_NEAR(joystick_normalise(INT_MAX, INT_MIN, INT_MAX, DZ), 1.0, 0);   /* no overflow */
    CHECK_NEAR(joystick_normalise(INT_MIN, INT_MAX, INT_MAX, DZ), -1.0, 0);
}

static void test_sweep(void)
{
    printf("normalise: every count, always -1..+1, monotonic, odd\n");
    for (int centre = 1900; centre <= 2200; centre += 100) {
        float prev = -2.0f;
        int in_range = 1, mono = 1, finite = 1;
        for (int raw = -20; raw <= FS + 20; raw++) {
            float x = joystick_normalise(raw, centre, FS, DZ);
            if (!isfinite(x)) finite = 0;
            if (x < -1.0f || x > 1.0f) in_range = 0;
            if (x < prev) mono = 0;
            prev = x;
        }
        CHECK(in_range);
        CHECK(mono);
        CHECK(finite);
    }
    /* symmetric about the centre when both sides have the same span */
    int sym = 1;
    for (int d = 0; d <= 2047; d++) {
        if (fabsf(joystick_normalise(2047 + d, 2047, 4094, DZ) +
                  joystick_normalise(2047 - d, 2047, 4094, DZ)) > 1e-6f) sym = 0;
    }
    CHECK(sym);
}

int main(void)
{
    printf("test_joystick_calc\n");
    test_centre_and_limits();
    test_deadzone();
    test_odd_inputs();
    test_sweep();
    return TEST_RESULT();
}

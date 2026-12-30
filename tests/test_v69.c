/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v69 host tests: measured DPI calibration.
 * Covers exact DPI math, quality gates (too short/fast, not
 * straight, drift, distance, range), timeout, jitter arming,
 * deviation/suggestion and verdicts. */
#include "../src/kbm_v69.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define MS 1000000ull

/* Feed n reports of (dx,dy), 8 ms apart starting at t. */
static uint64_t swipe(KbmV69State *s, uint64_t t, int n,
                      int32_t dx, int32_t dy) {
    for (int i = 0; i < n; i++) {
        kbm_v69_feed(s, dx, dy, t);
        t += 8 * MS;
    }
    return t;
}

int main(void) {
    KbmV69Diag d;
    uint64_t t0 = 1000 * MS;

    /* not_collected / idle shapes */
    kbm_v69_diag(NULL, 0, 800, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.collected);
    CHECK(d.informed_dpi == 800 && d.measured_dpi == 0);
    {
        KbmV69State s; kbm_v69_init(&s);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(d.collected && !strcmp(d.verdict, "idle"));
        CHECK(kbm_v69_stop(&s, t0) == 0); /* nothing armed */
    }

    /* exact math: 1600 DPI over 10.0 cm = 1600*10/2.54 = 6299.2
     * counts. Feed 6300 counts -> measured 1600 (rounded). */
    {
        KbmV69State s;
        CHECK(kbm_v69_start(&s, 100, 800, t0) == 0);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "armed_waiting_move"));
        /* jitter below threshold does not start the clock */
        kbm_v69_feed(&s, 1, 0, t0 + 100 * MS);
        kbm_v69_feed(&s, 0, 1, t0 + 108 * MS);
        CHECK(s.phase == KBM_V69_ARMED && s.reports == 0);
        uint64_t t = swipe(&s, t0 + 200 * MS, 63, 100, 0);
        CHECK(s.phase == KBM_V69_MEASURING);
        CHECK(kbm_v69_stop(&s, t) == 1);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "measured_ok"));
        CHECK(d.measured_dpi == 1600);
        CHECK(d.suggested_dpi == 1600);
        CHECK(d.deviation_pct == 100); /* 1600 vs informed 800 */
        CHECK(d.straight_pct == 100 && d.drift_pct == 0);
        CHECK(d.counts_x == 6300 && d.reports == 63);
        CHECK(d.duration_ms == 62 * 8);
        /* stop again is idempotent, apply marks once */
        CHECK(kbm_v69_stop(&s, t + MS) == 1);
        kbm_v69_mark_applied(&s);
        kbm_v69_diag(&s, 1, 1600, &d);
        CHECK(d.applied && !strcmp(d.verdict, "applied"));
        CHECK(d.deviation_pct == 0);
    }

    /* leftward swipe measures the same (abs) */
    {
        KbmV69State s;
        kbm_v69_start(&s, 200, 800, t0); /* 20 cm */
        uint64_t t = swipe(&s, t0, 63, -100, 0);
        CHECK(kbm_v69_stop(&s, t) == 1);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(d.measured_dpi == 800 && d.deviation_pct == 0);
    }

    /* distance gate */
    {
        KbmV69State s;
        CHECK(kbm_v69_start(&s, 49, 800, t0) == -1);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "refused_distance"));
        CHECK(kbm_v69_start(&s, 501, 800, t0) == -1);
        CHECK(kbm_v69_start(&s, 50, 800, t0) == 0);
        CHECK(kbm_v69_start(&s, 500, 800, t0) == 0);
    }

    /* too short: 200 counts over 10 cm */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 800, t0);
        uint64_t t = swipe(&s, t0, 50, 4, 0);
        CHECK(kbm_v69_stop(&s, t) == 0);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "refused_too_short"));
        CHECK(d.measured_dpi > 0); /* shown, not believed */
        kbm_v69_mark_applied(&s);   /* refused never applies */
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!d.applied);
    }

    /* too fast: enough counts inside 100 ms */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 800, t0);
        for (int i = 0; i < 10; i++)
            kbm_v69_feed(&s, 400, 0, t0 + (uint64_t)i * 10 * MS);
        CHECK(kbm_v69_stop(&s, t0 + 100 * MS) == 0);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "refused_too_fast"));
    }

    /* not straight: out and back, net small vs path */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 800, t0);
        uint64_t t = swipe(&s, t0, 40, 100, 0);
        t = swipe(&s, t, 20, -100, 0);
        CHECK(kbm_v69_stop(&s, t) == 0);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "refused_not_straight"));
        CHECK(d.straight_pct == 33);
        CHECK(d.reversals == 1);
    }

    /* drift: diagonal swipe */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 800, t0);
        uint64_t t = swipe(&s, t0, 63, 100, 40);
        CHECK(kbm_v69_stop(&s, t) == 0);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "refused_drift"));
        CHECK(d.drift_pct == 40);
    }

    /* small drift inside the gate passes */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 800, t0);
        uint64_t t = swipe(&s, t0, 63, 100, 10);
        CHECK(kbm_v69_stop(&s, t) == 1);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(d.drift_pct == 10 && d.measured_dpi == 1600);
    }

    /* timeout while armed and while measuring */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 800, t0);
        kbm_v69_tick(&s, t0 + 30001 * MS);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "refused_timeout"));
        kbm_v69_start(&s, 100, 800, t0);
        swipe(&s, t0, 10, 100, 0);
        kbm_v69_feed(&s, 100, 0, t0 + 30001 * MS);
        CHECK(s.phase == KBM_V69_REFUSED);
        CHECK(kbm_v69_stop(&s, t0 + 30002 * MS) == 0);
    }

    /* dpi range: absurd counts over 5 cm */
    {
        KbmV69State s;
        kbm_v69_start(&s, 50, 800, t0);
        uint64_t t = swipe(&s, t0, 100, 1000, 0);
        CHECK(kbm_v69_stop(&s, t) == 0);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "refused_dpi_range"));
    }

    /* cancel returns to a named idle; feed after done ignored */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 800, t0);
        swipe(&s, t0, 10, 100, 0);
        kbm_v69_cancel(&s);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(!strcmp(d.verdict, "cancelled") && d.counts_x == 0);
        kbm_v69_start(&s, 100, 800, t0);
        uint64_t t = swipe(&s, t0, 63, 100, 0);
        CHECK(kbm_v69_stop(&s, t) == 1);
        kbm_v69_feed(&s, 5000, 0, t + MS);
        kbm_v69_diag(&s, 1, 800, &d);
        CHECK(d.counts_x == 6300 && d.measured_dpi == 1600);
    }

    /* suggestion rounds to nearest 50, deviation signed */
    {
        KbmV69State s;
        kbm_v69_start(&s, 100, 1600, t0);
        /* 1250 DPI over 10 cm = 4921 counts */
        uint64_t t = swipe(&s, t0, 49, 100, 0);
        kbm_v69_feed(&s, 21, 0, t);
        CHECK(kbm_v69_stop(&s, t + 8 * MS) == 1);
        kbm_v69_diag(&s, 1, 1600, &d);
        CHECK(d.measured_dpi == 1250 && d.suggested_dpi == 1250);
        CHECK(d.deviation_pct == -21);
    }

    printf("test_v69: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

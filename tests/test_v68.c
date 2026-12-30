/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v68 host tests: event-driven early wake policy.
 * Covers wake/save accounting, grid-soon and rate-cap suppression
 * (deduped per event stamp), stale events, 60/120/250 Hz rules,
 * window roll, rate change and verdicts. */
#include "../src/kbm_v68.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define MS 1000000ull
#define US 1000ull

int main(void) {
    KbmV68Diag d;
    uint64_t t0 = 1000 * MS; /* arbitrary monotonic base */

    /* not_collected / waiting shapes */
    kbm_v68_diag(NULL, 0, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.collected);
    {
        KbmV68State s; kbm_v68_init(&s);
        kbm_v68_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "waiting_events"));
        /* no event: never wakes, nothing counted */
        CHECK(kbm_v68_decide(&s, 250, t0, t0 + 4 * MS, t0, 0)
              == KBM_V68_WAIT_NONE);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.wakes_total == 0 && d.window_wakes == 0);
    }
    CHECK(kbm_v68_decide(NULL, 250, t0, t0 + 4 * MS, t0, t0 + MS)
          == KBM_V68_WAIT_NONE);

    /* 250 Hz: event 0.5 ms after tick, deadline in 3.5 ms -> wake,
     * saved 3500 us, event age 0 (checked at arrival). */
    {
        KbmV68State s; kbm_v68_init(&s);
        uint64_t evt = t0 + 500 * US;
        CHECK(kbm_v68_decide(&s, 250, evt, t0 + 4 * MS, t0, evt)
              == KBM_V68_WAKE);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.hz == 250 && d.period_us == 4000);
        CHECK(d.window_wakes == 1 && d.saved_mean_us == 3500);
        CHECK(d.saved_max_us == 3500 && d.event_age_mean_us == 0);
        CHECK(!strcmp(d.verdict, "warming_up"));

        /* rate cap: another event 1 ms later (< period/2 = 2 ms)
         * is suppressed once, however many slices re-check it */
        uint64_t evt2 = evt + 1 * MS;
        for (int i = 0; i < 5; ++i)
            CHECK(kbm_v68_decide(&s, 250, evt2 + (uint64_t)i * 100 * US,
                                 t0 + 4 * MS, evt, evt2)
                  == KBM_V68_WAIT_MIN_INTERVAL);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.window_suppressed_cap == 1 && d.window_wakes == 1);

        /* cap expires at exactly period/2 after the early tick */
        uint64_t evt3 = evt + 2 * MS;
        CHECK(kbm_v68_decide(&s, 250, evt3, t0 + 8 * MS, evt, evt3)
              == KBM_V68_WAKE);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.window_wakes == 2 && d.saved_max_us == 5500);
    }

    /* grid-soon: remaining <= period/4 rides the grid, deduped;
     * remaining just above period/4 wakes */
    {
        KbmV68State s; kbm_v68_init(&s);
        uint64_t evt = t0 + 3 * MS; /* 1 ms before deadline = p/4 */
        CHECK(kbm_v68_decide(&s, 250, evt, t0 + 4 * MS, t0, evt)
              == KBM_V68_WAIT_SOON);
        CHECK(kbm_v68_decide(&s, 250, evt + 100 * US, t0 + 4 * MS,
                             t0, evt) == KBM_V68_WAIT_SOON);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.window_suppressed_soon == 1 && d.window_wakes == 0);
        uint64_t evt2 = t0 + 3 * MS - 1 * US; /* remaining 1001 us */
        CHECK(kbm_v68_decide(&s, 250, evt2, t0 + 4 * MS, t0, evt2)
              == KBM_V68_WAKE);
        /* past deadline: remaining 0, grid tick is due, no wake */
        uint64_t evt3 = t0 + 9 * MS;
        CHECK(kbm_v68_decide(&s, 250, evt3, t0 + 8 * MS, t0, evt3)
              == KBM_V68_WAIT_SOON);
    }

    /* stale event (served by last tick) never wakes */
    {
        KbmV68State s; kbm_v68_init(&s);
        CHECK(kbm_v68_decide(&s, 250, t0 + MS, t0 + 4 * MS,
                             t0 + MS, t0 + MS)
              == KBM_V68_WAIT_STALE_EVENT);
        CHECK(kbm_v68_decide(&s, 250, t0 + MS, t0 + 4 * MS,
                             t0 + 2 * MS, t0 + MS)
              == KBM_V68_WAIT_STALE_EVENT);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.window_wakes == 0 && d.window_suppressed_cap == 0 &&
              d.window_suppressed_soon == 0);
    }

    /* 60 Hz: period 16666 us; event right after tick saves ~16 ms;
     * cap is period/2 ~8.3 ms; unknown hz reads as 250 */
    {
        KbmV68State s; kbm_v68_init(&s);
        uint64_t evt = t0 + MS;
        CHECK(kbm_v68_decide(&s, 60, evt, t0 + 16666 * US, t0, evt)
              == KBM_V68_WAKE);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.hz == 60 && d.period_us == 16666);
        CHECK(d.saved_mean_us == 15666);
        uint64_t evt2 = evt + 8 * MS; /* inside 8.333 ms cap */
        CHECK(kbm_v68_decide(&s, 60, evt2, t0 + 33333 * US, evt, evt2)
              == KBM_V68_WAIT_MIN_INTERVAL);
        /* rate change restarts the window, cumulative survives */
        uint64_t evt3 = t0 + 100 * MS;
        CHECK(kbm_v68_decide(&s, 999, evt3, evt3 + 3 * MS,
                             evt3 - MS, evt3) == KBM_V68_WAKE);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.hz == 250 && d.wakes_total == 2 &&
              d.window_wakes == 1);
    }

    /* verdicts: active / capped / riding_grid over a full window */
    {
        KbmV68State s; kbm_v68_init(&s);
        for (int i = 0; i < 25; ++i) {
            uint64_t base = t0 + (uint64_t)i * 100 * MS;
            uint64_t evt = base + MS;
            kbm_v68_decide(&s, 250, evt, base + 4 * MS, base, evt);
        }
        kbm_v68_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "early_wake_active"));
        CHECK(d.saved_p50_us >= 2000 && d.saved_p95_us >= 2000);
    }
    {
        KbmV68State s; kbm_v68_init(&s);
        /* 1 wake then a burst of distinct events inside the cap */
        uint64_t evt = t0 + MS;
        kbm_v68_decide(&s, 250, evt, t0 + 4 * MS, t0, evt);
        for (int i = 1; i <= 24; ++i) {
            uint64_t e = evt + (uint64_t)i * 50 * US;
            kbm_v68_decide(&s, 250, e, t0 + 4 * MS, evt, e);
        }
        kbm_v68_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "rate_capped"));
        CHECK(d.window_suppressed_cap == 24);
    }
    {
        KbmV68State s; kbm_v68_init(&s);
        for (int i = 0; i < 25; ++i) {
            uint64_t base = t0 + (uint64_t)i * 100 * MS;
            uint64_t evt = base + 3500 * US; /* 0.5 ms before grid */
            kbm_v68_decide(&s, 250, evt, base + 4 * MS, base, evt);
        }
        kbm_v68_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "riding_grid"));
    }

    /* window rolls after 5 s; cumulative survives */
    {
        KbmV68State s; kbm_v68_init(&s);
        uint64_t evt = t0 + MS;
        kbm_v68_decide(&s, 250, evt, t0 + 4 * MS, t0, evt);
        uint64_t later = t0 + 6000 * MS;
        uint64_t evt2 = later + MS;
        CHECK(kbm_v68_decide(&s, 250, evt2, later + 4 * MS,
                             later, evt2) == KBM_V68_WAKE);
        kbm_v68_diag(&s, 1, &d);
        CHECK(d.window_wakes == 1 && d.wakes_total == 2);
    }

    printf("test_v68: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

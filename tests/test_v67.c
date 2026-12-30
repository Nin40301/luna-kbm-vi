/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v67 host tests: raw movement age at flush.
 * Covers the ns accumulator drain (exact stale boundary, batch
 * age oldest/newest/counts-weighted, future stamps, conservation)
 * and the v67 window/verdict aggregation. */
#include "../src/kbm_v67.h"
#include "../src/kbm_v26.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define MS 1000000ull
#define US 1000ull

static void feed(KbmV67State *s, int hz, uint64_t t0, int n,
                 uint32_t reports, uint32_t oldest_us,
                 uint32_t weighted_us, uint32_t stale) {
    for (int i = 0; i < n; ++i) {
        KbmV67Flush f;
        memset(&f, 0, sizeof(f));
        f.reports = reports;
        f.stale_reports = stale;
        f.oldest_age_us = oldest_us;
        f.newest_age_us = weighted_us / 2;
        f.weighted_age_us = weighted_us;
        kbm_v67_record(s, hz, t0 + (uint64_t)i * 4 * MS, &f);
    }
}

int main(void) {
    /* ---- accumulator ns drain: age of the delivered batch ---- */
    {
        KbmV26Accum a; kbm_v26_accum_init(&a);
        int64_t ox, oy, ddx, ddy; KbmV26DrainInfo inf;
        /* 3 reports: ages 3ms, 2ms, 1ms at drain; weights 10,1,1
         * counts -> weighted age dominated by the big old flick. */
        kbm_v26_accum_add_ex(&a, 1000 * MS, 10000, 0);
        kbm_v26_accum_add_ex(&a, 1001 * MS, 1000, 0);
        kbm_v26_accum_add_ex(&a, 1002 * MS, 0, 1000);
        kbm_v26_accum_drain_ex(&a, 1003 * MS, 250 * (int64_t)MS,
                               &ox, &oy, &ddx, &ddy, &inf);
        CHECK(ox == 11000 && oy == 1000 && ddx == 0 && ddy == 0);
        CHECK(inf.reports == 3 && inf.stale_reports == 0);
        CHECK(inf.oldest_age_us == 3000);
        CHECK(inf.newest_age_us == 1000);
        /* (3000*10000 + 2000*1000 + 1000*1000) / 12000 = 2750 */
        CHECK(inf.weighted_age_us == 2750);
        CHECK(kbm_v26_accum_conserved(&a));
    }
    /* Exact stale boundary in ns: 250.000 ms delivered,
     * 250.001 ms dropped (ms stamps could not tell these apart). */
    {
        KbmV26Accum a; kbm_v26_accum_init(&a);
        int64_t ox, oy; KbmV26DrainInfo inf;
        kbm_v26_accum_add_ex(&a, 1000 * MS, 5000, 0);
        kbm_v26_accum_drain_ex(&a, 1250 * MS, 250 * (int64_t)MS,
                               &ox, &oy, NULL, NULL, &inf);
        CHECK(ox == 5000 && inf.stale_reports == 0);
        kbm_v26_accum_add_ex(&a, 1000 * MS, 5000, 0);
        kbm_v26_accum_drain_ex(&a, 1250 * MS + 1 * US,
                               250 * (int64_t)MS,
                               &ox, &oy, NULL, NULL, &inf);
        CHECK(ox == 0 && inf.reports == 0 && inf.stale_reports == 1);
        CHECK(kbm_v26_accum_conserved(&a));
    }
    /* Future stamp (clock stepped back): age 0, counted, delivered. */
    {
        KbmV26Accum a; kbm_v26_accum_init(&a);
        int64_t ox, oy; KbmV26DrainInfo inf;
        kbm_v26_accum_add_ex(&a, 2000 * MS, 3000, -1000);
        kbm_v26_accum_drain_ex(&a, 1500 * MS, 250 * (int64_t)MS,
                               &ox, &oy, NULL, NULL, &inf);
        CHECK(ox == 3000 && oy == -1000);
        CHECK(inf.future_reports == 1 && inf.oldest_age_us == 0);
        CHECK(inf.weighted_age_us == 0);
        CHECK(kbm_v26_accum_conserved(&a));
    }
    /* Zero-weight batch: plain mean age fallback, no div by zero. */
    {
        KbmV26Accum a; kbm_v26_accum_init(&a);
        KbmV26DrainInfo inf;
        kbm_v26_accum_add_ex(&a, 1000 * MS, 0, 0);
        kbm_v26_accum_add_ex(&a, 1002 * MS, 0, 0);
        kbm_v26_accum_drain_ex(&a, 1004 * MS, -1,
                               NULL, NULL, NULL, NULL, &inf);
        CHECK(inf.reports == 2 && inf.weighted_age_us == 3000);
    }
    /* Empty drain: honest zeros. */
    {
        KbmV26Accum a; kbm_v26_accum_init(&a);
        KbmV26DrainInfo inf;
        kbm_v26_accum_drain_ex(&a, 1000 * MS, 250 * (int64_t)MS,
                               NULL, NULL, NULL, NULL, &inf);
        CHECK(inf.reports == 0 && inf.oldest_age_us == 0);
    }

    /* ---- v67 aggregation + verdicts ---- */
    KbmV67Diag d;
    /* not_collected shape */
    kbm_v67_diag(NULL, 0, &d);
    CHECK(d.collected == 0 && !strcmp(d.verdict, "not_collected"));
    CHECK(d.flushes == 0 && d.window_reports == 0);

    /* waiting_raw: provider present, nothing flushed yet */
    {
        KbmV67State s; kbm_v67_init(&s);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "waiting_raw"));
        /* empty flushes alone never invent an age verdict */
        feed(&s, 250, 1000 * MS, 100, 0, 0, 0, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "waiting_raw"));
        CHECK(d.flushes == 100 && d.window_reports == 0);
    }
    /* warming_up: some reports, window too small */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 250, 1000 * MS, 10, 2, 2000, 1000, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "warming_up"));
        CHECK(d.window_reports == 20);
        CHECK(d.reports_per_flush_x100 == 200);
    }
    /* fresh: weighted p95 within one 4 ms tick */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 250, 1000 * MS, 100, 2, 3000, 1500, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "fresh"));
        CHECK(d.hz == 250 && d.period_us == 4000);
        CHECK(d.weighted_p95_us <= 4000);
        CHECK(d.oldest_max_us == 3000 && d.max_batch_reports == 2);
        CHECK(d.weighted_mean_us == 1500);
    }
    /* batched: weighted p95 > 1 tick, oldest still young */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 250, 1000 * MS, 100, 4, 9000, 6000, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "batched"));
        CHECK(d.reports_per_flush_x100 == 400);
    }
    /* delayed: weighted p95 > 2 ticks */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 250, 1000 * MS, 100, 2, 30000, 20000, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "delayed"));
        CHECK(d.weighted_p95_us > 8000);
    }
    /* stale_dropped wins over fresh ages */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 250, 1000 * MS, 99, 2, 2000, 1000, 0);
        feed(&s, 250, 1000 * MS + 99 * 4 * MS, 1, 2, 2000, 1000, 3);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "stale_dropped"));
        CHECK(d.stale_reports == 3 && d.stale_total == 3);
    }
    /* Window rolls after 5 s: verdict recovers, cumulative kept. */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 250, 1000 * MS, 100, 2, 30000, 20000, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "delayed"));
        feed(&s, 250, 1000 * MS + 6000 * MS, 100, 2, 3000, 1500, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(!strcmp(d.verdict, "fresh"));
        CHECK(d.reports_total == 400);
        CHECK(d.window_reports == 200);
    }
    /* 60 Hz tick: same ages read fresh against a 16.6 ms period. */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 60, 1000 * MS, 100, 8, 14000, 8000, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(d.hz == 60 && d.period_us == 16666);
        CHECK(!strcmp(d.verdict, "fresh"));
    }
    /* Unknown rate reads as the 250 default, never guessed. */
    {
        KbmV67State s; kbm_v67_init(&s);
        feed(&s, 999, 1000 * MS, 100, 2, 3000, 1500, 0);
        kbm_v67_diag(&s, 1, &d);
        CHECK(d.hz == 250);
    }
    /* NULL safety */
    kbm_v67_record(NULL, 250, 0, NULL);
    {
        KbmV67State s; kbm_v67_init(&s);
        kbm_v67_record(&s, 250, 0, NULL);
        kbm_v67_diag(&s, 1, &d);
        CHECK(d.flushes == 0);
    }

    printf("test_v67: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

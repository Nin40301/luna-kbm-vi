/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v74 — still-mouse jitter test checks. */
#include "../src/kbm_v74.h"

#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define MS 1000000ull
#define T0 1000000000ull
/* window opens after the settle grace */
#define W0 (T0 + (uint64_t)KBM_V74_SETTLE_MS * MS)

static void start(KbmV74State *s) {
    kbm_v74_init(s);
    CHECK(kbm_v74_start(s, T0) == 0);
    CHECK(s->phase == KBM_V74_SETTLING);
}

/* feed at offset_ms inside the measuring window */
static void feed(KbmV74State *s, int dx, int dy, uint32_t off_ms) {
    kbm_v74_feed(s, dx, dy, W0 + (uint64_t)off_ms * MS);
}

/* oscillating dx counts: n reports of +/-amp, spaced step_ms */
static void oscillate(KbmV74State *s, int amp, int n,
                      uint32_t step_ms) {
    for (int i = 0; i < n; i++)
        feed(s, (i % 2) ? -amp : amp, 0, (uint32_t)i * step_ms);
}

int main(void) {
    KbmV74State s;
    KbmV74Diag d;

    /* not_collected shape */
    kbm_v74_diag(NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    CHECK(d.total_counts == 0 && d.counts_per_sec_x10 == 0);

    /* still_clean: nothing fed, auto-concludes at ~3 s */
    start(&s);
    kbm_v74_tick(&s, W0 + 2999 * MS);
    CHECK(s.phase == KBM_V74_MEASURING);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.phase == KBM_V74_DONE);
    CHECK(strcmp(s.verdict, "still_clean") == 0);
    CHECK(s.duration_ms == 3000);
    CHECK(s.path == 0 && s.counts_per_sec_x10 == 0);
    kbm_v74_diag(&s, 1, &d);
    CHECK(d.collected == 1 && d.total_counts == 0);
    CHECK(strstr(d.next_action_pt, "limpo") != NULL);

    /* settle grace: the starting click / hand leaving is dropped */
    start(&s);
    kbm_v74_feed(&s, 40, 25, T0 + 100 * MS);
    kbm_v74_feed(&s, -30, 0, T0 + 499 * MS);
    CHECK(s.phase == KBM_V74_SETTLING);
    CHECK(s.path == 0 && s.reports == 0);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(strcmp(s.verdict, "still_clean") == 0);

    /* clean edge: exactly 3 counts is still clean, 4 is low */
    start(&s);
    oscillate(&s, 1, 3, 500);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(strcmp(s.verdict, "still_clean") == 0);
    start(&s);
    oscillate(&s, 1, 4, 500);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(strcmp(s.verdict, "jitter_low") == 0);

    /* jitter_low: +-1 every 200 ms = 5 counts/s, net ~0 */
    start(&s);
    oscillate(&s, 1, 15, 200);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(strcmp(s.verdict, "jitter_low") == 0);
    CHECK(s.path == 15);
    CHECK(s.counts_per_sec_x10 == 50);
    CHECK(s.reversals >= 10);
    kbm_v74_diag(&s, 1, &d);
    CHECK(d.net_counts <= 1 && d.noisy_reports == 15);
    CHECK(strstr(d.next_action_pt, "mousepad") != NULL);

    /* low edge: exactly 10.0 counts/s is still low */
    start(&s);
    oscillate(&s, 1, 30, 100);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.counts_per_sec_x10 == 100);
    CHECK(strcmp(s.verdict, "jitter_low") == 0);

    /* inconclusive band: 20 counts/s, and exactly 30.0/s */
    start(&s);
    oscillate(&s, 2, 30, 100);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.counts_per_sec_x10 == 200);
    CHECK(strcmp(s.verdict, "inconclusive_repeat") == 0);
    start(&s);
    oscillate(&s, 3, 30, 100);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.counts_per_sec_x10 == 300);
    CHECK(strcmp(s.verdict, "inconclusive_repeat") == 0);

    /* jitter_high: 40 counts/s oscillating; 31/s also high */
    start(&s);
    oscillate(&s, 2, 60, 50);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.counts_per_sec_x10 == 400);
    CHECK(strcmp(s.verdict, "jitter_high") == 0);
    kbm_v74_diag(&s, 1, &d);
    CHECK(strstr(d.next_action_pt, "sensor") != NULL);
    start(&s);
    oscillate(&s, 3, 31, 95);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.counts_per_sec_x10 == 310);
    CHECK(strcmp(s.verdict, "jitter_high") == 0);

    /* drift: +1 every 100 ms walks one way (net = path) */
    start(&s);
    for (int i = 0; i < 30; i++) feed(&s, 1, 0, (uint32_t)i * 100);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(strcmp(s.verdict, "drift_suspected") == 0);
    CHECK(s.net_ratio_pct == 100);
    kbm_v74_diag(&s, 1, &d);
    CHECK(d.net_dx == 30 && d.net_counts == 30);
    CHECK(strstr(d.next_action_pt, "anda sozinho") != NULL);

    /* drift edge: net exactly 60% of path is drift, below is not */
    start(&s);
    for (int i = 0; i < 10; i++) {
        feed(&s, 4, 0, (uint32_t)i * 200);
        feed(&s, -1, 0, (uint32_t)i * 200 + 100);
    }
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.path == 50 && s.net_ratio_pct == 60);
    CHECK(strcmp(s.verdict, "drift_suspected") == 0);
    start(&s);
    for (int i = 0; i < 10; i++) {
        feed(&s, 5, 0, (uint32_t)i * 200);
        feed(&s, -2, 0, (uint32_t)i * 200 + 100);
    }
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.net_ratio_pct == 42);
    CHECK(strcmp(s.verdict, "inconclusive_repeat") == 0);

    /* small net under the drift floor is jitter, not drift */
    start(&s);
    for (int i = 0; i < 9; i++) feed(&s, 1, 0, (uint32_t)i * 300);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(strcmp(s.verdict, "jitter_low") == 0);

    /* refused_moved: one touch-sized report refuses on the spot */
    start(&s);
    feed(&s, 1, 0, 100);
    feed(&s, 20, 0, 500);
    CHECK(s.phase == KBM_V74_REFUSED);
    CHECK(strcmp(s.verdict, "refused_moved") == 0);
    CHECK(s.max_single == 20);
    kbm_v74_diag(&s, 1, &d);
    CHECK(strstr(d.next_action_pt, "encostou") != NULL);

    /* refused_moved by total path, no single big report */
    start(&s);
    oscillate(&s, 15, 70, 40);
    CHECK(s.phase == KBM_V74_MEASURING);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(s.path > KBM_V74_MOVED_TOTAL);
    CHECK(strcmp(s.verdict, "refused_moved") == 0);

    /* refused_too_short: stopping before the minimum window */
    start(&s);
    CHECK(kbm_v74_stop(&s, W0 + 1000 * MS) == 0);
    CHECK(strcmp(s.verdict, "refused_too_short") == 0);
    start(&s);
    CHECK(kbm_v74_stop(&s, T0 + 200 * MS) == 0); /* still settling */
    CHECK(strcmp(s.verdict, "refused_too_short") == 0);

    /* manual stop inside the window judges honestly */
    start(&s);
    CHECK(kbm_v74_stop(&s, W0 + 2500 * MS) == 1);
    CHECK(strcmp(s.verdict, "still_clean") == 0);
    CHECK(s.duration_ms == 2500);
    /* stop again on DONE is a no-op success */
    CHECK(kbm_v74_stop(&s, W0 + 2600 * MS) == 1);

    /* refused_too_long: nobody concluded it for >10 s */
    start(&s);
    kbm_v74_tick(&s, W0 + 11000 * MS);
    CHECK(s.phase == KBM_V74_REFUSED);
    CHECK(strcmp(s.verdict, "refused_too_long") == 0);

    /* zero-count reports count as reports, not noise */
    start(&s);
    feed(&s, 0, 0, 100);
    feed(&s, 0, 0, 200);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    CHECK(strcmp(s.verdict, "still_clean") == 0);
    CHECK(s.reports == 2 && s.noisy_reports == 0);

    /* cancel resets; feed ignored when idle/done */
    start(&s);
    feed(&s, 1, 0, 100);
    kbm_v74_cancel(&s);
    CHECK(s.phase == KBM_V74_IDLE);
    CHECK(strcmp(s.verdict, "cancelled") == 0);
    kbm_v74_feed(&s, 5, 0, W0 + 200 * MS);
    CHECK(s.reports == 0);
    start(&s);
    kbm_v74_tick(&s, W0 + 3000 * MS);
    kbm_v74_feed(&s, 5, 0, W0 + 3100 * MS);
    CHECK(s.path == 0);

    /* live diag while measuring shows the window so far */
    start(&s);
    oscillate(&s, 1, 5, 200);
    kbm_v74_diag(&s, 1, &d);
    CHECK(d.phase == KBM_V74_MEASURING);
    CHECK(d.total_counts == 5 && d.duration_ms == 800);
    CHECK(strcmp(d.verdict, "measuring") == 0);

    printf("test_v74: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v70 — acceleration linearity test checks. */
#include "../src/kbm_v70.h"

#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define MS 1000000ull
#define T0 1000000000ull

/* Feed a straight drag: total dx counts over dur_ms, in reports
 * of at most 50 counts, evenly timed. dy_total spread likewise. */
static void drag(KbmV70State *s, int total_dx, int total_dy,
                 uint32_t dur_ms, uint64_t start_ns) {
    int done_x = 0, done_y = 0;
    int step = total_dx >= 0 ? 50 : -50;
    int n = 0;
    while (done_x != total_dx) {
        int dx = step;
        if ((total_dx - done_x > 0 && total_dx - done_x < 50) ||
            (total_dx - done_x < 0 && total_dx - done_x > -50))
            dx = total_dx - done_x;
        done_x += dx;
        int dy = 0;
        if (total_dy) {
            /* proportional share of dy */
            int want = (int)((int64_t)total_dy * done_x / total_dx);
            dy = want - done_y;
            done_y = want;
        }
        uint64_t t = start_ns +
            (uint64_t)dur_ms * MS * (uint64_t)n /
                (uint64_t)((total_dx >= 0 ? total_dx : -total_dx) / 50 + 1);
        kbm_v70_feed(s, dx, dy, t);
        n++;
    }
    /* ensure last timestamp is exactly start+dur */
    kbm_v70_feed(s, 0, 0, start_ns + (uint64_t)dur_ms * MS);
}

static void session(KbmV70State *s, int slow_counts, uint32_t slow_ms,
                    int fast_counts, uint32_t fast_ms) {
    kbm_v70_init(s);
    CHECK(kbm_v70_start(s, 100, T0) == 0);
    drag(s, slow_counts, 0, slow_ms, T0 + 100 * MS);
    if (!kbm_v70_stop(s, T0 + 2000 * MS)) return;
    drag(s, fast_counts, 0, fast_ms, T0 + 3000 * MS);
    kbm_v70_stop(s, T0 + 5000 * MS);
}

int main(void) {
    KbmV70State s;
    KbmV70Diag d;

    /* not_collected shape */
    kbm_v70_diag(NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* distance gate */
    kbm_v70_init(&s);
    CHECK(kbm_v70_start(&s, 40, T0) == -1);
    CHECK(strcmp(s.verdict, "refused_distance") == 0);
    CHECK(kbm_v70_start(&s, 510, T0) == -1);

    /* linear: same counts slow (1.6 s) and fast (0.4 s) */
    session(&s, 3150, 1600, 3150, 400);
    CHECK(s.phase == KBM_V70_DONE);
    CHECK(strcmp(s.verdict, "linear_ok") == 0);
    CHECK(s.deviation_pct == 0);
    CHECK(s.speed_ratio_x100 == 400);
    kbm_v70_diag(&s, 1, &d);
    CHECK(d.collected == 1 && d.slow_counts == 3150 &&
          d.fast_counts == 3150 && d.slow_ms == 1600 &&
          d.fast_ms == 400);

    /* linear edge: +5% still linear */
    session(&s, 3000, 1600, 3150, 400);
    CHECK(strcmp(s.verdict, "linear_ok") == 0);
    CHECK(s.deviation_pct == 5);

    /* accel: fast reports +20% counts */
    session(&s, 3000, 1600, 3600, 400);
    CHECK(strcmp(s.verdict, "accel_suspected") == 0);
    CHECK(s.deviation_pct == 20);

    /* accel edge: +10% */
    session(&s, 3000, 1600, 3300, 400);
    CHECK(strcmp(s.verdict, "accel_suspected") == 0);

    /* decel: fast loses 20% */
    session(&s, 3000, 1600, 2400, 400);
    CHECK(strcmp(s.verdict, "decel_suspected") == 0);
    CHECK(s.deviation_pct == -20);

    /* inconclusive: +7% */
    session(&s, 3000, 1600, 3210, 400);
    CHECK(strcmp(s.verdict, "inconclusive_repeat") == 0);
    CHECK(s.deviation_pct == 7);

    /* leftward drags work the same */
    session(&s, -3000, 1600, -3000, 400);
    CHECK(strcmp(s.verdict, "linear_ok") == 0);

    /* slow drag too fast (<800 ms) refused by name */
    kbm_v70_init(&s);
    CHECK(kbm_v70_start(&s, 100, T0) == 0);
    drag(&s, 3000, 0, 500, T0 + 100 * MS);
    CHECK(kbm_v70_stop(&s, T0 + 1000 * MS) == 0);
    CHECK(strcmp(s.verdict, "refused_slow_too_fast") == 0);

    /* fast drag not 2x faster refused */
    session(&s, 3000, 1600, 3000, 1000);
    CHECK(s.phase == KBM_V70_REFUSED);
    CHECK(strcmp(s.verdict, "refused_speed_ratio") == 0);

    /* exactly 2x passes the ratio gate */
    session(&s, 3000, 1600, 3000, 800);
    CHECK(strcmp(s.verdict, "linear_ok") == 0);
    CHECK(s.speed_ratio_x100 == 200);

    /* direction flip refused */
    session(&s, 3000, 1600, -3000, 400);
    CHECK(strcmp(s.verdict, "refused_direction") == 0);

    /* too short */
    kbm_v70_init(&s);
    CHECK(kbm_v70_start(&s, 100, T0) == 0);
    drag(&s, 200, 0, 1600, T0 + 100 * MS);
    CHECK(kbm_v70_stop(&s, T0 + 2000 * MS) == 0);
    CHECK(strcmp(s.verdict, "refused_slow_too_short") == 0);

    /* back-and-forth: straightness gate */
    kbm_v70_init(&s);
    CHECK(kbm_v70_start(&s, 100, T0) == 0);
    drag(&s, 3000, 0, 1000, T0 + 100 * MS);
    drag(&s, -1000, 0, 500, T0 + 1200 * MS);
    CHECK(kbm_v70_stop(&s, T0 + 2000 * MS) == 0);
    CHECK(strcmp(s.verdict, "refused_slow_not_straight") == 0);

    /* diagonal: drift gate */
    kbm_v70_init(&s);
    CHECK(kbm_v70_start(&s, 100, T0) == 0);
    drag(&s, 3000, 900, 1600, T0 + 100 * MS);
    CHECK(kbm_v70_stop(&s, T0 + 2000 * MS) == 0);
    CHECK(strcmp(s.verdict, "refused_slow_drift") == 0);

    /* fast drag too fast to measure (<120 ms) */
    session(&s, 3000, 1600, 3000, 100);
    CHECK(strcmp(s.verdict, "refused_fast_too_fast") == 0);

    /* timeout while armed */
    kbm_v70_init(&s);
    CHECK(kbm_v70_start(&s, 100, T0) == 0);
    kbm_v70_tick(&s, T0 + 31000 * MS);
    CHECK(strcmp(s.verdict, "refused_timeout") == 0);

    /* jitter does not arm the clock */
    kbm_v70_init(&s);
    CHECK(kbm_v70_start(&s, 100, T0) == 0);
    kbm_v70_feed(&s, 1, 0, T0 + 100 * MS);
    CHECK(s.phase == KBM_V70_ARMED_SLOW);
    drag(&s, 3000, 0, 1600, T0 + 200 * MS);
    CHECK(kbm_v70_stop(&s, T0 + 3000 * MS) == 1);
    CHECK(s.phase == KBM_V70_ARMED_FAST);
    CHECK(s.slow.duration_ms == 1600);

    /* cancel resets */
    kbm_v70_cancel(&s);
    CHECK(s.phase == KBM_V70_IDLE);
    CHECK(strcmp(s.verdict, "cancelled") == 0);

    /* feed ignored when idle/done */
    kbm_v70_feed(&s, 500, 0, T0);
    CHECK(s.cur.reports == 0);

    /* diag next action names the accel case in PT */
    session(&s, 3000, 1600, 3600, 400);
    kbm_v70_diag(&s, 1, &d);
    CHECK(strstr(d.next_action_pt, "aceleração") != NULL);

    printf("test_v70: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

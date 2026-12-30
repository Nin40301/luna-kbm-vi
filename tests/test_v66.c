/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v66 host tests: injector deadline grid + tick
 * latency. Simulated clock: deadlines/starts/ends in ns. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v66.h"

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define MS 1000000ull
#define US 1000ull

/* Run n on-time ticks at 250 Hz starting at t0 (deadline grid
 * t0, t0+4ms, ...), each with work_us of work. Returns end time. */
static uint64_t run_steady(KbmV66State *s, uint64_t t0, int n,
                           uint32_t work_us) {
    uint64_t deadline = t0, end = t0;
    for (int i = 0; i < n; ++i) {
        end = deadline + (uint64_t)work_us * US;
        uint64_t sleep = kbm_v66_advance(s, 250, deadline, deadline,
                                         end);
        CHECK(s->next_deadline_ns == deadline + 4 * MS);
        CHECK(sleep == 4 * MS - (uint64_t)work_us * US);
        deadline = s->next_deadline_ns;
    }
    return end;
}

int main(void) {
    KbmV66State s;
    KbmV66Diag d;

    /* Rate normalization: only the config contract rates. */
    CHECK(kbm_v66_normalize_hz(60) == 60);
    CHECK(kbm_v66_normalize_hz(120) == 120);
    CHECK(kbm_v66_normalize_hz(250) == 250);
    CHECK(kbm_v66_normalize_hz(0) == 250);
    CHECK(kbm_v66_normalize_hz(1000) == 250);
    CHECK(kbm_v66_period_ns(250) == 4 * MS);
    CHECK(kbm_v66_period_ns(60) == 16666666ull);

    /* No provider: honest not_collected, nothing invented. */
    kbm_v66_diag(NULL, 0, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(!d.collected && !d.ticks && !d.hz);

    /* Provider but no tick yet: waiting, not stable. */
    kbm_v66_init(&s);
    kbm_v66_arm(&s, 250, 100 * MS);
    CHECK(s.next_deadline_ns == 104 * MS);
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "waiting_injection"));
    CHECK(d.collected && d.hz == 250 && d.period_us == 4000);

    /* Steady 250 Hz, 200 us work: stable, phase exact. */
    kbm_v66_init(&s);
    run_steady(&s, 0, 200, 200);
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "stable"));
    CHECK(d.window_ticks == 200 && d.late_pct == 0);
    CHECK(d.skipped_deadlines == 0 && d.severe_ticks == 0);
    CHECK(d.lateness_max_us == 0 && d.work_max_us == 200);
    CHECK(d.interval_dev_max_us == 0);

    /* Warming up: too few ticks to judge. */
    kbm_v66_init(&s);
    run_steady(&s, 0, 10, 200);
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "warming_up"));

    /* The v65 bug this closes: one 6 ms hitch (work overruns a
     * whole period) must NOT shift the phase. Next deadline stays
     * on the original 4 ms grid; the missed point is counted. */
    kbm_v66_init(&s);
    run_steady(&s, 0, 100, 200);            /* grid .. 400 ms */
    uint64_t deadline = s.next_deadline_ns; /* 400 ms */
    uint64_t sleep = kbm_v66_advance(&s, 250, deadline, deadline,
                                     deadline + 6 * MS);
    CHECK(s.next_deadline_ns == deadline + 8 * MS); /* on grid */
    CHECK(sleep == 2 * MS);
    CHECK(s.skipped_deadlines == 1);
    /* Following tick back on grid, interval dev names the hitch. */
    deadline = s.next_deadline_ns;
    kbm_v66_advance(&s, 250, deadline, deadline,
                    deadline + 200 * US);
    kbm_v66_diag(&s, 1, &d);
    CHECK(d.skipped_deadlines == 1 && d.skipped_total == 1);
    CHECK(d.interval_dev_max_us == 4000);
    CHECK(!strcmp(d.verdict, "work_heavy")); /* work max 6 ms */

    /* Work ending exactly on the next grid point: zero sleep,
     * nothing skipped, no burst. */
    kbm_v66_init(&s);
    sleep = kbm_v66_advance(&s, 250, 0, 0, 4 * MS);
    CHECK(sleep == 0 && s.next_deadline_ns == 4 * MS);
    CHECK(s.skipped_deadlines == 0);

    /* Wake-late: every tick starts 1 ms after its deadline with
     * light work. Phase holds (starts stay 4 ms apart), verdict
     * names wake overshoot, not work. */
    kbm_v66_init(&s);
    deadline = 0;
    for (int i = 0; i < 200; ++i) {
        uint64_t start = deadline + 1 * MS;
        kbm_v66_advance(&s, 250, deadline, start,
                        start + 200 * US);
        deadline = s.next_deadline_ns;
    }
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "wake_late"));
    CHECK(d.late_pct == 100 && d.severe_ticks == 0);
    CHECK(d.lateness_max_us == 1000);
    CHECK(d.lateness_p95_us == 1000);
    CHECK(d.work_max_us == 200);
    CHECK(d.interval_dev_max_us == 0); /* phase held */

    /* Work-heavy without skipping: 2.5 ms work every tick. */
    kbm_v66_init(&s);
    run_steady(&s, 0, 200, 2500);
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "work_heavy"));
    CHECK(d.work_p95_us == 4000); /* bucket bound >= 2500 */
    CHECK(d.skipped_deadlines == 0);

    /* Skipped with light work (long sleep overshoot past a whole
     * period, then recovery): named skipped, not work. */
    kbm_v66_init(&s);
    run_steady(&s, 0, 100, 200);
    deadline = s.next_deadline_ns;
    /* Starts 9 ms late (two grid points past), light work. */
    kbm_v66_advance(&s, 250, deadline, deadline + 9 * MS,
                    deadline + 9 * MS + 200 * US);
    CHECK(s.next_deadline_ns == deadline + 12 * MS);
    CHECK(s.skipped_deadlines == 2);
    CHECK(s.severe_ticks == 1);
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "skipped_deadlines"));

    /* Rate change rebases once, counted, window restarts. */
    kbm_v66_init(&s);
    run_steady(&s, 0, 100, 200);
    deadline = s.next_deadline_ns;
    kbm_v66_advance(&s, 120, deadline, deadline,
                    deadline + 200 * US);
    CHECK(s.reconfigurations == 1 && s.hz == 120);
    CHECK(s.next_deadline_ns == deadline + kbm_v66_period_ns(120));
    CHECK(s.win_ticks == 1);
    kbm_v66_diag(&s, 1, &d);
    CHECK(d.hz == 120 && d.reconfigurations == 1);
    CHECK(!strcmp(d.verdict, "warming_up"));

    /* Arm after pause: paused time is never lateness, cumulative
     * counters survive, window restarts. */
    kbm_v66_init(&s);
    run_steady(&s, 0, 100, 200);
    kbm_v66_arm(&s, 250, 10000 * MS);
    CHECK(s.ticks == 100 && s.win_ticks == 0);
    CHECK(s.next_deadline_ns == 10004 * MS);
    run_steady(&s, 10004 * MS, 100, 200);
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "stable"));
    CHECK(d.ticks == 200 && d.late_pct == 0);

    /* Window rolls after 5 s: old lateness leaves the verdict. */
    kbm_v66_init(&s);
    deadline = 0;
    for (int i = 0; i < 200; ++i) { /* wake-late window */
        uint64_t start = deadline + 1 * MS;
        kbm_v66_advance(&s, 250, deadline, start,
                        start + 200 * US);
        deadline = s.next_deadline_ns;
    }
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "wake_late"));
    /* Jump past the window and run steady: verdict recovers. */
    run_steady(&s, deadline + 6000 * MS, 200, 200);
    kbm_v66_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "stable"));
    CHECK(d.late_pct == 0 && d.window_ticks == 200);
    CHECK(s.late_ticks == 200); /* cumulative keeps the history */

    /* Clock going backwards never produces negative work/sleep. */
    kbm_v66_init(&s);
    sleep = kbm_v66_advance(&s, 250, 100 * MS, 100 * MS, 90 * MS);
    CHECK(sleep == 4 * MS);
    CHECK(s.win_max_work_us == 0);

    printf("test_v66: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

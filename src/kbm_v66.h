/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v66 — PC quality band opens (v66-80): injector
 * deadline grid + tick-latency measurement.
 *
 * Gap closed: the injector tick (default 250 Hz) carries buttons,
 * sticks and the raw-camera flush, but until v65 a late tick reset
 * the schedule phase to "now" (`next = now`), so every hitch
 * permanently shifted the cadence and the following intervals
 * varied — variable judder on camera/buttons. Nothing measured
 * tick lateness or tick work either: only insert duration and one
 * event->insert sample existed, so "camera inconsistent" could not
 * be split into wake-late vs work-heavy.
 *
 * v66 adds one pure, host-tested, allocation-free module:
 *  1. Phase-preserving deadline grid: the next deadline is the
 *     smallest grid point >= tick end. Deadlines already past are
 *     counted as skipped, never burst-replayed (no catch-up storm,
 *     no busy loop: sleep is always deadline - end, >= 0, and a
 *     zero sleep only happens when work ended exactly on a grid
 *     point). A rate change (60/120/250) rebases the grid once and
 *     is counted; pause/disable resets without false lateness.
 *  2. Measurement per 5 s window + cumulative: tick lateness
 *     (start - deadline), tick work (end - start), actual interval
 *     deviation, late/severe counts, skipped deadlines, histogram
 *     p50/p95 for lateness and work.
 *  3. Honest verdict naming the bottleneck only with evidence:
 *     stable / wake_late (sleep overshoot, work light) /
 *     work_heavy (tick work eats the period) / skipped_deadlines /
 *     warming_up / waiting_injection. No verdict invents a cause
 *     the counters did not show.
 * Pure C, no allocation, injected clock (ns parameters).
 */
#pragma once
#include <stdint.h>

#define KBM_V66_WINDOW_NS 5000000000ull /* 5 s measurement window */
#define KBM_V66_MIN_WINDOW_TICKS 50u    /* verdict needs this many */
#define KBM_V66_HIST_BUCKETS 7

typedef enum {
    KBM_V66_VERDICT_WAITING = 0, /* provider present, no tick yet */
    KBM_V66_VERDICT_WARMING = 1, /* window too small to judge */
    KBM_V66_VERDICT_STABLE = 2,
    KBM_V66_VERDICT_WAKE_LATE = 3,  /* starts late, work light */
    KBM_V66_VERDICT_WORK_HEAVY = 4, /* tick work eats the period */
    KBM_V66_VERDICT_SKIPPED = 5     /* deadlines skipped, cause mixed */
} KbmV66Verdict;

/* "waiting_injection" | "warming_up" | "stable" | "wake_late" |
 * "work_heavy" | "skipped_deadlines" */
const char *kbm_v66_verdict_name(KbmV66Verdict verdict);

/* Only 60/120/250 are real rates (config contract); anything else
 * is the 250 Hz default. Never guesses a rate. */
int kbm_v66_normalize_hz(int hz);
uint64_t kbm_v66_period_ns(int hz);

typedef struct {
    int hz;                 /* normalized rate in force, 0 = none */
    uint64_t period_ns;
    uint64_t next_deadline_ns; /* grid point of the next tick */
    uint64_t prev_start_ns;    /* last tick start (interval dev) */
    uint64_t window_start_ns;
    /* cumulative */
    uint64_t ticks;
    uint64_t late_ticks;       /* lateness > period/8 */
    uint64_t severe_ticks;     /* lateness > period/2 */
    uint64_t skipped_deadlines;
    uint64_t reconfigurations; /* rate changes rebasing the grid */
    uint32_t max_lateness_us;
    uint32_t max_work_us;
    /* current 5 s window */
    uint32_t win_ticks;
    uint32_t win_late;
    uint32_t win_severe;
    uint32_t win_skipped;
    uint32_t win_max_lateness_us;
    uint32_t win_max_work_us;
    uint32_t win_max_interval_dev_us;
    uint64_t win_lateness_sum_us;
    uint64_t win_work_sum_us;
    uint32_t late_hist[KBM_V66_HIST_BUCKETS];
    uint32_t work_hist[KBM_V66_HIST_BUCKETS];
} KbmV66State;

void kbm_v66_init(KbmV66State *s);

/* (Re)arm the grid at now_ns: next deadline = now + period.
 * Used on injection enable / resume so paused time never reads as
 * lateness. Cumulative counters survive; the window restarts. */
void kbm_v66_arm(KbmV66State *s, int hz, uint64_t now_ns);

/* Record one finished tick and plan the next deadline.
 *   deadline_ns: grid point this tick was scheduled for
 *   start_ns / end_ns: tick start/end (monotonic)
 * Returns the sleep until the next deadline (>= 0) and stores the
 * next grid point in s->next_deadline_ns. A hz different from the
 * armed rate rebases the grid at start_ns (counted) instead of
 * pretending the old phase still applies. */
uint64_t kbm_v66_advance(KbmV66State *s, int hz,
                         uint64_t deadline_ns,
                         uint64_t start_ns, uint64_t end_ns);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;        /* 1 = provider present (bridge) */
    int hz;
    uint32_t period_us;
    uint64_t ticks;
    uint32_t window_ticks;
    uint32_t late_pct;          /* window, percent of ticks */
    uint32_t severe_ticks;      /* window */
    uint32_t skipped_deadlines; /* window */
    uint64_t skipped_total;
    uint32_t lateness_p50_us;   /* window histogram estimate */
    uint32_t lateness_p95_us;
    uint32_t lateness_max_us;   /* window */
    uint32_t work_p50_us;
    uint32_t work_p95_us;
    uint32_t work_max_us;       /* window */
    uint32_t interval_dev_max_us; /* window |interval - period| */
    uint64_t reconfigurations;
    char verdict[24];
    char next_action_pt[160];
} KbmV66Diag;

/* Fill a snapshot. collected=0 (host / no provider) is the honest
 * not_collected shape: verdict "not_collected", everything zero. */
void kbm_v66_diag(const KbmV66State *s, int collected,
                  KbmV66Diag *out);

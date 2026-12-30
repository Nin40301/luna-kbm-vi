/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v68 — PC quality band (v66-80): event-driven early
 * wake of the injector tick.
 *
 * Gap closed: v66 gave the injector a phase-preserving deadline
 * grid and v67 measured how old raw movement is at flush, but the
 * tick still only ran ON the grid (250 Hz default = 4 ms period).
 * A key press, click or mouse report arriving just after a tick
 * waited almost a whole period before buttons/sticks/raw flush
 * reached the game — up to ~4 ms at 250 Hz, ~16.7 ms at 60 Hz —
 * even though the event was already in hand. That wait is pure
 * added latency a PC does not have.
 *
 * v68: the injector's sleep is sliced and an input event pending
 * since the last tick wakes an EXTRA tick early, under a pure,
 * host-tested policy:
 *  - only when the remaining wait is worth it (> period/4, so an
 *    event landing just before the grid point rides the grid);
 *  - at most one early tick per period/2 (min interval, floor
 *    1 ms), so a 1 kHz mouse cannot turn the injector into a
 *    1 kHz busy loop — worst case ~2x the grid rate while active;
 *  - the v66 grid is untouched: the early tick does not consume
 *    or shift the next grid deadline, regular ticks keep phase;
 *  - no new imports (sliced nanosleep + the existing pending
 *    event stamp), no filter/smoothing/sensitivity change: the
 *    same frame/flush path runs, just sooner.
 * Saved wait (deadline - wake) and event age at wake are measured
 * per 5 s window + cumulative; suppressed events are counted once
 * per distinct event stamp, never per sleep slice.
 * Pure C, no allocation, injected clock (ns parameters).
 */
#pragma once
#include <stdint.h>

#define KBM_V68_WINDOW_NS 5000000000ull /* 5 s measurement window */
#define KBM_V68_MIN_WINDOW_EVENTS 20u   /* verdict needs this many */
#define KBM_V68_MIN_INTERVAL_FLOOR_NS 1000000ull /* 1 ms */
#define KBM_V68_HIST_BUCKETS 8

typedef enum {
    KBM_V68_WAIT_NONE = 0,        /* no pending event */
    KBM_V68_WAIT_STALE_EVENT = 1, /* event already served by a tick */
    KBM_V68_WAIT_SOON = 2,        /* grid point too close to bother */
    KBM_V68_WAIT_MIN_INTERVAL = 3,/* early-tick rate cap */
    KBM_V68_WAKE = 4              /* run an extra tick now */
} KbmV68Decision;

const char *kbm_v68_decision_name(KbmV68Decision decision);

typedef enum {
    KBM_V68_VERDICT_WAITING = 0, /* provider present, no event yet */
    KBM_V68_VERDICT_WARMING = 1, /* window too small to judge */
    KBM_V68_VERDICT_ACTIVE = 2,  /* early wakes saving real wait */
    KBM_V68_VERDICT_CAPPED = 3,  /* most events hit the rate cap */
    KBM_V68_VERDICT_GRID = 4     /* events mostly ride the grid */
} KbmV68Verdict;

/* "waiting_events" | "warming_up" | "early_wake_active" |
 * "rate_capped" | "riding_grid" */
const char *kbm_v68_verdict_name(KbmV68Verdict verdict);

typedef struct {
    int hz;                  /* tick rate in force, 0 = none */
    uint64_t window_start_ns;
    uint64_t last_early_start_ns; /* last early tick start (cap) */
    uint64_t last_counted_evt_ns; /* suppression dedupe stamp */
    /* cumulative */
    uint64_t wakes;
    uint64_t suppressed_soon;
    uint64_t suppressed_cap;
    uint32_t max_saved_us;
    uint32_t max_event_age_us;
    /* current 5 s window */
    uint32_t win_wakes;
    uint32_t win_suppressed_soon;
    uint32_t win_suppressed_cap;
    uint32_t win_max_saved_us;
    uint32_t win_max_event_age_us;
    uint64_t win_saved_sum_us;
    uint64_t win_event_age_sum_us;
    uint32_t saved_hist[KBM_V68_HIST_BUCKETS];
} KbmV68State;

void kbm_v68_init(KbmV68State *s);

/* Decide, during the injector sleep, whether a pending input
 * event earns an extra tick now.
 *   hz: grid rate (60/120/250, else 250 via kbm_v66 rules)
 *   now_ns: current monotonic time
 *   deadline_ns: next grid point (unchanged by an early tick)
 *   last_tick_start_ns: start of the most recent tick (0 = none)
 *   pending_evt_ns: stamp of the oldest unserved input event
 *                   (0 = none)
 * WAKE records the saved wait + event age and arms the rate cap;
 * a suppression is counted once per distinct event stamp. */
KbmV68Decision kbm_v68_decide(KbmV68State *s, int hz,
                              uint64_t now_ns,
                              uint64_t deadline_ns,
                              uint64_t last_tick_start_ns,
                              uint64_t pending_evt_ns);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;        /* 1 = provider present (bridge) */
    int hz;
    uint32_t period_us;
    uint64_t wakes_total;
    uint32_t window_wakes;
    uint32_t window_suppressed_soon;
    uint32_t window_suppressed_cap;
    uint32_t saved_p50_us;   /* window histogram estimate */
    uint32_t saved_p95_us;
    uint32_t saved_max_us;   /* window */
    uint32_t saved_mean_us;  /* window, per early wake */
    uint32_t event_age_mean_us; /* window, per early wake */
    uint32_t event_age_max_us;  /* window */
    char verdict[24];
    char next_action_pt[160];
} KbmV68Diag;

/* Fill a snapshot. collected=0 (host / no provider) is the honest
 * not_collected shape: verdict "not_collected", everything zero. */
void kbm_v68_diag(const KbmV68State *s, int collected,
                  KbmV68Diag *out);

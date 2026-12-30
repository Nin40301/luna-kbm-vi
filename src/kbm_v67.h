/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v67 — PC quality band (v66-80): raw mouse movement
 * age at flush.
 *
 * Gap closed: v66 measured the injector tick, but nothing measured
 * how OLD the raw mouse movement is when the tick finally flushes
 * it into the camera cave. The accumulator stamped reports in
 * whole milliseconds and the drain discarded the stamps, so a
 * camera that felt late could not be split into "movement waited
 * in the batch" (polling slower than the tick, phase, HOLD
 * buffering) vs "tick itself late" (v66) vs "game frame late".
 * Stale-drop also worked at +-1 ms resolution.
 *
 * v67: the accumulator now stamps in ns (add_ex/drain_ex in
 * kbm_v26) and every drain reports the delivered batch's age:
 * oldest report, newest report and the counts-weighted mean age
 * (a big flick counts more than a 1-count report). This module
 * aggregates those per-flush samples over a 5 s window +
 * cumulative and names the verdict only with evidence:
 * fresh / batched / delayed / stale_dropped / warming_up /
 * waiting_raw. No filter, smoothing or sensitivity change: the
 * raw 1:1 path delivers exactly the same counts as v66, only the
 * stale boundary is now exact instead of +-1 ms.
 * Pure C, no allocation, injected clock (ns parameters).
 */
#pragma once
#include <stdint.h>

#define KBM_V67_WINDOW_NS 5000000000ull /* 5 s measurement window */
#define KBM_V67_MIN_WINDOW_REPORTS 50u  /* verdict needs this many */
#define KBM_V67_HIST_BUCKETS 8

typedef enum {
    KBM_V67_VERDICT_WAITING = 0, /* provider present, no raw flush */
    KBM_V67_VERDICT_WARMING = 1, /* window too small to judge */
    KBM_V67_VERDICT_FRESH = 2,   /* movement lands within a tick */
    KBM_V67_VERDICT_BATCHED = 3, /* waits >1 tick in the batch */
    KBM_V67_VERDICT_DELAYED = 4, /* old movement reaches camera */
    KBM_V67_VERDICT_STALE = 5    /* movement dropped as stale */
} KbmV67Verdict;

/* "waiting_raw" | "warming_up" | "fresh" | "batched" |
 * "delayed" | "stale_dropped" */
const char *kbm_v67_verdict_name(KbmV67Verdict verdict);

/* One drain of the raw accumulator (see KbmV26DrainInfo). Ages are
 * us at drain time; reports=0 is an empty flush (counted, no age
 * sample). stale_reports were dropped, never delivered. */
typedef struct {
    uint32_t reports;
    uint32_t stale_reports;
    uint32_t oldest_age_us;
    uint32_t newest_age_us;
    uint32_t weighted_age_us; /* counts-weighted mean age */
} KbmV67Flush;

typedef struct {
    int hz;                 /* tick rate in force, 0 = none */
    uint64_t window_start_ns;
    /* cumulative */
    uint64_t flushes;
    uint64_t flushes_with_reports;
    uint64_t reports;
    uint64_t stale_reports;
    uint32_t max_batch_reports;
    uint32_t max_oldest_age_us;
    uint32_t max_weighted_age_us;
    /* current 5 s window */
    uint32_t win_flushes;
    uint32_t win_flushes_with_reports;
    uint32_t win_reports;
    uint32_t win_stale_reports;
    uint32_t win_max_batch_reports;
    uint32_t win_max_oldest_age_us;
    uint32_t win_max_weighted_age_us;
    uint32_t win_max_newest_age_us;
    uint64_t win_weighted_age_sum_us; /* per flush, for the mean */
    uint32_t oldest_hist[KBM_V67_HIST_BUCKETS];
    uint32_t weighted_hist[KBM_V67_HIST_BUCKETS];
} KbmV67State;

void kbm_v67_init(KbmV67State *s);

/* Record one raw flush at now_ns under tick rate hz (60/120/250,
 * anything else reads as the 250 default via kbm_v66 rules).
 * Window rolls every 5 s of flush time; cumulative survives. */
void kbm_v67_record(KbmV67State *s, int hz, uint64_t now_ns,
                    const KbmV67Flush *flush);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;        /* 1 = provider present (bridge) */
    int hz;
    uint32_t period_us;
    uint64_t flushes;
    uint64_t reports_total;
    uint32_t window_flushes;
    uint32_t window_reports;
    uint32_t reports_per_flush_x100; /* window, moving flushes */
    uint32_t max_batch_reports;      /* window */
    uint32_t oldest_p50_us;          /* window histogram estimate */
    uint32_t oldest_p95_us;
    uint32_t oldest_max_us;          /* window */
    uint32_t weighted_p50_us;
    uint32_t weighted_p95_us;
    uint32_t weighted_max_us;        /* window */
    uint32_t weighted_mean_us;       /* window, per moving flush */
    uint32_t newest_max_us;          /* window */
    uint32_t stale_reports;          /* window */
    uint64_t stale_total;
    char verdict[24];
    char next_action_pt[160];
} KbmV67Diag;

/* Fill a snapshot. collected=0 (host / no provider) is the honest
 * not_collected shape: verdict "not_collected", everything zero. */
void kbm_v67_diag(const KbmV67State *s, int collected,
                  KbmV67Diag *out);

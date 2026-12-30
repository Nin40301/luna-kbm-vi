/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v26 P0: free-camera raw delivery hardening.
 *
 * Problem (PESQUISA-CAMERA-RAW-V26.md): the camera felt inconsistent
 * because a silent camera hook handed the mouse back to the analog
 * stick, the engine ring kept receiving mouse motion while raw aim
 * owned it (replay on the fall), and g_raw_active was read outside the
 * report lock (a report could go to both owners, or neither).
 *
 * This module is the pure, host-tested core of the fix:
 *
 *  1. Hysteresis: once raw owns the mouse, a silent hook holds raw
 *     ownership for at least KBM_V26_HOLD_GUARANTEED_MS (250 ms) --
 *     the stick never gets the mouse inside that window -- and up to
 *     KBM_V26_HOLD_MAX_MS (500 ms) while the mouse is actively
 *     moving. Only then is menu/idle declared. Explicit signals
 *     (overlay, pointer, weapon wheel, stick mode, pause, ...) fall
 *     back immediately, always with a named reason.
 *  2. One accumulator, one owner: raw reports enter a timestamped
 *     ring of (dx,dy) milli-count pairs. Every add/drain/drop is
 *     atomic for the pair (internal mutex), so a diagonal is never
 *     torn. The consumer is the cave flush (raw) or nobody: on a
 *     fall the pending sum is dropped and counted, never replayed
 *     into the stick. Movement older than KBM_V26_STALE_MS at drain
 *     time is dropped and counted (no jump after a menu/hitch).
 *  3. Delivery stats for the 5 s CAMERA-RAW log: reports per owner,
 *     game frames, holes (zero-delivery frame batch between moving
 *     batches), dropped stale/transition, max |delta| per flush,
 *     clip_127 hits and falls by reason.
 *
 * Conservation invariant (per axis, signed milli-counts):
 *   fed == delivered + dropped_stale + dropped_transition
 *          + dropped_overflow + pending
 * kbm_v26_accum_conserved() checks it; host tests hammer it.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <pthread.h>

#define KBM_V26_FRESH_MS            100  /* hook age <= this: raw (re)acquires */
#define KBM_V26_HOLD_GUARANTEED_MS  250  /* silent hook: stick never gets it */
#define KBM_V26_HOLD_MAX_MS         500  /* silent + mouse moving: hold to here */
#define KBM_V26_STALE_MS            250  /* pending older than this is dropped */
#define KBM_V26_ACCUM_ENTRIES       1024 /* reports; >=1 s even at 1000 Hz */

/* ---- hysteresis -------------------------------------------------------- */

typedef enum {
    KBM_V26_FALLBACK = 0,  /* analog stick owns the mouse */
    KBM_V26_RAW,           /* cave owns the mouse, hook fresh */
    KBM_V26_HOLD           /* cave owns the mouse, hook silent (hitch/menu?) */
} KbmV26State;

typedef enum {
    KBM_V26_REASON_NONE = 0,
    KBM_V26_REASON_NOT_GTA,
    KBM_V26_REASON_HOOKS_OFF,
    KBM_V26_REASON_PAUSED,
    KBM_V26_REASON_OVERLAY,
    KBM_V26_REASON_POINTER,
    KBM_V26_REASON_WEAPON_WHEEL,
    KBM_V26_REASON_STICK_MODE,
    KBM_V26_REASON_CALIB,
    KBM_V26_REASON_MOUSE_DPAD,
    KBM_V26_REASON_HOOK_SILENT_IDLE, /* silent, mouse not moving: menu/idle */
    KBM_V26_REASON_HOOK_SILENT_MENU, /* silent past hold while moving: menu */
    KBM_V26_REASON_HOOK_UNKNOWN,     /* no hook sample (detached/never hit) */
    KBM_V26_REASON_COUNT
} KbmV26Reason;

const char *kbm_v26_state_name(KbmV26State s);
const char *kbm_v26_reason_name(KbmV26Reason r);
/* 1 when the cave (not the stick) owns mouse motion in this state. */
int kbm_v26_owner_raw(KbmV26State s);

typedef struct {
    KbmV26State state;
    KbmV26Reason last_reason; /* reason of the last fall / current block */
    uint64_t since_ms;        /* when the current state began */
    uint64_t falls;           /* raw/hold -> fallback transitions */
    uint64_t acquires;        /* fallback -> raw transitions */
    uint64_t holds;           /* raw -> hold transitions */
} KbmV26Hyst;

typedef struct {
    uint64_t now_ms;
    KbmV26Reason explicit_reason; /* NONE = every explicit condition wants raw */
    int hook_age_ms;              /* ms since frame_hits last advanced, -1 unknown */
    int mouse_age_ms;             /* ms since last mouse movement, -1 never */
} KbmV26Input;

typedef struct {
    KbmV26State prev, state;
    int changed;                  /* state != prev */
    int fell;                     /* raw/hold -> fallback this step */
    int acquired;                 /* fallback -> raw this step */
    KbmV26Reason reason;          /* fall/block reason, NONE while raw/hold */
} KbmV26Step;

void kbm_v26_hyst_init(KbmV26Hyst *h);
KbmV26Step kbm_v26_hyst_step(KbmV26Hyst *h, const KbmV26Input *in);

/* ---- atomic dx/dy accumulator (one owner) ------------------------------ */

typedef struct {
    uint64_t t_ns;   /* v67: ns stamp (was whole ms, +-1 ms stale) */
    int64_t dx_milli, dy_milli;
} KbmV26Entry;

/* v67: what one drain delivered, with movement age at drain time.
 * Ages are us; a report stamped in the future (clock stepped
 * back) reads age 0 and is counted, never negative. */
typedef struct {
    uint32_t reports;          /* delivered reports */
    uint32_t stale_reports;    /* dropped as too old */
    uint32_t future_reports;   /* stamp ahead of drain clock */
    uint32_t oldest_age_us;    /* delivered batch, 0 when empty */
    uint32_t newest_age_us;
    uint32_t weighted_age_us;  /* counts-weighted mean age */
} KbmV26DrainInfo;

typedef struct {
    pthread_mutex_t lock;
    KbmV26Entry ring[KBM_V26_ACCUM_ENTRIES];
    unsigned head;   /* oldest entry */
    unsigned count;
    int64_t fed_dx, fed_dy;
    int64_t delivered_dx, delivered_dy;
    int64_t dropped_stale_dx, dropped_stale_dy;
    int64_t dropped_transition_dx, dropped_transition_dy;
    int64_t dropped_overflow_dx, dropped_overflow_dy;
    uint64_t reports, drains, dropped_stale_reports;
} KbmV26Accum;

void kbm_v26_accum_init(KbmV26Accum *a);
/* Add one report's pair atomically. Full ring drops the oldest entry
 * (counted as dropped_overflow, never silently). */
void kbm_v26_accum_add(KbmV26Accum *a, uint64_t now_ms,
                       int64_t dx_milli, int64_t dy_milli);
/* v67 ns-stamped add (the bridge hot path). */
void kbm_v26_accum_add_ex(KbmV26Accum *a, uint64_t now_ns,
                          int64_t dx_milli, int64_t dy_milli);
/* Drain everything fresh enough to deliver: entries older than
 * max_age_ms are dropped as stale (summed into dropped_*_milli when
 * non-NULL), the rest is summed into out_*_milli and cleared. */
void kbm_v26_accum_drain(KbmV26Accum *a, uint64_t now_ms, int max_age_ms,
                         int64_t *out_dx_milli, int64_t *out_dy_milli,
                         int64_t *dropped_dx_milli, int64_t *dropped_dy_milli);
/* v67 ns drain: exact stale boundary (max_age_ns < 0 = never
 * stale) plus the delivered batch's age in info (when non-NULL).
 * Same conservation accounting as the ms drain. */
void kbm_v26_accum_drain_ex(KbmV26Accum *a, uint64_t now_ns,
                            int64_t max_age_ns,
                            int64_t *out_dx_milli, int64_t *out_dy_milli,
                            int64_t *dropped_dx_milli,
                            int64_t *dropped_dy_milli,
                            KbmV26DrainInfo *info);
/* Drop all pending as a transition discard (fall/acquire: no replay).
 * Returns the dropped pair via out_* when non-NULL. */
void kbm_v26_accum_drop_all(KbmV26Accum *a,
                            int64_t *out_dx_milli, int64_t *out_dy_milli);
void kbm_v26_accum_pending(KbmV26Accum *a, int64_t *dx_milli, int64_t *dy_milli,
                           unsigned *entries);
/* 1 when fed == delivered + dropped_* + pending on both axes. */
int kbm_v26_accum_conserved(KbmV26Accum *a);

/* ---- delivery stats (5 s CAMERA-RAW log window) ------------------------ */
/* Caller serializes stats (the bridge holds g_lock); the accumulator
 * above is internally locked because producers/consumers differ. */

typedef struct {
    uint64_t reports_raw, reports_fallback;
    uint64_t flushes;                 /* cave flushes with a drain */
    uint64_t frames;                  /* game frames observed (frame_hits) */
    uint64_t holes;                   /* zero batch between moving batches */
    uint64_t clip127;                 /* boot-protocol +-127 saturations */
    uint64_t acquires, holds;
    uint64_t falls_by_reason[KBM_V26_REASON_COUNT];
    int64_t delivered_abs_milli;      /* sum |dx|+|dy| delivered to cave */
    int64_t dropped_stale_abs_milli;
    int64_t dropped_transition_abs_milli;
    int64_t max_abs_delta_milli;      /* max |dx|+|dy| of one flush */
    /* hole detection state (not reset by window take) */
    int last_batch_moved;
    int hole_candidate;
} KbmV26Stats;

void kbm_v26_stats_init(KbmV26Stats *s);
void kbm_v26_stats_report(KbmV26Stats *s, int raw_owner, unsigned clip_hits);
void kbm_v26_stats_flush(KbmV26Stats *s, int64_t dx_milli, int64_t dy_milli,
                         int64_t dropped_stale_dx_milli,
                         int64_t dropped_stale_dy_milli);
void kbm_v26_stats_dropped_transition(KbmV26Stats *s, int64_t dx_milli,
                                      int64_t dy_milli);
void kbm_v26_stats_transition(KbmV26Stats *s, const KbmV26Step *step);
/* One observed batch of game frames: n_frames advanced, the cave was
 * fed delivered_abs_milli since the previous batch, and the mouse
 * moved in the interval. A zero-delivery moving batch between two
 * moving batches is one hole. */
void kbm_v26_stats_game_frames(KbmV26Stats *s, uint64_t n_frames,
                               int64_t delivered_abs_milli, int mouse_moving);
/* Copy the window out and reset counters (hole state survives). */
void kbm_v26_stats_window_take(KbmV26Stats *s, KbmV26Stats *out);
/* 1 when the window has anything worth a log line. */
int kbm_v26_stats_window_active(const KbmV26Stats *s);
/* Format the CAMERA-RAW log line (no trailing newline). gap_*_us are
 * the measured mouse report gaps (0 = unknown). Returns length. */
int kbm_v26_format_log(char *buf, size_t n, KbmV26State state,
                       const KbmV26Stats *window,
                       int64_t pending_dx_milli, int64_t pending_dy_milli,
                       uint32_t gap_p50_us, uint32_t gap_p95_us);

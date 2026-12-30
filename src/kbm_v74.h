/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v74 — PC quality band (v66-80): guided still-mouse
 * jitter test (camera trembling / creeping while untouched).
 *
 * Gap closed: v69 measures DPI, v70 separates hardware
 * acceleration, v71-v73 treat tick judder — but nothing separated
 * a camera that trembles or walks by itself because the sensor /
 * surface is reporting counts while the mouse sits still (generic
 * mouse on a bad surface, dirty sensor, lift-off too high) from a
 * wrong DPI or a slow tick. That noise enters raw 1:1 aim
 * untouched, so it looks exactly like "camera inconsistent".
 *
 * v74: guided session on the /test screen. Start, take the hand
 * off the mouse; after a short settle grace (the click that
 * started it) the session measures raw counts for ~3 s and
 * auto-concludes (or stop by hand). Judgement separates shape:
 *  - still_clean: 0 or almost no counts while untouched;
 *  - jitter_low / jitter_high: counts oscillate (net displacement
 *    small vs total path) — sensor/surface tremor, by counts/s;
 *  - drift_suspected: net displacement is most of the total path
 *    — the pointer walks one way by itself;
 *  - inconclusive_repeat: between the bands, never a guess.
 * Gates fail closed and refuse BY NAME: a big single report or a
 * huge total path is refused_moved (someone touched it), stopping
 * before the minimum is refused_too_short, running past the
 * maximum is refused_too_long. Nothing is applied: no filter and
 * no deadzone is added to raw 1:1 aim; the verdict names the
 * physical fix (surface/mousepad, clean the sensor, lift less).
 * Pure C, no allocation, integer math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V74_SETTLE_MS 500u     /* hand leaving after start */
#define KBM_V74_MIN_MS 2000u       /* shortest believable window */
#define KBM_V74_TARGET_MS 3000u    /* auto-conclude here */
#define KBM_V74_MAX_MS 10000u      /* past this, refuse by name */
#define KBM_V74_MOVED_SINGLE 16    /* one report this big = touch */
#define KBM_V74_MOVED_TOTAL 900    /* total path this big = hand */
#define KBM_V74_CLEAN_MAX_TOTAL 3  /* counts in window: clean */
#define KBM_V74_LOW_MAX_CPS_X10 100  /* <=10.0 counts/s: low */
#define KBM_V74_HIGH_MIN_CPS_X10 300 /* >30.0 counts/s: high */
#define KBM_V74_DRIFT_MIN_NET 10     /* net counts to call drift */
#define KBM_V74_DRIFT_MIN_RATIO_PCT 60 /* net >= 60% of path */

typedef enum {
    KBM_V74_IDLE = 0,       /* no session */
    KBM_V74_SETTLING = 1,   /* grace: hand leaving, ignored */
    KBM_V74_MEASURING = 2,  /* counting raw reports, untouched */
    KBM_V74_DONE = 3,       /* judged, verdict final */
    KBM_V74_REFUSED = 4     /* a gate failed, verdict names it */
} KbmV74Phase;

typedef struct {
    KbmV74Phase phase;
    uint64_t start_ns;        /* session start (settle begins) */
    uint64_t measure_ns;      /* settle end, window begins */
    uint64_t last_ns;         /* last fed report */
    int64_t sum_dx;           /* net displacement */
    int64_t sum_dy;
    int64_t path;             /* total |dx|+|dy| counts */
    uint32_t reports;         /* reports fed in the window */
    uint32_t noisy_reports;   /* reports with any count */
    int max_single;           /* biggest |dx|+|dy| in one report */
    int reversals;            /* sign flips (oscillation proof) */
    int last_sign_x;
    int last_sign_y;
    /* result, valid when phase is DONE/REFUSED */
    uint32_t duration_ms;
    int counts_per_sec_x10;
    int net_ratio_pct;        /* net*100/path, 0 when path=0 */
    char verdict[32];
} KbmV74State;

void kbm_v74_init(KbmV74State *s);

/* Start a session: settle grace, then ~3 s untouched window.
 * Returns 0 always (no parameters to refuse). */
int kbm_v74_start(KbmV74State *s, uint64_t now_ns);

/* Feed one raw mouse report (counts as decoded), same feed point
 * as the v69/v70 sessions. Ignored unless settling/measuring;
 * settle counts are dropped (hand leaving). A touch-sized report
 * refuses the session by name on the spot. */
void kbm_v74_feed(KbmV74State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns);

/* Advance time: settle -> measuring, auto-conclude at the target
 * window, refuse past the maximum. */
void kbm_v74_tick(KbmV74State *s, uint64_t now_ns);

/* Stop and judge now. Returns 1 when judged (DONE), 0 when a
 * gate refused (too short / too long / moved). */
int kbm_v74_stop(KbmV74State *s, uint64_t now_ns);

void kbm_v74_cancel(KbmV74State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int phase;                 /* KbmV74Phase */
    uint32_t duration_ms;      /* window so far / judged */
    int64_t total_counts;      /* total path counts */
    int64_t net_dx;
    int64_t net_dy;
    int64_t net_counts;        /* |net dx| + |net dy| */
    int net_ratio_pct;
    int counts_per_sec_x10;
    uint32_t reports;
    uint32_t noisy_reports;
    int max_single;
    int reversals;
    char verdict[32];
    char next_action_pt[224];
} KbmV74Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v74_diag(const KbmV74State *s, int collected,
                  KbmV74Diag *out);

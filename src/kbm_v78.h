/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v78 — PC quality band (v66-80): guided fast-flick
 * sensor test (report clipping / spin-out at speed).
 *
 * Gap closed: v69 measures DPI on one drag, v70 linearity slow
 * vs fast on the same distance, v74 rest jitter, v75-v77 the
 * switches and wheel. None of them look INSIDE a fast flick.
 * A generic mouse at 125 Hz with an 8-bit delta field caps each
 * report at 127 counts: a hard flick saturates report after
 * report and the counts above the cap are simply lost, so the
 * camera turns less than the hand moved — "sometimes the camera
 * is slow / inconsistent" at exactly the moment of the flick.
 * A weak sensor also spins out: mid-flick it emits reports
 * against the flick direction and the camera stutters or kicks
 * back. No sensitivity setting fixes lost counts.
 *
 * v78: guided session on the /test screen. Start, then do 5
 * fast horizontal flicks (back and forth is fine, short pause
 * between them). The session segments flicks by quiet gaps and
 * judges only qualified fast flicks:
 *  - flick_clean: 5 fast flicks, no clipping, no reversal;
 *  - clipping_suspected: >=2 flicks with >=3 reports pinned at
 *    the 127/-128 delta cap (counts lost at speed);
 *  - spinout_suspected: >=2 reversal reports against the flick
 *    direction after real speed was reached;
 *  - flick_fault_suspected: clipping and spin-out together;
 *  - inconclusive_repeat: exactly one event (could be the hand).
 * Gates fail closed and refuse BY NAME: flicks too slow to test
 * speed (refused_too_slow), diagonal flicks (refused_drift),
 * never flicking / never finishing (refused_no_flick /
 * refused_timeout), stopping incomplete (refused_incomplete).
 * Small repositioning bursts are ignored, not judged. Nothing
 * is applied: no compensation filter enters the raw 1:1 aim
 * (lost counts cannot be invented back); the verdict names the
 * physical fix (raise polling / lower DPI on the mouse so a
 * report stays under the cap, clean the sensor, swap mouse).
 * Pure C, no allocation, integer math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V78_GRACE_MS 500u       /* start click leaving */
#define KBM_V78_FLICKS_TARGET 5     /* fast flicks to judge */
#define KBM_V78_QUIET_MS 400u       /* pause that ends a flick */
#define KBM_V78_FLICK_MIN_COUNTS 1200 /* horizontal counts/flick */
#define KBM_V78_FLICK_MAX_MS 700u   /* slower is not a flick */
#define KBM_V78_FLICK_MIN_CPS 3000  /* avg counts/s to qualify */
#define KBM_V78_FLICK_MIN_REPORTS 5
#define KBM_V78_START_DX 8          /* |dx| that opens a flick */
#define KBM_V78_SIGN_DX 16          /* |dx| that fixes direction */
#define KBM_V78_REVERSAL_DX 24      /* opposite |dx| = reversal */
#define KBM_V78_REVERSAL_PEAK 64    /* speed reached before it */
#define KBM_V78_CLIP_PER_FLICK 3    /* capped reports = clipped */
#define KBM_V78_SLOW_REFUSE 3       /* slow swipes before refuse */
#define KBM_V78_DRIFT_REFUSE 3      /* diagonal flicks to refuse */
#define KBM_V78_DRIFT_PCT 35        /* |dy| over |dx| = diagonal */
#define KBM_V78_SESSION_MAX_MS 60000u

typedef enum {
    KBM_V78_IDLE = 0,       /* no session */
    KBM_V78_GRACE = 1,      /* start click leaving, ignored */
    KBM_V78_COLLECTING = 2, /* waiting for / inside flicks */
    KBM_V78_DONE = 3,       /* judged, verdict final */
    KBM_V78_REFUSED = 4     /* a gate failed, verdict names it */
} KbmV78Phase;

typedef struct {
    KbmV78Phase phase;
    uint64_t start_ns;       /* session start (grace begins) */
    /* current flick being segmented */
    int flick_active;
    uint64_t flick_first_ns;
    uint64_t flick_last_ns;  /* last movement report */
    int64_t flick_dx;        /* signed sums of this flick */
    int64_t flick_dy;
    int flick_reports;
    int flick_sign;          /* -1/0/+1 dominant direction */
    int flick_peak;          /* largest |dx| report */
    int flick_clip;          /* reports at the 127/-128 cap */
    int flick_reversals;     /* reports against the direction */
    /* judged totals over qualified flicks */
    int flicks;              /* qualified fast flicks */
    int clip_reports;        /* capped reports, qualified only */
    int clip_flicks;         /* flicks with >= CLIP_PER_FLICK */
    int reversal_events;     /* reversal reports, qualified */
    int slow_flicks;         /* big but too slow, not judged */
    int drift_flicks;        /* diagonal, not judged */
    int small_bursts;        /* repositioning, ignored */
    int peak_report;         /* largest |dx| in a qualified flick */
    int best_cps;            /* best avg counts/s, qualified */
    int64_t total_counts;    /* |dx| sum over qualified flicks */
    uint32_t duration_ms;    /* session length when judged */
    char verdict[32];
} KbmV78State;

void kbm_v78_init(KbmV78State *s);

/* Start a session: grace, then 5 fast horizontal flicks.
 * Returns 0 always (no parameters to refuse). */
int kbm_v78_start(KbmV78State *s, uint64_t now_ns);

/* Feed one raw mouse report's deltas, same feed point as the
 * v69/v70/v74 sessions. Ignored unless a session is active. */
void kbm_v78_feed(KbmV78State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns);

/* Advance time: grace end, quiet-gap flick close, timeout. */
void kbm_v78_tick(KbmV78State *s, uint64_t now_ns);

/* Stop and judge now. Returns 1 when judged (DONE), 0 when a
 * gate refused (incomplete / too slow / drift ...). */
int kbm_v78_stop(KbmV78State *s, uint64_t now_ns);

void kbm_v78_cancel(KbmV78State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int phase;                 /* KbmV78Phase */
    int flicks;                /* qualified fast flicks */
    int flicks_target;
    int clip_reports;
    int clip_flicks;
    int reversal_events;
    int slow_flicks;
    int peak_report;
    int best_cps;
    int64_t total_counts;
    uint32_t duration_ms;
    char verdict[32];
    char next_action_pt[224];
} KbmV78Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v78_diag(const KbmV78State *s, int collected,
                  KbmV78Diag *out);

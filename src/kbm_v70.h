/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v70 — PC quality band (v66-80): mouse acceleration
 * linearity test (slow drag vs fast drag over the same distance).
 *
 * Gap closed: v69 measures DPI from one swipe, but a mouse with
 * built-in acceleration (common in generic sensors/firmware)
 * reports MORE counts for the same physical distance when moved
 * fast. That makes the camera turn farther on a flick than on a
 * slow aim — exactly "camera inconsistent" — and contaminates
 * the v69 DPI number depending on swipe speed. Nothing ever
 * separated hardware acceleration from a wrong DPI or a slow tick.
 *
 * v70: guided two-drag session over the same marked distance and
 * direction: drag 1 slow, drag 2 at least 2x faster. A linear
 * mouse reports (nearly) the same counts both times; deviation
 * (fast-slow)/slow names the truth:
 *  - |deviation| <= 5%  -> linear_ok (raw 1:1 is honest);
 *  - deviation >= +10%  -> accel_suspected (flicks overshoot);
 *  - deviation <= -10%  -> decel_suspected (fast drag loses
 *    counts: negative accel / smoothing / lift-off);
 *  - in between         -> inconclusive_repeat (never a guess).
 * Per-drag quality gates fail closed and refuse BY NAME (too
 * short, not straight, drift, slow drag too fast, fast drag not
 * 2x faster, direction flip, timeout). Nothing is applied or
 * compensated automatically — no filter is added to raw aim;
 * the verdict tells the user whether the mouse itself is linear
 * and whether the v69 DPI swipe speed matters.
 * Pure C, no allocation, integer math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V70_MIN_DISTANCE_CM_X10 50   /* 5.0 cm */
#define KBM_V70_MAX_DISTANCE_CM_X10 500  /* 50.0 cm */
#define KBM_V70_MIN_COUNTS 300
#define KBM_V70_MIN_STRAIGHT_PCT 90
#define KBM_V70_MAX_DRIFT_PCT 15
#define KBM_V70_SLOW_MIN_MS 800u   /* slow drag must take >= 0.8 s */
#define KBM_V70_FAST_MIN_MS 120u   /* fast drag still measurable */
#define KBM_V70_MIN_SPEED_RATIO_X100 200 /* fast >= 2.00x slow */
#define KBM_V70_LINEAR_MAX_DEV_PCT 5
#define KBM_V70_ACCEL_MIN_DEV_PCT 10
#define KBM_V70_TIMEOUT_NS 30000000000ull /* 30 s per drag */

typedef enum {
    KBM_V70_IDLE = 0,          /* no session */
    KBM_V70_ARMED_SLOW = 1,    /* waiting for slow drag */
    KBM_V70_MEASURING_SLOW = 2,
    KBM_V70_ARMED_FAST = 3,    /* slow judged ok, waiting fast */
    KBM_V70_MEASURING_FAST = 4,
    KBM_V70_DONE = 5,          /* both judged, verdict final */
    KBM_V70_REFUSED = 6        /* a gate failed, verdict names it */
} KbmV70Phase;

typedef struct {
    int64_t sum_dx;
    int64_t sum_dy;
    int64_t path_x;
    uint32_t reports;
    uint32_t duration_ms;
    int straight_pct;
    int drift_pct;
    int counts_x;              /* |sum dx|, judged drags only */
    int sign;                  /* direction of sum dx */
} KbmV70Drag;

typedef struct {
    KbmV70Phase phase;
    int distance_cm_x10;
    uint64_t armed_ns;
    uint64_t first_move_ns;
    uint64_t last_ns;
    KbmV70Drag cur;            /* drag being measured */
    KbmV70Drag slow;
    KbmV70Drag fast;
    int last_dx_sign;
    /* result, valid when phase is DONE */
    int deviation_pct;         /* (fast-slow)*100/slow, signed */
    int speed_ratio_x100;      /* slow_ms*100/fast_ms */
    char verdict[32];
} KbmV70State;

void kbm_v70_init(KbmV70State *s);

/* Arm a session (slow drag first). Returns 0, or -1 with verdict
 * "refused_distance" when outside 5..50 cm. */
int kbm_v70_start(KbmV70State *s, int distance_cm_x10,
                  uint64_t now_ns);

/* Feed one raw mouse report (counts as decoded). Ignored unless
 * armed/measuring. First real movement starts that drag's clock. */
void kbm_v70_feed(KbmV70State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns);

/* Advance time-based refusal (30 s without finishing a drag). */
void kbm_v70_tick(KbmV70State *s, uint64_t now_ns);

/* Stop and judge the current drag. Returns 1 when the slow drag
 * passed (session now armed for the fast drag) or when both are
 * judged (DONE, verdict linear_ok/accel_suspected/
 * decel_suspected/inconclusive_repeat); 0 when refused. */
int kbm_v70_stop(KbmV70State *s, uint64_t now_ns);

void kbm_v70_cancel(KbmV70State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int phase;                 /* KbmV70Phase */
    int distance_cm_x10;
    int slow_counts;
    int fast_counts;
    uint32_t slow_ms;
    uint32_t fast_ms;
    int speed_ratio_x100;
    int deviation_pct;
    int straight_pct;          /* last judged / current drag */
    int drift_pct;
    uint32_t reports;          /* current drag reports */
    char verdict[32];
    char next_action_pt[224];
} KbmV70Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v70_diag(const KbmV70State *s, int collected,
                  KbmV70Diag *out);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v69 — PC quality band (v66-80): measured DPI
 * calibration (guided horizontal swipe over a known distance).
 *
 * Gap closed: raw aim is forced to 25 cm/360 at the INFORMED DPI
 * (mouse_dpi, typed by the user, default 800). A generic mouse
 * whose real DPI is not what was typed silently scales the whole
 * camera — the cm/360 on screen is fiction and "camera slow /
 * inconsistent" cannot be separated from a wrong DPI. Nothing
 * ever measured the mouse itself; the guided calibration only
 * accepted hand-measured cm/degrees.
 *
 * v69: start a session with a known distance (ruler/mousepad,
 * 5..50 cm), swipe horizontally once, stop. The bridge feeds the
 * raw dx/dy counts it already decodes; this pure module sums
 * them and judges the swipe before believing it:
 *  - measured_dpi = |sum dx| counts over the known distance;
 *  - straightness = |sum dx| / sum|dx| (back-and-forth lowers it);
 *  - drift = |sum dy| / |sum dx| (diagonal swipe raises it);
 *  - gates: >=300 counts, straightness >=90%, drift <=15%,
 *    300 ms..30 s, result inside 100..32000 DPI. A swipe that
 *    fails is refused BY NAME, never averaged into a guess.
 * Nothing is applied automatically: the measured value is shown
 * next to the informed one and only an explicit apply (token-
 * gated endpoint, bridge side) writes mouse_dpi. No filter, no
 * sensitivity change by itself: raw 1:1 delivers the same counts;
 * only the DPI the cm/360 math divides by becomes true.
 * Pure C, no allocation, integer math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V69_MIN_DISTANCE_CM_X10 50   /* 5.0 cm */
#define KBM_V69_MAX_DISTANCE_CM_X10 500  /* 50.0 cm */
#define KBM_V69_MIN_COUNTS 300
#define KBM_V69_MIN_STRAIGHT_PCT 90
#define KBM_V69_MAX_DRIFT_PCT 15
#define KBM_V69_MIN_DURATION_MS 300u
#define KBM_V69_TIMEOUT_NS 30000000000ull /* 30 s armed/measuring */
#define KBM_V69_MIN_DPI 100
#define KBM_V69_MAX_DPI 32000

typedef enum {
    KBM_V69_IDLE = 0,      /* no session */
    KBM_V69_ARMED = 1,     /* started, waiting for first movement */
    KBM_V69_MEASURING = 2, /* movement seen, summing counts */
    KBM_V69_DONE = 3,      /* stopped, quality gates passed */
    KBM_V69_REFUSED = 4    /* stopped/timed out, gate failed */
} KbmV69Phase;

typedef struct {
    KbmV69Phase phase;
    int distance_cm_x10;
    int informed_dpi;      /* mouse_dpi when the session started */
    uint64_t armed_ns;
    uint64_t first_move_ns;
    uint64_t last_ns;
    int64_t sum_dx;
    int64_t sum_dy;
    int64_t path_x;        /* sum |dx| */
    int64_t path_y;        /* sum |dy| */
    uint32_t reports;
    uint32_t reversals;    /* dx sign flips while measuring */
    int last_dx_sign;
    /* result, valid when phase is DONE or REFUSED */
    int measured_dpi;
    int straight_pct;
    int drift_pct;
    uint32_t duration_ms;
    int applied;           /* bridge wrote mouse_dpi from this */
    char verdict[28];
} KbmV69State;

void kbm_v69_init(KbmV69State *s);

/* Arm a session. Returns 0, or -1 with verdict
 * "refused_distance" when the distance is outside 5..50 cm. */
int kbm_v69_start(KbmV69State *s, int distance_cm_x10,
                  int informed_dpi, uint64_t now_ns);

/* Feed one raw mouse report (counts as decoded, before any
 * scaling). Ignored unless armed/measuring. First real movement
 * (|dx|+|dy| >= 2 in one report) starts the clock, so reaching
 * for the mouse after pressing start is not timed. */
void kbm_v69_feed(KbmV69State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns);

/* Advance time-based refusal (30 s without finishing). */
void kbm_v69_tick(KbmV69State *s, uint64_t now_ns);

/* Stop and judge the swipe. Returns 1 when DONE (measured_dpi
 * believable), 0 when refused (verdict names the gate). */
int kbm_v69_stop(KbmV69State *s, uint64_t now_ns);

void kbm_v69_cancel(KbmV69State *s);

/* Mark the measured value as written to mouse_dpi (bridge, only
 * after an explicit user apply). No-op unless DONE. */
void kbm_v69_mark_applied(KbmV69State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;         /* 1 = provider present (bridge) */
    int phase;             /* KbmV69Phase */
    int distance_cm_x10;
    int informed_dpi;      /* current mouse_dpi (live) */
    int64_t counts_x;      /* |sum dx| so far / final */
    uint32_t reports;
    uint32_t reversals;
    int measured_dpi;      /* 0 until a swipe is judged */
    int suggested_dpi;     /* measured rounded to nearest 50 */
    int deviation_pct;     /* measured vs informed, signed % */
    int straight_pct;
    int drift_pct;
    uint32_t duration_ms;
    int applied;
    char verdict[28];
    char next_action_pt[192];
} KbmV69Diag;

/* Fill a snapshot. collected=0 (host / no provider) is the honest
 * not_collected shape. informed_dpi is the live mouse_dpi so the
 * deviation shown is against what the camera uses now. */
void kbm_v69_diag(const KbmV69State *s, int collected,
                  int informed_dpi, KbmV69Diag *out);

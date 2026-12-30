/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v76 — PC quality band (v66-80): guided scroll-wheel
 * encoder-health test (reverse / double-step on the wheel).
 *
 * Gap closed: v69 measures DPI, v70 separates hardware
 * acceleration, v74 measures still-mouse tremor and v75 measures
 * click-switch health — but nothing separated a worn generic-mouse
 * wheel encoder from aim/weapon settings. In GTA the wheel swaps
 * weapons (scroll, no ADS) and zooms (scroll, ADS), so an encoder
 * that emits a step BACKWARDS mid-scroll (weapon jumps the wrong
 * way, zoom reverses) or DOUBLE-steps one notch (skips a weapon,
 * zoom jumps two) reads exactly like "scroll inconsistent" and no
 * sensitivity change fixes an encoder.
 *
 * v76: guided session on the /test screen. Start, then scroll
 * slowly (about one notch per second) 10 notches in ONE direction,
 * then 10 notches back in the opposite direction. The first
 * direction seen defines leg 1, so up-first and down-first both
 * work. The session judges only the wheel deltas it was fed, in
 * the same units the engine consumes (one unit = one step):
 *  - scroll_clean: 10 + 10 slow notches, no extra events;
 *  - reverse_suspected: >=2 steps against the instructed leg
 *    direction (encoder emitting backwards);
 *  - double_suspected: >=2 extra steps (a report carrying 2-3
 *    steps for one slow notch, or an extra step <=120 ms after
 *    the intended one);
 *  - scroll_fault_suspected: reverse and extra together;
 *  - inconclusive_repeat: exactly one event (could be a finger
 *    rocking the wheel between notches).
 * Gates fail closed and refuse BY NAME: scrolling faster than the
 * slow instruction allows separating (refused_too_fast, intended
 * steps 121-349 ms apart or a report with >3 steps), pressing a
 * button mid-test (refused_button_pressed), never scrolling /
 * never finishing (refused_no_scroll / refused_timeout), extra
 * deliberate steps after the count is complete
 * (refused_extra_steps), stopping incomplete
 * (refused_incomplete). Nothing is applied: no scroll debounce or
 * step filter is added (it would eat legitimate fast scroll and
 * add latency); the verdict names the physical fix (clean / swap
 * the mouse, or move weapon/zoom off the wheel). Pure C, no
 * allocation, integer math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V76_GRACE_MS 500u       /* start click / hand settling */
#define KBM_V76_STEPS_TARGET 10     /* slow notches per leg */
#define KBM_V76_BURST_MAX_MS 120u   /* extra step this soon = burst */
#define KBM_V76_STEP_MIN_GAP_MS 350u /* slow-scroll instruction */
#define KBM_V76_STEP_MAX_MAG 3      /* >3 steps/report = spun fast */
#define KBM_V76_WAIT_FIRST_MAX_MS 15000u
#define KBM_V76_LEG_MAX_MS 45000u
#define KBM_V76_SETTLE_MS 500u      /* watch after the last notch */
#define KBM_V76_SETTLE_MAX_MS 5000u /* faults cannot extend forever */

typedef enum {
    KBM_V76_IDLE = 0,        /* no session */
    KBM_V76_GRACE = 1,       /* settling, wheel ignored */
    KBM_V76_WAIT_FIRST = 2,  /* waiting for the first notch */
    KBM_V76_LEG1 = 3,        /* 10 notches, first direction */
    KBM_V76_LEG2 = 4,        /* 10 notches back, opposite */
    KBM_V76_SETTLE = 5,      /* count complete, fault watch */
    KBM_V76_DONE = 6,        /* judged, verdict final */
    KBM_V76_REFUSED = 7      /* a gate failed, verdict names it */
} KbmV76Phase;

typedef struct {
    KbmV76Phase phase;
    uint64_t start_ns;       /* session start (grace begins) */
    uint64_t leg_ns;         /* current leg began (first notch /
                                leg transition) */
    uint64_t settle_ns;      /* settle watch (re)began */
    uint64_t last_step_ns;   /* last intended notch, this leg */
    int direction1;          /* -1 / 0 unknown / +1 (leg 1) */
    int steps_leg1;          /* intended notches, leg 1 */
    int steps_leg2;          /* intended notches, leg 2 */
    int reverse_events;      /* steps against the leg direction */
    int burst_events;        /* extra step <=120 ms after intended */
    int multi_reports;       /* reports with 2-3 steps, one notch */
    int max_step;            /* largest |wheel| in one report */
    uint32_t min_gap_ms;     /* smallest intended-notch gap */
    int have_gap;
    uint32_t duration_ms;    /* session length when judged */
    char verdict[32];
} KbmV76State;

void kbm_v76_init(KbmV76State *s);

/* Start a session: grace, 10 slow notches one way, 10 back.
 * Returns 0 always (no parameters to refuse). */
int kbm_v76_start(KbmV76State *s, uint64_t now_ns);

/* Feed one raw mouse report's wheel delta (engine units, + = up)
 * and button byte, same feed point as the v69/v70/v74/v75
 * sessions. Ignored unless a session is active. Any button down
 * after the grace refuses by name. */
void kbm_v76_feed(KbmV76State *s, int32_t wheel, uint8_t buttons,
                  uint64_t now_ns);

/* Advance time: grace end, settle judgement, wait/leg timeouts. */
void kbm_v76_tick(KbmV76State *s, uint64_t now_ns);

/* Stop and judge now. Returns 1 when judged (DONE), 0 when a
 * gate refused (incomplete / too fast ...). */
int kbm_v76_stop(KbmV76State *s, uint64_t now_ns);

void kbm_v76_cancel(KbmV76State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int phase;                 /* KbmV76Phase */
    int steps_leg1;
    int steps_leg2;
    int steps_target;
    int direction1;            /* -1 down-first, +1 up-first */
    int reverse_events;
    int burst_events;
    int multi_reports;
    int max_step;
    uint32_t min_gap_ms;       /* 0 when no gap measured */
    uint32_t duration_ms;
    char verdict[32];
    char next_action_pt[224];
} KbmV76Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v76_diag(const KbmV76State *s, int collected,
                  KbmV76Diag *out);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v77 — PC quality band (v66-80): guided aim-button
 * health test (switch bounce / hold dropout on the RIGHT button).
 *
 * Gap closed: v75 measures the left (fire) switch and v76 the
 * wheel encoder, but the right button is the one held for ADS.
 * A worn right switch drops aim mid-hold (ADS flickers out while
 * the finger never moved) or double-fires on release (aim
 * re-enters by itself) — exactly the "camera/aim inconsistent"
 * complaint, and no sensitivity, DPI (v69), linearity (v70) or
 * tick (v66-v73) setting fixes a switch. Nothing separated it.
 *
 * v77: guided session on the /test screen. Start, then hold the
 * right button for ~3 s (as if aiming), release, then click it
 * 10 times slowly (about one per second). The session judges
 * only the right-button transitions it was fed:
 *  - aim_clean: hold solid, 10 slow clicks, no extra events;
 *  - aim_bounce_suspected: >=2 extra presses <=120 ms after a
 *    release (one aim click registering twice);
 *  - aim_dropout_suspected: >=2 short release/re-press gaps
 *    while supposedly holding aim;
 *  - aim_fault_suspected: bounce and dropout together;
 *  - inconclusive_repeat: exactly one event (could be a finger).
 * Gates fail closed and refuse BY NAME: letting go early
 * (refused_released_early), clicking faster than the slow
 * instruction allows separating (refused_too_fast), another
 * button interfering (refused_other_button), never holding /
 * never finishing (refused_no_hold / refused_timeout), stopping
 * incomplete (refused_incomplete). Nothing is applied: no
 * debounce filter is added (it would eat legitimate fast aim
 * taps and add latency); the verdict names the physical fix
 * (clean / swap the mouse, or move aim to a healthy button).
 * Pure C, no allocation, integer math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V77_GRACE_MS 500u      /* start click leaving */
#define KBM_V77_HOLD_MS 3000u      /* hold window */
#define KBM_V77_HOLD_EARLY_MS 2700u /* release before this = early */
#define KBM_V77_DROPOUT_MAX_MS 300u /* re-press gap still a dropout */
#define KBM_V77_CLICKS_TARGET 10   /* slow clicks to judge */
#define KBM_V77_BOUNCE_MAX_MS 120u /* press this soon = bounce */
#define KBM_V77_CLICK_MIN_GAP_MS 350u /* slow-click instruction */
#define KBM_V77_CLICK_MAX_HOLD_MS 1500u /* a click is not a hold */
#define KBM_V77_WAIT_HOLD_MAX_MS 15000u
#define KBM_V77_CLICKS_MAX_MS 45000u
#define KBM_V77_SETTLE_MS 300u     /* catch bounce after click 10 */

typedef enum {
    KBM_V77_IDLE = 0,        /* no session */
    KBM_V77_GRACE = 1,       /* start click leaving, ignored */
    KBM_V77_WAIT_HOLD = 2,   /* waiting for the hold press */
    KBM_V77_HOLDING = 3,     /* inside the ~3 s hold window */
    KBM_V77_WAIT_RELEASE = 4,/* hold done, waiting to let go */
    KBM_V77_CLICKS = 5,      /* counting slow clicks */
    KBM_V77_SETTLE = 6,      /* click 10 done, bounce watch */
    KBM_V77_DONE = 7,        /* judged, verdict final */
    KBM_V77_REFUSED = 8      /* a gate failed, verdict names it */
} KbmV77Phase;

typedef struct {
    KbmV77Phase phase;
    uint64_t start_ns;       /* session start (grace begins) */
    uint64_t hold_press_ns;  /* first hold press */
    uint64_t clicks_ns;      /* clicks phase begins */
    uint64_t press_ns;       /* current press began */
    uint64_t release_ns;     /* last release (hold or click) */
    int last_down;           /* -1 unknown, 0 up, 1 down (RMB) */
    int press_is_bounce;     /* current press classified bounce */
    int clicks;              /* intended clicks completed */
    int bounce_events;       /* extra presses <=120 ms after release */
    int dropouts;            /* short gaps inside the hold */
    uint32_t dropout_max_gap_ms;
    uint32_t min_gap_ms;     /* smallest release->press gap seen */
    int have_gap;
    uint32_t press_min_ms;   /* intended click durations */
    uint32_t press_max_ms;
    uint64_t press_total_ms;
    uint32_t duration_ms;    /* session length when judged */
    char verdict[32];
} KbmV77State;

void kbm_v77_init(KbmV77State *s);

/* Start a session: grace, hold ~3 s, release, 10 slow clicks.
 * Returns 0 always (no parameters to refuse). */
int kbm_v77_start(KbmV77State *s, uint64_t now_ns);

/* Feed one raw mouse report's button byte (bit1 = right button),
 * same feed point as the v69/v70/v74/v75/v76 sessions. Ignored unless a
 * session is active. Another button down refuses by name. */
void kbm_v77_feed(KbmV77State *s, uint8_t buttons, uint64_t now_ns);

/* Advance time: grace end, hold completion / early release,
 * bounce settle after click 10, wait/click timeouts. */
void kbm_v77_tick(KbmV77State *s, uint64_t now_ns);

/* Stop and judge now. Returns 1 when judged (DONE), 0 when a
 * gate refused (incomplete / early / too fast ...). */
int kbm_v77_stop(KbmV77State *s, uint64_t now_ns);

void kbm_v77_cancel(KbmV77State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int phase;                 /* KbmV77Phase */
    int clicks;                /* intended clicks completed */
    int clicks_target;
    int bounce_events;
    int dropouts;
    uint32_t dropout_max_gap_ms;
    uint32_t min_gap_ms;       /* 0 when no gap measured */
    uint32_t press_min_ms;
    uint32_t press_max_ms;
    uint32_t press_avg_ms;
    uint32_t duration_ms;
    char verdict[32];
    char next_action_pt[224];
} KbmV77Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v77_diag(const KbmV77State *s, int collected,
                  KbmV77Diag *out);

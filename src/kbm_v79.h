/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v79 — PC quality band (v66-80): guided keyboard
 * health test (chatter / hold dropout on the W movement key).
 *
 * Gap closed: v69 measures DPI, v70 linearity, v71-v73 the
 * tick, v74 still-mouse tremor, v75/v77 the mouse switches,
 * v76 the wheel, v78 the sensor inside a fast flick — but
 * nothing measured the KEYBOARD. A worn generic-keyboard W
 * chatters (one tap registering twice: the character stutters
 * forward, menus double-step) or drops out while held (W
 * releases by itself: the character stops walking, the car
 * cuts throttle mid-hold); both read exactly like "movement
 * inconsistent" and no sensitivity/mapping change fixes a
 * dying key contact.
 *
 * v79: guided session on the /test screen. Start, then hold W
 * for ~3 s, release, then tap W 10 times slowly (about one
 * per second). The session judges only the W transitions it
 * was fed:
 *  - key_clean: hold solid, 10 slow taps, no extra events;
 *  - chatter_suspected: >=2 extra presses <=120 ms after a
 *    release (one tap registering twice);
 *  - key_dropout_suspected: >=2 short release/re-press gaps
 *    while supposedly holding;
 *  - key_fault_suspected: chatter and dropout together;
 *  - inconclusive_repeat: exactly one event (could be a finger).
 * Gates fail closed and refuse BY NAME: letting go early
 * (refused_released_early), tapping faster than the slow
 * instruction allows separating (refused_too_fast), another
 * key/modifier interfering (refused_other_key), never holding
 * / never finishing (refused_no_hold / refused_timeout), a
 * tap turning into a hold (refused_tap_held), stopping
 * incomplete (refused_incomplete). Nothing is applied: no
 * debounce filter is added to the keyboard (it would eat
 * legitimate fast taps and add latency to movement); the
 * verdict names the physical fix (clean / swap the keyboard,
 * or remap movement to a healthy key).
 * Pure C, no allocation, integer math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V79_GRACE_MS 500u       /* start click leaving */
#define KBM_V79_HOLD_MS 3000u       /* hold window */
#define KBM_V79_HOLD_EARLY_MS 2700u /* release before this = early */
#define KBM_V79_DROPOUT_MAX_MS 300u /* re-press gap still a dropout */
#define KBM_V79_TAPS_TARGET 10      /* slow taps to judge */
#define KBM_V79_CHATTER_MAX_MS 120u /* press this soon = chatter */
#define KBM_V79_TAP_MIN_GAP_MS 350u /* slow-tap instruction */
#define KBM_V79_TAP_MAX_HOLD_MS 1500u /* a tap is not a hold */
#define KBM_V79_WAIT_HOLD_MAX_MS 15000u
#define KBM_V79_TAPS_MAX_MS 45000u
#define KBM_V79_SETTLE_MS 300u      /* catch chatter after tap 10 */

typedef enum {
    KBM_V79_IDLE = 0,        /* no session */
    KBM_V79_GRACE = 1,       /* start click leaving, ignored */
    KBM_V79_WAIT_HOLD = 2,   /* waiting for the hold press */
    KBM_V79_HOLDING = 3,     /* inside the ~3 s hold window */
    KBM_V79_WAIT_RELEASE = 4,/* hold done, waiting to let go */
    KBM_V79_TAPS = 5,        /* counting slow taps */
    KBM_V79_SETTLE = 6,      /* tap 10 done, chatter watch */
    KBM_V79_DONE = 7,        /* judged, verdict final */
    KBM_V79_REFUSED = 8      /* a gate failed, verdict names it */
} KbmV79Phase;

typedef struct {
    KbmV79Phase phase;
    uint64_t start_ns;       /* session start (grace begins) */
    uint64_t hold_press_ns;  /* first hold press */
    uint64_t taps_ns;        /* taps phase begins */
    uint64_t press_ns;       /* current press began */
    uint64_t release_ns;     /* last release (hold or tap) */
    int last_down;           /* -1 unknown, 0 up, 1 down (W) */
    int press_is_chatter;    /* current press classified chatter */
    int taps;                /* intended taps completed */
    int chatter_events;      /* extra presses <=120 ms after release */
    int dropouts;            /* short gaps inside the hold */
    uint32_t dropout_max_gap_ms;
    uint32_t min_gap_ms;     /* smallest release->press gap seen */
    int have_gap;
    uint32_t press_min_ms;   /* intended tap durations */
    uint32_t press_max_ms;
    uint64_t press_total_ms;
    uint32_t duration_ms;    /* session length when judged */
    char verdict[32];
} KbmV79State;

void kbm_v79_init(KbmV79State *s);

/* Start a session: grace, hold W ~3 s, release, 10 slow taps.
 * Returns 0 always (no parameters to refuse). */
int kbm_v79_start(KbmV79State *s, uint64_t now_ns);

/* Feed one raw keyboard report reduced to two facts: w_down =
 * the W usage (0x1A) is in the real key set, other_down = any
 * other key or modifier is down. Ignored unless a session is
 * active. Another key/modifier down refuses by name. */
void kbm_v79_feed(KbmV79State *s, int w_down, int other_down,
                  uint64_t now_ns);

/* Advance time: grace end, hold completion / early release,
 * chatter settle after tap 10, wait/tap timeouts. */
void kbm_v79_tick(KbmV79State *s, uint64_t now_ns);

/* Stop and judge now. Returns 1 when judged (DONE), 0 when a
 * gate refused (incomplete / early / too fast ...). */
int kbm_v79_stop(KbmV79State *s, uint64_t now_ns);

void kbm_v79_cancel(KbmV79State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int phase;                 /* KbmV79Phase */
    int taps;                  /* intended taps completed */
    int taps_target;
    int chatter_events;
    int dropouts;
    uint32_t dropout_max_gap_ms;
    uint32_t min_gap_ms;       /* 0 when no gap measured */
    uint32_t press_min_ms;
    uint32_t press_max_ms;
    uint32_t press_avg_ms;
    uint32_t duration_ms;
    char verdict[32];
    char next_action_pt[224];
} KbmV79Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v79_diag(const KbmV79State *s, int collected,
                  KbmV79Diag *out);

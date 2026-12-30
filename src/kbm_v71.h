/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v71 — PC quality band (v66-80): optional anti-judder.
 *
 * Gap closed: a generic 125 Hz mouse delivers one batch every
 * 8 ms while the injector ticks at 250 Hz (4 ms), so raw camera
 * movement lands as batch, zero, batch, zero — visible stepping
 * (judder) even with perfect DPI (v69), linear sensor (v70),
 * on-grid tick (v66) and fresh batches (v67). Nothing spread a
 * batch over the ticks until the next expected report.
 *
 * v71: OPT-IN only, default OFF (off = identity, raw 1:1 exactly
 * as v70). When Miguel turns it on, each flush releases
 * pending/K counts (K = ticks per ~8 ms report interval, 1..4,
 * so 250 Hz -> K=2, 60 Hz -> K=1 identity), with a milli-count
 * carry so small counts are never starved or invented. Total
 * counts are conserved exactly: every input count is released
 * eventually, none is created, scaled or dropped. Safety valves
 * keep it from ever fighting the player:
 *  - flick (|in| >= 240 counts in one flush) bypasses: all
 *    pending + input released now, flick latency untouched;
 *  - direction reversal flushes pending now (no counter-push);
 *  - pending older than 12 ms flushes now (bounded added delay);
 *  - turning it off releases everything on the next flush.
 * Session-only: it does not persist across boots, so a bad feel
 * can never survive a restart. Pure C, no allocation, integer
 * math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V71_REPORT_US 8000u     /* 125 Hz generic mouse batch */
#define KBM_V71_MAX_K 4
#define KBM_V71_FLICK_COUNTS 240    /* |dx|+|dy| in one flush */
#define KBM_V71_MAX_PENDING_NS 12000000ull /* 12 ms added-delay cap */

typedef struct {
    int enabled;               /* default 0 = raw 1:1 identity */
    int64_t pending_x;         /* counts held for later ticks */
    int64_t pending_y;
    int64_t carry_x_milli;     /* fractional release carry */
    int64_t carry_y_milli;
    uint64_t pending_since_ns; /* when pending last became nonzero */
    int hz;                    /* last injector rate seen */
    int k;                     /* last spread factor used */
    uint64_t flushes;
    uint64_t smoothed_flushes; /* enabled, K>1, held something back */
    uint64_t bypass_flick;
    uint64_t reversal_flushes;
    uint64_t age_flushes;
    uint64_t off_flushes;      /* released held counts after off */
    int64_t input_counts;      /* |dx|+|dy| in, lifetime */
    int64_t output_counts;     /* |dx|+|dy| out, lifetime */
    int64_t max_pending;       /* largest |pending| sum seen */
    char last_action[24];      /* identity|smoothed|flick|... */
} KbmV71State;

void kbm_v71_init(KbmV71State *s);

/* Turn on/off. Off does not drop held counts: the next step
 * releases them all. Returns the new enabled state. */
int kbm_v71_set_enabled(KbmV71State *s, int enabled);

/* Spread factor for an injector rate: ticks per report interval,
 * clamped 1..4; hz<=0 -> 1 (identity). */
int kbm_v71_k_for_hz(int hz);

/* v72: spread factor for an explicit report interval (us, from
 * the measured polling). interval<=0 falls back to the 8 ms
 * assumption; hz<=0 -> 1 (identity). */
int kbm_v71_k_for_interval(int hz, uint32_t interval_us);

/* One raw flush: counts in, counts to feed the camera out.
 * Disabled (or K=1 with nothing held) is exact identity. */
void kbm_v71_step(KbmV71State *s, int hz, uint64_t now_ns,
                  int64_t in_x, int64_t in_y,
                  int64_t *out_x, int64_t *out_y);

/* v72: same step with the report interval measured (kbm_v72)
 * instead of assumed 8 ms. The pending-age cap grows with the
 * interval (interval + 4 ms, max 20 ms) so a slow mouse is not
 * flushed early by the 12 ms cap meant for 125 Hz. */
void kbm_v71_step_ex(KbmV71State *s, int hz, uint32_t interval_us,
                     uint64_t now_ns, int64_t in_x, int64_t in_y,
                     int64_t *out_x, int64_t *out_y);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int enabled;
    int hz;
    int k;
    int64_t pending_x;
    int64_t pending_y;
    uint64_t flushes;
    uint64_t smoothed_flushes;
    uint64_t bypass_flick;
    uint64_t reversal_flushes;
    uint64_t age_flushes;
    int64_t input_counts;
    int64_t output_counts;
    int64_t max_pending;
    char verdict[32];
    char next_action_pt[224];
} KbmV71Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v71_diag(const KbmV71State *s, int collected,
                  KbmV71Diag *out);

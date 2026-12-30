/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v83 — plug-and-play band: session stability
 * ("estabilidade da sessão", roadmap goal: 30 min+).
 *
 * Gap closed: v81 says "ready now" and v82 folds the
 * one-button diagnostic, but nothing proved the session
 * STAYS ready: a raw-aim drop, a USB replug or the game
 * closing after 3 minutes looked exactly like a clean
 * 30-minute session in every line. The roadmap's
 * "estabilidade 30min+" had no instrument.
 *
 * v83 is a pure sampler fed by the API poll (bridge uptime
 * + the v81 verdict): it tracks the continuous ready_raw
 * streak, the longest streak, observed ready time,
 * interruptions (ready_raw lost, first blocker named) and
 * observation gaps. Honesty rules:
 *  - a gap > KBM_V83_GAP_S between polls breaks the proven
 *    streak (continuity was not observed) and counts as
 *    unobserved time, never as stable time;
 *  - bridge uptime going backwards = new session, counters
 *    restart and the restart is counted, never merged;
 *  - not_collected samples never touch the state;
 *  - stable_30min only with a proven continuous streak of
 *    1800 s of ready_raw. Playable-but-fallback is its own
 *    verdict, never "stable".
 * Read-only: nothing is launched, applied or filtered;
 * raw 1:1 aim is untouched. Pure C, no allocation.
 */
#pragma once
#include <stdint.h>

#define KBM_V83_GOAL_S 1800u   /* 30 min continuous ready_raw */
#define KBM_V83_GAP_S 120u     /* poll gap that breaks proof */

typedef struct {
    int collected;             /* 1 = bridge sample present */
    uint32_t uptime_s;         /* bridge uptime, monotonic */
    int ready_raw;             /* v81: playable + raw 1:1 */
    int ready_to_play;         /* v81: playable (maybe fallback) */
    const char *blocker_id;    /* v81 first blocker or "" */
    const char *startup_verdict; /* v81 verdict or "" */
} KbmV83Sample;

typedef struct {
    int seen;
    uint32_t first_uptime_s;
    uint32_t last_uptime_s;
    int last_ready_raw;
    int streak_active;
    uint32_t streak_start_s;
    uint32_t longest_streak_s;
    uint32_t total_ready_s;    /* observed ready_raw seconds */
    unsigned interruptions;
    char last_interrupt_id[40];
    unsigned gaps;
    uint32_t unobserved_s;
    unsigned restarts;
    unsigned samples;
    int ever_ready_raw;
} KbmV83State;

typedef struct {
    int collected;
    char verdict[32];
    uint32_t streak_s;         /* current continuous ready_raw */
    uint32_t longest_streak_s;
    uint32_t total_ready_s;
    uint32_t session_s;        /* uptime since first sample */
    uint32_t goal_s;           /* KBM_V83_GOAL_S */
    int goal_pct;              /* longest streak vs goal, 0..100 */
    unsigned interruptions;
    char last_interrupt_id[40];
    unsigned gaps;
    uint32_t unobserved_s;
    unsigned restarts;
    unsigned samples;
    char next_action_pt[224];
} KbmV83Diag;

void kbm_v83_reset(KbmV83State *st);

/* Feed one sample, fill the diag. NULL state/sample/diag or
 * a not_collected sample leaves the state untouched and
 * reports not_collected. */
void kbm_v83_sample(KbmV83State *st, const KbmV83Sample *in,
                    KbmV83Diag *out);

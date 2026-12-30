/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v84 — plug-and-play band: recovery time
 * ("tempo de recuperação").
 *
 * Gap closed: v83 counts interruptions of ready_raw and
 * names the first blocker, but nothing measured how long
 * the player stays without raw aim until it comes back.
 * A USB replug that recovers in 5 s and a raw-aim drop
 * that needs a manual restart after 5 min looked the
 * same in every line. Plug and play is also how fast it
 * heals on its own.
 *
 * v84 is a pure sampler fed by the API poll (bridge uptime
 * + the v81 verdict), same feed as v83: it times each
 * observed ready_raw loss until ready_raw returns.
 * Honesty rules:
 *  - startup (never ready yet) is not a recovery episode;
 *  - a poll gap > KBM_V84_GAP_S during an episode cancels
 *    it as unobserved: no recovery time is invented;
 *  - bridge uptime going backwards = new session, counters
 *    restart and the restart is counted, never merged;
 *  - not_collected samples never touch the state;
 *  - playable-but-fallback while down is still down: the
 *    episode only ends when raw 1:1 is back.
 * Read-only: nothing is launched, applied or filtered;
 * raw 1:1 aim is untouched. Pure C, no allocation.
 */
#pragma once
#include <stdint.h>

#define KBM_V84_GAP_S 120u     /* poll gap that voids timing */
#define KBM_V84_FAST_S 10u     /* recovery at most this = fast */
#define KBM_V84_SLOW_S 60u     /* recovery over this = slow */

typedef struct {
    int collected;             /* 1 = bridge sample present */
    uint32_t uptime_s;         /* bridge uptime, monotonic */
    int ready_raw;             /* v81: playable + raw 1:1 */
    int ready_to_play;         /* v81: playable (maybe fallback) */
    const char *blocker_id;    /* v81 first blocker or "" */
    const char *startup_verdict; /* v81 verdict or "" */
} KbmV84Sample;

typedef struct {
    int seen;
    uint32_t last_uptime_s;
    int last_ready_raw;
    int ever_ready_raw;
    int down_active;
    uint32_t down_start_s;
    char down_blocker_id[40];  /* first blocker of episode */
    unsigned episodes;         /* observed ready_raw losses */
    unsigned recoveries;       /* episodes that healed */
    int32_t last_recovery_s;   /* -1 = none proven yet */
    uint32_t worst_recovery_s;
    uint32_t total_down_s;     /* observed healed down time */
    unsigned unobserved_episodes;
    unsigned gaps;
    unsigned restarts;
    unsigned samples;
    int last_unobserved;       /* last episode voided by gap */
} KbmV84State;

typedef struct {
    int collected;
    char verdict[32];
    int down_now;
    uint32_t current_down_s;   /* 0 when not down */
    unsigned episodes;
    unsigned recoveries;
    int32_t last_recovery_s;   /* -1 = none proven yet */
    uint32_t worst_recovery_s;
    uint32_t total_down_s;
    unsigned unobserved_episodes;
    unsigned gaps;
    unsigned restarts;
    unsigned samples;
    char blocker_id[40];
    char next_action_pt[224];
} KbmV84Diag;

void kbm_v84_reset(KbmV84State *st);

/* Feed one sample, fill the diag. NULL state/sample/diag or
 * a not_collected sample leaves the state untouched and
 * reports not_collected. */
void kbm_v84_sample(KbmV84State *st, const KbmV84Sample *in,
                    KbmV84Diag *out);

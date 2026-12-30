/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v85 — plug-and-play band: time to play
 * ("tempo até jogar").
 *
 * Gap closed: v81 says what is missing now, v83 proves the
 * session stays ready and v84 times recovery, but nothing
 * measured the first trip: how long from opening the LUNA
 * test screen until raw aim is ready, and which startup
 * gate ate most of that time. A 40 s plug-and-play start
 * and a 12 min fight with one gate looked the same.
 *
 * v85 is a pure sampler fed by the API poll (bridge uptime
 * + the v81 verdict), same feed as v83/v84. It times two
 * milestones from the first observed sample: first playable
 * (maybe fallback) and first ready_raw, and accumulates
 * dwell seconds per first-blocker while waiting, so the
 * slowest gate is named with its cost.
 * Honesty rules:
 *  - already ready at the first sample = start unobserved,
 *    no time-to-ready is invented;
 *  - a poll gap > KBM_V85_GAP_S before ready voids the
 *    milestone times (screen was closed, nobody saw it);
 *  - dwell is credited to the previous sample's blocker
 *    only across observed intervals, never across a gap;
 *  - bridge uptime going backwards = new session, counters
 *    restart and the restart is counted, never merged;
 *  - not_collected samples never touch the state;
 *  - playable-but-fallback is its own milestone, never
 *    counted as raw-ready.
 * Read-only: nothing is launched, applied or filtered;
 * raw 1:1 aim is untouched. Pure C, no allocation.
 */
#pragma once
#include <stdint.h>

#define KBM_V85_GAP_S 120u     /* poll gap that voids timing */
#define KBM_V85_FAST_S 180u    /* ready at most this = fast */
#define KBM_V85_SLOW_S 600u    /* ready/waiting over this = slow */
#define KBM_V85_BLOCKERS 12    /* dwell table slots */

typedef struct {
    int collected;             /* 1 = bridge sample present */
    uint32_t uptime_s;         /* bridge uptime, monotonic */
    int ready_raw;             /* v81: playable + raw 1:1 */
    int ready_to_play;         /* v81: playable (maybe fallback) */
    const char *blocker_id;    /* v81 first blocker or "" */
    const char *startup_verdict; /* v81 verdict or "" */
} KbmV85Sample;

typedef struct {
    char id[40];
    uint32_t dwell_s;
} KbmV85BlockerDwell;

typedef struct {
    int seen;
    uint32_t first_uptime_s;   /* first observed sample */
    uint32_t last_uptime_s;
    int last_ready_raw;
    char last_blocker_id[40];  /* blocker of previous sample */
    int ever_ready_raw;
    int ever_playable;
    int start_unobserved;      /* ready/gap before proof */
    int32_t time_to_playable_s; /* -1 = none proven yet */
    int32_t time_to_ready_s;    /* -1 = none proven yet */
    int32_t uptime_at_ready_s;  /* bridge age at first raw */
    KbmV85BlockerDwell dwell[KBM_V85_BLOCKERS];
    uint32_t dwell_other_s;    /* blockers beyond the table */
    unsigned gaps;
    unsigned restarts;
    unsigned samples;
} KbmV85State;

typedef struct {
    int collected;
    char verdict[32];
    int ready_raw_now;
    int32_t time_to_playable_s; /* -1 = none proven yet */
    int32_t time_to_ready_s;    /* -1 = none proven yet */
    int32_t uptime_at_ready_s;  /* -1 = never raw yet */
    uint32_t waiting_observed_s; /* first sample -> now/ready */
    char slowest_blocker_id[40];
    uint32_t slowest_blocker_s;
    char current_blocker_id[40];
    unsigned gaps;
    unsigned restarts;
    unsigned samples;
    char next_action_pt[224];
} KbmV85Diag;

void kbm_v85_reset(KbmV85State *st);

/* Feed one sample, fill the diag. NULL state/sample/diag or
 * a not_collected sample leaves the state untouched and
 * reports not_collected. */
void kbm_v85_sample(KbmV85State *st, const KbmV85Sample *in,
                    KbmV85Diag *out);

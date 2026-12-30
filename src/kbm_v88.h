/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v88 — plug-and-play band: toggle sprint
 * ("correr por toque", accessibility).
 *
 * Gap closed: running on foot required holding Shift for
 * the whole crossing. That is hard with a weak grip or
 * one-handed play, and no sensitivity or tick setting
 * changes it. PC games commonly offer toggle sprint; the
 * bridge did not (v87 did the same for aim).
 *
 * How Shift really runs here (read from the engine, not
 * invented): generic profiles map Shift to a held L3;
 * the GTA VI foot layer maps Shift to L3+RUN_PULSE, a
 * momentary L3 click shaped by shift_mode (1 = one 120 ms
 * click, 2 = double click, 0 = hold). So the v88 latch is
 * a logical run state: while latched the engine emits
 * exactly what a held Shift would emit (held L3, or the
 * RUN_PULSE timing), and when movement (re)starts it
 * re-pulses, because a pulse game cancels its own sprint
 * when the stick stops -- the latch must follow the real
 * run state, never claim sprint the game already dropped.
 *
 * v88: remembered preference (sprint_toggle=0/1 in the
 * global config, default 0 = exactly the v87 hold-Shift).
 * When on, one Shift press on foot latches running and
 * the next Shift press releases it, including while still
 * held. The latch only exists on foot where Shift really
 * is sprint (plain L3 or L3+RUN_PULSE, nothing else);
 * vehicle/passenger/swim/bike/moto/air Shift keep their
 * own jobs and can never latch. Menu, pointer mode,
 * layer change, disconnect, release-all and changing the
 * preference mid-hold clear it, so running can never
 * stick across a context. A Shift press that turns into
 * a Shift+key chord is not a sprint toggle (reverted).
 * A failed save is named (save_pending) and retried by
 * the dirty-config loop, never reported as saved.
 * Pure C, no allocation, no clock.
 */
#pragma once
#include <stdint.h>

typedef struct {
    int saved;          /* value known to be in the config file */
    int live;           /* preference the engine is using now */
    int restored;       /* live still equals the boot restore */
    int restored_on;    /* the boot restore turned it on */
    int save_pending;   /* live != saved, save owed/failed */
    uint64_t toggles;   /* preference changes this boot */
    uint64_t saves_ok;
    uint64_t saves_failed;
} KbmV88State;

/* Boot restore: live starts at the saved config value. */
void kbm_v88_init(KbmV88State *s, int saved);

/* Toggle the live preference. Returns 1 when it changed
 * (a save is owed), 0 when it already was that value. */
int kbm_v88_set_live(KbmV88State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v88_record_save(KbmV88State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int latch_active;   /* running is latched on right now */
    int physical_down;  /* Shift physically held right now */
    uint64_t latch_presses; /* Shift presses that flipped the latch */
    uint64_t latch_resets;  /* safety clears (menu/layer/etc.) */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           sprint_latched|save_pending|not_collected */
    char next_action_pt[224];
} KbmV88Diag;

/* Fill a snapshot. collected=0 is the honest not_collected
 * shape. latch/physical/counters come from the engine. */
void kbm_v88_diag(const KbmV88State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  KbmV88Diag *out);

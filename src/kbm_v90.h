/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v90 — plug-and-play band: toggle crouch
 * ("agachar por toque", accessibility).
 *
 * Gap closed: crouching/stealth on foot required holding
 * Ctrl for the whole stealth crossing. Toggle aim (v87),
 * sprint (v88) and walk (v89) removed the other holds;
 * crouch was the last one pinning a finger down. PC games
 * commonly offer toggle crouch; the bridge did not.
 *
 * v90: remembered preference (crouch_toggle=0/1 in the
 * global config, default 0 = exactly the v89 hold-Ctrl).
 * When on, one Ctrl press on foot latches crouch (Circle)
 * and the next Ctrl press releases it, including while
 * still held. The latch only exists on foot where Ctrl
 * really is plain crouch and nothing else (exact Circle
 * output); vehicle/passenger/swim/bike/moto/air/map Ctrl
 * keep their own jobs (lean, duck, chords) and can never
 * latch. A Ctrl press that forms a Ctrl+key chord
 * (Ctrl+Tab weapon, Ctrl+M menu) is not a crouch toggle:
 * no flip when a chord key is already held, and a chord
 * formed after the Ctrl press reverts the flip it made.
 * While a live Ctrl chord runs, the latch is silenced
 * exactly like a held Ctrl. Menu, pointer mode,
 * mouse-dpad, layer change, disconnect, release-all and
 * changing the preference mid-hold clear it, so crouch
 * can never stick across a context. A Circle output from
 * another input is preserved on the releasing tap. A
 * failed save is named (save_pending) and retried by the
 * dirty-config loop, never reported as saved. Pure C, no
 * allocation, no clock.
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
} KbmV90State;

/* Boot restore: live starts at the saved config value. */
void kbm_v90_init(KbmV90State *s, int saved);

/* Toggle the live preference. Returns 1 when it changed
 * (a save is owed), 0 when it already was that value. */
int kbm_v90_set_live(KbmV90State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v90_record_save(KbmV90State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int latch_active;   /* forward movement latched on right now */
    int physical_down;  /* Ctrl physically held right now */
    uint64_t latch_presses; /* Ctrl presses that flipped the latch */
    uint64_t latch_resets;  /* safety clears (menu/layer/etc.) */
    uint64_t latch_cancels; /* chord reverts of a Ctrl flip */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           crouch_latched|save_pending|not_collected */
    char next_action_pt[224];
} KbmV90Diag;

/* Fill a snapshot. collected=0 is the honest not_collected
 * shape. latch/physical/counters come from the engine. */
void kbm_v90_diag(const KbmV90State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  uint64_t latch_cancels, KbmV90Diag *out);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v89 — plug-and-play band: toggle walk /
 * auto-forward ("andar por toque", accessibility).
 *
 * Gap closed: walking forward on foot required holding W
 * for the whole crossing. Together with toggle aim (v87)
 * and toggle sprint (v88) that still pinned one hand to
 * the keyboard; one-handed / mouse-only play was not
 * possible. PC games commonly offer auto-forward; the
 * bridge did not.
 *
 * v89: remembered preference (walk_toggle=0/1 in the
 * global config, default 0 = exactly the v88 hold-W).
 * When on, one W press on foot latches forward movement
 * (left stick up) and the next W press releases it,
 * including while still held. Pressing S (back) cancels
 * the latch at once and S then moves back normally; A/D
 * strafe combines with the latch (diagonals work). The
 * latch only exists on foot where W really is plain
 * forward and nothing else (exact LS_UP output); vehicle
 * W (accelerate), swim/bike/moto/air/passenger/map W keep
 * their own jobs and can never latch -- auto-accelerate
 * in a car would be dangerous, so it is refused by
 * construction. Menu, pointer mode, mouse-dpad, layer
 * change, disconnect, release-all and changing the
 * preference mid-hold clear it, so forward movement can
 * never stick across a context. A W press that forms a
 * Ctrl/Shift+W chord is not a walk toggle. A forward
 * output from another input (arrow up) is preserved on
 * the releasing tap. A failed save is named
 * (save_pending) and retried by the dirty-config loop,
 * never reported as saved. Pure C, no allocation, no clock.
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
} KbmV89State;

/* Boot restore: live starts at the saved config value. */
void kbm_v89_init(KbmV89State *s, int saved);

/* Toggle the live preference. Returns 1 when it changed
 * (a save is owed), 0 when it already was that value. */
int kbm_v89_set_live(KbmV89State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v89_record_save(KbmV89State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int latch_active;   /* forward movement latched on right now */
    int physical_down;  /* W physically held right now */
    uint64_t latch_presses; /* W presses that flipped the latch */
    uint64_t latch_resets;  /* safety clears (menu/layer/etc.) */
    uint64_t latch_cancels; /* S presses that cancelled the latch */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           walk_latched|save_pending|not_collected */
    char next_action_pt[224];
} KbmV89Diag;

/* Fill a snapshot. collected=0 is the honest not_collected
 * shape. latch/physical/counters come from the engine. */
void kbm_v89_diag(const KbmV89State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  uint64_t latch_cancels, KbmV89Diag *out);

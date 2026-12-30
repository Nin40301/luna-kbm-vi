/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v87 — plug-and-play band: toggle aim
 * ("mirar por toque", accessibility).
 *
 * Gap closed: aiming on foot required holding RMB for the
 * whole fight. That is hard with a weak grip, a worn aim
 * switch (v77) or one-handed play, and no sensitivity or
 * tick setting changes it. PC games commonly offer toggle
 * aim; the bridge did not.
 *
 * v87: remembered preference (aim_toggle=0/1 in the global
 * config, default 0 = exactly the v86 hold-to-aim). When
 * on, one RMB press on foot latches L2 aim and the next
 * RMB press releases it, so ADS sensitivity and RMB+scroll
 * zoom follow the latch, not the physical button. The
 * latch only exists on foot where RMB really maps to L2;
 * menu, pointer mode, layer change, disconnect and
 * release-all clear it, so aim can never stick across a
 * context. A failed save is named (save_pending) and
 * retried by the dirty-config loop, never reported as
 * saved. Pure C, no allocation, no clock.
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
} KbmV87State;

/* Boot restore: live starts at the saved config value. */
void kbm_v87_init(KbmV87State *s, int saved);

/* Toggle the live preference. Returns 1 when it changed
 * (a save is owed), 0 when it already was that value. */
int kbm_v87_set_live(KbmV87State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v87_record_save(KbmV87State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int latch_active;   /* aim is latched on right now */
    int physical_down;  /* RMB physically held right now */
    uint64_t latch_presses; /* RMB presses that flipped the latch */
    uint64_t latch_resets;  /* safety clears (menu/layer/etc.) */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           aim_latched|save_pending|not_collected */
    char next_action_pt[224];
} KbmV87Diag;

/* Fill a snapshot. collected=0 is the honest not_collected
 * shape. latch/physical/counters come from the engine. */
void kbm_v87_diag(const KbmV87State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  KbmV87Diag *out);

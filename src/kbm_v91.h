/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v91 — plug-and-play band: toggle weapon
 * wheel ("roda de armas por toque", accessibility).
 *
 * Gap closed: choosing a weapon required holding Tab for
 * the whole wheel visit while also scrolling/moving the
 * mouse to pick. Toggle aim (v87), sprint (v88), walk
 * (v89) and crouch (v90) removed the other holds; the
 * weapon wheel was the last one pinning a finger down
 * during a choice. PC games commonly offer a toggle
 * weapon wheel; the bridge did not.
 *
 * v91: remembered preference (weapon_wheel_toggle=0/1 in
 * the global config, default 0 = exactly the v90
 * hold-Tab). When on, one Tab press latches the wheel
 * (L1) and the next Tab press closes it, including while
 * still held; scroll stays inside the latched wheel and
 * raw aim stays blocked while it is open, exactly like a
 * held Tab. The latch only exists where Tab really is
 * plain L1 and nothing else (exact L1 output: foot,
 * vehicle, bike, air, passenger in the GTA profile);
 * menu/map, pointer mode and mouse-dpad own the keyboard
 * and can never latch, and a Tab bound to L1+anything
 * else is refused. A Tab press that forms a Ctrl+Tab /
 * Shift+Tab chord is not a wheel toggle: no flip when
 * the modifier is already held, and a modifier pressed
 * after the Tab press reverts the flip it made. Layer
 * change, disconnect, release-all and changing the
 * preference mid-hold clear it, so the wheel can never
 * stick across a context. An L1 output from another
 * input is preserved on the closing tap. A failed save
 * is named (save_pending) and retried by the dirty-config
 * loop, never reported as saved. Pure C, no allocation,
 * no clock.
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
} KbmV91State;

/* Boot restore: live starts at the saved config value. */
void kbm_v91_init(KbmV91State *s, int saved);

/* Toggle the live preference. Returns 1 when it changed
 * (a save is owed), 0 when it already was that value. */
int kbm_v91_set_live(KbmV91State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v91_record_save(KbmV91State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int latch_active;   /* weapon wheel latched on right now */
    int physical_down;  /* Tab physically held right now */
    uint64_t latch_presses; /* Tab presses that flipped the latch */
    uint64_t latch_resets;  /* safety clears (menu/layer/etc.) */
    uint64_t latch_cancels; /* chord reverts of a Tab flip */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           wheel_latched|save_pending|not_collected */
    char next_action_pt[224];
} KbmV91Diag;

/* Fill a snapshot. collected=0 is the honest not_collected
 * shape. latch/physical/counters come from the engine. */
void kbm_v91_diag(const KbmV91State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  uint64_t latch_cancels, KbmV91Diag *out);

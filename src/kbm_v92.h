/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v92 — plug-and-play band: toggle cruise
 * ("acelerar por toque", accessibility).
 *
 * Gap closed: a long drive pins W down the whole way.
 * Toggle aim (v87), sprint (v88), walk (v89), crouch
 * (v90) and weapon wheel (v91) removed the on-foot
 * holds, but toggle walk deliberately refused the
 * vehicle (auto-accelerate with no way out would be a
 * hazard, not accessibility). v92 is that missing piece
 * with the exits built in.
 *
 * v92: remembered preference (cruise_toggle=0/1 in the
 * global config, default 0 = exactly the v91 hold-W).
 * When on, one W press latches the throttle (R2) in the
 * driver layers where W really is plain throttle and S
 * really is plain brake (exact R2/L2 outputs: car, moto
 * and boat in the GTA profile) and the next W press
 * releases it, including while still held. The brake
 * always wins: pressing S cancels the latch at once and
 * brakes normally, and the handbrake (Space = plain
 * Cross in car/moto) cancels it too. The pedal ramp
 * follows the latch, so throttle still rises 75->255
 * instead of jumping. On foot, passenger, bicycle, air,
 * swim, parachute and map W keep their own jobs and can
 * never latch; menu/map, pointer mode and mouse-dpad
 * own the keyboard. A W bound to R2+anything else is
 * refused, a Ctrl/Shift+W chord press never flips, and
 * no latch turns on while the brake is held. Layer
 * change, disconnect, release-all and changing the
 * preference mid-hold clear it, so the throttle can
 * never stick across a context. An R2 output from
 * another input is preserved on the releasing tap. A
 * failed save is named (save_pending) and retried by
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
} KbmV92State;

/* Boot restore: live starts at the saved config value. */
void kbm_v92_init(KbmV92State *s, int saved);

/* Toggle the live preference. Returns 1 when it changed
 * (a save is owed), 0 when it already was that value. */
int kbm_v92_set_live(KbmV92State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v92_record_save(KbmV92State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int latch_active;   /* cruise throttle latched on right now */
    int physical_down;  /* W physically held right now */
    uint64_t latch_presses; /* W presses that flipped the latch */
    uint64_t latch_resets;  /* safety clears (menu/layer/etc.) */
    uint64_t latch_cancels; /* brake/handbrake cancels */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           cruise_latched|save_pending|not_collected */
    char next_action_pt[224];
} KbmV92Diag;

/* Fill a snapshot. collected=0 is the honest not_collected
 * shape. latch/physical/counters come from the engine. */
void kbm_v92_diag(const KbmV92State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  uint64_t latch_cancels, KbmV92Diag *out);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v94 — plug-and-play band: toggle brake
 * ("freio por toque", accessibility).
 *
 * Gap closed: toggle cruise (v92) removed holding W on a
 * long drive, but stopping/reversing still pinned S down
 * the whole manoeuvre, and with both pedals by tap the
 * driver can run the car with one hand. v94 is the brake
 * half, with the exits built in.
 *
 * v94: remembered preference (brake_toggle=0/1 in the
 * global config, default 0 = exactly the v93 hold-S).
 * When on, one S press latches the brake/reverse (L2) in
 * the driver layers where S really is plain brake and W
 * really is plain throttle (exact L2/R2 outputs: car,
 * moto and boat in the GTA profile) and the next S press
 * releases it, including while still held. Throttle
 * always wins: pressing W cancels the latch at once and
 * accelerates normally (and latches cruise instead when
 * v92 is also on: tap W go, tap S stop), and the
 * handbrake (Space = plain Cross in car/moto) cancels it
 * too. The pedal ramp follows the latch, so brake still
 * rises 90->255 instead of jumping. On foot, passenger,
 * bicycle, air, swim, parachute and map S keep their own
 * jobs and can never latch; menu/map, pointer mode and
 * mouse-dpad own the keyboard. An S bound to L2+anything
 * else is refused, a Ctrl/Shift+S chord press never
 * flips, and no latch turns on while the throttle is
 * held. Layer change, disconnect, release-all and
 * changing the preference mid-hold clear it, so the
 * brake can never stick across a context. An L2 output
 * from another input is preserved on the releasing tap.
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
} KbmV94State;

/* Boot restore: live starts at the saved config value. */
void kbm_v94_init(KbmV94State *s, int saved);

/* Toggle the live preference. Returns 1 when it changed
 * (a save is owed), 0 when it already was that value. */
int kbm_v94_set_live(KbmV94State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v94_record_save(KbmV94State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int latch_active;   /* brake/reverse latched on right now */
    int physical_down;  /* S physically held right now */
    uint64_t latch_presses; /* S presses that flipped the latch */
    uint64_t latch_resets;  /* safety clears (menu/layer/etc.) */
    uint64_t latch_cancels; /* throttle/handbrake cancels */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           brake_latched|save_pending|not_collected */
    char next_action_pt[224];
} KbmV94Diag;

/* Fill a snapshot. collected=0 is the honest not_collected
 * shape. latch/physical/counters come from the engine. */
void kbm_v94_diag(const KbmV94State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  uint64_t latch_cancels, KbmV94Diag *out);

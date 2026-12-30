/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v73 — PC quality band (v66-80): the optional
 * anti-judder (v71/v72) preference is remembered across boots.
 *
 * Gap closed: v71/v72 anti-judder was session-only. A player who
 * turned it on because their generic 125 Hz mouse stepped had to
 * open F10/F11 and turn it on again after every reboot — the
 * opposite of plug and play. Every other quality choice (DPI,
 * cm/360, ADS %) already persisted in the config.
 *
 * v73: pure preference state machine. The saved value lives in
 * the global config (anti_judder=0/1, default 0 = raw 1:1
 * identity, exactly the v72 default). At boot the saved value is
 * restored into the live anti-judder before the first flush. A
 * toggle updates live + config and saves; a failed save is named
 * (save_pending) and retried by the dirty-config loop, never
 * silently dropped and never reported as saved. Live and saved
 * diverging is always visible in the diag. Pure C, no
 * allocation, no clock.
 */
#pragma once
#include <stdint.h>

typedef struct {
    int saved;          /* value known to be in the config file */
    int live;           /* value the anti-judder is running now */
    int restored;       /* live still equals the boot restore */
    int restored_on;    /* the boot restore turned it on */
    int save_pending;   /* live != saved, save owed/failed */
    uint64_t toggles;   /* live changes this boot */
    uint64_t saves_ok;
    uint64_t saves_failed;
} KbmV73State;

/* Boot restore: live starts at the saved config value. */
void kbm_v73_init(KbmV73State *s, int saved);

/* Toggle the live value. Returns 1 when it changed (a save is
 * owed), 0 when it already was that value. */
int kbm_v73_set_live(KbmV73State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v73_record_save(KbmV73State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           save_pending|not_collected */
    char next_action_pt[224];
} KbmV73Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v73_diag(const KbmV73State *s, int collected,
                  KbmV73Diag *out);

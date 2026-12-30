/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v86 — plug-and-play band: TV-readable mode
 * ("modo TV legível", accessibility).
 *
 * Gap closed: the test screen grew to dozens of diagnostic
 * lines read from the couch, several metres from the TV.
 * The default small text is fine at a desk and hard on a TV,
 * and there was no remembered accessibility choice: every
 * boot started small again.
 *
 * v86: pure preference state machine, same honest shape as
 * the v73 anti-judder preference. The saved value lives in
 * the global config (tv_readable=0/1, default 0 = exactly
 * the v85 look). On, the test screen applies a large-font,
 * high-contrast class (font 140%, stronger foreground) and
 * the choice is restored at boot before the screen is
 * served. A toggle updates live + config and saves; a
 * failed save is named (save_pending) and retried by the
 * dirty-config loop, never reported as saved. Display
 * only: no input, gate or raw 1:1 aim change. Pure C, no
 * allocation, no clock.
 */
#pragma once
#include <stdint.h>

#define KBM_V86_FONT_PCT_OFF 100
#define KBM_V86_FONT_PCT_ON 140

typedef struct {
    int saved;          /* value known to be in the config file */
    int live;           /* value the screen is using now */
    int restored;       /* live still equals the boot restore */
    int restored_on;    /* the boot restore turned it on */
    int save_pending;   /* live != saved, save owed/failed */
    uint64_t toggles;   /* live changes this boot */
    uint64_t saves_ok;
    uint64_t saves_failed;
} KbmV86State;

/* Boot restore: live starts at the saved config value. */
void kbm_v86_init(KbmV86State *s, int saved);

/* Toggle the live value. Returns 1 when it changed (a save is
 * owed), 0 when it already was that value. */
int kbm_v86_set_live(KbmV86State *s, int on);

/* Record the outcome of persisting the live value. */
void kbm_v86_record_save(KbmV86State *s, int ok);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int saved;
    int live;
    int restored;
    int restored_on;
    int save_pending;
    int font_pct;       /* 100 off, 140 on */
    int high_contrast;  /* 1 when live */
    uint64_t toggles;
    uint64_t saves_ok;
    uint64_t saves_failed;
    char verdict[32];   /* off_saved|on_saved|on_restored|
                           save_pending|not_collected */
    char next_action_pt[224];
} KbmV86Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v86_diag(const KbmV86State *s, int collected,
                  KbmV86Diag *out);

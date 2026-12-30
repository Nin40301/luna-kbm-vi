/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v82 — plug-and-play band: one-button
 * diagnostic ("diagnóstico em 1 botão").
 *
 * Gap closed: v80 consolidated PC quality and v81
 * consolidated startup readiness, but when something is
 * wrong the player still has to photograph 80 lines or
 * export a big JSON and guess which part matters. Support
 * then starts with twenty questions. v82 folds the three
 * answers that decide the next step — startup (v81), PC
 * quality (v80) and combo guard (v63) — plus the honest
 * in-game icon state (renderer_ready) into:
 *  - ONE verdict, first problem first: blocked startup >
 *    quality fault > changed combo (collect only) >
 *    playable with warnings > playable, icons pending >
 *    all ready (only when a renderer is actually proven);
 *  - exactly ONE next step in plain Portuguese, taken from
 *    the module that owns the first problem;
 *  - a short share_text_pt the test screen copies with one
 *    button, ready to paste to whoever is helping. It
 *    never claims icons were swapped while
 *    renderer_ready is 0, and a part that was never
 *    collected reads not_collected, never "fine".
 * Read-only: nothing is launched, applied or filtered;
 * raw 1:1 aim is untouched. Pure C, no allocation.
 */
#pragma once
#include <stdint.h>

typedef struct {
    /* v81 startup readiness. NULL / not_collected = absent. */
    const char *startup_verdict;
    const char *startup_blocker;     /* gate id or "" */
    const char *startup_next_pt;
    int startup_gates_ok;
    int startup_gates_total;
    int ready_to_play;
    int raw_ready;
    /* v80 consolidated PC quality. */
    const char *quality_verdict;
    const char *quality_worst;       /* check id or "" */
    const char *quality_next_pt;
    int quality_clean;
    int quality_total;
    /* v63 combo guard. */
    const char *combo_verdict;
    const char *combo_next_pt;
    /* 1 only with a proven in-game renderer. Today: 0. */
    int renderer_ready;
} KbmV82Input;

typedef struct {
    int collected;        /* 1 = at least one part collected */
    int share_ready;      /* 1 = share_text_pt is meaningful */
    int renderer_ready;   /* echoed, never invented */
    char verdict[36];
    char worst_id[40];    /* blocker / worst check / "combo"
                             / "icons" / "" */
    char next_action_pt[224];
    char share_text_pt[768];
} KbmV82Diag;

/* Fold startup + quality + combo + icon state into the
 * one-button diagnostic. NULL input = not_collected. */
void kbm_v82_evaluate(const KbmV82Input *in, KbmV82Diag *out);

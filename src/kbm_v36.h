/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v36: structured keycap plan for every resolved prompt.
 *
 * Gap closed: v35 resolved the REAL bound key, but only as an internal
 * name ("SPACE", "MOUSE4", "WHEEL_UP", "CTRL+SEMICOLON"). A renderer
 * fed that raw would draw internal names, would not know keyboard vs
 * mouse vs wheel, tap vs hold, and could truncate a long label inside
 * the game's prompt slot. This module turns a v35 resolution into a
 * renderer-ready plan, fail-closed:
 *
 *  - display_label is a short human keycap in PT-BR ("Espaco" with
 *    cedilla, "Mouse 4", "Roda cima", "Ctrl+;"), never an internal
 *    enum name; every named bindable code has one (exhaustively
 *    host-tested over the whole key table).
 *  - kind (keyboard|mouse|wheel|chord) and gesture (tap|hold) are
 *    structured: hold prompts (weapon wheel, map) carry the hold
 *    variant so a renderer draws the ring instead of a tap cap.
 *  - width_units/font_permille size the cap deterministically: a
 *    label that cannot fit at a readable font refuses the plan
 *    (keycap_too_wide) instead of truncating inside the game.
 *  - plan_allowed requires the v35 show gate (toggle, kill switch,
 *    E x F signal, conflicts); draw_allowed additionally requires the
 *    proven renderer, still 0 in this build. v36 never fakes a swap.
 *
 * Pure C, no allocation, host-tested. It never writes to the game.
 */
#pragma once
#include <stddef.h>
#include "kbm_v35.h"

typedef enum {
    KBM_V36_KIND_NONE = 0,
    KBM_V36_KIND_KEYBOARD,
    KBM_V36_KIND_MOUSE,
    KBM_V36_KIND_WHEEL,
    KBM_V36_KIND_CHORD
} KbmV36Kind;

typedef struct {
    char display_label[32]; /* human keycap, "" if none/unknown */
    char alt_label[32];     /* alternate slot keycap, "" if none */
    const char *kind;       /* keyboard|mouse|wheel|chord|none */
    const char *alt_kind;
    const char *gesture;    /* tap|hold */
    int width_units;        /* cap width, 1000 = one square key */
    int font_permille;      /* 1000 = full size, lower = shrunk to fit */
    int label_fits;         /* label fits at a readable font */
    int plan_allowed;       /* v35 show gate + label fits */
    int draw_allowed;       /* plan_allowed && renderer proven (0) */
    const char *reason;     /* ok|keycap_unknown|keycap_too_wide|<v35> */
    const char *reason_pt;
} KbmV36Plan;

/* Human keycap for one internal key name ("SPACE" -> "Espaco" with
 * cedilla, "MOUSE4" -> "Mouse 4", "CTRL+E" -> "Ctrl+E").
 * Returns kind, or KBM_V36_KIND_NONE with label "" when unknown. */
KbmV36Kind kbm_v36_keycap_label(const char *internal, char *label,
                                size_t label_n);
const char *kbm_v36_kind_name(KbmV36Kind kind);
/* Gesture of a catalog prompt: "hold" for weapon-wheel/map prompts,
 * "tap" otherwise. Unknown id -> "tap". */
const char *kbm_v36_gesture(const char *prompt_id);
/* Deterministic cap sizing for a display label. */
int kbm_v36_width_units(const char *label);
int kbm_v36_font_permille(int width_units);

/* Build the plan for one v35 resolution. Returns 0, -1 on bad args. */
int kbm_v36_plan(const KbmV35Resolution *res, KbmV36Plan *out);

typedef struct {
    size_t total, planned, hold, mouse, wheel, chord;
    size_t labels_fit, labels_total;
    int max_width_units;
} KbmV36Summary;
/* Counts over the whole v35 catalog for API/UI summary. */
KbmV36Summary kbm_v36_summary(const KbmProfile *p, const KbmV35Input *in);

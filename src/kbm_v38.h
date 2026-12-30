/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v38: extended prompt coverage -- combo/hold prompts and the
 * audited actions the v35 catalog (30 prompts) never covered.
 *
 * Gap closed: v35-v37 plan keycaps for 30 prompts, but the GTA
 * profile has prompt-able actions outside that catalog: hold
 * prompts (partner/explosives G, suboptions Y, talk T, character
 * Alt), combo prompts (focus L3+R3 = Caps, inventory hold L1+R1 =
 * I), and plain missing contexts (horn/lights/handbrake/radio in
 * vehicle, bike hop/bell, air gear, swim dive, parachute holster,
 * boat horn/lights, passenger duck, map return, pause). A renderer
 * fed only the v35 catalog would keep the PS icon on every one of
 * those -- "nenhuma tecla faltando" was not true for prompts.
 *
 * This module adds a second action-first catalog (52 prompts)
 * resolved through the exact v35 binding resolver and v37 layout
 * keycap plan, plus the two things v36 could not express:
 *  - gesture combo / hold_combo (two PS buttons, optionally held),
 *    with hold_ms only where measured (partner ~350 ms; 0 = not
 *    measured, never invented);
 *  - ambiguity audit: prompts sharing button+context+gesture with
 *    another action (square melee vs reload, dpad_down objective
 *    vs raw dpad, R3 throw vs look-back, menu accept/back vs
 *    jump/crouch, trunk vs radio-off, phone vs raise, radio-prev
 *    vs shoulder, map zoom vs map nav, passenger weapon vs reload)
 *    refuse fail-closed with reason ambiguous_button until a
 *    prompt-text/context signal is collected -- same honesty rule
 *    as triangle without the E x F signal. Hold-vs-tap on the same
 *    button (partner vs dpad_right tap) is gesture-distinguished
 *    and planned, flagged as such.
 *
 * Every v35/v36/v37 gate is inherited (toggle OFF, kill switch,
 * conflicts, reserved/unbound, too-wide). draw_allowed still
 * requires the proven renderer (0): v38 never fakes a swap.
 * Pure C, no allocation, host-tested. It never writes to the game.
 */
#pragma once
#include <stddef.h>
#include "kbm_v37.h"

typedef struct {
    KbmV35PromptDef def;   /* id/ps_prompt/action/context/label */
    const char *gesture;   /* tap|hold|combo|hold_combo */
    const char *ambiguity; /* none|gesture|button */
    int hold_ms;           /* measured hold threshold, 0 = unknown */
} KbmV38PromptDef;

const KbmV38PromptDef *kbm_v38_prompts(size_t *count);
const KbmV38PromptDef *kbm_v38_prompt_by_id(const char *id);

typedef struct {
    const KbmV38PromptDef *def;
    KbmV35Resolution res;  /* v35 resolution (would_show cleared
                              when v38 refuses for ambiguity) */
    KbmV37Plan plan;       /* v37 layout plan, gesture = v38 gesture */
    int plan_allowed;      /* plan.plan.plan_allowed after v38 gate */
    int draw_allowed;      /* plan_allowed && renderer proven (0) */
    const char *reason;    /* ok|ambiguous_button|<v35/v36 reason> */
    const char *reason_pt;
} KbmV38Resolution;

/* Resolve one extended prompt. layout = KBM_LAYOUT_* (v37 legend). */
int kbm_v38_resolve(int layout, const KbmProfile *p,
                    const KbmV38PromptDef *def, const KbmV35Input *in,
                    KbmV38Resolution *out);
int kbm_v38_resolve_id(int layout, const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV38Resolution *out);

typedef struct {
    size_t total, planned, hold, combo, hold_combo;
    size_t gesture_distinguished, ambiguous_refused;
    size_t labels_fit, labels_total;
    int max_width_units;
    size_t coverage_total;   /* v35 catalog + v38 catalog */
    size_t coverage_planned; /* v37 planned + v38 planned */
} KbmV38Summary;
KbmV38Summary kbm_v38_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in);

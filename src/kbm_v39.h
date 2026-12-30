/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v39: reverse audit action -> prompt.
 *
 * Gap closed: v35+v38 catalogue 82 prompts, but nobody proved that
 * every action in the v24/v31 inventory (161 actions, 18 contexts)
 * is classified. A prompt catalogue can look complete while whole
 * actions have no prompt plan at all -- "nenhuma tecla faltando"
 * was asserted from the catalogue side only.
 *
 * This module classifies EVERY inventory action exactly once:
 *  - prompt_planejado: in the v35/v38/v39 catalogue and planned
 *    (unambiguous button+context+gesture);
 *  - prompt_ambiguo: catalogued but refused fail-closed
 *    (ambiguous_button, or triangle without the proven E x F
 *    signal) -- the original PS prompt stays until a signal
 *    distinguishes it;
 *  - sem_prompt_por_desenho: no discrete button prompt exists to
 *    swap (analog stick, analog trigger axis, scroll/slot wheel
 *    macro, or outside the game: PS menu / LUNA settings);
 *  - faltando: a real gap, listed with its reason, never hidden.
 *
 * Rule for a prompt to exist: discrete digital button + a live
 * profile action to resolve the keycap from + unambiguous in its
 * context. The audit found 10 such prompts missing from the
 * catalogues (air yaw square/circle, R1 fire in car/passenger/
 * boat/parachute/air, map dpad nav) and adds them as the v39
 * supplement, resolved through the exact v35/v38 machinery. Map
 * nav up/down share dpad with map zoom, so they are catalogued as
 * ambiguous and refuse. Gaps that depend on console evidence or a
 * profile action that does not exist (menu/phone dpad nav, dodge,
 * reject call, quick navigation, scan, inspect, and bicycle
 * pedal-hard -- inventory says L3, profile says CROSS+stick, a
 * conflict only the console settles) stay faltando with reasons;
 * no prompt is invented for them.
 *
 * Classification is structural: toggle OFF / kill switch / layout
 * never change it (they gate the live plan, counted separately).
 * draw_allowed still requires the proven renderer (0).
 * Pure C, no allocation, host-tested. It never writes to the game.
 */
#pragma once
#include <stddef.h>
#include "kbm_v38.h"
#include "kbm_v24.h"

typedef enum {
    KBM_V39_PLANNED = 0,   /* prompt_planejado */
    KBM_V39_AMBIGUOUS,     /* prompt_ambiguo (refused fail-closed) */
    KBM_V39_NO_PROMPT,     /* sem_prompt_por_desenho */
    KBM_V39_MISSING        /* faltando (real gap, with reason) */
} KbmV39Class;

typedef enum {
    KBM_V39_R_NONE = 0,
    KBM_V39_R_AMBIGUOUS_BUTTON,
    KBM_V39_R_NO_EXF_SIGNAL,
    KBM_V39_R_ANALOG_STICK,
    KBM_V39_R_ANALOG_AXIS,
    KBM_V39_R_WHEEL_MACRO,
    KBM_V39_R_OUTSIDE_GAME,
    KBM_V39_R_NO_PROFILE_ACTION,
    KBM_V39_R_INVENTORY_PROFILE_CONFLICT
} KbmV39Reason;

typedef struct {
    const KbmV24Action *action; /* inventory row (ctx/action/prompt) */
    KbmV39Class cls;
    KbmV39Reason reason;
    const char *prompt_id;      /* catalogue id or "" */
    const char *catalog;        /* "v35" | "v38" | "v39" | "" */
    const char *profile_action; /* live binding action or "" */
} KbmV39Entry;

/* Classify inventory row `index` (0..kbm_v24_actions count-1).
 * Returns 0, or -1 on bad args (out still filled as faltando). */
int kbm_v39_classify(size_t index, KbmV39Entry *out);
const char *kbm_v39_class_name(KbmV39Class cls);
const char *kbm_v39_reason_name(KbmV39Reason reason);
const char *kbm_v39_reason_pt(KbmV39Reason reason);

/* v39 supplement catalogue (10 prompts the audit proved missing),
 * same def/resolver as v38. */
const KbmV38PromptDef *kbm_v39_prompts(size_t *count);
const KbmV38PromptDef *kbm_v39_prompt_by_id(const char *id);
int kbm_v39_resolve(int layout, const KbmProfile *p,
                    const KbmV38PromptDef *def, const KbmV35Input *in,
                    KbmV38Resolution *out);
int kbm_v39_resolve_id(int layout, const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV38Resolution *out);

typedef struct {
    size_t total_actions;      /* inventory rows classified */
    size_t classified;         /* planned+ambiguous+no_prompt */
    size_t planned;            /* prompt_planejado (structural) */
    size_t ambiguous;          /* prompt_ambiguo (structural) */
    size_t ambiguous_button;
    size_t ambiguous_exf;
    size_t no_prompt;          /* sem_prompt_por_desenho */
    size_t no_prompt_stick;
    size_t no_prompt_axis;
    size_t no_prompt_macro;
    size_t no_prompt_outside;
    size_t missing;            /* faltando */
    size_t supplement_total;   /* v39 catalogue size */
    size_t supplement_planned; /* live plan (toggle/binding gates) */
    size_t supplement_ambiguous;
    size_t coverage_total;     /* v35+v38+v39 prompts */
    size_t coverage_planned;   /* live planned across catalogues */
    size_t catalog_unanchored; /* catalogue prompts with no inventory
                                  action (catalogue covers beyond the
                                  v24 inventory; reported, not hidden) */
} KbmV39Summary;
KbmV39Summary kbm_v39_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v40: close the 15 v39 action gaps.
 *
 * Real input changes behind the catalogue:
 *  - Alt tap already dodges (hold switches character);
 *  - Z tap = objective, Z hold = quick navigation (new macro);
 *  - Y tap = Waink scan (D-pad up+R1), Y hold = sub-options;
 *  - Mouse3 tap = throw path (R3), hold = inspect (L2+R3);
 *  - arrows already drive menu/phone D-pad navigation;
 *  - Backspace already sends Circle (back / reject call).
 * Bicycle pedal-hard stays ambiguous: inventory says L3, profile
 * says Cross+stick; only the console settles the drawn prompt.
 * Menu/phone/reject prompts share their button with on-foot
 * actions, so they are catalogued ambiguous and refuse fail-closed
 * until a prompt signal distinguishes context. No icon is drawn:
 * renderer_ready remains 0 and draw_allowed remains 0.
 */
#pragma once
#include <stddef.h>
#include "kbm_v39.h"

typedef struct {
    const KbmV24Action *action;
    KbmV39Class cls;
    KbmV39Reason reason;
    const char *prompt_id;
    const char *catalog;        /* v35|v38|v39|v40|"" */
    const char *profile_action;
} KbmV40Entry;

int kbm_v40_classify(size_t index, KbmV40Entry *out);
const KbmV38PromptDef *kbm_v40_prompts(size_t *count);
const KbmV38PromptDef *kbm_v40_prompt_by_id(const char *id);
int kbm_v40_resolve(int layout, const KbmProfile *p,
                    const KbmV38PromptDef *def, const KbmV35Input *in,
                    KbmV38Resolution *out);
int kbm_v40_resolve_id(int layout, const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV38Resolution *out);

typedef struct {
    size_t total_actions, classified, planned, ambiguous;
    size_t ambiguous_button, ambiguous_exf, no_prompt, missing;
    size_t supplement_total, supplement_planned, supplement_ambiguous;
    size_t coverage_total, coverage_planned, catalog_unanchored;
    size_t gaps_closed; /* v39 faltando now classified */
} KbmV40Summary;
KbmV40Summary kbm_v40_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in);

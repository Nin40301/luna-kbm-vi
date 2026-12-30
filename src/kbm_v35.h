/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v35: binding-aware prompt resolver.
 *
 * Gap closed: until v34 the prompt decision/card/shadow used the FACTORY
 * key of a stage (triangle=F, interact=E, ...). After a v34 preset
 * (left/mouse/compact) or a manual remap the key the player must press
 * is no longer the factory one, so a keycap built from the factory table
 * would lie. This module resolves every catalogued prompt against the
 * LIVE profile binding for its action+context and decides, fail-closed,
 * what a renderer/shadow may show:
 *
 *  - resolved_key always reports the real current binding (primary slot,
 *    else alternate; chord modifier prefixed), with its source
 *    (factory vs binding) and the factory key for comparison.
 *  - would_show_key is non-empty only when showing is allowed:
 *    toggle ON, no kill switch, action present exactly once, bound to a
 *    named non-reserved key, no hard conflict in its layer, and -- for
 *    triangle prompts -- a proven E x F signal (button alone never
 *    distinguishes interact from enter-vehicle). Otherwise the original
 *    PS prompt stays (keep) and reason says why.
 *  - draw_allowed additionally requires renderer_ready. It is 0 in this
 *    build: no in-game renderer is proven yet (depends on the E x F
 *    collection on Miguel's console). v35 never fakes a swapped icon.
 *
 * Pure C, no allocation, host-tested. It never writes to the game.
 */
#pragma once
#include <stddef.h>
#include "kbm_config.h"

typedef struct {
    const char *id;          /* catalog id, e.g. "triangle_interact" */
    const char *ps_prompt;   /* e.g. "triangle", "cross", "l1" */
    const char *action;      /* profile action id, e.g. "interact" */
    int context_layer;       /* KBM_LAYER_* the prompt belongs to */
    int needs_exf_signal;    /* triangle: E vs F must be proven first */
    const char *label_pt;
} KbmV35PromptDef;

const KbmV35PromptDef *kbm_v35_prompts(size_t *count);
const KbmV35PromptDef *kbm_v35_prompt_by_id(const char *id);

typedef struct {
    int toggle_on;           /* prompt-icons toggle (kill switch = OFF) */
    int kill_active;         /* explicit kill switch engaged */
    int prompt_signal_ok;    /* E x F signal: -1 unknown, 0 no, 1 proven */
    int current_layer;       /* KBM_LAYER_* live context, -1 unknown */
    int renderer_ready;      /* proven in-game renderer (0 in v35) */
} KbmV35Input;

typedef struct {
    const KbmV35PromptDef *def;
    char resolved_key[24];   /* real current keycap, "" if none */
    char alt_key[24];        /* other bound slot, "" if none */
    char factory_key[24];    /* factory keycap for comparison */
    const char *source;      /* "factory" | "binding" | "none" */
    const char *preset;      /* profile binding_preset ("" = manual) */
    int changed;             /* binding differs from factory */
    int in_current_context;  /* 1 yes, 0 no, -1 current unknown */
    int show_allowed;        /* binding-level: would_show_key is valid */
    int draw_allowed;        /* show_allowed && renderer_ready */
    char would_show_key[24]; /* keycap a shadow/renderer would show */
    const char *reason;      /* ok|toggle_off|kill_switch|no_exf_signal|
                                action_missing|ambiguous_action|unbound|
                                reserved_key|unknown_key|binding_conflict|
                                context_mismatch */
    const char *reason_pt;
    char conflict_action[KBM_ID_LEN]; /* when reason=binding_conflict */
} KbmV35Resolution;

/* Resolve one catalog prompt against a live profile. Returns 0, or -1
 * on bad args (out still filled with a refusal when possible). */
int kbm_v35_resolve(const KbmProfile *p, const KbmV35PromptDef *def,
                    const KbmV35Input *in, KbmV35Resolution *out);
/* Resolve by catalog id. -1 unknown id / bad args. */
int kbm_v35_resolve_id(const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV35Resolution *out);
/* Stage bridge for the legacy prompt stages (1=triangle_f, 2=e,
 * 3=space, 4=r, 5=tab, 6=dpad): catalog id or NULL. */
const char *kbm_v35_stage_prompt_id(int stage);

/* Shadow would_show (KbmPrShow: 0 keep, 1 E, 2 F) -> real keycap.
 * Returns 1 and fills key when the shadow may show that action's
 * current binding; 0 (keep, key="") otherwise, with reason. This is
 * what makes the shadow follow a remap instead of factory E/F. */
int kbm_v35_shadow_key(const KbmProfile *p, int would_show,
                       const KbmV35Input *in, char *key, size_t key_n,
                       const char **reason);

/* Counts over the whole catalog for API/UI summary. */
typedef struct {
    size_t total, resolved, changed, refused, show_allowed;
} KbmV35Summary;
KbmV35Summary kbm_v35_summary(const KbmProfile *p, const KbmV35Input *in);

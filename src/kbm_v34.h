/* SPDX-License-Identifier: GPL-3.0-or-later
 * v34 live binding editor core: context presets, persistent snapshot and
 * rollback. Pure profile transforms; API/UI/bridge own persistence calls.
 */
#pragma once
#include "kbm_config.h"

typedef struct {
    int changed_slots;
    int applied_actions;
    int skipped_actions;
    int conflicts;
    char conflict_action[KBM_ID_LEN];
    char conflict_key[24];
} KbmV34Result;

/* Snapshot current keys before a mutation. Reason is a short code
 * (manual|bind|capture|preset|reset|import). Returns backup sequence. */
int kbm_v34_snapshot(KbmProfile *p, const char *reason);
/* Swap current keys with the snapshot (rollback, then redo by rolling back
 * again). 0 ok, -1 when there is no snapshot. */
int kbm_v34_rollback(KbmProfile *p);
/* Hard conflicts: same key+modifier in the same exact layer (specific
 * layers intentionally shadow BOTH/moto/boat vehicle inheritance). */
int kbm_v34_conflicts(const KbmProfile *p, KbmV34Result *out);
/* Apply pc|compact|mouse|left. context_layer=-1 all contexts, otherwise
 * KBM_LAYER_* exact layer (moto/boat also include inherited vehicle).
 * Atomic: on conflict/invalid preset the profile is left untouched. */
int kbm_v34_apply_preset(KbmProfile *p, const char *preset,
                         int context_layer, KbmV34Result *out);
int kbm_v34_context_from_name(const char *name); /* -2 invalid, -1 all */
const char *kbm_v34_context_name(int layer);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v57 — writable proof verdict (ladder rung 5).
 * Pure evaluator over the installer journal; see kbm_v57.h. */
#include "kbm_v57.h"
#include <string.h>

static void copy_str(char *dst, size_t n, const char *src) {
    if (!n) return;
    if (!src) src = "";
    size_t i = 0;
    for (; i + 1 < n && src[i]; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

void kbm_v57_diag_default(KbmV57Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    copy_str(out->verdict, sizeof(out->verdict), "not_collected");
    out->writable_for_ladder = -1;
    out->pre_read_ok = out->clean_before_ok = -1;
    out->state_write_ok = out->state_readback_ok = -1;
    out->cave_write_ok = out->cave_readback_ok = -1;
    out->jump_write_ok = out->jump_readback_ok = -1;
    out->state_pa_ok = -1;
    out->pid = -1;
}

const char *kbm_v57_provenance_name(int prov) {
    switch (prov) {
    case KBM_V57_PROV_CANDIDATE: return "candidate";
    case KBM_V57_PROV_FRESH: return "fresh_install";
    case KBM_V57_PROV_FOUND_OURS: return "found_ours";
    default: return "none";
    }
}

const char *kbm_v57_stage_name(int stage) {
    switch (stage) {
    case KBM_V57_STAGE_PRE_READ: return "pre_read";
    case KBM_V57_STAGE_FOREIGN: return "foreign_cave_state";
    case KBM_V57_STAGE_JUMP_WITHOUT_CAVE: return "jump_without_cave";
    case KBM_V57_STAGE_STATE_WRITE: return "state_write";
    case KBM_V57_STAGE_CAVE_WRITE: return "cave_write";
    case KBM_V57_STAGE_CAVE_READBACK: return "cave_readback";
    case KBM_V57_STAGE_STATE_READBACK: return "state_readback";
    case KBM_V57_STAGE_JUMP_WRITE: return "jump_write";
    case KBM_V57_STAGE_JUMP_READBACK: return "jump_readback";
    case KBM_V57_STAGE_STATE_PA: return "state_pa";
    case KBM_V57_STAGE_IDENTITY: return "identity_drift";
    case KBM_V57_STAGE_OVERWRITTEN: return "overwritten_after";
    default: return "none";
    }
}

static int stage_failed(const KbmV57Input *in) {
    return in->pre_read_ok == 0 || in->clean_before_ok == 0 ||
           in->state_write_ok == 0 || in->state_readback_ok == 0 ||
           in->cave_write_ok == 0 || in->cave_readback_ok == 0 ||
           in->jump_write_ok == 0 || in->jump_readback_ok == 0 ||
           in->state_pa_ok == 0;
}

static int all_stages_ok(const KbmV57Input *in, int need_jump_write) {
    return in->pre_read_ok == 1 && in->clean_before_ok == 1 &&
           in->state_write_ok == 1 && in->state_readback_ok == 1 &&
           in->cave_write_ok == 1 && in->cave_readback_ok == 1 &&
           (!need_jump_write || in->jump_write_ok == 1) &&
           in->jump_readback_ok == 1 && in->state_pa_ok == 1;
}

void kbm_v57_evaluate(const KbmV57Input *in, KbmV57Diag *out) {
    if (!out) return;
    kbm_v57_diag_default(out);
    if (!in || !in->collected) return;

    out->collected = 1;
    out->provenance = (int)in->provenance;
    out->failure_stage = (int)in->failure_stage;
    out->pre_read_ok = in->pre_read_ok;
    out->clean_before_ok = in->clean_before_ok;
    out->state_write_ok = in->state_write_ok;
    out->state_readback_ok = in->state_readback_ok;
    out->cave_write_ok = in->cave_write_ok;
    out->cave_readback_ok = in->cave_readback_ok;
    out->jump_write_ok = in->jump_write_ok;
    out->jump_readback_ok = in->jump_readback_ok;
    out->state_pa_ok = in->state_pa_ok;
    out->attempts = in->attempts;
    out->successes = in->successes;
    out->pid = in->pid;
    copy_str(out->title_id, sizeof(out->title_id), in->title_id);

    const char *verdict;
    /* Candidate probe: collects the journal, counts nothing and
     * never becomes known-no — the RVA itself is unproven. */
    if (in->provenance == KBM_V57_PROV_CANDIDATE ||
        in->provenance == KBM_V57_PROV_NONE) {
        verdict = "candidate_unknown";
        goto done;
    }
    /* Identity drift anywhere in the sequence voids the round:
     * the writes may have landed in a dying process. */
    if (!in->identity_ok) {
        verdict = "identity_drift";
        out->failure_stage = KBM_V57_STAGE_IDENTITY;
        goto done;
    }
    /* Another patch overwrote the cave after install: writable was
     * proven once but is not stable on this installation. */
    if (in->overwritten_after) {
        verdict = "overwritten_after_proof";
        out->failure_stage = KBM_V57_STAGE_OVERWRITTEN;
        out->writable_for_ladder = 0;
        goto done;
    }
    /* Blocked before any write (foreign cave/state, jump without
     * our cave): no write was attempted, writable stays unknown. */
    if (in->failure_stage == KBM_V57_STAGE_FOREIGN ||
        in->failure_stage == KBM_V57_STAGE_JUMP_WITHOUT_CAVE ||
        in->clean_before_ok == 0) {
        verdict = "blocked_no_write_attempted";
        goto done;
    }
    if (stage_failed(in) || in->failure_stage != KBM_V57_STAGE_NONE) {
        /* A real write/read-back failure in the proven layout with
         * stable identity is known-no for this combo. A pre-read
         * failure alone proves nothing about writability. */
        if (in->failure_stage == KBM_V57_STAGE_PRE_READ &&
            in->state_write_ok != 0 && in->cave_write_ok != 0 &&
            in->jump_write_ok != 0) {
            verdict = "pre_read_failed";
            goto done;
        }
        verdict = "write_failed";
        out->writable_for_ladder = 0;
        goto done;
    }
    if (in->provenance == KBM_V57_PROV_FOUND_OURS) {
        /* State/cave rewritten + read back fresh, jump verified in
         * place but not written by this run: partial proof only. */
        verdict = all_stages_ok(in, 0) ? "partial_write_proven"
                                       : "incomplete_journal";
        goto done;
    }
    /* Fresh install: every stage must be explicitly ok; a missing
     * (-1) stage is an incomplete journal, never proof. */
    if (!all_stages_ok(in, 1)) {
        verdict = "incomplete_journal";
        goto done;
    }
    verdict = "write_proven_fresh";
    out->rung5_may_count = 1;
    out->writable_for_ladder = 1;
done:
    copy_str(out->verdict, sizeof(out->verdict), verdict);
}

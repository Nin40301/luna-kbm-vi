/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v58 — rollback-rehearsed verdict (ladder rung 6).
 * Pure evaluator over the rehearsal journal; see kbm_v58.h. */
#include "kbm_v58.h"
#include <string.h>

static void copy_str(char *dst, size_t n, const char *src) {
    size_t i = 0;
    if (!n) return;
    if (src) for (; i + 1 < n && src[i]; i++) dst[i] = src[i];
    dst[i] = '\0';
}

void kbm_v58_diag_default(KbmV58Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    copy_str(out->verdict, sizeof out->verdict, "not_collected");
    out->rollback_for_ladder = -1;
    out->drain_ok = out->restore_write_ok = -1;
    out->restore_readback_ok = out->quiet_ok = -1;
    out->reinstall_write_ok = out->reinstall_readback_ok = -1;
    out->resume_ok = out->enabled_off_ok = -1;
    out->pid = -1;
}

const char *kbm_v58_provenance_name(int prov) {
    switch (prov) {
    case KBM_V58_PROV_CANDIDATE: return "candidate";
    case KBM_V58_PROV_FRESH: return "fresh_install";
    case KBM_V58_PROV_FOUND_OURS: return "found_ours";
    default: return "none";
    }
}

const char *kbm_v58_stage_name(int stage) {
    switch (stage) {
    case KBM_V58_STAGE_PRECHECK: return "precheck_foreign";
    case KBM_V58_STAGE_DRAIN: return "drain_no_frames";
    case KBM_V58_STAGE_RESTORE_WRITE: return "restore_write";
    case KBM_V58_STAGE_RESTORE_READBACK: return "restore_readback";
    case KBM_V58_STAGE_QUIET_HITS: return "quiet_hits_advanced";
    case KBM_V58_STAGE_QUIET_NO_TIME: return "quiet_no_game_time";
    case KBM_V58_STAGE_REINSTALL_WRITE: return "reinstall_write";
    case KBM_V58_STAGE_REINSTALL_READBACK: return "reinstall_readback";
    case KBM_V58_STAGE_RESUME: return "resume_no_hits";
    case KBM_V58_STAGE_ABORTED: return "aborted_before_restore";
    case KBM_V58_STAGE_IDENTITY: return "identity_drift";
    default: return "none";
    }
}

static int stage_failed(const KbmV58Input *in) {
    return in->drain_ok == 0 || in->restore_write_ok == 0 ||
           in->restore_readback_ok == 0 || in->quiet_ok == 0 ||
           in->reinstall_write_ok == 0 ||
           in->reinstall_readback_ok == 0 || in->resume_ok == 0 ||
           in->enabled_off_ok == 0;
}

static int all_stages_ok(const KbmV58Input *in) {
    return in->drain_ok == 1 && in->restore_write_ok == 1 &&
           in->restore_readback_ok == 1 && in->quiet_ok == 1 &&
           in->reinstall_write_ok == 1 &&
           in->reinstall_readback_ok == 1 && in->resume_ok == 1 &&
           in->enabled_off_ok == 1;
}

/* Failures that prove rollback does NOT work here (known-no),
 * as opposed to timeouts/aborts that prove nothing. */
static int proven_failure_stage(int stage) {
    return stage == KBM_V58_STAGE_RESTORE_WRITE ||
           stage == KBM_V58_STAGE_RESTORE_READBACK ||
           stage == KBM_V58_STAGE_QUIET_HITS ||
           stage == KBM_V58_STAGE_REINSTALL_WRITE ||
           stage == KBM_V58_STAGE_REINSTALL_READBACK;
}

void kbm_v58_evaluate(const KbmV58Input *in, KbmV58Diag *out) {
    if (!out) return;
    kbm_v58_diag_default(out);
    if (!in || !in->collected) return;
    out->collected = 1;
    out->provenance = (int)in->provenance;
    out->failure_stage = (int)in->failure_stage;
    out->drain_ok = in->drain_ok;
    out->restore_write_ok = in->restore_write_ok;
    out->restore_readback_ok = in->restore_readback_ok;
    out->quiet_ok = in->quiet_ok;
    out->reinstall_write_ok = in->reinstall_write_ok;
    out->reinstall_readback_ok = in->reinstall_readback_ok;
    out->resume_ok = in->resume_ok;
    out->enabled_off_ok = in->enabled_off_ok;
    out->attempts = in->attempts;
    out->successes = in->successes;
    out->pid = in->pid;
    copy_str(out->title_id, sizeof out->title_id, in->title_id);

    if (in->provenance == KBM_V58_PROV_CANDIDATE ||
        in->provenance == KBM_V58_PROV_NONE) {
        copy_str(out->verdict, sizeof out->verdict, "candidate_unknown");
        return; /* never counts, never known-no */
    }
    if (!in->identity_ok) {
        copy_str(out->verdict, sizeof out->verdict, "identity_drift");
        out->failure_stage = KBM_V58_STAGE_IDENTITY;
        return; /* annulled: unknown */
    }
    if (in->failure_stage == KBM_V58_STAGE_PRECHECK) {
        copy_str(out->verdict, sizeof out->verdict,
                 "blocked_no_rehearsal");
        return; /* nothing attempted: unknown */
    }
    if (stage_failed(in) || in->failure_stage != KBM_V58_STAGE_NONE) {
        if (proven_failure_stage((int)in->failure_stage)) {
            copy_str(out->verdict, sizeof out->verdict,
                     "rollback_failed");
            out->rollback_for_ladder = 0; /* known-no */
        } else if (in->failure_stage == KBM_V58_STAGE_DRAIN) {
            copy_str(out->verdict, sizeof out->verdict,
                     "drain_unproven");
        } else if (in->failure_stage == KBM_V58_STAGE_QUIET_NO_TIME) {
            copy_str(out->verdict, sizeof out->verdict,
                     "quiet_unproven");
        } else if (in->failure_stage == KBM_V58_STAGE_RESUME) {
            copy_str(out->verdict, sizeof out->verdict,
                     "resume_unproven");
        } else if (in->failure_stage == KBM_V58_STAGE_ABORTED) {
            copy_str(out->verdict, sizeof out->verdict,
                     "aborted_unknown");
        } else {
            copy_str(out->verdict, sizeof out->verdict,
                     "incomplete_unknown");
        }
        return;
    }
    if (!all_stages_ok(in)) {
        copy_str(out->verdict, sizeof out->verdict,
                 "incomplete_unknown");
        return; /* a stage never ran: not proof */
    }
    copy_str(out->verdict, sizeof out->verdict, "rollback_rehearsed");
    out->rung6_may_count = 1;
    out->rollback_for_ladder = 1;
}

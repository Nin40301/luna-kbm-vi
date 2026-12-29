/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_prompt_render.h"
#include <string.h>

/* ---- 1. AOB scanner ---------------------------------------------------- */

static int aob_pattern_valid(const KbmPrAobPattern *pat) {
    if (!pat || !pat->bytes || !pat->mask || pat->len == 0) return 0;
    for (size_t i = 0; i < pat->len; i++)
        if (pat->mask[i] != 0) return 1; /* at least one constrained bit */
    return 0; /* all-wildcard: matches everywhere, proves nothing */
}

size_t kbm_prompt_render_aob_count(const uint8_t *buf, size_t len,
                                   const KbmPrAobPattern *pat,
                                   size_t *first_offset) {
    if (!buf || !aob_pattern_valid(pat) || pat->len > len) return 0;
    size_t count = 0;
    for (size_t off = 0; off + pat->len <= len; off++) {
        size_t i = 0;
        while (i < pat->len &&
               (buf[off + i] & pat->mask[i]) == (pat->bytes[i] & pat->mask[i]))
            i++;
        if (i == pat->len) {
            if (count == 0 && first_offset) *first_offset = off;
            count++;
        }
    }
    return count;
}

KbmPrAobResult kbm_prompt_render_aob_check(const uint8_t *buf, size_t len,
                                           const KbmPrAobPattern *pat,
                                           const uint8_t *expected,
                                           size_t expected_len) {
    KbmPrAobResult r;
    memset(&r, 0, sizeof r);
    r.reason = "invalid_pattern";
    if (!buf || !aob_pattern_valid(pat)) return r;
    if (!expected || expected_len == 0) {
        r.reason = "no_expected_bytes";
        return r;
    }
    r.count = kbm_prompt_render_aob_count(buf, len, pat, &r.offset);
    r.unique = (r.count == 1);
    if (r.count == 0) { r.reason = "no_match"; return r; }
    if (!r.unique) { r.reason = "not_unique"; return r; }
    if (expected_len > len - r.offset) {
        r.reason = "expected_out_of_range";
        return r;
    }
    if (memcmp(buf + r.offset, expected, expected_len) != 0) {
        r.reason = "expected_mismatch";
        return r;
    }
    r.expected_ok = 1;
    r.ok = 1;
    r.reason = "unique_expected_ok";
    return r;
}

/* ---- 2. E x F signal machine ------------------------------------------- */

const char *kbm_prompt_render_show_name(KbmPrShow show) {
    switch (show) {
    case KBM_PR_SHOW_E: return "show_e";
    case KBM_PR_SHOW_F: return "show_f";
    default: return "show_keep";
    }
}

const char *kbm_prompt_render_state_name(KbmPrState state) {
    switch (state) {
    case KBM_PR_STATE_PROVEN_E: return "proven_e";
    case KBM_PR_STATE_PROVEN_F: return "proven_f";
    case KBM_PR_STATE_AMBIGUOUS: return "ambiguous";
    case KBM_PR_STATE_STALE: return "stale";
    case KBM_PR_STATE_REFUSED: return "refused";
    default: return "unknown";
    }
}

static KbmPrDecision keep(KbmPrState state, const char *reason) {
    KbmPrDecision d;
    d.show = KBM_PR_SHOW_KEEP;
    d.state = state;
    d.reason = reason;
    d.block_e = 0;
    d.block_f = 0;
    return d;
}

static int tuple_valid(const KbmPrTuple *t) {
    if (t->show != KBM_PR_SHOW_E && t->show != KBM_PR_SHOW_F) return 0;
    if (t->site_id == 0 || t->icon_id == 0) return 0;
    if (!t->action_hash && !t->label_hash && !t->caller_id) return 0;
    if (t->in_vehicle != 0 && t->in_vehicle != 1) return 0;
    if (t->in_menu != 0) return 0; /* menu prompts never swap */
    if (t->hold_variant < -1 || t->hold_variant > 1) return 0;
    return 1;
}

static int tuple_matches(const KbmPrTuple *t, const KbmPrEvent *ev) {
    if (!tuple_valid(t)) return 0;
    if (t->site_id != ev->site_id || t->icon_id != ev->icon_id) return 0;
    if (t->action_hash != ev->action_hash) return 0;
    if (t->label_hash != ev->label_hash) return 0;
    if (t->caller_id != ev->caller_id) return 0;
    if (t->in_vehicle != ev->in_vehicle) return 0;
    if (t->in_menu != ev->in_menu) return 0;
    /* hold -1 in the tuple = proven not distinguished; otherwise exact,
     * so an unknown event variant never matches a tap/hold tuple. */
    if (t->hold_variant != -1 && t->hold_variant != ev->hold_variant)
        return 0;
    return 1;
}

KbmPrDecision kbm_prompt_render_decide(const KbmPrEvent *ev,
                                       const KbmPrTuple *tuples,
                                       size_t tuple_count,
                                       const KbmPrGate *gate,
                                       uint64_t now_ms, uint64_t now_frame) {
    /* Kill conditions first: they win over perfect evidence. */
    if (!ev || !gate) return keep(KBM_PR_STATE_REFUSED, "no_event");
    if (!gate->toggle_on) return keep(KBM_PR_STATE_REFUSED, "toggle_off");
    if (gate->owner != KBM_PR_OWNER_KBM)
        return keep(KBM_PR_STATE_REFUSED, "owner_not_kbm");
    /* Freshness: future timestamps are as untrustworthy as old ones. */
    if (now_ms < ev->at_ms ||
        now_ms - ev->at_ms > KBM_PROMPT_RENDER_MAX_AGE_MS)
        return keep(KBM_PR_STATE_STALE, "stale_event");
    if (ev->frame_id && now_frame && ev->frame_id != now_frame)
        return keep(KBM_PR_STATE_STALE, "stale_frame");
    /* Context vetoes: menu/system prompts and unknown context keep PS. */
    if (ev->in_menu != 0) return keep(KBM_PR_STATE_REFUSED, "in_menu");
    if (ev->in_vehicle != 0 && ev->in_vehicle != 1)
        return keep(KBM_PR_STATE_REFUSED, "context_unknown");
    if (ev->hold_variant < -1 || ev->hold_variant > 1)
        return keep(KBM_PR_STATE_REFUSED, "hold_invalid");
    if (ev->site_id == 0 || ev->icon_id == 0)
        return keep(KBM_PR_STATE_REFUSED, "no_site");
    if (!ev->action_hash && !ev->label_hash && !ev->caller_id)
        return keep(KBM_PR_STATE_REFUSED, "no_signal");
    if (!tuples || tuple_count == 0)
        return keep(KBM_PR_STATE_UNKNOWN, "no_tuples");

    KbmPrShow found = KBM_PR_SHOW_KEEP;
    for (size_t i = 0; i < tuple_count; i++) {
        if (!tuple_matches(&tuples[i], ev)) continue;
        if (found == KBM_PR_SHOW_KEEP) {
            found = tuples[i].show;
        } else if (found != tuples[i].show) {
            /* Same exact tuple labelled E and F in collection: it can
             * never decide again until the table is re-proven. */
            return keep(KBM_PR_STATE_AMBIGUOUS, "ambiguous_tuple");
        }
    }
    if (found == KBM_PR_SHOW_KEEP)
        return keep(KBM_PR_STATE_UNKNOWN, "unknown_tuple");

    KbmPrDecision d;
    d.show = found;
    d.state = (found == KBM_PR_SHOW_E) ? KBM_PR_STATE_PROVEN_E
                                       : KBM_PR_STATE_PROVEN_F;
    d.reason = (found == KBM_PR_SHOW_E) ? "proven_e" : "proven_f";
    d.block_e = (found == KBM_PR_SHOW_F);
    d.block_f = (found == KBM_PR_SHOW_E);
    return d;
}

/* ---- 3. Restore journal -------------------------------------------------- */

void kbm_prompt_render_journal_init(KbmPrJournal *j) {
    if (!j) return;
    memset(j, 0, sizeof *j);
    j->phase = KBM_PR_JOURNAL_IDLE;
    j->journal[0] = j->journal[1] = j->journal[2] = -1;
    j->reason = "idle";
}

int kbm_prompt_render_journal_record(KbmPrJournal *j, uint64_t id,
                                     const uint8_t *original, size_t len) {
    if (!j || !original || len == 0 || len > KBM_PR_JOURNAL_MAX_BYTES)
        return 0;
    if (j->phase != KBM_PR_JOURNAL_IDLE) {
        j->reason = "record_after_drain";
        return 0;
    }
    for (size_t i = 0; i < j->count; i++) {
        if (j->entries[i].id != id) continue;
        if (j->entries[i].len == len &&
            memcmp(j->entries[i].original, original, len) == 0)
            return 1; /* identical re-record: no-op */
        j->reason = "conflicting_original";
        return 0;
    }
    if (j->count >= KBM_PR_JOURNAL_MAX_ENTRIES) {
        j->reason = "journal_full";
        return 0;
    }
    KbmPrJournalEntry *e = &j->entries[j->count++];
    e->id = id;
    e->len = len;
    e->restored = 0;
    e->verified = 0;
    memcpy(e->original, original, len);
    return 1;
}

int kbm_prompt_render_journal_begin_drain(KbmPrJournal *j) {
    if (!j || j->phase != KBM_PR_JOURNAL_IDLE) return 0;
    j->phase = KBM_PR_JOURNAL_DRAIN;
    j->reason = "draining";
    return 1;
}

KbmPrJournalPhase kbm_prompt_render_journal_drain_done(KbmPrJournal *j,
                                                       int ok) {
    if (!j) return KBM_PR_JOURNAL_FAILED;
    /* Retry is allowed from FAILED only when drain is the failed step. */
    int retry = (j->phase == KBM_PR_JOURNAL_FAILED && j->journal[0] == 0);
    if (j->phase != KBM_PR_JOURNAL_DRAIN && !retry) {
        j->reason = "drain_out_of_order";
        return j->phase;
    }
    j->journal[0] = ok ? 1 : 0;
    if (!ok) {
        j->phase = KBM_PR_JOURNAL_FAILED;
        j->reason = "drain_failed";
        return j->phase;
    }
    j->phase = KBM_PR_JOURNAL_RESTORE;
    j->reason = "drained";
    return j->phase;
}

KbmPrJournalPhase kbm_prompt_render_journal_restore(KbmPrJournal *j,
                                                    KbmPrWriteFn write_fn,
                                                    void *ctx) {
    if (!j) return KBM_PR_JOURNAL_FAILED;
    int retry = (j->phase == KBM_PR_JOURNAL_FAILED &&
                 j->journal[0] == 1 && j->journal[1] == 0);
    if (j->phase != KBM_PR_JOURNAL_RESTORE && !retry) {
        j->reason = "restore_out_of_order";
        return j->phase;
    }
    if (!write_fn && j->count > 0) {
        j->journal[1] = 0;
        j->phase = KBM_PR_JOURNAL_FAILED;
        j->reason = "no_write_backend";
        return j->phase;
    }
    for (size_t i = 0; i < j->count; i++) {
        KbmPrJournalEntry *e = &j->entries[i];
        if (e->restored) continue; /* retry only redoes pending entries */
        if (!write_fn(ctx, e->id, e->original, e->len)) {
            j->journal[1] = 0;
            j->phase = KBM_PR_JOURNAL_FAILED;
            j->reason = "restore_failed";
            return j->phase;
        }
        e->restored = 1;
    }
    j->journal[1] = 1;
    j->phase = KBM_PR_JOURNAL_VERIFY;
    j->reason = "restored";
    return j->phase;
}

KbmPrJournalPhase kbm_prompt_render_journal_verify(KbmPrJournal *j,
                                                   KbmPrReadFn read_fn,
                                                   void *ctx) {
    if (!j) return KBM_PR_JOURNAL_FAILED;
    int retry = (j->phase == KBM_PR_JOURNAL_FAILED &&
                 j->journal[0] == 1 && j->journal[1] == 1 &&
                 j->journal[2] == 0);
    if (j->phase != KBM_PR_JOURNAL_VERIFY && !retry) {
        j->reason = "verify_out_of_order";
        return j->phase;
    }
    if (!read_fn && j->count > 0) {
        j->journal[2] = 0;
        j->phase = KBM_PR_JOURNAL_FAILED;
        j->reason = "no_read_backend";
        return j->phase;
    }
    for (size_t i = 0; i < j->count; i++) {
        KbmPrJournalEntry *e = &j->entries[i];
        uint8_t buf[KBM_PR_JOURNAL_MAX_BYTES];
        if (!e->restored) { /* cannot verify what was never restored */
            j->journal[2] = 0;
            j->phase = KBM_PR_JOURNAL_FAILED;
            j->reason = "verify_before_restore";
            return j->phase;
        }
        if (!read_fn(ctx, e->id, buf, e->len) ||
            memcmp(buf, e->original, e->len) != 0) {
            e->verified = 0;
            j->journal[2] = 0;
            j->phase = KBM_PR_JOURNAL_FAILED;
            j->reason = "verify_mismatch";
            return j->phase;
        }
        e->verified = 1;
    }
    j->journal[2] = 1;
    j->phase = KBM_PR_JOURNAL_DONE;
    j->reason = "rollback_verified";
    return j->phase;
}

const char *kbm_prompt_render_journal_phase_name(KbmPrJournalPhase phase) {
    switch (phase) {
    case KBM_PR_JOURNAL_DRAIN: return "drain";
    case KBM_PR_JOURNAL_RESTORE: return "restore";
    case KBM_PR_JOURNAL_VERIFY: return "verify";
    case KBM_PR_JOURNAL_DONE: return "done";
    case KBM_PR_JOURNAL_FAILED: return "failed";
    default: return "idle";
    }
}

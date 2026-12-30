/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v55 — site-context validation (ladder rung 3).
 * See kbm_v55.h. Pure C, no allocation, read-only, fail-closed:
 * unknown/truncated/XO/drifted context never counts rung 3, and
 * our own jump never proves the original bytes underneath it.
 */
#include <string.h>
#include "kbm_v55.h"

uint64_t kbm_v55_fnv1a(const uint8_t *buf, size_t len) {
    uint64_t h = 14695981039346656037ull;
    if (!buf) return h;
    for (size_t i = 0; i < len; ++i) {
        h ^= buf[i];
        h *= 1099511628211ull;
    }
    return h;
}

static uint64_t fnv_more(uint64_t h, const uint8_t *buf, size_t len) {
    if (!buf) return h;
    for (size_t i = 0; i < len; ++i) {
        h ^= buf[i];
        h *= 1099511628211ull;
    }
    return h;
}

uint64_t kbm_v55_context_hash(const uint8_t *pre, size_t pre_len,
                              int site_kind,
                              const uint8_t *post, size_t post_len) {
    static const char domain[] = "LUNA-V55-CTX";
    uint8_t frame[3];
    frame[0] = (uint8_t)pre_len;
    frame[1] = (uint8_t)site_kind;
    frame[2] = (uint8_t)post_len;
    uint64_t h = kbm_v55_fnv1a((const uint8_t *)domain,
                               sizeof domain - 1);
    h = fnv_more(h, frame, sizeof frame);
    h = fnv_more(h, pre, pre_len);
    h = fnv_more(h, post, post_len);
    return h;
}

const char *kbm_v55_site_kind_name(int kind) {
    switch (kind) {
    case KBM_V55_SITE_ORIG: return "orig";
    case KBM_V55_SITE_JUMP: return "jump";
    default: return "none";
    }
}

void kbm_v55_diag_default(KbmV55Diag *out) {
    memset(out, 0, sizeof *out);
    out->expected_bytes_for_ladder = -1;
    out->site_match = -1;
    out->context_match = -1;
    out->mismatch_index = -1;
    memcpy(out->verdict, "not_collected", sizeof "not_collected");
    memcpy(out->context_proof, "none", sizeof "none");
}

static void set_verdict(KbmV55Diag *d, const char *v) {
    size_t n = strlen(v);
    if (n >= sizeof d->verdict) n = sizeof d->verdict - 1;
    memcpy(d->verdict, v, n);
    d->verdict[n] = '\0';
}

static void set_proof(KbmV55Diag *d, const char *p) {
    size_t n = strlen(p);
    if (n >= sizeof d->context_proof) n = sizeof d->context_proof - 1;
    memcpy(d->context_proof, p, n);
    d->context_proof[n] = '\0';
}

void kbm_v55_evaluate(const KbmV55Input *in, KbmV55Diag *out) {
    kbm_v55_diag_default(out);
    if (!in || !in->aob_collected) return;
    out->collected = 1;
    memcpy(out->title_id, in->title_id, sizeof out->title_id);
    out->title_id[sizeof out->title_id - 1] = '\0';

    /* The v54 scan itself must be a proof-grade input: identity
     * drift, XO text, truncation or read errors mean uniqueness
     * (and therefore which site to validate) is unproven. */
    if (!in->identity_ok) { set_verdict(out, "identity_drift"); return; }
    if (in->text_xo && !in->aob_complete) {
        set_verdict(out, "xo_no_context");
        return;
    }
    if (!in->aob_complete || in->truncated || in->read_errors) {
        set_verdict(out, in->truncated ? "aob_truncated"
                                        : "aob_incomplete");
        return;
    }
    /* Complete scan: exactly one candidate site, of one kind. */
    if (in->orig_hits == 1 && in->jump_hits >= 1) {
        /* Original bytes AND our jump both present: two sites,
         * refuse to pick one. */
        set_verdict(out, "aob_ambiguous_sites");
        out->expected_bytes_for_ladder = 0;
        return;
    }
    if (in->orig_hits == 0 && in->jump_hits == 0) {
        set_verdict(out, "aob_zero");
        out->expected_bytes_for_ladder = 0;
        return;
    }
    if (in->orig_hits > 1 || in->jump_hits > 1 ||
        in->orig_hits < 0 || in->jump_hits < 0) {
        set_verdict(out, "aob_not_unique");
        out->expected_bytes_for_ladder = 0;
        return;
    }
    int hooked = in->jump_hits == 1;
    if ((hooked && in->site_kind != KBM_V55_SITE_JUMP) ||
        (!hooked && in->site_kind != KBM_V55_SITE_ORIG)) {
        set_verdict(out, "site_kind_mismatch");
        return;
    }
    out->site_kind = in->site_kind;
    out->site_rva = in->site_rva;
    out->pre_len = in->pre_len;
    out->post_len = in->post_len;

    if (in->window_xo) { set_verdict(out, "xo_context_refused"); return; }
    if (!in->window_read_ok || !in->window ||
        in->pre_len > KBM_V55_PRE_LEN ||
        in->post_len > KBM_V55_POST_LEN) {
        set_verdict(out, "window_read_error");
        return;
    }
    const uint8_t *pre = in->window;
    const uint8_t *site = in->window + in->pre_len;
    const uint8_t *post = site + KBM_V55_SITE_LEN;

    /* Hash whatever was honestly read, even when truncated: the
     * framing carries the lengths, so partial hashes are useful
     * evidence and can never pass as the full window. */
    out->context_hash = kbm_v55_context_hash(pre, in->pre_len,
                                             in->site_kind,
                                             post, in->post_len);
    out->window_hash = kbm_v55_fnv1a(
        in->window, in->pre_len + KBM_V55_SITE_LEN + in->post_len);

    /* Re-validate the site bytes on this fresh read: what the
     * scan found must still be there (TOCTOU / hook installed or
     * removed in between is drift, named, never proof). */
    const uint8_t *want_site = hooked ? in->jump : KBM_V54_SIG_ORIG;
    if (!want_site) { set_verdict(out, "window_read_error"); return; }
    if (memcmp(site, want_site, KBM_V55_SITE_LEN)) {
        out->site_match = 0;
        if (!hooked && in->jump &&
            !memcmp(site, in->jump, KBM_V55_SITE_LEN))
            set_verdict(out, "site_changed_to_jump");
        else if (hooked &&
                 !memcmp(site, KBM_V54_SIG_ORIG, KBM_V55_SITE_LEN))
            set_verdict(out, "site_changed_to_orig");
        else
            set_verdict(out, "site_mismatch");
        return;
    }
    out->site_match = 1;

    if (in->pre_len < KBM_V55_PRE_LEN ||
        in->post_len < KBM_V55_POST_LEN) {
        set_verdict(out, "context_truncated");
        return;
    }

    /* Full window, site re-proven. Now the context itself. */
    if (in->expected_known && in->expected_pre && in->expected_post) {
        int bad = -1;
        for (size_t i = 0; i < KBM_V55_PRE_LEN && bad < 0; ++i)
            if (pre[i] != in->expected_pre[i])
                bad = (int)i; /* 0..31 = pre, 32..63 = post */
        for (size_t i = 0; i < KBM_V55_POST_LEN && bad < 0; ++i)
            if (post[i] != in->expected_post[i])
                bad = KBM_V55_PRE_LEN + (int)i;
        out->mismatch_index = bad;
        out->context_match = bad < 0;
        set_proof(out, "bytes");
    } else if (in->have_expected_hash) {
        out->context_match = out->context_hash == in->expected_hash;
        set_proof(out, "hash");
    } else {
        /* No frozen expected context for this combo (the case
         * today for every combo): collect the hash for a future
         * release, count nothing. */
        set_verdict(out, hooked ? "hooked_context_unknown"
                                : "context_unknown");
        return;
    }

    if (!out->context_match) {
        set_verdict(out, "context_mismatch");
        out->expected_bytes_for_ladder = 0;
        return;
    }
    if (hooked) {
        /* Context matches, but the original bytes under our jump
         * are unprovable: rung 3 stays uncounted by design. */
        set_verdict(out, "hooked_context_match");
        return;
    }
    set_verdict(out, "context_match");
    out->rung3_may_count = 1;
    out->expected_bytes_for_ladder = 1;
}

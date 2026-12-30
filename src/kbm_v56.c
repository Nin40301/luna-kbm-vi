/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v56 — cave/state cleanliness (ladder rung 4).
 * See kbm_v56.h. Pure C, no allocation, read-only, fail-closed:
 * a candidate probe on an unproven combo never counts, foreign
 * bytes under proven provenance are known-no, and XO/drift/error
 * stay unknown instead of being forced.
 */
#include <string.h>
#include "kbm_v56.h"

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int float_finite(const uint8_t *p) {
    /* IEEE-754 exponent all-ones = Inf/NaN. Bit test only: no
     * libm, no float traps, identical on host and payload. */
    return ((rd32(p) >> 23) & 0xffu) != 0xffu;
}

static size_t nonzero_count(const uint8_t *b, size_t n) {
    size_t c = 0;
    for (size_t i = 0; i < n; ++i) if (b[i]) ++c;
    return c;
}

static uint64_t domain_hash(const char *domain, const uint8_t *buf,
                            size_t len) {
    uint64_t h = kbm_v55_fnv1a((const uint8_t *)domain,
                               strlen(domain));
    for (size_t i = 0; i < len; ++i) {
        h ^= buf[i];
        h *= 1099511628211ull;
    }
    return h;
}

const char *kbm_v56_provenance_name(int prov) {
    switch (prov) {
    case KBM_V56_PROV_CANDIDATE: return "candidate";
    case KBM_V56_PROV_SITE_RVA_MATCH: return "site_rva_match";
    case KBM_V56_PROV_INSTALLED: return "installed_by_us";
    default: return "none";
    }
}

const char *kbm_v56_class_name(int cls) {
    switch (cls) {
    case KBM_V56_CLASS_ZERO: return "zero";
    case KBM_V56_CLASS_OURS: return "ours";
    case KBM_V56_CLASS_FOREIGN: return "foreign";
    case KBM_V56_CLASS_CORRUPT: return "corrupt";
    default: return "unknown";
    }
}

void kbm_v56_diag_default(KbmV56Diag *out) {
    memset(out, 0, sizeof *out);
    out->cave_clean_for_ladder = -1;
    out->cave_mismatch_index = -1;
    out->state_magic_ok = -1;
    out->state_enabled = -1;
    memcpy(out->verdict, "not_collected", sizeof "not_collected");
}

static void set_verdict(KbmV56Diag *d, const char *v) {
    size_t n = strlen(v);
    if (n >= sizeof d->verdict) n = sizeof d->verdict - 1;
    memcpy(d->verdict, v, n);
    d->verdict[n] = '\0';
}

/* RawAimState layout (kbm_gta6.c): magic/enabled, total+last
 * yaw/pitch floats, frame_hits/reset_req/last_reset/last_time,
 * frame delta floats, zoom x/y/z/w floats. Ours = magic exact,
 * enabled in {0,1,2}, every float finite, last_reset never ahead
 * of reset_req. Magic with insane fields is corrupt, not ours:
 * another patch (or a torn write) squatting on the magic must
 * not inherit our provenance. */
static int state_classify(const uint8_t *st, KbmV56Diag *d) {
    d->state_nonzero = nonzero_count(st, KBM_V56_STATE_LEN);
    d->state_hash = domain_hash("LUNA-V56-STATE", st,
                                KBM_V56_STATE_LEN);
    if (!d->state_nonzero) return KBM_V56_CLASS_ZERO;
    d->state_magic_ok = rd32(st) == KBM_V56_RAW_MAGIC;
    d->state_enabled = (int)rd32(st + 4);
    if (!d->state_magic_ok) return KBM_V56_CLASS_FOREIGN;
    static const size_t float_off[] = {
        8, 12, 16, 20, 40, 44, 48, 52, 56, 60
    };
    if (d->state_enabled > 2) return KBM_V56_CLASS_CORRUPT;
    for (size_t i = 0; i < sizeof float_off / sizeof *float_off; ++i)
        if (!float_finite(st + float_off[i]))
            return KBM_V56_CLASS_CORRUPT;
    if (rd32(st + 32) > rd32(st + 28)) /* last_reset > reset_req */
        return KBM_V56_CLASS_CORRUPT;
    return KBM_V56_CLASS_OURS;
}

static int cave_classify(const KbmV56Input *in, KbmV56Diag *d) {
    d->cave_nonzero = nonzero_count(in->cave, KBM_V56_CAVE_LEN);
    d->cave_hash = domain_hash("LUNA-V56-CAVE", in->cave,
                               KBM_V56_CAVE_LEN);
    if (!d->cave_nonzero) return KBM_V56_CLASS_ZERO;
    if (!in->expected_cave) return KBM_V56_CLASS_FOREIGN;
    for (size_t i = 0; i < KBM_V56_CAVE_LEN; ++i) {
        if (in->cave[i] != in->expected_cave[i]) {
            d->cave_mismatch_index = (int)i;
            return KBM_V56_CLASS_FOREIGN;
        }
    }
    return KBM_V56_CLASS_OURS;
}

void kbm_v56_evaluate(const KbmV56Input *in, KbmV56Diag *out) {
    kbm_v56_diag_default(out);
    if (!in || !in->collected) return;
    out->collected = 1;
    out->provenance = (int)in->provenance;
    out->cave_rva = in->cave_rva;
    out->state_rva = in->state_rva;
    memcpy(out->title_id, in->title_id, sizeof out->title_id);
    out->title_id[sizeof out->title_id - 1] = '\0';

    if (!in->collector_ok) { set_verdict(out, "vmmap_failed"); return; }
    if (!in->identity_ok) { set_verdict(out, "identity_drift"); return; }

    /* Classify whatever was honestly read, even when the other
     * half is XO: hashes/classes are evidence for a future
     * freeze, they just do not count without provenance. */
    if (in->cave_read_ok && in->cave)
        out->cave_class = cave_classify(in, out);
    if (in->state_read_ok && in->state)
        out->state_class = state_classify(in->state, out);

    int proven = in->provenance == KBM_V56_PROV_SITE_RVA_MATCH ||
                 in->provenance == KBM_V56_PROV_INSTALLED;
    if (!proven) {
        /* Candidate probe on an unproven combo: zero/ours/foreign
         * at a guessed RVA proves nothing about the real cave. */
        set_verdict(out, "candidate_unknown");
        return;
    }

    /* Readable foreign/corrupt bytes override every provenance,
     * including our own installed flag (overwrite race). */
    if (out->cave_class == KBM_V56_CLASS_FOREIGN) {
        set_verdict(out, "cave_foreign");
        out->cave_clean_for_ladder = 0;
        return;
    }
    if (out->state_class == KBM_V56_CLASS_FOREIGN) {
        set_verdict(out, "state_foreign");
        out->cave_clean_for_ladder = 0;
        return;
    }
    if (out->state_class == KBM_V56_CLASS_CORRUPT) {
        set_verdict(out, "state_corrupt");
        out->cave_clean_for_ladder = 0;
        return;
    }

    int cave_known = out->cave_class == KBM_V56_CLASS_ZERO ||
                     out->cave_class == KBM_V56_CLASS_OURS;
    int state_known = out->state_class == KBM_V56_CLASS_ZERO ||
                      out->state_class == KBM_V56_CLASS_OURS;
    if (!cave_known || !state_known) {
        /* Unreadable half. Only a verified-live installed hook
         * still proves rung 4 (install write+read-back and the
         * 1 s overwrite check); anything else stays unknown. */
        if (in->provenance == KBM_V56_PROV_INSTALLED &&
            in->site_kind != KBM_V55_SITE_ORIG) {
            set_verdict(out, "installed_ours_unreadable");
            out->rung4_may_count = 1;
            out->cave_clean_for_ladder = 1;
            return;
        }
        if (!cave_known)
            set_verdict(out, in->cave_xo ? "xo_no_cave"
                                         : "cave_read_error");
        else
            set_verdict(out, in->state_xo ? "xo_no_state"
                                          : "state_read_error");
        return;
    }

    /* Both halves zero-or-ours. The site must agree: our jump
     * pointing at a zero cave would crash the game thread, so
     * that combination is inconsistent, never clean. */
    if (in->site_kind == KBM_V55_SITE_JUMP &&
        out->cave_class == KBM_V56_CLASS_ZERO) {
        set_verdict(out, "jump_without_cave");
        out->cave_clean_for_ladder = 0;
        return;
    }
    if (out->cave_class == KBM_V56_CLASS_ZERO &&
        out->state_class == KBM_V56_CLASS_ZERO)
        set_verdict(out, "clean_zero");
    else if (out->cave_class == KBM_V56_CLASS_OURS &&
             out->state_class == KBM_V56_CLASS_OURS)
        set_verdict(out, "ours");
    else if (out->cave_class == KBM_V56_CLASS_OURS)
        set_verdict(out, "cave_ours_state_zero");
    else
        set_verdict(out, "state_ours_cave_zero");
    out->rung4_may_count = 1;
    out->cave_clean_for_ladder = 1;
}

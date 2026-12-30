/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v59 — console-proof bundle verdict (ladder rung 7).
 * Pure evaluator over the rung 1-6 evidence snapshot; see
 * kbm_v59.h. */
#include "kbm_v59.h"
#include <string.h>

static void copy_str(char *dst, size_t n, const char *src) {
    size_t i = 0;
    if (!n) return;
    if (src) for (; i + 1 < n && src[i]; i++) dst[i] = src[i];
    dst[i] = '\0';
}

void kbm_v59_diag_default(KbmV59Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    copy_str(out->verdict, sizeof out->verdict, "not_collected");
    out->console_proof_for_ladder = -1;
    out->missing_mask = KBM_V59_BITS_ALL;
    out->pid = -1;
}

const char *kbm_v59_provenance_name(int prov) {
    switch (prov) {
    case KBM_V59_PROV_CANDIDATE: return "candidate";
    case KBM_V59_PROV_CONSOLE: return "console_bundle";
    default: return "none";
    }
}

/* FNV-1a-64, same family as the v55/v56 evidence hashes. Not
 * cryptographic: binds photo to log, never a signature. */
static uint64_t fnv_mix(uint64_t h, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    for (size_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

static uint64_t fnv_str(uint64_t h, const char *s) {
    static const uint8_t sep = 0x1f;
    if (s) h = fnv_mix(h, s, strlen(s));
    return fnv_mix(h, &sep, 1);
}

static uint64_t fnv_u64(uint64_t h, uint64_t v) {
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)(v >> (8 * i));
    return fnv_mix(h, b, sizeof b);
}

static uint64_t fnv_i32(uint64_t h, int32_t v) {
    return fnv_u64(h, (uint64_t)(uint32_t)v);
}

uint64_t kbm_v59_digest(const KbmV59Input *in) {
    if (!in || !in->title_id[0]) return 0;
    uint64_t h = 1469598103934665603ull;
    h = fnv_str(h, "LUNA-V59-CONSOLE-PROOF");
    h = fnv_str(h, in->title_id);
    h = fnv_str(h, in->game_version);
    h = fnv_u64(h, in->firmware);
    h = fnv_i32(h, in->identity_system);
    h = fnv_i32(h, in->aob_one_hit);
    h = fnv_i32(h, in->expected_bytes);
    h = fnv_i32(h, in->cave_clean);
    h = fnv_i32(h, in->writable);
    h = fnv_i32(h, in->rollback);
    h = fnv_i32(h, in->profile_key_complete ? 1 : 0);
    h = fnv_u64(h, in->context_hash);
    h = fnv_u64(h, in->cave_hash);
    h = fnv_u64(h, in->state_hash);
    h = fnv_i32(h, in->pid_write);
    h = fnv_i32(h, in->pid_rollback);
    return h ? h : 1; /* 0 stays reserved for "no bundle" */
}

static void proof_code_of(uint64_t digest, char *out, size_t n) {
    static const char hexd[] = "0123456789ABCDEF";
    char tmp[16];
    /* 8 hex digits from the digest, grouped for reading off a TV
     * photo: LUNA-XXXX-XXXX. Short on purpose; the full digest in
     * the exported JSON is the precise half of the pair. */
    uint32_t v = (uint32_t)(digest >> 32) ^ (uint32_t)digest;
    memcpy(tmp, "LUNA-", 5);
    for (int i = 0; i < 4; i++)
        tmp[5 + i] = hexd[(v >> (28 - 4 * i)) & 0xf];
    tmp[9] = '-';
    for (int i = 0; i < 4; i++)
        tmp[10 + i] = hexd[(v >> (12 - 4 * i)) & 0xf];
    tmp[14] = '\0';
    copy_str(out, n, tmp);
}

static uint32_t proven_mask_of(const KbmV59Input *in) {
    uint32_t m = 0;
    if (in->identity_system == 1) m |= KBM_V59_BIT_IDENTITY;
    if (in->aob_one_hit == 1) m |= KBM_V59_BIT_AOB;
    if (in->expected_bytes == 1) m |= KBM_V59_BIT_BYTES;
    if (in->cave_clean == 1) m |= KBM_V59_BIT_CAVE;
    if (in->writable == 1) m |= KBM_V59_BIT_WRITABLE;
    if (in->rollback == 1) m |= KBM_V59_BIT_ROLLBACK;
    if (in->profile_key_complete) m |= KBM_V59_BIT_PROFILE;
    return m;
}

static int any_known_no(const KbmV59Input *in) {
    return in->identity_system == 0 || in->aob_one_hit == 0 ||
           in->expected_bytes == 0 || in->cave_clean == 0 ||
           in->writable == 0 || in->rollback == 0;
}

static int pid_mismatch(const KbmV59Input *in) {
    return in->pid_write >= 0 && in->pid_rollback >= 0 &&
           in->pid_write != in->pid_rollback;
}

static int bundle_complete(const KbmV59Input *in) {
    return in && in->collected &&
           in->provenance == KBM_V59_PROV_CONSOLE &&
           in->title_id[0] && in->game_version[0] && in->firmware &&
           proven_mask_of(in) == KBM_V59_BITS_ALL &&
           !any_known_no(in) && !pid_mismatch(in);
}

int kbm_v59_verify(const KbmV59Input *in, const char *presented_code,
                   uint64_t presented_digest) {
    if (!bundle_complete(in) || !presented_code || !presented_digest)
        return 0;
    uint64_t digest = kbm_v59_digest(in);
    if (!digest || presented_digest != digest) return 0;
    char code[16];
    proof_code_of(digest, code, sizeof code);
    return !strcmp(presented_code, code);
}

void kbm_v59_evaluate(const KbmV59Input *in, KbmV59Diag *out) {
    if (!out) return;
    kbm_v59_diag_default(out);
    if (!in || !in->collected) return;
    out->collected = 1;
    out->provenance = (int)in->provenance;
    out->proven_mask = proven_mask_of(in);
    out->missing_mask = KBM_V59_BITS_ALL & ~out->proven_mask;
    out->firmware = in->firmware;
    copy_str(out->title_id, sizeof out->title_id, in->title_id);
    copy_str(out->game_version, sizeof out->game_version,
             in->game_version);
    if (in->pid_write >= 0 && in->pid_write == in->pid_rollback)
        out->pid = in->pid_write;
    else if (in->pid_write >= 0 && in->pid_rollback < 0)
        out->pid = in->pid_write;
    else if (in->pid_rollback >= 0 && in->pid_write < 0)
        out->pid = in->pid_rollback;

    if (in->provenance != KBM_V59_PROV_CONSOLE) {
        copy_str(out->verdict, sizeof out->verdict,
                 "candidate_unknown");
        return; /* never counts, never known-no, no code issued */
    }
    if (!in->title_id[0] || !in->game_version[0] || !in->firmware) {
        copy_str(out->verdict, sizeof out->verdict,
                 "bundle_incomplete");
        return; /* no exact combo, no bundle */
    }

    /* The code is issued for any console snapshot with an exact
     * combo, complete or not, so a photo of the current state can
     * be tied to this evidence. Issuing it proves nothing. */
    out->digest = kbm_v59_digest(in);
    proof_code_of(out->digest, out->proof_code,
                  sizeof out->proof_code);

    if (pid_mismatch(in)) {
        copy_str(out->verdict, sizeof out->verdict,
                 "pid_mismatch_unknown");
        return; /* journals from two processes: annulled */
    }
    if (any_known_no(in)) {
        copy_str(out->verdict, sizeof out->verdict,
                 "evidence_known_no");
        return; /* earlier rung failed; rung 7 stays unknown */
    }
    if (out->missing_mask) {
        copy_str(out->verdict, sizeof out->verdict,
                 "bundle_incomplete");
        return;
    }

    out->ready_for_photo = 1;
    if (!in->external_photo_verified) {
        copy_str(out->verdict, sizeof out->verdict,
                 "ready_for_console_photo");
        return; /* readiness is not proof: ladder stays -1 */
    }
    if (!kbm_v59_verify(in, in->presented_code,
                        in->presented_digest)) {
        copy_str(out->verdict, sizeof out->verdict,
                 "proof_mismatch_unknown");
        return; /* stale photo/typo: unknown, never known-no */
    }
    copy_str(out->verdict, sizeof out->verdict,
             "console_proof_verified");
    out->rung7_may_count = 1;
    out->console_proof_for_ladder = 1;
}

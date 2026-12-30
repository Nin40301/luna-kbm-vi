/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v59 — console proof bundle (ladder rung 7).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable, v52/v53
 * rung 1 (system identity), v54 rung 2 (AOB 1 hit), v55 rung 3
 * (site context), v56 rung 4 (cave/state clean), v57 rung 5
 * (write proven), v58 rung 6 (rollback rehearsed). Rung 7 is
 * "console_proof: photo/log proof on the exact combo console".
 * Until v58 nothing fed it: the ladder input was
 * v51in.console_proof, hardcoded -1, and there was no defined
 * artifact for Miguel to photograph or export — a photo of loose
 * diagnostic lines could not be tied to one exact evidence state,
 * and a log could not be checked against the screen.
 *
 * v59 defines that artifact. From the rung 1-6 evidence already
 * collected for THIS title (verdicts for the ladder plus the
 * context/cave/state hashes), it builds a deterministic proof
 * bundle: a domain-separated FNV-1a-64 digest over the canonical
 * evidence (combo, firmware, rung values, hashes, journal pid)
 * and a short proof code (LUNA-XXXX-XXXX) derived from it, shown
 * on the /test screen and in /api/prompt_icons_state (v35.v59).
 * Miguel photographs the screen showing the code and exports the
 * same JSON; whoever checks the photo outside the console can
 * recompute the digest from the bundle fields and confirm the
 * photo and the log describe the same evidence state.
 *
 * Honesty rules, same as every rung before it:
 *  - The bundle never proves itself. Generating a code on the
 *    console is readiness, not proof: rung 7 counts only when an
 *    external check of the photo/log is frozen into a later
 *    release (external_photo_verified with the presented code and
 *    digest matching this exact bundle). Runtime self-attestation
 *    does not exist in this module.
 *  - ready_for_console_photo requires rungs 1-6 all proven (1)
 *    for this title plus a complete profile key. Any rung still
 *    unknown (-1) or profile part missing = bundle_incomplete
 *    with the missing mask named; the code is still issued so a
 *    photo of the current state is tieable, but it proves
 *    nothing about rung 7.
 *  - A rung proven known-no (0) is evidence_known_no: the combo
 *    failed earlier, console proof stays unknown (-1), never a
 *    known-no of its own.
 *  - Candidate/host evidence never counts and never becomes
 *    known-no. Journal pid mismatch (write vs rollback journals
 *    from different game processes) annuls readiness: unknown.
 *  - FNV-1a is not cryptographic. The digest binds photo to log
 *    against accidental mismatch and stale screenshots; it is not
 *    a signature and is never presented as one.
 *
 * Pure C, no allocation, never writes to the game. The API layer
 * (kbm_api.c) supplies the snapshot from the v53-v58 diagnostics.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    KBM_V59_PROV_NONE = 0,    /* host / nothing collected */
    KBM_V59_PROV_CANDIDATE,   /* unproven combo: never counts */
    KBM_V59_PROV_CONSOLE      /* bundle built on the console */
} KbmV59Provenance;

/* Missing/proven mask bits: rungs 1-6 plus the profile key. */
#define KBM_V59_BIT_IDENTITY  (1u << 0)
#define KBM_V59_BIT_AOB       (1u << 1)
#define KBM_V59_BIT_BYTES     (1u << 2)
#define KBM_V59_BIT_CAVE      (1u << 3)
#define KBM_V59_BIT_WRITABLE  (1u << 4)
#define KBM_V59_BIT_ROLLBACK  (1u << 5)
#define KBM_V59_BIT_PROFILE   (1u << 6)
#define KBM_V59_BITS_ALL      0x7fu

typedef struct {
    int collected;       /* an evidence snapshot fed this verdict */
    KbmV59Provenance provenance;
    char title_id[16];
    char game_version[16];
    uint32_t firmware;   /* BCD, 0 = not collected */
    /* Rung values for the ladder, THIS title only:
     * 1 proven, 0 known-no, -1 unknown/not collected. */
    int identity_system; /* rung 1 (v53) */
    int aob_one_hit;     /* rung 2 (v54, as 1/-2/-1 mapped by API) */
    int expected_bytes;  /* rung 3 (v55) */
    int cave_clean;      /* rung 4 (v56) */
    int writable;        /* rung 5 (v57) */
    int rollback;        /* rung 6 (v58) */
    int profile_key_complete;
    /* Evidence hashes, 0 = not collected. Part of the digest so a
     * photo cannot be paired with a log from another state. */
    uint64_t context_hash; /* v55 */
    uint64_t cave_hash;    /* v56 */
    uint64_t state_hash;   /* v56 */
    int pid_write;         /* v57 journal pid, -1 unknown */
    int pid_rollback;      /* v58 journal pid, -1 unknown */
    /* External proof, frozen by a later release only after a human
     * checked Miguel's photo/log outside the console. Both the
     * presented code and digest must match this bundle. */
    int external_photo_verified;
    char presented_code[16];
    uint64_t presented_digest;
} KbmV59Input;

typedef struct {
    int collected;
    char verdict[36];    /* see kbm_v59_evaluate */
    int rung7_may_count;
    int console_proof_for_ladder; /* 1 yes / -1 unknown (never 0:
                                     absence of a photo proves
                                     nothing either way) */
    int ready_for_photo; /* rungs 1-6 + profile proven, code live */
    uint32_t proven_mask;
    uint32_t missing_mask;
    uint64_t digest;     /* 0 until a bundle is built */
    char proof_code[16]; /* "LUNA-XXXX-XXXX", "" until built */
    int provenance;      /* KbmV59Provenance */
    int pid;             /* journal pid agreed by v57/v58, else -1 */
    char title_id[16];
    char game_version[16];
    uint32_t firmware;
} KbmV59Diag;

void kbm_v59_diag_default(KbmV59Diag *out);
void kbm_v59_evaluate(const KbmV59Input *in, KbmV59Diag *out);
const char *kbm_v59_provenance_name(int prov);

/* Digest of the canonical evidence snapshot (0 for NULL/empty
 * title). Deterministic: same evidence, same digest, on host and
 * console alike, so an exported bundle can be rechecked anywhere. */
uint64_t kbm_v59_digest(const KbmV59Input *in);

/* 1 only when the snapshot is a complete console bundle (rungs
 * 1-6 + profile proven, journals from one process) AND the
 * presented code/digest match it exactly. This is the check an
 * external photo/log verification performs; it is also what
 * evaluate() requires before rung 7 may count. */
int kbm_v59_verify(const KbmV59Input *in, const char *presented_code,
                   uint64_t presented_digest);

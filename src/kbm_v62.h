/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v62 — freeze-readiness check for a console proof.
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable,
 * v52-v58 fed rungs 1-6, v59 built the rung-7 proof bundle,
 * v60 collected the profile-key parts and v61 added the
 * frozen-proof registry (profile table as data, empty today).
 * What was still missing was the bridge between "evidence
 * collected on Miguel's console" and "one row frozen in a
 * release": nothing said, in one place, whether the live
 * evidence is complete enough to freeze, exactly which piece
 * is still missing, or produced the candidate row — so the
 * first real proof would have been assembled by hand from
 * loose diagnostic lines, with every chance of freezing a
 * partial or mismatched row.
 *
 * v62 is that check. It takes the live snapshot the API
 * already has (combo, rung 1-6 values, v55 context state,
 * proven v60 stack parts, v59 bundle, v61 registry state)
 * and answers one question: ready to freeze, and if not,
 * what is missing, named, with the single next action in
 * PT-BR. When everything is present it also formats the
 * candidate KbmV61Row as C source, validated whole by
 * kbm_v61_row_validate before it is shown.
 *
 * Honesty rules, same as every rung before it:
 *   - ready_for_external_check is NOT proof and NOT frozen.
 *     The photo/log still has to be checked outside the
 *     console and the row added to a release by a human;
 *     runtime never freezes itself and never promotes.
 *   - The candidate row is only formatted when a proof_ref
 *     naming the external evidence is supplied; the runtime
 *     passes none, so on the console candidate_row stays
 *     empty and the next action is "send photo + JSON".
 *   - Context can only be frozen from the original site
 *     (v55 verdict context_unknown/context_match, site_kind
 *     original, hash collected). A hooked site never freezes
 *     the bytes under our jump.
 *   - Stack parts only freeze in proven name@version#hash
 *     form (v60 proven fields); a comm name seen is missing,
 *     named, never upgraded.
 *   - Any rung proven known-no (0) blocks freezing
 *     (freeze_blocked_known_no); unknown rungs are missing,
 *     never known-no. An already-frozen combo reports
 *     already_frozen instead of offering a second row.
 *
 * Pure C, no allocation, never writes to the game.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v61.h"

/* Freeze-readiness pieces. */
#define KBM_V62_BIT_COMBO    (1u << 0) /* fw listed + title/version */
#define KBM_V62_BIT_RUNGS    (1u << 1) /* rungs 1-6 all proven */
#define KBM_V62_BIT_CONTEXT  (1u << 2) /* original-site context hash */
#define KBM_V62_BIT_KSTUFF   (1u << 3) /* proven name@version#hash */
#define KBM_V62_BIT_ELFLDR   (1u << 4)
#define KBM_V62_BIT_PROFILE  (1u << 5) /* profile key complete */
#define KBM_V62_BIT_PHOTO    (1u << 6) /* v59 bundle ready + code */
#define KBM_V62_BITS_ALL     0x7fu

typedef struct {
    int collected;           /* a live snapshot fed this verdict */
    uint32_t firmware;       /* BCD, 0 = not collected */
    char title_id[16];
    char game_version[16];
    char install[64];        /* proven install, "" = unknown */
    char model[64];          /* proven model, "" = unknown;
                               wider than row: malformed
                               value mismatches, never
                               truncates into a match */
    /* Rung values for THIS title: 1 proven, 0 known-no,
     * -1 unknown. Rung 3 may still be -1 while its context
     * hash is collected (that is exactly what freezing
     * decides), so rung 3 counts here via the context bit,
     * not via expected_bytes alone. */
    int identity_system;     /* rung 1 */
    int aob_one_hit;         /* rung 2 */
    int expected_bytes;      /* rung 3 (may be -1 pre-freeze) */
    int cave_clean;          /* rung 4 */
    int writable;            /* rung 5 */
    int rollback;            /* rung 6 */
    /* v55 context collection for this title. */
    char context_verdict[32]; /* context_unknown|context_match|... */
    int context_site_kind;    /* KbmV55SiteKind, 1 = original */
    uint64_t context_hash;    /* 0 = not collected */
    /* Proven stack parts (v60 proven fields only). */
    char kstuff[64];         /* name@version#hash or "" */
    char elfldr[64];
    int profile_key_complete;
    /* v59 bundle for this title. */
    int bundle_ready;        /* ready_for_photo */
    char photo_code[16];     /* LUNA-XXXX-XXXX or "" */
    uint64_t photo_digest;   /* 0 = none */
    int bundle_pid;          /* journal pid agreed, -1 unknown */
    /* v61 registry state for this combo. */
    uint32_t frozen_applies_mask; /* KBM_V61_BIT_* already live */
    /* External evidence reference. Runtime passes "": only a
     * human checking the photo/log outside the console can
     * name it, and only then is a candidate row formatted. */
    char proof_ref[48];
} KbmV62Input;

typedef struct {
    int collected;
    char verdict[36];    /* not_collected | freeze_incomplete |
                            freeze_blocked_known_no |
                            ready_for_external_check |
                            already_frozen */
    int ready;           /* 1 only ready_for_external_check */
    uint32_t ready_mask;   /* KBM_V62_BIT_* present */
    uint32_t missing_mask; /* KBM_V62_BIT_* still missing */
    char missing_pt[256];  /* PT-BR, names every missing piece */
    char next_action_pt[160]; /* PT-BR, the single next step */
    /* Candidate frozen row as C source. Only when ready AND
     * a proof_ref was supplied AND the row validates whole;
     * otherwise "". Never a self-frozen row. */
    char candidate_row[640];
    char row_refusal[64];  /* why no candidate row, named */
} KbmV62Diag;

void kbm_v62_diag_default(KbmV62Diag *out);
void kbm_v62_evaluate(const KbmV62Input *in, KbmV62Diag *out);

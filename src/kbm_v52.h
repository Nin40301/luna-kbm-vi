/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v52 — system identity evidence (promotion ladder rung 1).
 *
 * Roadmap v51-v65: multi-version/multi-firmware, one combo at a time.
 * v51 made the promotion ladder executable, but rung 1
 * (identity_system) still trusted the caller's claim: any non-empty
 * title/version/firmware labelled SYSTEM counted, with no check that
 * the values came from system metadata, were well-formed, or agreed
 * with each other. The only identity the bridge actually had was
 * camera_code_match — circular, and rightly refused by v51.
 *
 * v52 adds the missing evidence path: a strict, bounded extractor
 * for the system param.json fields that name a title
 * (titleId / contentVersion / contentId, same shape the launcher's
 * own sce_sys/param.json uses) plus cross-checks before anything may
 * count as rung 1:
 *   - provenance must be declared SYSTEM_PARAM_JSON by the collector
 *     that read the system file; camera_match / user claim / none
 *     never count, however well-formed the text is (the parser alone
 *     cannot prove where bytes came from — provenance is the
 *     collector's attestation, format is this module's job);
 *   - duplicate keys, escapes/control chars in values, oversized
 *     input and missing fields refuse (no first-match guessing);
 *   - titleId is PPSA + 5 digits, contentVersion is NN.NNN.NNN,
 *     contentId embeds the same titleId, and the running-process
 *     title (when known) must match;
 *   - firmware must be on the discrete v31 list and the combo must
 *     exist in the v31 matrix (unknown combo never counts rung 1).
 *
 * Pure C, no allocation, never writes to the game. Today no bridge
 * collector reads the GTA param.json yet, so the API honestly
 * reports not_collected and the v51 ladder still stops at rung 1.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v31.h"
#include "kbm_v51.h"

#define KBM_V52_PARAM_JSON_MAX 65536u
#define KBM_V52_FIELD_TITLE   (1u << 0)
#define KBM_V52_FIELD_VERSION (1u << 1)
#define KBM_V52_FIELD_CONTENT (1u << 2)
#define KBM_V52_FIELDS_ALL    0x7u

typedef enum {
    KBM_V52_PROVENANCE_NONE = 0,      /* not collected */
    KBM_V52_PROVENANCE_CAMERA_MATCH,  /* circular: never counts */
    KBM_V52_PROVENANCE_USER_CLAIM,    /* typed/pasted: never counts */
    KBM_V52_PROVENANCE_SYSTEM_PARAM_JSON /* collector read system file */
} KbmV52Provenance;

typedef struct {
    const char *param_json;   /* bounded text, need not be NUL-terminated */
    size_t param_json_len;
    uint32_t firmware;        /* BCD, 0 = not collected */
    KbmV52Provenance provenance;
    const char *expected_title_id; /* running process title, ""/NULL = unknown */
} KbmV52Input;

typedef struct {
    char title_id[16];        /* extracted, "" when absent/refused early */
    char game_version[16];
    char content_id[48];
    uint32_t fields_found;    /* KBM_V52_FIELD_* mask */
    KbmV31Class cls;          /* v31 matrix class of the extracted combo */
    int rung1_may_count;      /* 1 only system_identity_proven */
    KbmV51IdentitySource identity_source; /* for the v51 ladder input */
    const char *verdict;      /* system_identity_proven | not_collected |
                                 provenance_refused | malformed |
                                 duplicate_key | missing_field |
                                 title_mismatch | content_mismatch |
                                 unknown_combo | firmware_unlisted */
    const char *reason_pt;    /* PT-BR, safe for JSON/UI */
} KbmV52Result;

/* NULL input = nothing collected: not_collected, rung 1 refused. */
KbmV52Result kbm_v52_evaluate(const KbmV52Input *in);

typedef struct {
    char verdict[28];
    char cls[12];
    char title_id[16];
    char game_version[16];
    uint32_t fields_found;
    int rung1_may_count;
    int identity_system;      /* 1 when identity_source == SYSTEM */
} KbmV52Diag;

void kbm_v52_diag(const KbmV52Input *in, KbmV52Diag *out);

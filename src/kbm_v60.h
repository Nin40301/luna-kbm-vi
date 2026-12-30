/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v60 — profile-key collection (install/model/stack).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable and
 * v52-v59 fed rungs 1-7 with real collectors. One input still
 * blocked the ladder from ever closing: profile_key_complete.
 * kbm_api.c fed kbm_v31_profile_key() four hardcoded empty
 * strings (install/model/kstuff/elfldr), so the key was never
 * complete, the v51 ladder could never reach known_proven /
 * candidate_for_promotion, and the v59 proof bundle could never
 * be ready_for_console_photo — no matter what the console
 * proved. That is compat-matrix gap 3 (profile key without
 * install/model, kstuff/elfldr not_collected).
 *
 * v60 is the missing collector/evaluator for those four parts:
 *   install  derived in the API from the v53 system-identity
 *            source path (internal/external/sandbox/system) plus
 *            the v54 text verdict (readable = _noxo, XO = _xo);
 *   model    bridge probe of candidate sysctl names, classified
 *            strictly (only an explicit base/pro token counts;
 *            a CPU string is recorded raw and refused);
 *   kstuff   bridge process-list probe (presence by comm name)
 *   elfldr   bridge process-list probe (presence by comm name)
 * Presence is not proof: a stack part only counts toward a
 * complete key as name@version#hash (>=8 hex) with OBSERVED or
 * FROZEN provenance. A comm name seen in the process list is
 * recorded as present-but-incomplete (version+hash still
 * missing, named), never upgraded. User claims and inferences
 * are shown but never count. Malformed values refuse by name.
 *
 * Pure C, no allocation, never writes to the game. The bridge
 * supplies the probe snapshot; the API supplies install + combo.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define KBM_V60_BIT_FW      (1u << 0)
#define KBM_V60_BIT_TITLE   (1u << 1)
#define KBM_V60_BIT_VERSION (1u << 2)
#define KBM_V60_BIT_INSTALL (1u << 3)
#define KBM_V60_BIT_MODEL   (1u << 4)
#define KBM_V60_BIT_KSTUFF  (1u << 5)
#define KBM_V60_BIT_ELFLDR  (1u << 6)
#define KBM_V60_BITS_ALL    0x7fu

typedef enum {
    KBM_V60_PROV_NONE = 0,   /* not collected */
    KBM_V60_PROV_USER,       /* user claim: shown, never counts */
    KBM_V60_PROV_INFERRED,   /* inferred: shown, never counts */
    KBM_V60_PROV_OBSERVED,   /* system/process/file observation */
    KBM_V60_PROV_FROZEN      /* frozen into a release after check */
} KbmV60Provenance;

typedef struct {
    char value[64];
    int provenance;          /* KbmV60Provenance */
} KbmV60Part;

typedef struct {
    int collected;           /* a snapshot fed this verdict */
    uint32_t firmware;       /* BCD, 0 = not collected */
    char title_id[16];
    char game_version[16];
    KbmV60Part install;
    KbmV60Part model;
    KbmV60Part kstuff;
    KbmV60Part elfldr;
} KbmV60Input;

typedef struct {
    int collected;
    char verdict[36];        /* not_collected | profile_key_complete |
                                profile_key_incomplete |
                                profile_key_refused_format */
    int complete_for_ladder; /* all 7 parts proven */
    uint32_t proven_mask;
    uint32_t present_mask;   /* any value seen, proven or not */
    uint32_t missing_mask;   /* not proven */
    char install[64];        /* proven value, else "" */
    char model[64];
    char kstuff[64];
    char elfldr[64];
    char install_seen[64];   /* value seen (any provenance) */
    char model_seen[64];
    char kstuff_seen[64];
    char elfldr_seen[64];
    char missing_pt[192];    /* PT-BR, names what is missing */
    uint64_t digest;         /* FNV-1a-64 of proven parts, 0 if none */
} KbmV60Diag;

void kbm_v60_diag_default(KbmV60Diag *out);
void kbm_v60_evaluate(const KbmV60Input *in, KbmV60Diag *out);
const char *kbm_v60_provenance_name(int prov);

/* Install kind from the v53 candidate source index (0 appmeta =
 * location unknown -> "", 1 sandbox, 2 internal, 3/4 external,
 * 5 system) and the v54 text state (0 unknown, 1 readable/noxo,
 * 2 execute-only/xo). Writes "" when the location is unknown:
 * appmeta proves identity, not where the game is installed. */
void kbm_v60_install_from_source(int source_index, int text_state,
                                 char *out, size_t n);

/* Strict model classification of a raw sysctl string: only an
 * explicit base/pro token (case-insensitive, delimiter-bounded)
 * classifies; anything else (CPU names, empty, both tokens)
 * writes "". Never guesses base from silence. */
void kbm_v60_classify_model_raw(const char *raw, char *out, size_t n);

/* Process comm presence matchers (case-insensitive substring).
 * Presence only: version+hash remain to be proven. */
int kbm_v60_comm_is_kstuff(const char *comm);
int kbm_v60_comm_is_elfldr(const char *comm);

/* Bridge probe snapshot: process-list + model sysctl attempts.
 * Candidate sysctl names are hypotheses; which answered (and
 * with what raw value) is exactly what the diag reports. */
typedef struct {
    int collected;
    int rounds;
    int proc_scanned;        /* processes examined, -1 = error */
    char kstuff_comm[32];    /* comm seen, "" = not seen */
    char elfldr_comm[32];
    int sysctl_tried;
    int sysctl_answered;
    char model_sysctl[32];   /* name that classified, "" = none */
    char model_raw[64];      /* first raw answer, sanitized */
    char model_value[16];    /* base|pro, "" = unclassified */
} KbmV60ProbeDiag;

void kbm_v60_probe_default(KbmV60ProbeDiag *out);

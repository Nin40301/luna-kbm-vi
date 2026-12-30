/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v51 — multi-version/multi-firmware promotion ladder.
 *
 * Roadmap v51-v65: profiles are promoted one combo at a time, only
 * with proof. Until v50 the promotion ladder existed only as prose
 * (COMPATIBILIDADE-MATRIZ-ROADMAP-V25.md section 4): nothing in code
 * said which rung a combo was on, what evidence was next, or refused
 * out-of-order evidence (e.g. a signature claimed before identity
 * came from the system, or "same code as another title" treated as
 * proof).
 *
 * v51 makes the ladder executable and fail-closed:
 *   1 identity_system   title+version+firmware from a system source
 *                       (camera_code_match is circular, never counts)
 *   2 aob_one_hit       AOB+mask scan with EXACTLY 1 hit in module
 *                       (0 or >=2 refuses; no "closest match")
 *   3 expected_bytes    expected bytes + neighbouring context match
 *   4 cave_clean        cave/state zeroed or provably ours
 *   5 writable          write proven possible on this FW/install
 *                       (XO retail aborts here, never forced)
 *   6 rollback          kill switch drain->restore->verify rehearsed
 *   7 console_proof     photo/log proof on the exact combo console
 *
 * Rules: rungs are sequential (later evidence never skips a missing
 * earlier rung and is flagged out_of_order), a combo is never
 * auto-promoted at runtime (full ladder on a COMPAT combo yields
 * candidate_for_promotion, still collect-only until a code release
 * adds the row), and write_may_be_gated is 1 only for the already
 * KNOWN exact combo with the full ladder and a complete profile
 * key. Pure C, no allocation, never writes to the game.
 */
#pragma once
#include <stdint.h>
#include "kbm_v31.h"

#define KBM_V51_STEP_IDENTITY   (1u << 0)
#define KBM_V51_STEP_AOB        (1u << 1)
#define KBM_V51_STEP_BYTES      (1u << 2)
#define KBM_V51_STEP_CAVE       (1u << 3)
#define KBM_V51_STEP_WRITABLE   (1u << 4)
#define KBM_V51_STEP_ROLLBACK   (1u << 5)
#define KBM_V51_STEP_PROOF      (1u << 6)
#define KBM_V51_STEPS_ALL       0x7fu
#define KBM_V51_STEP_COUNT      7

/* Identity provenance. Only SYSTEM counts as rung 1. */
typedef enum {
    KBM_V51_IDENTITY_NONE = 0,        /* not collected */
    KBM_V51_IDENTITY_CAMERA_MATCH,    /* inferred from hook bytes: circular */
    KBM_V51_IDENTITY_SYSTEM           /* title/version from system source */
} KbmV51IdentitySource;

typedef struct {
    const char *title_id;      /* ""/NULL = not collected */
    const char *game_version;  /* ""/NULL = not collected */
    uint32_t firmware;         /* BCD, 0 = not collected */
    KbmV51IdentitySource identity_source;
    int aob_hits;              /* -1 unknown, -2 not-unique (0 or >=2
                                  known only as "not 1"), else hit count */
    int expected_bytes_ok;     /* -1 unknown, 0 no, 1 yes (same below) */
    int cave_clean;
    int writable_ok;
    int rollback_rehearsed;
    int console_proof;
    int profile_key_complete;  /* install/model/stack collected (v31) */
} KbmV51Input;

typedef struct {
    KbmV31Class cls;           /* matrix class of the combo (v31) */
    const char *verdict;       /* unknown_combo | refused_collect_only |
                                  compat_collect_only | known_collecting |
                                  candidate_for_promotion | known_proven */
    uint32_t steps_done;       /* bitmask of proven rungs (in order) */
    uint32_t steps_missing;    /* bitmask not yet proven */
    int steps_done_count;      /* sequential rungs proven from rung 1 */
    int next_step;             /* 1..7 first missing rung, 0 = ladder full */
    const char *next_step_name;
    const char *next_step_pt;  /* PT-BR, safe for JSON/UI */
    int out_of_order;          /* later evidence claimed past a gap */
    int collect_only;          /* 1 unless known_proven */
    int write_may_be_gated;    /* 1 only known_proven; v31 gate decides */
} KbmV51Result;

KbmV51Result kbm_v51_evaluate(const KbmV51Input *in);
const char *kbm_v51_step_name(int step); /* 1..7, else "none" */

typedef struct {
    char verdict[28];
    char cls[12];
    uint32_t steps_done, steps_missing;
    int steps_done_count, next_step, out_of_order;
    int collect_only, write_may_be_gated;
    char next_step_name[24];
} KbmV51Diag;

/* NULL input = nothing collected: unknown_combo, rung 1 next. */
void kbm_v51_diag(const KbmV51Input *in, KbmV51Diag *out);

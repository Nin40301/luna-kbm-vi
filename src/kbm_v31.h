/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v31: compatibility matrix Fase 0 (COMPATIBILIDADE-MATRIZ-
 * ROADMAP-V25.md) + action-inventory coverage accounting.
 *
 * Real improvement over v25/v30 classification:
 *  - Full 3 titles x 5 game versions matrix as data. A real combo
 *    (e.g. PPSA29660, PPSA01547 on an old version) no longer falls
 *    into a wrong "unknown_title" bucket: every named combo has an
 *    explicit class and reason.
 *  - Firmware is a DISCRETE list, not a range. The v25 range
 *    0x1400-0x1442 would have accepted a firmware that does not
 *    exist in the list (e.g. 14.30); v31 refuses unlisted firmware.
 *  - KNOWN means proven on Miguel's console: exactly PPSA38500
 *    01.002.001 on FW 14.23. The same title+version on another
 *    listed firmware is COMPAT (collect only), not "known".
 *  - Profile key carries installation/model/stack; unknown parts
 *    render "?" and key_complete stays 0, so a partial identity
 *    can never look proven (stack_ok can never be honest without
 *    collected kstuff/elfldr version+hash).
 *
 * This module is pure and host-tested. It never writes to the game
 * and never loosens the v25 gate: compat/refused/unknown are
 * collect-only, unknown never writes, and no combo outside the
 * single proven one is described as supported.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    KBM_V31_CLASS_UNKNOWN = 0, /* unlisted title/version: never writes */
    KBM_V31_CLASS_REFUSED,     /* named combo, refused: collect only */
    KBM_V31_CLASS_COMPAT,      /* collect; experimental strict gate only */
    KBM_V31_CLASS_KNOWN        /* proven combo exact: 38500/01.002.001/14.23 */
} KbmV31Class;

typedef struct {
    const char *title_id;     /* PPSA38500 / PPSA01547 / PPSA29660 */
    const char *game_version; /* 01.002.000 .. 01.003.001 */
    KbmV31Class base_class;   /* class before firmware is considered */
    const char *note_pt;
} KbmV31MatrixRow;

const KbmV31MatrixRow *kbm_v31_matrix(size_t *count);

/* Discrete firmware list (BCD: 14.23 = 0x1423). Returns 1 when the
 * firmware is a listed 14.xx stack target, 0 otherwise (including
 * in-range-but-unlisted values such as 0x1430 and 0 = not collected).
 * Firmwares <= 13.60 use the classic TF kstuff path: they are a
 * different stack, reported by kbm_v31_fw_stack(), never "listed". */
int kbm_v31_fw_listed(uint32_t firmware);
const char *kbm_v31_fw_stack(uint32_t firmware); /* "14xx_no_tf" |
    "classic_tf_le_13_60" | "unlisted" | "not_collected" */

typedef struct {
    KbmV31Class cls;
    const KbmV31MatrixRow *row; /* matched matrix row or NULL */
    const char *reason;         /* machine code */
    const char *reason_pt;      /* PT-BR, safe for JSON/UI */
    int collect_only;           /* 1 unless exact proven combo */
    int write_may_be_gated;     /* 1 only for exact proven combo; the
                                   v25 gate still decides activation */
} KbmV31Classification;

/* title_id/game_version "" or NULL = not collected yet. firmware 0 =
 * not collected. Classification never upgrades on missing data. */
KbmV31Classification kbm_v31_classify(const char *title_id,
                                      const char *game_version,
                                      uint32_t firmware);
const char *kbm_v31_class_name(KbmV31Class cls);

/* Full profile identity: fw|title|version|install|model|kstuff|elfldr.
 * Empty/NULL parts render "?" and *complete (when non-NULL) is 1 only
 * when every part was collected. Returns length or -1. */
int kbm_v31_profile_key(char *buf, size_t n, uint32_t firmware,
                        const char *title_id, const char *game_version,
                        const char *install_kind, const char *model,
                        const char *kstuff, const char *elfldr,
                        int *complete);

/* ---- action-inventory coverage accounting (v31) ---------------------
 * Counts how the action-first table (kbm_v24) covers contexts, so
 * "nenhuma tecla faltando" is measured, not asserted. A context is
 * thin when it has fewer than KBM_V31_THIN_CONTEXT_MIN actions: those
 * are declared gaps (swim/parachute have no context at all yet and
 * are reported by name), never silently complete. */
#define KBM_V31_THIN_CONTEXT_MIN 5
typedef struct {
    size_t total_actions;
    size_t contexts_present;
    size_t thin_contexts;     /* present but < MIN actions */
    size_t ambiguous_prompts; /* ctx+prompt with >1 distinct pc_key */
} KbmV31Coverage;
KbmV31Coverage kbm_v31_action_coverage(void);
/* PT-BR one-liner naming the declared missing contexts. */
const char *kbm_v31_missing_contexts_pt(void);

/* ---- authoritative write decision (v31) ------------------------------
 * Single owner of write_allowed for prompt icons. The v25 gate and
 * kbm_prompt_icons_decide are legacy display; they must not authorize
 * a write on their own (two parallel gates was a Fase-0 gap).
 * COMPAT/REFUSED/UNKNOWN never write, even with experimental ack and
 * every evidence = 1: compat is collect-only, full stop. KNOWN writes
 * only with a complete profile key (install/model/stack collected)
 * and every evidence proven; renderer missing = armed, no write. */
typedef struct {
    int toggle_on;
    int experimental_ack;   /* accepted for compat, ignored for write */
    int prompt_signal_ok;   /* -1 unknown, 0 no, 1 yes */
    int signature_unique;
    int expected_bytes_ok;
    int writable_ok;
    int backup_verified;
    int kill_switch_ready;
    int renderer_ready;
} KbmV31GateInput;
typedef struct {
    const char *state;      /* off|collect|armed|active */
    int write_allowed;
    int collect_only;
    const char *reason;
    const char *missing_pt;
} KbmV31Decision;
KbmV31Decision kbm_v31_decide(const KbmV31Classification *cls,
                              int profile_key_complete,
                              const KbmV31GateInput *in);

/* ---- process selection for read-only collection ----------------------
 * Hook mode accepts only the proven title (unchanged behaviour).
 * Collect mode accepts any GTA VI family title; more than one family
 * process is ambiguous and selects none (refuse, never guess). */
int kbm_v31_is_family_title(const char *title_id);
typedef struct { int pid; const char *title_id; } KbmV31Candidate;
/* mode_collect=0 hook, 1 collect. Returns pid or -1. */
int kbm_v31_select_candidate(const KbmV31Candidate *cands, size_t n,
                             int mode_collect);

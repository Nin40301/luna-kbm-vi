/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v63 — combo-change guard (no proof carry-over).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51-v62 built the promotion ladder, its
 * collectors, the proof bundle, the frozen-proof registry and
 * the freeze-readiness check. What was still missing was the
 * guard for the day something changes under a proven combo:
 * GTA updates to a new version, the firmware moves, a
 * different title/edition launches, the install moves to
 * external storage, or kstuff/elfldr change. Nothing compared
 * the live combo against the combo the evidence was collected
 * under, so stale proof could silently be read as if it still
 * described the console in front of the player.
 *
 * v63 is that comparison. It takes two snapshots (baseline =
 * first combo collected this boot, current = live combo) and
 * answers: same combo, or what changed, named in PT-BR, and
 * whether proof collected under the baseline may carry over.
 *
 * Honesty rules, same as every rung before it:
 *   - Carry-over is allowed ONLY when every core field
 *     (firmware, title, game version) is known on both sides
 *     and identical, and no other known field changed.
 *   - A field unknown on either side is unknown, never
 *     "changed" and never "same": it blocks carry-over for
 *     the core, and is named as unknown for the rest.
 *   - Any known change means collect-only for the new combo:
 *     proof does not transfer, the ladder restarts for that
 *     combo, and the baseline is NOT silently replaced
 *     (that would erase the evidence of the change). Only an
 *     explicit acknowledgement adopts the new baseline, and
 *     even then carry-over stays 0 — proofs restart.
 *   - Direction (upgrade/downgrade) is reported for firmware
 *     and game version when both parse; unparseable is
 *     "unknown direction", never guessed.
 *   - A change is not a failure and not known-no: the new
 *     combo is simply unproven until collected combo by combo.
 *
 * Pure C, no allocation, never writes to the game.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define KBM_V63_BIT_FIRMWARE (1u << 0)
#define KBM_V63_BIT_TITLE    (1u << 1)
#define KBM_V63_BIT_GAMEVER  (1u << 2)
#define KBM_V63_BIT_INSTALL  (1u << 3)
#define KBM_V63_BIT_MODEL    (1u << 4)
#define KBM_V63_BIT_KSTUFF   (1u << 5)
#define KBM_V63_BIT_ELFLDR   (1u << 6)
#define KBM_V63_BIT_CONTEXT  (1u << 7)
#define KBM_V63_BITS_ALL     0xffu
#define KBM_V63_BITS_CORE    0x07u /* firmware|title|gamever */

typedef struct {
    int collected;        /* a live snapshot fed this side */
    uint32_t firmware;    /* BCD, 0 = unknown */
    char title_id[16];    /* "" = unknown */
    char game_version[16];/* "" = unknown */
    char install[64];     /* proven install, "" = unknown */
    char model[64];       /* proven model, "" = unknown */
    char kstuff[64];      /* proven name@version#hash or "" */
    char elfldr[64];
    uint64_t context_hash;/* v55 site context, 0 = unknown */
} KbmV63Snapshot;

typedef struct {
    KbmV63Snapshot baseline; /* first combo collected this boot */
    KbmV63Snapshot current;  /* live combo */
    /* Explicit human acknowledgement of a change. Runtime
     * passes 0: the baseline is never adopted silently. */
    int ack_change;
} KbmV63Input;

typedef struct {
    int collected;
    char verdict[36]; /* not_collected | no_baseline |
                         combo_same | combo_changed_collect_only |
                         combo_change_acknowledged */
    uint32_t changed_mask; /* KBM_V63_BIT_* known to differ */
    uint32_t unknown_mask; /* KBM_V63_BIT_* unknown on a side */
    int proof_carryover_allowed; /* 1 only combo_same, core known */
    int collect_only;            /* 1 unless carry-over allowed
                                    with a baseline present */
    int should_adopt_baseline;   /* first snapshot, or acked change */
    char game_direction[16];     /* upgrade|downgrade|same|unknown */
    char firmware_direction[16]; /* upgrade|downgrade|same|unknown */
    char changed_pt[256];        /* PT-BR, names every change */
    char next_action_pt[160];    /* PT-BR, the single next step */
    uint64_t current_digest;     /* FNV-1a-64 of current combo,
                                    0 when not collected;
                                    non-cryptographic */
} KbmV63Diag;

void kbm_v63_evaluate(const KbmV63Input *in, KbmV63Diag *out);

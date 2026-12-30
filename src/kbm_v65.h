/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v65 — human acknowledgement + corrupt-baseline
 * quarantine: closing the v51-v65 multi-version band.
 *
 * v63/v64 deliberately never adopt a changed combo silently
 * and never overwrite a corrupt/unreadable baseline record.
 * But until v65 the runtime had NO human path at all: ack was
 * hardcoded 0, so a legitimate change (GTA updated, firmware
 * moved, install moved) left the guard in collect-only
 * forever, and a corrupt record was a dead end that only
 * deleting files by hand could clear. A fail-closed guard
 * with no explicit human exit is not finished multi-version
 * support; it is a trap.
 *
 * v65 is that exit, bound to the exact state the human saw:
 *   - When a known change is pending, the diag issues a short
 *     code derived from baseline seq+checksum, the changed
 *     mask and the current combo digest. The token-gated
 *     /api/combo_ack endpoint accepts action+code; the pending
 *     request is one-shot and only applies if, at consumption
 *     time, the state still matches the code. If anything
 *     moved in between, the ack is refused by name and the
 *     baseline is untouched — the human re-reads and re-acks
 *     the change that is actually in front of them.
 *   - Ack requires a known change AND a core-complete current
 *     combo: adopting a half-known combo as the new reference
 *     would poison every later boot (the v64 encode would
 *     refuse to save it anyway). Ack never carries proof
 *     over: the ladder restarts for the new combo (v63 rule).
 *   - A corrupt/too-big/unreadable record can be quarantined
 *     by the same code-bound path: the bridge renames it
 *     aside (evidence preserved, never deleted, never
 *     overwritten), and only then may the current combo be
 *     adopted as a fresh reference. The code binds the load
 *     status and a fingerprint of the refused record, so a
 *     different record than the one shown is never moved.
 *
 * The code is FNV-1a-64, non-cryptographic: it binds the
 * request to the displayed state; authentication is the
 * session token on the endpoint, as with every mutating API.
 * Pure C, no allocation, never writes to the game.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v64.h"

typedef enum {
    KBM_V65_ACTION_NONE = 0,
    KBM_V65_ACTION_ACK_CHANGE = 1,
    KBM_V65_ACTION_QUARANTINE = 2
} KbmV65Action;

typedef struct {
    int collected;            /* live combo snapshot present */
    int load_status;          /* KbmV64LoadStatus */
    int baseline_present;
    uint32_t baseline_seq;
    uint64_t baseline_checksum;
    uint64_t record_fingerprint; /* refused record bytes/reason */
    uint32_t changed_mask;    /* v63 guard, ack=0 evaluation */
    uint64_t current_digest;  /* v63 current combo digest */
    int current_core_complete;
    int pending_action;       /* KbmV65Action, one-shot */
    char pending_code[16];    /* code the human confirmed */
} KbmV65Input;

typedef struct {
    int collected;
    char verdict[44]; /* not_collected | ack_not_needed |
                         ack_ready | ack_applied |
                         ack_refused_stale_code |
                         ack_refused_no_change |
                         ack_refused_incomplete_core |
                         quarantine_ready | quarantine_applied |
                         quarantine_refused_stale_code |
                         quarantine_refused_not_corrupt */
    int ack_ready;            /* a change awaits human ack */
    int quarantine_ready;     /* a refused record awaits human */
    int ack_may_apply;        /* pending ack matched: caller
                                 re-evaluates v64 with ack=1 */
    int quarantine_may_apply; /* pending quarantine matched:
                                 caller renames record aside */
    char code[16];            /* code for the ready action,
                                 "" when nothing is ready */
    char next_action_pt[224];
} KbmV65Diag;

void kbm_v65_evaluate(const KbmV65Input *in, KbmV65Diag *out);

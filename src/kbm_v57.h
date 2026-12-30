/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v57 — writable proof (ladder rung 5).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable, v52/v53
 * proved+collected rung 1 (system identity), v54 rung 2 (AOB
 * exactly-1-hit), v55 rung 3 (site context), v56 rung 4 (cave/state
 * clean). Rung 5 is "write proven on this firmware/installation".
 * Until v56 nothing fed it: the ladder input was
 * v51in.writable_ok, hardcoded -1, even though the camera-hook
 * installer (try_hook_locked in kbm_gta6.c) already writes the
 * state, the cave and the jump and read-backs the cave and jump on
 * the one proven combo. That evidence was thrown away.
 *
 * v57 journals exactly that existing install sequence — it adds
 * NO new write to the game. The one behaviour change is a state
 * read-back after the state+cave writes (magic + sane enabled),
 * closing the only write in the sequence that was never verified.
 *
 * Rung 5 counts only for a FRESH install in this exact process:
 * pre-reads ok, cave/state clean before (zero or provably ours),
 * state write + read-back, cave write + read-back, jump write +
 * read-back, state physical address resolved, and pid/base/CR3
 * identity stable from first read to last read-back. Finding our
 * jump+cave already installed ("found ours") proves somebody wrote
 * them earlier in this process; the state/cave are still rewritten
 * and read back fresh, but the site jump was not written by this
 * run, so it is partial_write_proven and never counts rung 5.
 * A candidate probe on an unproven combo can never count and can
 * never become known-no either: a failed write at an unproven RVA
 * says nothing about the real site. Blocked-by-foreign-patch means
 * no write was attempted: writable stays unknown. A write or
 * read-back failure under proven provenance (the known layout,
 * identity stable) is known-no. If another patch overwrites the
 * cave after a proven install, the proof is invalidated
 * (overwritten_after_proof, known-no) instead of coasting.
 *
 * Pure C, no allocation, never writes to the game. The bridge
 * (kbm_gta6.c) supplies the journal from the real installer.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    KBM_V57_PROV_NONE = 0,
    KBM_V57_PROV_CANDIDATE,  /* unproven combo/RVA: never counts */
    KBM_V57_PROV_FRESH,      /* we wrote the jump in this run */
    KBM_V57_PROV_FOUND_OURS  /* jump+cave already ours on entry */
} KbmV57Provenance;

typedef enum {
    KBM_V57_STAGE_NONE = 0,
    KBM_V57_STAGE_PRE_READ,
    KBM_V57_STAGE_FOREIGN,       /* cave/state foreign: no write tried */
    KBM_V57_STAGE_JUMP_WITHOUT_CAVE,
    KBM_V57_STAGE_STATE_WRITE,
    KBM_V57_STAGE_CAVE_WRITE,
    KBM_V57_STAGE_CAVE_READBACK,
    KBM_V57_STAGE_STATE_READBACK,
    KBM_V57_STAGE_JUMP_WRITE,
    KBM_V57_STAGE_JUMP_READBACK,
    KBM_V57_STAGE_STATE_PA,
    KBM_V57_STAGE_IDENTITY,
    KBM_V57_STAGE_OVERWRITTEN    /* cave overwritten after install */
} KbmV57Stage;

typedef struct {
    int collected;       /* an installer round fed this verdict */
    int identity_ok;     /* pid/base/CR3 stable start -> end */
    KbmV57Provenance provenance;
    /* Stage results: 1 ok, 0 failed, -1 not attempted/unknown. */
    int pre_read_ok;
    int clean_before_ok; /* cave+state zero or provably ours */
    int state_write_ok;
    int state_readback_ok;
    int cave_write_ok;
    int cave_readback_ok;
    int jump_write_ok;   /* -1 when found ours (not written now) */
    int jump_readback_ok;
    int state_pa_ok;
    KbmV57Stage failure_stage; /* first failing stage, NONE if ok */
    int overwritten_after;     /* cave overwritten post-install */
    unsigned attempts;         /* installer rounds this process */
    unsigned successes;        /* rounds reaching ATTACHED */
    int pid;                   /* process the journal belongs to */
    char title_id[16];
} KbmV57Input;

typedef struct {
    int collected;
    int running;         /* always 0: journal, not a worker */
    char verdict[36];    /* see kbm_v57_evaluate */
    int rung5_may_count;
    int writable_for_ladder; /* 1 yes / 0 known no / -1 unknown */
    int provenance;      /* KbmV57Provenance */
    int failure_stage;   /* KbmV57Stage */
    int pre_read_ok, clean_before_ok;
    int state_write_ok, state_readback_ok;
    int cave_write_ok, cave_readback_ok;
    int jump_write_ok, jump_readback_ok;
    int state_pa_ok;
    unsigned attempts, successes;
    int pid;
    char title_id[16];
} KbmV57Diag;

void kbm_v57_diag_default(KbmV57Diag *out);
void kbm_v57_evaluate(const KbmV57Input *in, KbmV57Diag *out);
const char *kbm_v57_provenance_name(int prov);
const char *kbm_v57_stage_name(int stage);

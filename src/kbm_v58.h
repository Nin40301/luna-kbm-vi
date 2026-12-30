/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v58 — rollback rehearsed (ladder rung 6).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable, v52/v53
 * rung 1 (system identity), v54 rung 2 (AOB 1 hit), v55 rung 3
 * (site context), v56 rung 4 (cave/state clean), v57 rung 5
 * (write proven). Rung 6 is "rollback rehearsed: kill switch
 * drain->restore->verify". Until v57 nothing fed it: the ladder
 * input was v51in.rollback_rehearsed, hardcoded -1, and the only
 * rollback that existed was enabled=0 (the cave stays installed
 * and runs the game's own instructions) plus a PKG file preserved
 * on the VM — neither proves the original bytes can be put back
 * on this firmware/installation and verified.
 *
 * v58 rehearses the real rollback once per game process, only on
 * the one proven combo where the camera hook already installs,
 * and only while raw aim is still off (enabled==0, hook live):
 *   drain    enabled=0 written + read back, frame_hits keep
 *            advancing (threads pass the cave in sync-only mode)
 *   restore  original 13 bytes written back over our jump +
 *            read back byte for byte
 *   quiet    frame_hits stop advancing while the game clock
 *            (camtime) keeps advancing: the site no longer
 *            reaches our cave, and the game is provably alive
 *   reinstall our jump written again + read back, frame_hits
 *            advance again, enabled still 0
 * The rehearsal is staged across gta6_poll ticks (no sleeping
 * under the lock, raw enable is refused while it runs) and ends
 * exactly where it started: hook installed, enabled=0. It adds
 * no write to any other combo and no new site: restore/reinstall
 * touch only the already-proven hook site, with the same
 * identity checks as the installer.
 *
 * Rung 6 counts only for a complete rehearsal in this exact
 * process (fresh install or found-ours: rollback is proven by
 * doing it now, either way). A candidate probe on an unproven
 * combo can never count and never becomes known-no. Drain or
 * resume timeouts (menu, loading, no frames) and aborts before
 * the restore are unknown, never known-no: nothing was proven
 * either way. A restore/reinstall write or read-back failure,
 * or frame_hits advancing after the original bytes are back
 * (restore did not take effect), under proven provenance with
 * stable identity is known-no. Identity drift annuls the round.
 * An incomplete journal never counts.
 *
 * Pure C, no allocation, never writes to the game. The bridge
 * (kbm_gta6.c) supplies the journal from the staged rehearsal.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    KBM_V58_PROV_NONE = 0,
    KBM_V58_PROV_CANDIDATE,  /* unproven combo/RVA: never counts */
    KBM_V58_PROV_FRESH,      /* we wrote the jump in this run */
    KBM_V58_PROV_FOUND_OURS  /* jump+cave already ours on entry */
} KbmV58Provenance;

typedef enum {
    KBM_V58_STAGE_NONE = 0,
    KBM_V58_STAGE_PRECHECK,       /* foreign/not ours: no rehearsal */
    KBM_V58_STAGE_DRAIN,          /* no frames: unknown, not no */
    KBM_V58_STAGE_RESTORE_WRITE,
    KBM_V58_STAGE_RESTORE_READBACK,
    KBM_V58_STAGE_QUIET_HITS,     /* hits advanced on original bytes */
    KBM_V58_STAGE_QUIET_NO_TIME,  /* game clock frozen: unknown */
    KBM_V58_STAGE_REINSTALL_WRITE,
    KBM_V58_STAGE_REINSTALL_READBACK,
    KBM_V58_STAGE_RESUME,         /* no hits after reinstall: unknown */
    KBM_V58_STAGE_ABORTED,        /* stopped before restore: unknown */
    KBM_V58_STAGE_IDENTITY        /* pid/base/CR3 drift: annulled */
} KbmV58Stage;

typedef struct {
    int collected;       /* a rehearsal round fed this verdict */
    int identity_ok;     /* pid/base/CR3 stable start -> end */
    KbmV58Provenance provenance;
    /* Stage results: 1 ok, 0 failed, -1 not attempted/unknown. */
    int drain_ok;        /* enabled=0 read back + hits advanced */
    int restore_write_ok;
    int restore_readback_ok;
    int quiet_ok;        /* hits frozen + camtime advanced */
    int reinstall_write_ok;
    int reinstall_readback_ok;
    int resume_ok;       /* hits advanced again after reinstall */
    int enabled_off_ok;  /* enabled still 0 at the end */
    KbmV58Stage failure_stage; /* first failing stage, NONE if ok */
    unsigned attempts;   /* rehearsal rounds this process */
    unsigned successes;  /* rounds fully rehearsed */
    int pid;             /* process the journal belongs to */
    char title_id[16];
} KbmV58Input;

typedef struct {
    int collected;
    int running;         /* staged rehearsal in progress (bridge) */
    char verdict[36];    /* see kbm_v58_evaluate */
    int rung6_may_count;
    int rollback_for_ladder; /* 1 yes / 0 known no / -1 unknown */
    int provenance;      /* KbmV58Provenance */
    int failure_stage;   /* KbmV58Stage */
    int drain_ok, restore_write_ok, restore_readback_ok, quiet_ok;
    int reinstall_write_ok, reinstall_readback_ok, resume_ok;
    int enabled_off_ok;
    unsigned attempts, successes;
    int pid;
    char title_id[16];
} KbmV58Diag;

void kbm_v58_diag_default(KbmV58Diag *out);
void kbm_v58_evaluate(const KbmV58Input *in, KbmV58Diag *out);
const char *kbm_v58_provenance_name(int prov);
const char *kbm_v58_stage_name(int stage);

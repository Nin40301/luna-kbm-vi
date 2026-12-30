/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v56 — cave/state cleanliness (ladder rung 4).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable, v52/v53
 * proved+collected rung 1 (system identity), v54 collected rung 2
 * (AOB exactly-1-hit), v55 collected rung 3 (site context). Rung 4
 * is "cave/state zeroed or provably ours". Until v55 nothing fed
 * it: the ladder input was v51in.cave_clean, hardcoded -1, even
 * though the hook installer already refuses foreign cave/state
 * bytes on the one proven combo.
 *
 * What is actually known today (kbm_gta6.c constants, nothing
 * invented): for PPSA38500 v01.002.001 the 194-byte code cave at
 * CAVE_RVA, the 64-byte RawAimState at STATE_RVA (magic 'RAW6')
 * and the hook site at HOOK_RVA. On any other combo those RVAs
 * are only a candidate probe: whatever sits there is classified
 * and hashed for evidence, but it can never count rung 4, because
 * the candidate location itself is unproven for that combo.
 *
 * Rung 4 counts only with proven candidate provenance:
 *   - SITE_RVA_MATCH: complete v54 scan, unique orig/jump site at
 *     exactly the known HOOK_RVA on PPSA38500 (same layout), or
 *   - INSTALLED_BY_US: our hook is verified live in this exact
 *     process (try_hook_locked wrote/read-back the cave or found
 *     it exact; the 1 s cave-overwrite check keeps it honest).
 * And only when the cave is all-zero or byte-exact ours, the state
 * is all-zero or provably ours (magic + sane fields), and the
 * site agrees (our jump with a zero cave is inconsistent, never
 * clean). Foreign cave bytes (another patch, e.g. VI-Patch "No
 * clothing"), foreign/corrupt state = known-no (0) under proven
 * provenance. XO/unreadable cave or state, identity drift and
 * collector failure stay unknown (-1): the guarded reader is
 * never pointed at XO/DEVICE to force a verdict. The one
 * exception is INSTALLED_BY_US with an unreadable cave: the
 * install-time write+read-back plus the live overwrite check are
 * the proof, and a readable-but-foreign cave still overrides it.
 *
 * Pure C, no allocation, never writes to the game. The bridge
 * worker (kbm_gta6.c) supplies the guarded reads.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v55.h" /* KbmV55SiteKind */

#define KBM_V56_CAVE_LEN 194
#define KBM_V56_STATE_LEN 64
#define KBM_V56_RAW_MAGIC 0x52415736u /* 'RAW6' */

typedef enum {
    KBM_V56_PROV_NONE = 0,
    KBM_V56_PROV_CANDIDATE,      /* probe RVA only: never counts */
    KBM_V56_PROV_SITE_RVA_MATCH, /* unique site at known HOOK_RVA */
    KBM_V56_PROV_INSTALLED       /* our verified hook in this pid */
} KbmV56Provenance;

typedef enum {
    KBM_V56_CLASS_UNKNOWN = 0, /* not read / unreadable */
    KBM_V56_CLASS_ZERO,
    KBM_V56_CLASS_OURS,
    KBM_V56_CLASS_FOREIGN,     /* nonzero, not ours */
    KBM_V56_CLASS_CORRUPT      /* state: our magic, insane fields */
} KbmV56Class;

typedef struct {
    int collected;       /* a collector round fed this verdict */
    int collector_ok;    /* vmmap classification succeeded */
    int identity_ok;     /* pid/title/base/CR3 stable throughout */
    KbmV56Provenance provenance;
    KbmV55SiteKind site_kind; /* unique site kind from v54 */
    uint64_t cave_rva, state_rva;
    /* Guarded reads. read_ok=0 + xo=1: not in readable ranges
     * (execute-only/gap/DEVICE: refused, never DMAP-forced).
     * read_ok=0 + xo=0: the read itself failed. */
    const uint8_t *cave;         /* KBM_V56_CAVE_LEN bytes */
    const uint8_t *expected_cave;/* our cave bytes, NULL = unknown */
    int cave_read_ok, cave_xo;
    const uint8_t *state;        /* KBM_V56_STATE_LEN bytes */
    int state_read_ok, state_xo;
    char title_id[16];
} KbmV56Input;

typedef struct {
    int collected;
    int running;
    char verdict[32];    /* see kbm_v56_evaluate */
    int rung4_may_count;
    int cave_clean_for_ladder; /* 1 yes / 0 known no / -1 unknown */
    int provenance;      /* KbmV56Provenance */
    int cave_class;      /* KbmV56Class */
    int state_class;     /* KbmV56Class */
    uint64_t cave_rva, state_rva;
    size_t cave_nonzero, state_nonzero;
    int cave_mismatch_index; /* vs expected cave, -1 none/unknown */
    int state_magic_ok;      /* -1 unknown, 0 no, 1 yes */
    int state_enabled;       /* -1 unknown, else raw enabled field */
    uint64_t cave_hash;      /* FNV-1a-64, 0 = not read */
    uint64_t state_hash;
    char title_id[16];
} KbmV56Diag;

void kbm_v56_diag_default(KbmV56Diag *out);
void kbm_v56_evaluate(const KbmV56Input *in, KbmV56Diag *out);
const char *kbm_v56_provenance_name(int prov);
const char *kbm_v56_class_name(int cls);

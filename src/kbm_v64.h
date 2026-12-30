/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v64 — persistent combo baseline across boots.
 *
 * v63 compared the live combo with the first combo collected
 * in the same boot. That guard forgot everything at reboot:
 * if GTA, firmware, install or stack changed while the console
 * was off, the first snapshot of the new boot silently became
 * the new reference and the change was never named.
 *
 * v64 persists that reference. The bridge stores one small
 * text record in the LUNA config directory (atomic tmp+rename
 * in the bridge; this module is the strict codec + decision):
 *   - first core-complete combo (firmware+title+game version
 *     known) is adopted and saved;
 *   - later boots load it BEFORE adopting anything, so a
 *     change made while powered off is detected by the v63
 *     guard exactly like a change inside one boot;
 *   - a changed combo is never saved over the baseline
 *     silently (ack stays 0 in runtime, as in v63);
 *   - a corrupt/unreadable record is never overwritten and
 *     never treated as "no baseline": collect-only, named,
 *     until a human looks at it. Erasing it automatically
 *     would erase the evidence of the change/corruption;
 *   - an incomplete-core snapshot is never adopted/persisted:
 *     waiting for identity beats freezing a half-known combo
 *     as the reference for every later boot.
 *
 * The record checksum is FNV-1a-64, non-cryptographic: it
 * detects truncation/corruption, it does not authenticate.
 * Pure C, no allocation, never writes to the game.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v63.h"

#define KBM_V64_FORMAT_VERSION 1
#define KBM_V64_RECORD_MAX 1024

/* Load outcome supplied by the bridge file reader. */
typedef enum {
    KBM_V64_LOAD_NOT_TRIED = 0,
    KBM_V64_LOAD_NO_PROVIDER, /* host/no store: memory only */
    KBM_V64_LOAD_NOT_FOUND,   /* first run: no record yet */
    KBM_V64_LOAD_LOADED,      /* record decoded+verified */
    KBM_V64_LOAD_CORRUPT,     /* present but refused by codec */
    KBM_V64_LOAD_IO_ERROR,    /* present/unreadable or denied */
    KBM_V64_LOAD_TOO_BIG      /* present but over record cap */
} KbmV64LoadStatus;

typedef struct {
    KbmV63Snapshot snapshot; /* collected=1, core complete */
    uint32_t seq;            /* 1 for first, +1 per acked adopt */
    uint64_t checksum;       /* FNV-1a-64 of canonical payload */
} KbmV64Record;

typedef struct {
    int load_status;         /* KbmV64LoadStatus */
    int baseline_present;    /* loaded or adopted earlier */
    int baseline_from_disk;  /* 1 loaded, 0 adopted this boot */
    KbmV63Snapshot baseline;
    uint32_t baseline_seq;
    KbmV63Snapshot current;
    int ack_change;          /* runtime passes 0, as in v63 */
    int baseline_persisted;  /* adopted baseline reached disk */
    int save_failed;         /* previous save attempt failed */
} KbmV64Input;

typedef struct {
    int collected;
    char verdict[40]; /* not_collected | baseline_waiting_core |
                         baseline_adopted_persist |
                         baseline_adopted_memory_only |
                         baseline_loaded_same |
                         baseline_loaded_changed |
                         baseline_waiting_current_core |
                         baseline_corrupt_collect_only |
                         baseline_unreadable_collect_only |
                         combo_same | combo_changed_collect_only |
                         combo_change_acknowledged */
    int baseline_present;
    int baseline_from_disk;
    int should_adopt_baseline;
    int should_save_baseline; /* adopt + store available */
    int persisted;            /* baseline is on disk (loaded or
                                 saved by caller after adopt) */
    uint32_t baseline_seq;
    uint64_t baseline_checksum;
    KbmV63Diag guard;         /* v63 comparison, when applicable */
    char next_action_pt[192];
} KbmV64Diag;

/* 1 when firmware+title+game version are all known. */
int kbm_v64_core_complete(const KbmV63Snapshot *s);

/* Encode one record. Returns length (>0) or -1 when the
 * snapshot is not core-complete, a field is malformed, or the
 * buffer is too small. Output is NUL-terminated text. */
int kbm_v64_encode(const KbmV63Snapshot *s, uint32_t seq,
                   char *out, size_t cap);

/* Strict decode: exact header/keys/order, bounded fields,
 * core complete, checksum verified, no trailing junk.
 * Returns 0 ok, -1 refused (reason named when buf given). */
int kbm_v64_decode(const char *text, size_t len,
                   KbmV64Record *out, char *reason, size_t reason_cap);

const char *kbm_v64_load_status_name(int status);
void kbm_v64_evaluate(const KbmV64Input *in, KbmV64Diag *out);

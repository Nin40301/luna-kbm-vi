/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v54 — AOB signature collector (ladder rung 2).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable, v52
 * validated rung 1 (system identity), v53 wired the collector that
 * feeds it. Rung 2 is an AOB+mask scan with EXACTLY 1 hit in the
 * module. Until v53 nothing collected it: the ladder input was
 * ev.signature_unique, hardcoded -1, so rung 2 could never be
 * proven or honestly refused on a new combo.
 *
 * v54 is the collector for the one signature we actually know:
 * the 13 original bytes at the camLookAroundHelper::Update hook
 * site (soldsawn's reverse engineering, already in kbm_gta6.c).
 * On another game version that site moves; finding it by signature
 * instead of fixed RVA is exactly the multi-version step. The
 * scanner is streaming (chunk overlap handled, hits split across
 * chunk/range boundaries inside one contiguous range are found,
 * hits never span a range gap), counts original-byte hits and
 * our-own-jump hits separately, and only a COMPLETE scan of every
 * readable executable range may count rung 2:
 *   - text execute-only (prot=4) = xo_no_aob, hits unknown, the
 *     DMAP reader is never pointed at XO pages to force it;
 *   - truncated / read error / identity drift = incomplete, hits
 *     are a lower bound, never uniqueness proof;
 *   - our jump found once with zero originals = hooked_site_found:
 *     it proves our hook is in this process, NOT rung 2 for a new
 *     combo (the original bytes are gone under the jump);
 *   - 0 or >=2 originals in a complete scan = honest refusal.
 *
 * Pure C, no allocation, never writes to the game. The bridge
 * worker (kbm_gta6.c) supplies classified ranges + guarded reads.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define KBM_V54_SIG_LEN 13
/* Original hook-site bytes, PPSA38500 v01.002.001 (kbm_gta6.c). */
extern const uint8_t KBM_V54_SIG_ORIG[KBM_V54_SIG_LEN];

typedef struct {
    uint8_t jump[KBM_V54_SIG_LEN]; /* our jump bytes, 0 = not given */
    int have_jump;
    uint8_t tail[KBM_V54_SIG_LEN - 1]; /* overlap of current range */
    size_t tail_len;
    uint64_t tail_addr;    /* VA of tail[0] */
    uint64_t range_end;    /* expected next VA, 0 = no open range */
    uint64_t bytes_scanned;
    uint32_t ranges_scanned;
    int orig_hits;
    int jump_hits;
    uint64_t orig_first_rva, orig_second_rva;
    uint64_t jump_first_rva;
    uint64_t base;
} KbmV54Scanner;

void kbm_v54_scanner_init(KbmV54Scanner *s, uint64_t base,
                          const uint8_t *jump /* NULL = none */);
/* Feed one chunk of a contiguous range. A chunk whose addr does
 * not continue the open range starts a new range (overlap reset:
 * a signature never spans a gap). */
void kbm_v54_scanner_feed(KbmV54Scanner *s, uint64_t addr,
                          const uint8_t *buf, size_t len);

typedef struct {
    int collected;         /* a scan round finished for this title */
    int running;
    int complete;          /* every text range readable + scanned */
    int identity_ok;       /* pid/title/base/CR3 stable all scan */
    int truncated;         /* byte/time cap hit */
    uint32_t read_errors;
    uint64_t text_bytes;        /* executable ranges in module */
    uint64_t text_readable;     /* ... of those, readable */
    uint64_t text_xo;           /* ... execute-only / unreadable */
    uint64_t bytes_scanned;
    uint32_t ranges_scanned;
    int orig_hits;         /* -1 unknown (not collected) */
    int jump_hits;
    uint64_t orig_first_rva, orig_second_rva, jump_first_rva;
    char title_id[16];
    char verdict[28];      /* see kbm_v54_finish */
    int rung2_may_count;
    int aob_hits_for_ladder; /* 1 / -2 known not-1 / -1 unknown */
} KbmV54Diag;

void kbm_v54_diag_default(KbmV54Diag *out);

/* Decide the verdict from a finished scan. Fills verdict,
 * rung2_may_count and aob_hits_for_ladder in *d (counts/ranges
 * already filled by the collector). */
void kbm_v54_finish(KbmV54Diag *d);

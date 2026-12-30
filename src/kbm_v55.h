/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v55 — site-context validation (ladder rung 3).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable, v52/v53
 * proved+collected rung 1 (system identity), v54 collected rung 2
 * (AOB signature with exactly 1 hit). Rung 3 is "expected bytes +
 * neighbouring context match". Until v54 nothing read the bytes
 * around the unique hit: the ladder input was
 * v51in.expected_bytes_ok, hardcoded -1, so rung 3 could never be
 * proven or honestly refused on a new combo.
 *
 * What is actually known today (kbm_gta6.c constants, nothing
 * invented): the 13 original bytes at the camLookAroundHelper::
 * Update hook site and our own jump over them, for PPSA38500
 * v01.002.001. The neighbouring bytes before/after the site are
 * NOT known for any combo, so this release must not claim them:
 * the collector re-reads a +-32-byte window around the unique
 * v54 hit (or our jump), re-validates the site bytes themselves
 * (a site that changed between scan and window read is drift,
 * not proof), and records an FNV-1a-64 hash of the context so a
 * future release can freeze the expected context from console
 * evidence. Verdict in that case is the honest context_unknown
 * (collect), and rung 3 does not count.
 *
 * Rung 3 counts only when ALL of these hold: complete v54 scan,
 * identity stable, exactly one original hit and no jump hit, the
 * full window readable (no XO/gap/truncation), the re-read site
 * still holds the original bytes, and the context matches an
 * expected context frozen in code (expected bytes, or a frozen
 * context hash from an earlier console collection). Our own jump
 * never proves rung 3: the original bytes under it are gone, so
 * a hooked site can at most collect/match its context, never the
 * expected original bytes. Context mismatch, truncated window,
 * XO, drift and read errors all refuse with a named verdict.
 *
 * Pure C, no allocation, never writes to the game. The bridge
 * worker (kbm_gta6.c) supplies the v54 result + guarded window.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v54.h"

#define KBM_V55_PRE_LEN 32
#define KBM_V55_POST_LEN 32
#define KBM_V55_SITE_LEN KBM_V54_SIG_LEN
#define KBM_V55_WINDOW_LEN (KBM_V55_PRE_LEN + KBM_V55_SITE_LEN + \
                            KBM_V55_POST_LEN)

typedef enum {
    KBM_V55_SITE_NONE = 0,
    KBM_V55_SITE_ORIG,   /* unique original-byte hit from v54 */
    KBM_V55_SITE_JUMP    /* our own jump: originals unprovable */
} KbmV55SiteKind;

typedef struct {
    /* v54 scan outcome for this title/process. */
    int aob_collected;
    int aob_complete;      /* every text range readable + scanned */
    int identity_ok;       /* pid/title/base/CR3 stable throughout */
    int truncated;
    uint32_t read_errors;
    uint64_t text_xo;      /* execute-only text bytes in module */
    int orig_hits;         /* -1 unknown */
    int jump_hits;         /* -1 unknown */
    /* Candidate site (valid when orig or jump is the unique hit). */
    KbmV55SiteKind site_kind;
    uint64_t site_rva;
    const uint8_t *jump;   /* our jump bytes, NULL = not given */
    /* Window re-read around the site: pre_len bytes before it,
     * then the 13 site bytes, then post_len bytes, contiguous in
     * window[]. window_read_ok=0 means the read itself failed;
     * window_xo=1 means the site/window is not in readable text
     * (execute-only or outside the classified ranges: never
     * DMAP-read to force it). pre/post < 32 = window truncated
     * by a range boundary. */
    const uint8_t *window;
    size_t pre_len, post_len;
    int window_read_ok;
    int window_xo;
    /* Expected context frozen in code for this combo. Neither is
     * known today: expected_known=0 and have_expected_hash=0 in
     * the collector, hence context_unknown (collect the hash).
     * A future release freezes one of them from console proof. */
    int expected_known;
    const uint8_t *expected_pre;   /* KBM_V55_PRE_LEN bytes */
    const uint8_t *expected_post;  /* KBM_V55_POST_LEN bytes */
    int have_expected_hash;
    uint64_t expected_hash;
    char title_id[16];
} KbmV55Input;

typedef struct {
    int collected;          /* a v54 scan round fed this verdict */
    int running;
    char verdict[32];       /* see kbm_v55_evaluate */
    int rung3_may_count;
    int expected_bytes_for_ladder; /* 1 yes / 0 known no / -1 unknown */
    int site_kind;          /* KbmV55SiteKind */
    uint64_t site_rva;
    size_t pre_len, post_len;
    int site_match;         /* -1 unknown, 0 no, 1 yes (re-read) */
    int context_match;      /* -1 unknown, 0 no, 1 yes */
    char context_proof[8];  /* none | bytes | hash */
    int mismatch_index;    /* 0..31 pre, 32..63 post, -1 none */
    uint64_t context_hash;  /* FNV-1a-64 of pre+post, 0 = none */
    uint64_t window_hash;   /* FNV-1a-64 of pre+site+post, 0 = none */
    char title_id[16];
} KbmV55Diag;

void kbm_v55_diag_default(KbmV55Diag *out);
void kbm_v55_evaluate(const KbmV55Input *in, KbmV55Diag *out);
const char *kbm_v55_site_kind_name(int kind);

/* FNV-1a-64 (standard offset basis). Not cryptographic: it is a
 * freeze/compare fingerprint combined with the unique AOB hit,
 * the site bytes and system identity, never a standalone proof. */
uint64_t kbm_v55_fnv1a(const uint8_t *buf, size_t len);
/* Domain-separated context hash: lengths and site kind are part
 * of the preimage, so a truncated window can never collide with
 * the full window by construction of the input framing. */
uint64_t kbm_v55_context_hash(const uint8_t *pre, size_t pre_len,
                              int site_kind,
                              const uint8_t *post, size_t post_len);

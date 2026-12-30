/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v25 E x F scanner backend session (pure, host-tested).
 *
 * Owns everything between the guarded reader (kbm_exf_collect policy +
 * the PS5 primitives in kbm_gta6.c) and the wizard/UI/API:
 *  - labelled scene captures as PAGE HASHES only (never raw bytes),
 *  - vmmap summary of the last classification (counts/bytes/text_prot),
 *  - A-B-A candidate pages: stable in E, stable+different in F,
 *    back to a third value in N, absent-as-E/F in M, >=2 boots,
 *  - wizard/coverage advancement per accepted capture,
 *  - JSON export of hashes + candidates (no dump, no image bytes).
 *
 * A capture is accepted only when the guarded scan completed or hit
 * the deliberate total cap with pages recorded; cancelled/drift/error
 * captures are reported and never counted as labelled evidence.
 * Nothing here reads or writes game memory, and renderer_ready stays
 * 0: candidates are evidence for the next stage, not an icon swap.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_exf_collect.h"

/* Own sort: the v25 coleta payload died before main on Miguel's PS5
 * (E04, no Ghostcontrol notify) and the only new imports vs v24 were
 * calloc/qsort. Do not depend on libc symbols the payload rtld may not
 * resolve on that stack; malloc/free/memset are proven since v14. */
void kbm_exf_sort(void *base, size_t n, size_t size,
                  int (*cmp)(const void *, const void *));

#define KBM_EXF_MAX_PAGES_PER_CAPTURE 16384u /* 64 MiB of page hashes */
#define KBM_EXF_MAX_CAPTURES_PER_SCENE 4u
#define KBM_EXF_MAX_CANDIDATES 256u

typedef struct {
    uint64_t addr;          /* page-aligned VA in the game */
    uint64_t hash;          /* FNV-1a of the 4 KiB page */
} KbmExfPageHash;

typedef struct {
    KbmExfScene scene;
    uint32_t boot_id;
    uint64_t at_ms;
    KbmExfIdentity identity;
    uint64_t bytes_read;
    uint64_t vmas_scanned, vmas_refused;
    int truncated;          /* total/page cap hit: partial coverage */
    int partial;            /* v29: time_cap, stored, never labelled */
    char reason[24];        /* guarded-scan reason */
    KbmExfPageHash *pages;  /* owned, sorted by addr */
    size_t page_count;
} KbmExfCapture;

typedef struct {
    /* vmmap classification of the last capture attempt */
    uint64_t vma_total, vma_readable, vma_xo, vma_device, vma_unknown;
    uint64_t bytes_readable, bytes_writable;
    char text_prot[16];     /* xo_no_aob|readable|unknown */
    int vmmap_valid;
} KbmExfVmmapSummary;

typedef struct {
    uint64_t addr;          /* v29: offset from image base when key_is_offset */
    int key_is_offset;
    uint64_t hash_e, hash_f, hash_n;
    unsigned n_e, n_f, n_n, n_v, n_m;
    int survives;
    const char *reason;
} KbmExfPageCandidate;

/* v28: one accepted capture, for undo + persistence. */
#define KBM_EXF_HISTORY_MAX 128u
typedef struct {
    KbmExfScene scene;
    uint32_t boot_id;
    int wizard_advanced;    /* coverage was incremented for it */
} KbmExfHistoryEntry;

/* v28: shadow log-only counters (would_show, draws nothing). */
typedef struct {
    unsigned long long events, keep, show_e, show_f;
    unsigned long long stale, button_only, no_tuple, gate_closed;
    char last_reason[40];
    char last_source[16];
} KbmExfShadowStats;

typedef struct {
    KbmExfWizard wizard;
    KbmExfCapture captures[KBM_EXF_SCENE_COUNT][KBM_EXF_MAX_CAPTURES_PER_SCENE];
    unsigned capture_count[KBM_EXF_SCENE_COUNT];
    unsigned captures_accepted, captures_rejected;
    char last_reason[32];
    KbmExfVmmapSummary vmmap;
    int running;            /* a capture scan is in flight */
    KbmExfScene running_scene;
    uint64_t progress_bytes, progress_pages;
    /* v28 coleta estavel */
    KbmExfHistoryEntry history[KBM_EXF_HISTORY_MAX];
    unsigned history_count;
    KbmExfShadowStats shadow;
    int resumed;            /* restored from persisted blob */
    int persisted;          /* last save to disk succeeded */
    char persist_reason[32];
} KbmExfSession;

void kbm_exf_session_init(KbmExfSession *s);
void kbm_exf_session_reset(KbmExfSession *s); /* frees page hashes */

/* Record the vmmap summary produced by classification (before scan). */
void kbm_exf_session_set_vmmap(KbmExfSession *s,
                               const KbmExfVma *vmas, size_t count);

/* Accept a finished capture. Takes ownership of cap->pages on success
 * (cap->pages set NULL); on rejection the caller still owns them.
 * Returns 1 accepted (wizard advanced), 0 rejected (reason kept).
 * Rejected: scan reason not ok/total_cap, no pages, scene mismatch
 * with the wizard's requested scene is NOT rejected (manual capture
 * of another scene still counts, wizard just keeps asking). */
int kbm_exf_session_accept(KbmExfSession *s, KbmExfCapture *cap);

/* Compute candidate pages across stored captures. Returns count
 * written to out (<= max). Survivors first, then by addr. */
size_t kbm_exf_session_candidates(const KbmExfSession *s,
                                  KbmExfPageCandidate *out, size_t max);
/* v29: same, plus count of pre-filtered candidates dropped by cap. */
size_t kbm_exf_session_candidates_ex(const KbmExfSession *s,
                                     KbmExfPageCandidate *out, size_t max,
                                     size_t *dropped);

/* JSON status for UI/API: wizard, coverage, vmmap, captures,
 * candidate summary. Returns length or -1 on overflow. */
int kbm_exf_session_status_json(const KbmExfSession *s, char *buf, size_t n);
/* Full export: status + every candidate with per-scene hashes.
 * Hashes/candidates only; no raw memory. */
int kbm_exf_session_export_json(const KbmExfSession *s, char *buf, size_t n);

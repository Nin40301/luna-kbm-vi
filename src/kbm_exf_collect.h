/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v25 pre-console E x F collection layer (pure, host-tested).
 *
 * Everything a future console collector needs BEFORE it may touch the
 * PS5, per PESQUISA-SINAL-EXF-ASSINATURA-V25-CONSOLIDADA.md. This module
 * never reads/writes game memory itself, draws nothing, and ships NO
 * tuples, hashes or offsets: without labelled console evidence every
 * decision stays SHOW_KEEP / would_show=keep and renderer_ready=0.
 *
 * Pieces:
 *  1. Signal-source event: token | control_id | caller | button_only |
 *     none. button_only/none on foot NEVER yields SHOW_E/SHOW_F
 *     (triangle alone cannot tell interact from vehicle).
 *  2. Extended tuple: generation + prompt count + hold/ring + combo
 *     mask on top of the kbm_prompt_render exact tuple.
 *  3. Guarded read-only scanner policy: VMA classification (only READ,
 *     DEFAULT/VNODE/SWAP; XO prot=4, DEVICE/PHYS/MGTDEVICE and
 *     execute-only excluded), 64 KiB chunks, time/total caps,
 *     cancellable, sentinel buffer, pid/title/base/CR3 revalidated per
 *     chunk through caller callbacks. Hashes/candidates only, no dump.
 *  4. A-B-A differential over labelled scene snapshots (N/E/F/V/M):
 *     a candidate slot survives only if stable in-scene, changes
 *     E<->F consistently, returns to N without prompt, absent in M.
 *  5. Wizard state machine for scenes N/E/F/V/M with coverage targets
 *     (>=20 E, >=20 F, >=10 negatives, >=3 repeats, 2 boots) and
 *     PT-BR next-step instructions for plug-and-play collection.
 *  6. Shadow mode: would_show E/F/keep + reason/source/age, no draw.
 *  7. Provenance/coverage/text_prot/signature summary for the API.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_prompt_render.h"

/* ---- 1. signal-source event -------------------------------------------- */

typedef enum {
    KBM_EXF_SRC_NONE = 0,       /* nothing observed */
    KBM_EXF_SRC_BUTTON_ONLY,    /* only the glyph/button: never decides */
    KBM_EXF_SRC_TOKEN,          /* action token/hash at construction */
    KBM_EXF_SRC_CONTROL_ID,     /* control id in the prompt object */
    KBM_EXF_SRC_CALLER          /* caller/site that requested prompt */
} KbmExfSource;

const char *kbm_exf_source_name(KbmExfSource s);
/* 1 when the source can ever prove E x F (token/control_id/caller). */
int kbm_exf_source_can_prove(KbmExfSource s);

typedef struct {
    KbmExfSource source;
    KbmPrEvent ev;          /* site/icon/hashes/caller/context/freshness */
    uint64_t control_id;    /* prompt-object control id, 0 = absent */
    uint32_t generation;    /* prompt generation counter, 0 = unknown */
    uint32_t prompt_count;  /* prompts on screen, 0 = unknown */
    int hold_ring;          /* -1 unknown, 0 tap, 1 hold ring shown */
    uint32_t combo_mask;    /* extra buttons in combo, 0 = single */
} KbmExfEvent;

/* ---- 2. extended tuple -------------------------------------------------- */

typedef struct {
    KbmPrTuple base;        /* exact site/icon/action/label/caller/ctx */
    KbmExfSource source;    /* source that proved this row */
    uint64_t control_id;    /* exact when source==CONTROL_ID */
    uint32_t generation;    /* 0 = generation not distinguished (proven) */
    uint32_t prompt_count;  /* 0 = count not distinguished (proven) */
    int hold_ring;          /* -1 = not distinguished, else exact */
    uint32_t combo_mask;    /* exact; combo never collapses to single */
} KbmExfTuple;

int kbm_exf_tuple_valid(const KbmExfTuple *t);
int kbm_exf_tuple_matches(const KbmExfTuple *t, const KbmExfEvent *ev);

/* ---- 6. shadow decision (would_show, draws nothing) --------------------- */

typedef struct {
    KbmPrShow would_show;   /* keep unless proven tuple + fresh + gate */
    KbmPrState state;
    const char *reason;     /* machine code */
    KbmExfSource source;
    uint64_t age_ms;        /* now - event, UINT64_MAX when clock back */
    int block_e, block_f;   /* input follows icon only in proven window */
} KbmExfShadow;

KbmExfShadow kbm_exf_shadow_decide(const KbmExfEvent *ev,
                                   const KbmExfTuple *tuples,
                                   size_t tuple_count,
                                   const KbmPrGate *gate,
                                   uint64_t now_ms, uint64_t now_frame);

/* ---- 3. guarded read-only scanner policy -------------------------------- */

#define KBM_EXF_CHUNK_BYTES   65536u
#define KBM_EXF_PAGE_BYTES    4096u
#define KBM_EXF_MAX_TOTAL     (256u * 1024u * 1024u)
#define KBM_EXF_MAX_MS        30000u
#define KBM_EXF_SENTINEL      0xA5u

/* VMA protection bits (PS5-style): READ=1 WRITE=2 EXEC=4. prot==4 is
 * execute-only retail .text: never read, never DMAP. */
#define KBM_EXF_PROT_READ  1u
#define KBM_EXF_PROT_WRITE 2u
#define KBM_EXF_PROT_EXEC  4u

typedef enum {
    KBM_EXF_VMA_DEFAULT = 0,
    KBM_EXF_VMA_VNODE,
    KBM_EXF_VMA_SWAP,
    KBM_EXF_VMA_DEVICE,     /* excluded */
    KBM_EXF_VMA_PHYS,       /* excluded */
    KBM_EXF_VMA_MGTDEVICE,  /* excluded */
    KBM_EXF_VMA_UNKNOWN     /* excluded: unclassified proves nothing */
} KbmExfVmaType;

typedef struct {
    uint64_t start, end;    /* [start,end) */
    uint32_t prot;
    KbmExfVmaType type;
    int is_text;            /* executable image text segment */
} KbmExfVma;

/* 1 = may be read by the collector. Requires READ, a known safe type,
 * non-empty range; XO (EXEC without READ) and DEVICE family refused. */
int kbm_exf_vma_readable(const KbmExfVma *vma);
const char *kbm_exf_vma_refuse_reason(const KbmExfVma *vma);

/* Identity that must be revalidated before every chunk. Any drift
 * (pid/title/base/CR3) aborts the scan: the process may have changed. */
typedef struct {
    int pid;
    char title_id[12];
    uint64_t base;
    uint64_t cr3;
} KbmExfIdentity;

int kbm_exf_identity_equal(const KbmExfIdentity *a, const KbmExfIdentity *b);

typedef struct {
    uint64_t total_cap;     /* bytes, 0 = default cap */
    uint32_t time_cap_ms;   /* 0 = default cap */
    volatile int *cancel;   /* caller-owned cancel flag, may be NULL */
} KbmExfScanLimits;

/* Caller callbacks (console backend or host fake). read_fn fills
 * buf[0..len) at addr, returns bytes read or -1. identity_fn returns
 * the CURRENT identity. now_fn returns monotonic ms. */
typedef int (*KbmExfReadFn)(void *ctx, uint64_t addr, uint8_t *buf, size_t len);
typedef int (*KbmExfIdentityFn)(void *ctx, KbmExfIdentity *out);
typedef uint64_t (*KbmExfNowFn)(void *ctx);
/* Called per successfully read chunk with its FNV-1a hash only. */
typedef void (*KbmExfChunkFn)(void *ctx, uint64_t addr, size_t len, uint64_t hash);

typedef struct {
    uint64_t bytes_read;
    uint64_t chunks;
    uint64_t vmas_scanned, vmas_refused;
    int completed;          /* every readable VMA fully read */
    const char *reason;     /* ok|cancelled|time_cap|total_cap|identity_drift|
                               read_error|sentinel|no_readable_vma */
} KbmExfScanResult;

/* Guarded scan: classifies VMAs, reads only readable ones in 64 KiB
 * chunks into a caller buffer of >= KBM_EXF_CHUNK_BYTES pre-filled by
 * us with the sentinel; a short/failed read or untouched sentinel
 * aborts (phantom read). No bytes are retained or exported. */
KbmExfScanResult kbm_exf_scan_guarded(const KbmExfVma *vmas, size_t vma_count,
                                      const KbmExfIdentity *expected,
                                      const KbmExfScanLimits *limits,
                                      uint8_t *chunk_buf, size_t chunk_buf_len,
                                      KbmExfReadFn read_fn,
                                      KbmExfIdentityFn identity_fn,
                                      KbmExfNowFn now_fn,
                                      KbmExfChunkFn chunk_fn, void *ctx);

uint64_t kbm_exf_fnv1a(const uint8_t *buf, size_t len);

/* text_prot summary for the API: "xo_no_aob" when any text VMA is
 * execute-only, "readable" when text is READ|EXEC, else "unknown". */
const char *kbm_exf_text_prot_name(const KbmExfVma *vmas, size_t count);

/* Signature verdict: exactly one AOB match + expected bytes, or the
 * declared xo_no_aob state. Anything else is refused, never guessed. */
typedef enum {
    KBM_EXF_SIG_REFUSED = 0,
    KBM_EXF_SIG_UNIQUE,
    KBM_EXF_SIG_XO_NO_AOB
} KbmExfSignature;

KbmExfSignature kbm_exf_signature_verdict(const KbmPrAobResult *aob,
                                          const char *text_prot);
const char *kbm_exf_signature_name(KbmExfSignature s);

/* ---- 4. A-B-A differential ---------------------------------------------- */

typedef enum {
    KBM_EXF_SCENE_N = 0,    /* no prompt */
    KBM_EXF_SCENE_E,        /* interact only, far from vehicle */
    KBM_EXF_SCENE_F,        /* vehicle enter, on foot */
    KBM_EXF_SCENE_V,        /* in vehicle, exit prompt */
    KBM_EXF_SCENE_M,        /* menu/map/wheel: must stay absent */
    KBM_EXF_SCENE_COUNT
} KbmExfScene;

const char *kbm_exf_scene_name(KbmExfScene s);
const char *kbm_exf_scene_instruction_pt(KbmExfScene s);

/* One labelled snapshot slot (hash of a candidate field/page). */
typedef struct {
    KbmExfScene scene;
    uint64_t slot_id;       /* candidate identity (addr-class, not dump) */
    uint64_t value_hash;    /* hash of observed value */
    uint32_t boot_id;
} KbmExfSample;

typedef struct {
    uint64_t slot_id;
    int survives;           /* passed every A-B-A rule */
    const char *reason;
    unsigned n_e, n_f, n_n, n_v, n_m;
} KbmExfCandidate;

/* Evaluate one candidate slot across samples. Survives iff: >=3 E and
 * >=3 F samples each internally stable, E hash != F hash, N present
 * with a hash different from both (returns to baseline), no M sample
 * carrying the E or F hash, and samples span >=2 boots. */
KbmExfCandidate kbm_exf_differential(const KbmExfSample *samples,
                                     size_t count, uint64_t slot_id);

/* ---- 5. wizard + coverage ------------------------------------------------ */

#define KBM_EXF_TARGET_E        20u
#define KBM_EXF_TARGET_F        20u
#define KBM_EXF_TARGET_NEG      10u
#define KBM_EXF_TARGET_REPEATS  3u
#define KBM_EXF_TARGET_BOOTS    2u

typedef struct {
    unsigned labelled_e, labelled_f, labelled_neg; /* N+V+M negatives */
    unsigned labelled_n, labelled_v, labelled_m; /* v29 per-scene */
    unsigned repeats_e, repeats_f;
    unsigned boots;
    unsigned divergences;   /* same tuple, two labels: must stay 0 */
} KbmExfCoverage;

typedef struct {
    KbmExfScene scene;      /* scene the wizard is asking for now */
    unsigned scene_done;    /* labelled samples in current scene */
    KbmExfCoverage cov;
    int finished;           /* coverage targets all met, 0 divergences */
    uint32_t boot_ids[4];   /* distinct boots seen (first 4) */
    unsigned rotation_idx;  /* position in N/E/N/F/N/V/N/M rotation */
} KbmExfWizard;

void kbm_exf_wizard_init(KbmExfWizard *w);
/* Record one labelled sample in the current scene; advances to the
 * next scene that still needs samples (N interleaved). Returns the
 * scene now requested. Wrong-scene labels are the caller's to avoid:
 * the wizard only counts what it asked for. */
KbmExfScene kbm_exf_wizard_record(KbmExfWizard *w, uint32_t boot_id);
void kbm_exf_wizard_divergence(KbmExfWizard *w);
int kbm_exf_coverage_met(const KbmExfCoverage *cov);
/* 0..1000 permille of the acceptance coverage. */
unsigned kbm_exf_coverage_permille(const KbmExfCoverage *cov);

/* ---- 7. provenance summary for API --------------------------------------- */

typedef struct {
    KbmExfSource signal_source;   /* best source observed, NONE default */
    const char *text_prot;        /* xo_no_aob|readable|unknown */
    KbmExfSignature signature;
    KbmExfCoverage coverage;
    KbmPrShow would_show;
    const char *would_reason;
    int renderer_ready;           /* always 0 pre-console */
    int collect_only;             /* always 1 pre-console */
} KbmExfProvenance;

/* Honest pre-console defaults: nothing collected, keep triangle. */
KbmExfProvenance kbm_exf_provenance_default(void);

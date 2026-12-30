/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v72 — PC quality band (v66-80): anti-judder that
 * adapts to the measured mouse polling instead of assuming
 * 125 Hz.
 *
 * Gap closed: v71 spreads a batch over K ticks assuming a
 * generic 125 Hz mouse (one batch every 8 ms). On a 250/500/
 * 1000 Hz mouse there is no batch to spread, yet v71 still held
 * counts back over 2 ticks at 250 Hz — added delay for nothing.
 * On a slower mouse (e.g. ~62 Hz) 8 ms under-spreads and the
 * stepping remains. The measured polling already exists (v47:
 * gap p50 + class with fresh-evidence expiry); nothing fed it
 * to the anti-judder.
 *
 * v72: pure decision module. Candidate report interval comes
 * from fresh v47 evidence (gap p50 rounded to a 500 us grid,
 * else the measured class bucket); with no fresh evidence it
 * falls back to the declared v71 assumption (8000 us,
 * source=assumed_125, never dressed up as measured). A new
 * interval far from the adopted one (>12.5%) must stay stable
 * for 500 ms before adoption, so gap jitter never flaps K
 * between flushes. K = ticks per report interval, clamped
 * 1..4 (250 Hz mouse + 250 Hz injector -> K=1 identity).
 * Counts conservation stays in kbm_v71_step_ex; this module
 * only chooses the interval. Pure C, no allocation, integer
 * math, injected clock (ns).
 */
#pragma once
#include <stdint.h>

#define KBM_V72_ASSUMED_US     8000u   /* v71 assumption: 125 Hz */
#define KBM_V72_MIN_INTERVAL_US 500u
#define KBM_V72_MAX_INTERVAL_US 16000u /* ~62 Hz floor */
#define KBM_V72_GAP_MIN_US     500u    /* below: batching artefact */
#define KBM_V72_GAP_MAX_US     32000u
#define KBM_V72_EVIDENCE_FRESH_MS 10000 /* == v47 evidence TTL */
#define KBM_V72_STABLE_NS      500000000ull /* 500 ms to adopt */

typedef enum {
    KBM_V72_SRC_ASSUMED_125 = 0,
    KBM_V72_SRC_MEASURED_GAP = 1,
    KBM_V72_SRC_MEASURED_CLASS = 2
} KbmV72Source;

const char *kbm_v72_source_name(KbmV72Source source);

typedef struct {
    int injector_hz;       /* injector tick rate, <=0 unknown */
    int class_hz;          /* v47 effective class, 0 = no claim */
    uint32_t gap_p50_us;   /* v47 median inter-report gap */
    int evidence_age_ms;   /* v47 evidence age, -1 = none */
} KbmV72Input;

typedef struct {
    uint32_t adopted_interval_us; /* 0 = nothing adopted yet */
    KbmV72Source adopted_source;
    uint32_t pending_interval_us; /* candidate waiting stability */
    KbmV72Source pending_source;
    uint64_t pending_since_ns;
    /* last decision, for diagnostics */
    int injector_hz;
    int k;
    uint32_t candidate_interval_us;
    KbmV72Source candidate_source;
    int holding;           /* candidate differs, not yet stable */
    int class_hz;
    uint32_t gap_p50_us;
    int evidence_age_ms;
    uint64_t decisions;
    uint64_t measured_decisions;
    uint64_t assumed_decisions;
    uint64_t hold_decisions;
    uint64_t adoptions;    /* interval changes adopted */
} KbmV72State;

typedef struct {
    uint32_t interval_us;  /* adopted interval to spread over */
    int k;                 /* ticks per interval, 1..4 */
    KbmV72Source source;   /* provenance of the adopted interval */
    int holding;           /* a different candidate is stabilising */
} KbmV72Decision;

void kbm_v72_init(KbmV72State *s);

/* Candidate interval from one input, before hysteresis.
 * Returns interval us; *source gets its provenance. */
uint32_t kbm_v72_candidate_us(const KbmV72Input *in,
                              KbmV72Source *source);

/* Decide the interval/K for this flush (updates hysteresis). */
KbmV72Decision kbm_v72_decide(KbmV72State *s, const KbmV72Input *in,
                              uint64_t now_ns);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int collected;             /* 1 = provider present (bridge) */
    int injector_hz;
    int k;
    uint32_t interval_us;      /* adopted */
    uint32_t candidate_us;
    int holding;
    int class_hz;
    uint32_t gap_p50_us;
    int evidence_age_ms;
    uint64_t decisions;
    uint64_t measured_decisions;
    uint64_t assumed_decisions;
    uint64_t hold_decisions;
    uint64_t adoptions;
    char source[24];
    char verdict[32];
    char next_action_pt[224];
} KbmV72Diag;

/* Fill a snapshot. collected=0 is the honest not_collected shape. */
void kbm_v72_diag(const KbmV72State *s, int collected,
                  KbmV72Diag *out);

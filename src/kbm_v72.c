/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v72 — adaptive anti-judder interval (see kbm_v72.h). */
#include "kbm_v72.h"
#include "kbm_v71.h"
#include <stdio.h>
#include <string.h>

const char *kbm_v72_source_name(KbmV72Source source) {
    switch (source) {
    case KBM_V72_SRC_MEASURED_GAP: return "measured_gap";
    case KBM_V72_SRC_MEASURED_CLASS: return "measured_class";
    default: return "assumed_125";
    }
}

void kbm_v72_init(KbmV72State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->k = 1;
    s->evidence_age_ms = -1;
}

static int class_valid(int hz) {
    switch (hz) {
    case 125: case 250: case 500: case 1000:
    case 2000: case 4000: case 8000:
        return 1;
    default:
        return 0;
    }
}

uint32_t kbm_v72_candidate_us(const KbmV72Input *in,
                              KbmV72Source *source) {
    KbmV72Source src = KBM_V72_SRC_ASSUMED_125;
    uint32_t interval = KBM_V72_ASSUMED_US;
    if (in && in->evidence_age_ms >= 0 &&
        in->evidence_age_ms <= KBM_V72_EVIDENCE_FRESH_MS) {
        if (in->gap_p50_us >= KBM_V72_GAP_MIN_US &&
            in->gap_p50_us <= KBM_V72_GAP_MAX_US) {
            /* 500 us grid: gap jitter must not flap the interval. */
            interval = ((in->gap_p50_us + 250u) / 500u) * 500u;
            src = KBM_V72_SRC_MEASURED_GAP;
        } else if (class_valid(in->class_hz)) {
            interval = 1000000u / (uint32_t)in->class_hz;
            src = KBM_V72_SRC_MEASURED_CLASS;
        }
    }
    if (interval < KBM_V72_MIN_INTERVAL_US)
        interval = KBM_V72_MIN_INTERVAL_US;
    if (interval > KBM_V72_MAX_INTERVAL_US)
        interval = KBM_V72_MAX_INTERVAL_US;
    if (source) *source = src;
    return interval;
}

static int far_apart(uint32_t a, uint32_t b) {
    uint32_t diff = a > b ? a - b : b - a;
    return diff > b / 8u; /* >12.5% of the reference */
}

KbmV72Decision kbm_v72_decide(KbmV72State *s, const KbmV72Input *in,
                              uint64_t now_ns) {
    KbmV72Decision d;
    memset(&d, 0, sizeof(d));
    d.interval_us = KBM_V72_ASSUMED_US;
    d.k = 1;
    d.source = KBM_V72_SRC_ASSUMED_125;
    if (!s || !in) return d;

    KbmV72Source cand_src;
    uint32_t cand = kbm_v72_candidate_us(in, &cand_src);
    s->decisions++;
    if (cand_src == KBM_V72_SRC_ASSUMED_125) s->assumed_decisions++;
    else s->measured_decisions++;
    s->injector_hz = in->injector_hz;
    s->candidate_interval_us = cand;
    s->candidate_source = cand_src;
    s->class_hz = in->class_hz;
    s->gap_p50_us = in->gap_p50_us;
    s->evidence_age_ms = in->evidence_age_ms;
    s->holding = 0;

    if (!s->adopted_interval_us) {
        s->adopted_interval_us = cand;
        s->adopted_source = cand_src;
        s->adoptions++;
        s->pending_interval_us = 0;
    } else if (!far_apart(cand, s->adopted_interval_us)) {
        /* Same interval within jitter: keep it, but provenance
         * follows the evidence (measured beats assumed, expired
         * evidence stops claiming measured). */
        s->adopted_source = cand_src;
        s->pending_interval_us = 0;
    } else if (!s->pending_interval_us ||
               far_apart(cand, s->pending_interval_us)) {
        s->pending_interval_us = cand;
        s->pending_source = cand_src;
        s->pending_since_ns = now_ns;
        s->holding = 1;
    } else if (now_ns >= s->pending_since_ns &&
               now_ns - s->pending_since_ns >= KBM_V72_STABLE_NS) {
        s->adopted_interval_us = cand;
        s->adopted_source = cand_src;
        s->adoptions++;
        s->pending_interval_us = 0;
    } else {
        s->holding = 1;
    }
    if (s->holding) s->hold_decisions++;

    s->k = kbm_v71_k_for_interval(in->injector_hz,
                                  s->adopted_interval_us);
    d.interval_us = s->adopted_interval_us;
    d.k = s->k;
    d.source = s->adopted_source;
    d.holding = s->holding;
    return d;
}

void kbm_v72_diag(const KbmV72State *s, int collected,
                  KbmV72Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->collected = collected ? 1 : 0;
    out->k = 1;
    out->evidence_age_ms = -1;
    snprintf(out->source, sizeof(out->source), "assumed_125");
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "anti-judder adaptativo só existe no PS5; sem medição vale a suposição de 125 Hz da v71");
        return;
    }
    out->injector_hz = s->injector_hz;
    out->k = s->k;
    out->interval_us = s->adopted_interval_us;
    out->candidate_us = s->candidate_interval_us;
    out->holding = s->holding;
    out->class_hz = s->class_hz;
    out->gap_p50_us = s->gap_p50_us;
    out->evidence_age_ms = s->evidence_age_ms;
    out->decisions = s->decisions;
    out->measured_decisions = s->measured_decisions;
    out->assumed_decisions = s->assumed_decisions;
    out->hold_decisions = s->hold_decisions;
    out->adoptions = s->adoptions;
    snprintf(out->source, sizeof(out->source), "%s",
             kbm_v72_source_name(s->adopted_source));
    if (!s->decisions) {
        snprintf(out->verdict, sizeof(out->verdict), "waiting_raw");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "aguardando movimento no GTA para medir o polling e adaptar o anti-judder");
    } else if (s->holding) {
        snprintf(out->verdict, sizeof(out->verdict), "holding_stable");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "polling mudou; segurando o intervalo atual até o novo ficar estável por 0,5 s, sem oscilar");
    } else if (s->adopted_source == KBM_V72_SRC_ASSUMED_125) {
        snprintf(out->verdict, sizeof(out->verdict), "assumed_125");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem medição fresca do polling: vale a suposição de 125 Hz (8 ms) da v71; jogue para medir");
    } else if (s->k <= 1) {
        snprintf(out->verdict, sizeof(out->verdict),
                 "measured_identity");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "mouse medido rápido o bastante: anti-judder não segura nada, saída crua sem atraso extra");
    } else {
        snprintf(out->verdict, sizeof(out->verdict), "measured_spread");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "lote espalhado no intervalo medido do mouse (%u us, k=%d), sem supor 125 Hz",
                 s->adopted_interval_us, s->k);
    }
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v67 — raw mouse movement age at flush.
 * See kbm_v67.h. Pure C, no allocation. */
#include "kbm_v67.h"
#include "kbm_v66.h" /* tick-rate normalization/period (one rule) */

#include <string.h>

/* Histogram bucket upper bounds in us; last bucket is overflow. */
static const uint32_t k_bounds[KBM_V67_HIST_BUCKETS] = {
    500u, 1000u, 2000u, 4000u, 8000u, 16000u, 32000u, 0xffffffffu
};

const char *kbm_v67_verdict_name(KbmV67Verdict verdict) {
    switch (verdict) {
    case KBM_V67_VERDICT_WARMING: return "warming_up";
    case KBM_V67_VERDICT_FRESH:   return "fresh";
    case KBM_V67_VERDICT_BATCHED: return "batched";
    case KBM_V67_VERDICT_DELAYED: return "delayed";
    case KBM_V67_VERDICT_STALE:   return "stale_dropped";
    case KBM_V67_VERDICT_WAITING:
    default:                      return "waiting_raw";
    }
}

void kbm_v67_init(KbmV67State *s) {
    memset(s, 0, sizeof(*s));
}

static void window_reset(KbmV67State *s, uint64_t now_ns) {
    s->window_start_ns = now_ns;
    s->win_flushes = 0;
    s->win_flushes_with_reports = 0;
    s->win_reports = 0;
    s->win_stale_reports = 0;
    s->win_max_batch_reports = 0;
    s->win_max_oldest_age_us = 0;
    s->win_max_weighted_age_us = 0;
    s->win_max_newest_age_us = 0;
    s->win_weighted_age_sum_us = 0;
    memset(s->oldest_hist, 0, sizeof(s->oldest_hist));
    memset(s->weighted_hist, 0, sizeof(s->weighted_hist));
}

static void hist_add(uint32_t *hist, uint32_t us) {
    for (int i = 0; i < KBM_V67_HIST_BUCKETS; ++i) {
        if (us <= k_bounds[i]) { ++hist[i]; return; }
    }
    ++hist[KBM_V67_HIST_BUCKETS - 1];
}

/* Histogram percentile estimate: upper bound of the bucket where
 * the cumulative count reaches pct% (overflow bucket reports the
 * window max, so p95 never understates a real tail). */
static uint32_t hist_pct(const uint32_t *hist, uint32_t total,
                         int pct, uint32_t max_us) {
    if (!total) return 0;
    uint64_t need = ((uint64_t)total * (uint64_t)pct + 99u) / 100u;
    if (!need) need = 1;
    uint64_t acc = 0;
    for (int i = 0; i < KBM_V67_HIST_BUCKETS; ++i) {
        acc += hist[i];
        if (acc >= need)
            return i == KBM_V67_HIST_BUCKETS - 1 ? max_us
                                                 : k_bounds[i];
    }
    return max_us;
}

void kbm_v67_record(KbmV67State *s, int hz, uint64_t now_ns,
                    const KbmV67Flush *flush) {
    if (!s || !flush) return;
    s->hz = kbm_v66_normalize_hz(hz);
    if (!s->window_start_ns ||
        now_ns < s->window_start_ns ||
        now_ns - s->window_start_ns >= KBM_V67_WINDOW_NS)
        window_reset(s, now_ns);

    ++s->flushes;
    ++s->win_flushes;
    s->stale_reports += flush->stale_reports;
    s->win_stale_reports += flush->stale_reports;
    if (!flush->reports) return; /* empty flush: counted, no age */

    ++s->flushes_with_reports;
    ++s->win_flushes_with_reports;
    s->reports += flush->reports;
    s->win_reports += flush->reports;
    if (flush->reports > s->max_batch_reports)
        s->max_batch_reports = flush->reports;
    if (flush->reports > s->win_max_batch_reports)
        s->win_max_batch_reports = flush->reports;
    if (flush->oldest_age_us > s->max_oldest_age_us)
        s->max_oldest_age_us = flush->oldest_age_us;
    if (flush->weighted_age_us > s->max_weighted_age_us)
        s->max_weighted_age_us = flush->weighted_age_us;
    if (flush->oldest_age_us > s->win_max_oldest_age_us)
        s->win_max_oldest_age_us = flush->oldest_age_us;
    if (flush->weighted_age_us > s->win_max_weighted_age_us)
        s->win_max_weighted_age_us = flush->weighted_age_us;
    if (flush->newest_age_us > s->win_max_newest_age_us)
        s->win_max_newest_age_us = flush->newest_age_us;
    s->win_weighted_age_sum_us += flush->weighted_age_us;
    hist_add(s->oldest_hist, flush->oldest_age_us);
    hist_add(s->weighted_hist, flush->weighted_age_us);
}

static void copy_str(char *dst, size_t n, const char *src) {
    size_t i = 0;
    if (!n) return;
    for (; i + 1 < n && src[i]; ++i) dst[i] = src[i];
    dst[i] = 0;
}

void kbm_v67_diag(const KbmV67State *s, int collected,
                  KbmV67Diag *out) {
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        copy_str(out->verdict, sizeof(out->verdict), "not_collected");
        copy_str(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem medição neste ambiente");
        return;
    }
    out->collected = 1;
    out->hz = s->hz;
    out->period_us = s->hz
        ? (uint32_t)(kbm_v66_period_ns(s->hz) / 1000u) : 0;
    out->flushes = s->flushes;
    out->reports_total = s->reports;
    out->window_flushes = s->win_flushes;
    out->window_reports = s->win_reports;
    out->reports_per_flush_x100 = s->win_flushes_with_reports
        ? (uint32_t)((uint64_t)s->win_reports * 100u /
                     s->win_flushes_with_reports) : 0;
    out->max_batch_reports = s->win_max_batch_reports;
    out->oldest_p50_us = hist_pct(s->oldest_hist,
                                  s->win_flushes_with_reports, 50,
                                  s->win_max_oldest_age_us);
    out->oldest_p95_us = hist_pct(s->oldest_hist,
                                  s->win_flushes_with_reports, 95,
                                  s->win_max_oldest_age_us);
    out->oldest_max_us = s->win_max_oldest_age_us;
    out->weighted_p50_us = hist_pct(s->weighted_hist,
                                    s->win_flushes_with_reports, 50,
                                    s->win_max_weighted_age_us);
    out->weighted_p95_us = hist_pct(s->weighted_hist,
                                    s->win_flushes_with_reports, 95,
                                    s->win_max_weighted_age_us);
    out->weighted_max_us = s->win_max_weighted_age_us;
    out->weighted_mean_us = s->win_flushes_with_reports
        ? (uint32_t)(s->win_weighted_age_sum_us /
                     s->win_flushes_with_reports) : 0;
    out->newest_max_us = s->win_max_newest_age_us;
    out->stale_reports = s->win_stale_reports;
    out->stale_total = s->stale_reports;

    KbmV67Verdict verdict;
    const char *next_pt;
    uint32_t period_us = out->period_us ? out->period_us : 4000u;
    if (!s->flushes_with_reports) {
        verdict = KBM_V67_VERDICT_WAITING;
        next_pt = "entre no GTA com a mira crua ativa e mexa o "
                  "mouse; a medição começa sozinha";
    } else if (s->win_reports < KBM_V67_MIN_WINDOW_REPORTS) {
        verdict = KBM_V67_VERDICT_WARMING;
        next_pt = "mexa o mouse alguns segundos para a janela "
                  "fechar";
    } else if (s->win_stale_reports) {
        /* Movement was dropped as too old: the strongest signal,
         * it means buffering outlived the stale boundary. */
        verdict = KBM_V67_VERDICT_STALE;
        next_pt = "movimento foi descartado por velho; se a "
                  "câmera pular, mande foto desta linha";
    } else if (out->weighted_p95_us > 2u * period_us ||
               out->oldest_p95_us > 4u * period_us) {
        /* Delivered movement is routinely several ticks old:
         * HOLD buffering or a hitch upstream of the flush. */
        verdict = KBM_V67_VERDICT_DELAYED;
        next_pt = "o movimento chega velho na câmera; mande foto "
                  "desta linha e da v66 para eu separar a causa";
    } else if (out->weighted_p95_us > period_us) {
        /* Waits more than one tick in the batch but lands young:
         * polling slower than the tick or phase alignment. */
        verdict = KBM_V67_VERDICT_BATCHED;
        next_pt = "o movimento espera mais de um tick no lote; "
                  "confira o polling do mouse na linha v47";
    } else {
        verdict = KBM_V67_VERDICT_FRESH;
        next_pt = "movimento fresco na câmera; nada a fazer";
    }
    copy_str(out->verdict, sizeof(out->verdict),
             kbm_v67_verdict_name(verdict));
    copy_str(out->next_action_pt, sizeof(out->next_action_pt),
             next_pt);
}

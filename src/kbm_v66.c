/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v66 — injector deadline grid + tick latency.
 * See kbm_v66.h. Pure C, no allocation. */
#include "kbm_v66.h"

#include <string.h>

/* Histogram bucket upper bounds in us; last bucket is overflow. */
static const uint32_t k_bounds[KBM_V66_HIST_BUCKETS] = {
    100u, 250u, 500u, 1000u, 2000u, 4000u, 0xffffffffu
};

const char *kbm_v66_verdict_name(KbmV66Verdict verdict) {
    switch (verdict) {
    case KBM_V66_VERDICT_WARMING:    return "warming_up";
    case KBM_V66_VERDICT_STABLE:     return "stable";
    case KBM_V66_VERDICT_WAKE_LATE:  return "wake_late";
    case KBM_V66_VERDICT_WORK_HEAVY: return "work_heavy";
    case KBM_V66_VERDICT_SKIPPED:    return "skipped_deadlines";
    case KBM_V66_VERDICT_WAITING:
    default:                         return "waiting_injection";
    }
}

int kbm_v66_normalize_hz(int hz) {
    return (hz == 60 || hz == 120 || hz == 250) ? hz : 250;
}

uint64_t kbm_v66_period_ns(int hz) {
    return 1000000000ull / (uint64_t)kbm_v66_normalize_hz(hz);
}

void kbm_v66_init(KbmV66State *s) {
    memset(s, 0, sizeof(*s));
}

static void window_reset(KbmV66State *s, uint64_t now_ns) {
    s->window_start_ns = now_ns;
    s->win_ticks = 0;
    s->win_late = 0;
    s->win_severe = 0;
    s->win_skipped = 0;
    s->win_max_lateness_us = 0;
    s->win_max_work_us = 0;
    s->win_max_interval_dev_us = 0;
    s->win_lateness_sum_us = 0;
    s->win_work_sum_us = 0;
    memset(s->late_hist, 0, sizeof(s->late_hist));
    memset(s->work_hist, 0, sizeof(s->work_hist));
}

void kbm_v66_arm(KbmV66State *s, int hz, uint64_t now_ns) {
    s->hz = kbm_v66_normalize_hz(hz);
    s->period_ns = kbm_v66_period_ns(s->hz);
    s->next_deadline_ns = now_ns + s->period_ns;
    s->prev_start_ns = 0;
    window_reset(s, now_ns);
}

static void hist_add(uint32_t *hist, uint32_t us) {
    for (int i = 0; i < KBM_V66_HIST_BUCKETS; ++i) {
        if (us <= k_bounds[i]) { ++hist[i]; return; }
    }
    ++hist[KBM_V66_HIST_BUCKETS - 1];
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
    for (int i = 0; i < KBM_V66_HIST_BUCKETS; ++i) {
        acc += hist[i];
        if (acc >= need)
            return i == KBM_V66_HIST_BUCKETS - 1 ? max_us
                                                 : k_bounds[i];
    }
    return max_us;
}

uint64_t kbm_v66_advance(KbmV66State *s, int hz,
                         uint64_t deadline_ns,
                         uint64_t start_ns, uint64_t end_ns) {
    int want_hz = kbm_v66_normalize_hz(hz);
    if (!s->hz) {
        /* First tick without an explicit arm: grid from deadline. */
        s->hz = want_hz;
        s->period_ns = kbm_v66_period_ns(want_hz);
        window_reset(s, start_ns);
    } else if (want_hz != s->hz) {
        /* Rate changed: old phase is meaningless. Rebase at this
         * tick's start, count it, restart the window so verdicts
         * never mix two periods. */
        ++s->reconfigurations;
        s->hz = want_hz;
        s->period_ns = kbm_v66_period_ns(want_hz);
        deadline_ns = start_ns;
        s->prev_start_ns = 0;
        window_reset(s, start_ns);
    }
    if (end_ns < start_ns) end_ns = start_ns;
    if (start_ns >= s->window_start_ns &&
        start_ns - s->window_start_ns >= KBM_V66_WINDOW_NS &&
        s->win_ticks)
        window_reset(s, start_ns);

    uint64_t period = s->period_ns;
    uint64_t lateness_ns = start_ns > deadline_ns
                               ? start_ns - deadline_ns : 0;
    uint64_t work_ns = end_ns - start_ns;
    uint32_t lateness_us = (uint32_t)(lateness_ns / 1000u);
    uint32_t work_us = (uint32_t)(work_ns / 1000u);

    ++s->ticks;
    ++s->win_ticks;
    if (lateness_ns > period / 8u) { ++s->late_ticks; ++s->win_late; }
    if (lateness_ns > period / 2u) {
        ++s->severe_ticks;
        ++s->win_severe;
    }
    if (lateness_us > s->max_lateness_us)
        s->max_lateness_us = lateness_us;
    if (work_us > s->max_work_us) s->max_work_us = work_us;
    if (lateness_us > s->win_max_lateness_us)
        s->win_max_lateness_us = lateness_us;
    if (work_us > s->win_max_work_us) s->win_max_work_us = work_us;
    s->win_lateness_sum_us += lateness_us;
    s->win_work_sum_us += work_us;
    hist_add(s->late_hist, lateness_us);
    hist_add(s->work_hist, work_us);
    if (s->prev_start_ns && start_ns > s->prev_start_ns) {
        uint64_t interval = start_ns - s->prev_start_ns;
        uint64_t dev = interval > period ? interval - period
                                          : period - interval;
        uint32_t dev_us = (uint32_t)(dev / 1000u);
        if (dev_us > s->win_max_interval_dev_us)
            s->win_max_interval_dev_us = dev_us;
    }
    s->prev_start_ns = start_ns;

    /* Phase-preserving grid: smallest grid point >= end. Past
     * grid points are skipped+counted, never burst-replayed. */
    uint64_t next;
    uint64_t skipped = 0;
    if (end_ns <= deadline_ns) {
        next = deadline_ns + period;
    } else {
        uint64_t k = (end_ns - deadline_ns + period - 1u) / period;
        if (!k) k = 1;
        next = deadline_ns + k * period;
        skipped = k - 1u;
    }
    if (skipped) {
        s->skipped_deadlines += skipped;
        s->win_skipped += (uint32_t)skipped;
    }
    s->next_deadline_ns = next;
    return next > end_ns ? next - end_ns : 0;
}

static void copy_str(char *dst, size_t n, const char *src) {
    size_t len = strlen(src);
    if (len >= n) len = n - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

void kbm_v66_diag(const KbmV66State *s, int collected,
                  KbmV66Diag *out) {
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        copy_str(out->verdict, sizeof(out->verdict), "not_collected");
        copy_str(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem medição neste ambiente; no PS5 a linha v66 "
                 "mostra o atraso real do tick");
        return;
    }
    out->collected = 1;
    out->hz = s->hz;
    out->period_us = (uint32_t)(s->period_ns / 1000u);
    out->ticks = s->ticks;
    out->window_ticks = s->win_ticks;
    out->late_pct = s->win_ticks
        ? (uint32_t)((uint64_t)s->win_late * 100u / s->win_ticks) : 0;
    out->severe_ticks = s->win_severe;
    out->skipped_deadlines = s->win_skipped;
    out->skipped_total = s->skipped_deadlines;
    out->lateness_p50_us = hist_pct(s->late_hist, s->win_ticks, 50,
                                    s->win_max_lateness_us);
    out->lateness_p95_us = hist_pct(s->late_hist, s->win_ticks, 95,
                                    s->win_max_lateness_us);
    out->lateness_max_us = s->win_max_lateness_us;
    out->work_p50_us = hist_pct(s->work_hist, s->win_ticks, 50,
                                s->win_max_work_us);
    out->work_p95_us = hist_pct(s->work_hist, s->win_ticks, 95,
                                s->win_max_work_us);
    out->work_max_us = s->win_max_work_us;
    out->interval_dev_max_us = s->win_max_interval_dev_us;
    out->reconfigurations = s->reconfigurations;

    KbmV66Verdict verdict;
    const char *next_pt;
    uint32_t period_us = out->period_us ? out->period_us : 4000u;
    if (!s->ticks) {
        verdict = KBM_V66_VERDICT_WAITING;
        next_pt = "ative o teclado/mouse (Enter no GTA) e jogue "
                  "alguns segundos; a medição começa sozinha";
    } else if (s->win_ticks < KBM_V66_MIN_WINDOW_TICKS) {
        verdict = KBM_V66_VERDICT_WARMING;
        next_pt = "jogue alguns segundos para a janela fechar";
    } else if (out->work_p95_us * 2u >= period_us ||
               out->work_max_us >= period_us) {
        /* Work itself eats half the period at p95 (or a whole
         * period once): the tick, not the wake-up, is the ceiling. */
        verdict = KBM_V66_VERDICT_WORK_HEAVY;
        next_pt = "o trabalho do tick está pesado; mande foto "
                  "desta linha para eu atacar o custo certo";
    } else if (s->win_skipped) {
        verdict = KBM_V66_VERDICT_SKIPPED;
        next_pt = "houve engasgo com prazo pulado; se a câmera "
                  "travar junto, mande foto desta linha";
    } else if (out->late_pct > 2u ||
               out->lateness_p95_us * 8u > period_us) {
        /* Starts late often but work is light: sleep/wake overshoot
         * is the named cause the counters support. */
        verdict = KBM_V66_VERDICT_WAKE_LATE;
        next_pt = "o tick acorda atrasado com trabalho leve; a "
                  "grade v66 segura a fase, mande foto se persistir";
    } else {
        verdict = KBM_V66_VERDICT_STABLE;
        next_pt = "cadência estável; nada a fazer";
    }
    copy_str(out->verdict, sizeof(out->verdict),
             kbm_v66_verdict_name(verdict));
    copy_str(out->next_action_pt, sizeof(out->next_action_pt),
             next_pt);
}

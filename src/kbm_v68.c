/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v68 — event-driven early wake of the injector.
 * See kbm_v68.h. Pure C, no allocation. */
#include "kbm_v68.h"
#include "kbm_v66.h"

#include <string.h>

/* Saved-wait histogram bucket upper bounds in us; last is overflow. */
static const uint32_t k_bounds[KBM_V68_HIST_BUCKETS] = {
    250u, 500u, 1000u, 2000u, 4000u, 8000u, 16000u, 0xffffffffu
};

const char *kbm_v68_decision_name(KbmV68Decision decision) {
    switch (decision) {
    case KBM_V68_WAIT_STALE_EVENT:  return "wait_stale_event";
    case KBM_V68_WAIT_SOON:         return "wait_grid_soon";
    case KBM_V68_WAIT_MIN_INTERVAL: return "wait_rate_cap";
    case KBM_V68_WAKE:              return "wake_early";
    case KBM_V68_WAIT_NONE:
    default:                        return "wait_no_event";
    }
}

const char *kbm_v68_verdict_name(KbmV68Verdict verdict) {
    switch (verdict) {
    case KBM_V68_VERDICT_WARMING: return "warming_up";
    case KBM_V68_VERDICT_ACTIVE:  return "early_wake_active";
    case KBM_V68_VERDICT_CAPPED:  return "rate_capped";
    case KBM_V68_VERDICT_GRID:    return "riding_grid";
    case KBM_V68_VERDICT_WAITING:
    default:                      return "waiting_events";
    }
}

void kbm_v68_init(KbmV68State *s) {
    memset(s, 0, sizeof(*s));
}

static void window_reset(KbmV68State *s, uint64_t now_ns) {
    s->window_start_ns = now_ns;
    s->win_wakes = 0;
    s->win_suppressed_soon = 0;
    s->win_suppressed_cap = 0;
    s->win_max_saved_us = 0;
    s->win_max_event_age_us = 0;
    s->win_saved_sum_us = 0;
    s->win_event_age_sum_us = 0;
    memset(s->saved_hist, 0, sizeof(s->saved_hist));
}

static void hist_add(uint32_t *hist, uint32_t us) {
    for (int i = 0; i < KBM_V68_HIST_BUCKETS; ++i) {
        if (us <= k_bounds[i]) { ++hist[i]; return; }
    }
    ++hist[KBM_V68_HIST_BUCKETS - 1];
}

static uint32_t hist_pct(const uint32_t *hist, uint32_t total,
                         int pct, uint32_t max_us) {
    if (!total) return 0;
    uint64_t need = ((uint64_t)total * (uint64_t)pct + 99u) / 100u;
    if (!need) need = 1;
    uint64_t acc = 0;
    for (int i = 0; i < KBM_V68_HIST_BUCKETS; ++i) {
        acc += hist[i];
        if (acc >= need)
            return i == KBM_V68_HIST_BUCKETS - 1 ? max_us
                                                 : k_bounds[i];
    }
    return max_us;
}

KbmV68Decision kbm_v68_decide(KbmV68State *s, int hz,
                              uint64_t now_ns,
                              uint64_t deadline_ns,
                              uint64_t last_tick_start_ns,
                              uint64_t pending_evt_ns) {
    if (!s) return KBM_V68_WAIT_NONE;
    int want_hz = kbm_v66_normalize_hz(hz);
    uint64_t period = kbm_v66_period_ns(want_hz);
    if (s->hz != want_hz) {
        /* Rate changed: old window mixes two periods; restart it.
         * Cumulative counters and the cap stamp survive. */
        s->hz = want_hz;
        window_reset(s, now_ns);
    } else if (now_ns >= s->window_start_ns &&
               now_ns - s->window_start_ns >= KBM_V68_WINDOW_NS &&
               (s->win_wakes || s->win_suppressed_soon ||
                s->win_suppressed_cap)) {
        window_reset(s, now_ns);
    }
    if (!pending_evt_ns) return KBM_V68_WAIT_NONE;
    /* An event stamped at/before the last tick start was already
     * served by that tick (the bridge clears the stamp when it
     * takes it; a leftover stamp must never wake). */
    if (last_tick_start_ns && pending_evt_ns <= last_tick_start_ns)
        return KBM_V68_WAIT_STALE_EVENT;
    uint64_t remaining = deadline_ns > now_ns
                             ? deadline_ns - now_ns : 0;
    if (remaining <= period / 4u) {
        if (s->last_counted_evt_ns != pending_evt_ns) {
            s->last_counted_evt_ns = pending_evt_ns;
            ++s->suppressed_soon;
            ++s->win_suppressed_soon;
        }
        return KBM_V68_WAIT_SOON;
    }
    uint64_t min_interval = period / 2u;
    if (min_interval < KBM_V68_MIN_INTERVAL_FLOOR_NS)
        min_interval = KBM_V68_MIN_INTERVAL_FLOOR_NS;
    if (s->last_early_start_ns &&
        now_ns >= s->last_early_start_ns &&
        now_ns - s->last_early_start_ns < min_interval) {
        if (s->last_counted_evt_ns != pending_evt_ns) {
            s->last_counted_evt_ns = pending_evt_ns;
            ++s->suppressed_cap;
            ++s->win_suppressed_cap;
        }
        return KBM_V68_WAIT_MIN_INTERVAL;
    }
    /* Wake: record what this event would have waited. */
    uint32_t saved_us = (uint32_t)(remaining / 1000u);
    uint32_t age_us = now_ns > pending_evt_ns
                          ? (uint32_t)((now_ns - pending_evt_ns) / 1000u)
                          : 0;
    s->last_early_start_ns = now_ns;
    s->last_counted_evt_ns = pending_evt_ns;
    ++s->wakes;
    ++s->win_wakes;
    if (saved_us > s->max_saved_us) s->max_saved_us = saved_us;
    if (age_us > s->max_event_age_us) s->max_event_age_us = age_us;
    if (saved_us > s->win_max_saved_us)
        s->win_max_saved_us = saved_us;
    if (age_us > s->win_max_event_age_us)
        s->win_max_event_age_us = age_us;
    s->win_saved_sum_us += saved_us;
    s->win_event_age_sum_us += age_us;
    hist_add(s->saved_hist, saved_us);
    return KBM_V68_WAKE;
}

static void copy_str(char *dst, size_t n, const char *src) {
    size_t len = strlen(src);
    if (len >= n) len = n - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

void kbm_v68_diag(const KbmV68State *s, int collected,
                  KbmV68Diag *out) {
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        copy_str(out->verdict, sizeof(out->verdict), "not_collected");
        copy_str(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem medição neste ambiente; no PS5 a linha v68 "
                 "mostra o despertar cedo real");
        return;
    }
    out->collected = 1;
    out->hz = s->hz;
    out->period_us = s->hz
        ? (uint32_t)(kbm_v66_period_ns(s->hz) / 1000u) : 0;
    out->wakes_total = s->wakes;
    out->window_wakes = s->win_wakes;
    out->window_suppressed_soon = s->win_suppressed_soon;
    out->window_suppressed_cap = s->win_suppressed_cap;
    out->saved_p50_us = hist_pct(s->saved_hist, s->win_wakes, 50,
                                 s->win_max_saved_us);
    out->saved_p95_us = hist_pct(s->saved_hist, s->win_wakes, 95,
                                 s->win_max_saved_us);
    out->saved_max_us = s->win_max_saved_us;
    out->saved_mean_us = s->win_wakes
        ? (uint32_t)(s->win_saved_sum_us / s->win_wakes) : 0;
    out->event_age_mean_us = s->win_wakes
        ? (uint32_t)(s->win_event_age_sum_us / s->win_wakes) : 0;
    out->event_age_max_us = s->win_max_event_age_us;

    uint32_t events = s->win_wakes + s->win_suppressed_soon +
                      s->win_suppressed_cap;
    KbmV68Verdict verdict;
    const char *next_pt;
    if (!s->wakes && !s->suppressed_soon && !s->suppressed_cap) {
        verdict = KBM_V68_VERDICT_WAITING;
        next_pt = "ative o teclado/mouse (Enter no GTA) e jogue "
                  "alguns segundos; o despertar começa sozinho";
    } else if (events < KBM_V68_MIN_WINDOW_EVENTS) {
        verdict = KBM_V68_VERDICT_WARMING;
        next_pt = "jogue alguns segundos para a janela fechar";
    } else if (s->win_suppressed_cap > s->win_wakes &&
               s->win_suppressed_cap >= s->win_suppressed_soon) {
        verdict = KBM_V68_VERDICT_CAPPED;
        next_pt = "muito evento entre batimentos; o teto segura "
                  "o custo, mande foto se a mira pesar";
    } else if (s->win_wakes >= s->win_suppressed_soon) {
        verdict = KBM_V68_VERDICT_ACTIVE;
        next_pt = "despertar cedo ativo, economizando espera; "
                  "nada a fazer";
    } else {
        verdict = KBM_V68_VERDICT_GRID;
        next_pt = "eventos caem perto do batimento e pegam a "
                  "grade; nada a fazer";
    }
    copy_str(out->verdict, sizeof(out->verdict),
             kbm_v68_verdict_name(verdict));
    copy_str(out->next_action_pt, sizeof(out->next_action_pt),
             next_pt);
}

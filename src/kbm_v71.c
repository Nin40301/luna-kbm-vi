/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v71 — optional anti-judder (see kbm_v71.h). */
#include "kbm_v71.h"
#include <stdio.h>
#include <string.h>

static int64_t iabs64(int64_t v) { return v < 0 ? -v : v; }
static int sign64(int64_t v) { return (v > 0) - (v < 0); }

void kbm_v71_init(KbmV71State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->k = 1;
    snprintf(s->last_action, sizeof(s->last_action), "identity");
}

int kbm_v71_set_enabled(KbmV71State *s, int enabled) {
    if (!s) return 0;
    s->enabled = enabled ? 1 : 0;
    return s->enabled;
}

int kbm_v71_k_for_interval(int hz, uint32_t interval_us) {
    if (hz <= 0) return 1;
    if (!interval_us) interval_us = KBM_V71_REPORT_US;
    uint32_t period_us = 1000000u / (uint32_t)hz;
    if (!period_us) return KBM_V71_MAX_K;
    int k = (int)((interval_us + period_us / 2) / period_us);
    if (k < 1) k = 1;
    if (k > KBM_V71_MAX_K) k = KBM_V71_MAX_K;
    return k;
}

int kbm_v71_k_for_hz(int hz) {
    return kbm_v71_k_for_interval(hz, KBM_V71_REPORT_US);
}

static void release_all(KbmV71State *s, int64_t in_x, int64_t in_y,
                        int64_t *out_x, int64_t *out_y,
                        const char *action) {
    *out_x = in_x + s->pending_x;
    *out_y = in_y + s->pending_y;
    s->pending_x = s->pending_y = 0;
    s->carry_x_milli = s->carry_y_milli = 0;
    s->pending_since_ns = 0;
    snprintf(s->last_action, sizeof(s->last_action), "%s", action);
}

void kbm_v71_step(KbmV71State *s, int hz, uint64_t now_ns,
                  int64_t in_x, int64_t in_y,
                  int64_t *out_x, int64_t *out_y) {
    kbm_v71_step_ex(s, hz, KBM_V71_REPORT_US, now_ns,
                    in_x, in_y, out_x, out_y);
}

void kbm_v71_step_ex(KbmV71State *s, int hz, uint32_t interval_us,
                     uint64_t now_ns, int64_t in_x, int64_t in_y,
                     int64_t *out_x, int64_t *out_y) {
    if (!s || !out_x || !out_y) return;
    if (!interval_us) interval_us = KBM_V71_REPORT_US;
    uint64_t max_pending_ns = KBM_V71_MAX_PENDING_NS;
    if (interval_us > KBM_V71_REPORT_US) {
        max_pending_ns = ((uint64_t)interval_us + 4000ull) * 1000ull;
        if (max_pending_ns > 20000000ull) max_pending_ns = 20000000ull;
    }
    s->flushes++;
    s->hz = hz;
    s->k = kbm_v71_k_for_interval(hz, interval_us);
    s->input_counts += iabs64(in_x) + iabs64(in_y);

    if (!s->enabled) {
        if (s->pending_x || s->pending_y) s->off_flushes++;
        release_all(s, in_x, in_y, out_x, out_y, "identity");
    } else if (iabs64(in_x) + iabs64(in_y) >= KBM_V71_FLICK_COUNTS) {
        s->bypass_flick++;
        release_all(s, in_x, in_y, out_x, out_y, "flick_bypass");
    } else if ((s->pending_x && in_x && sign64(in_x) != sign64(s->pending_x)) ||
               (s->pending_y && in_y && sign64(in_y) != sign64(s->pending_y))) {
        s->reversal_flushes++;
        release_all(s, in_x, in_y, out_x, out_y, "reversal_flush");
    } else if ((s->pending_x || s->pending_y) && s->pending_since_ns &&
               now_ns > s->pending_since_ns &&
               now_ns - s->pending_since_ns > max_pending_ns) {
        s->age_flushes++;
        release_all(s, in_x, in_y, out_x, out_y, "age_flush");
    } else if (s->k <= 1) {
        release_all(s, in_x, in_y, out_x, out_y, "identity_k1");
    } else {
        int was_zero = !s->pending_x && !s->pending_y;
        s->pending_x += in_x;
        s->pending_y += in_y;
        if (was_zero && (s->pending_x || s->pending_y))
            s->pending_since_ns = now_ns;
        /* Release pending/K with milli carry: exact conservation,
         * a lone count still lands within K ticks. */
        int64_t rel_x_milli = s->pending_x * 1000 / s->k + s->carry_x_milli;
        int64_t rel_y_milli = s->pending_y * 1000 / s->k + s->carry_y_milli;
        *out_x = rel_x_milli / 1000;
        *out_y = rel_y_milli / 1000;
        s->carry_x_milli = rel_x_milli - *out_x * 1000;
        s->carry_y_milli = rel_y_milli - *out_y * 1000;
        s->pending_x -= *out_x;
        s->pending_y -= *out_y;
        if (!s->pending_x && !s->pending_y) s->pending_since_ns = 0;
        if (s->pending_x || s->pending_y) s->smoothed_flushes++;
        snprintf(s->last_action, sizeof(s->last_action), "smoothed");
    }

    int64_t pend = iabs64(s->pending_x) + iabs64(s->pending_y);
    if (pend > s->max_pending) s->max_pending = pend;
    s->output_counts += iabs64(*out_x) + iabs64(*out_y);
}

void kbm_v71_diag(const KbmV71State *s, int collected,
                  KbmV71Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->collected = collected ? 1 : 0;
    out->k = 1;
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "anti-judder só existe no PS5; desligado por padrão, mira crua 1:1");
        return;
    }
    out->enabled = s->enabled;
    out->hz = s->hz;
    out->k = s->k;
    out->pending_x = s->pending_x;
    out->pending_y = s->pending_y;
    out->flushes = s->flushes;
    out->smoothed_flushes = s->smoothed_flushes;
    out->bypass_flick = s->bypass_flick;
    out->reversal_flushes = s->reversal_flushes;
    out->age_flushes = s->age_flushes;
    out->input_counts = s->input_counts;
    out->output_counts = s->output_counts;
    out->max_pending = s->max_pending;
    if (!s->enabled) {
        snprintf(out->verdict, sizeof(out->verdict), "off_raw_1_1");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "desligado: mira crua 1:1 igual à v70; ligue só se a câmera andar em degraus com mouse 125 Hz");
    } else if (s->k <= 1) {
        snprintf(out->verdict, sizeof(out->verdict), "on_identity_k1");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "ligado, mas neste Hz não há degrau para espalhar: saída idêntica à crua");
    } else if (!s->smoothed_flushes) {
        snprintf(out->verdict, sizeof(out->verdict), "on_waiting");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "ligado e aguardando movimento no GTA para espalhar os lotes");
    } else {
        snprintf(out->verdict, sizeof(out->verdict), "on_smoothing");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "ligado: lote espalhado em %d batimentos, counts conservados, flick sem atraso; desligue se preferir o cru", s->k);
    }
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v47 — measured polling / bottleneck verdict /
 * adaptive drain. See kbm_v47.h. Pure C, no allocation. */
#include "kbm_v47.h"

#include <string.h>

static const int k_buckets[] = {125, 250, 500, 1000, 2000, 4000, 8000};

const char *kbm_v47_verdict_name(KbmV47Verdict verdict) {
    switch (verdict) {
    case KBM_V47_VERDICT_IDLE:   return "idle_low_activity";
    case KBM_V47_VERDICT_DEVICE: return "device_nominal_limit";
    case KBM_V47_VERDICT_OK:     return "measured_ok";
    case KBM_V47_VERDICT_DRAIN:  return "drain_poll_timeout";
    case KBM_V47_VERDICT_BATCH:  return "batch_coalescing";
    case KBM_V47_VERDICT_BELOW:  return "below_nominal_unexplained";
    case KBM_V47_VERDICT_UNKNOWN:
    default:                     return "unknown_no_evidence";
    }
}

void kbm_v47_init(KbmV47State *s) {
    memset(s, 0, sizeof(*s));
    s->verdict = KBM_V47_VERDICT_UNKNOWN;
    s->poll_timeout_ms = KBM_V47_POLL_DEFAULT_MS;
}

int kbm_v47_classify_hz(int measured_hz) {
    int cls = 0;
    if (measured_hz <= 0) return 0;
    for (size_t i = 0; i < sizeof(k_buckets) / sizeof(k_buckets[0]); ++i) {
        /* Claim a bucket only at >= 80% of it: idle dilution and
         * window edges cost a few percent, never a whole bucket. */
        if (measured_hz * 5 >= k_buckets[i] * 4) cls = k_buckets[i];
    }
    return cls;
}

int kbm_v47_window_hz(uint32_t reports, uint32_t window_ms) {
    if (!reports || !window_ms) return 0;
    return (int)((uint64_t)reports * 1000u / window_ms);
}

int kbm_v47_gap_hz(uint32_t gap_p50_us, uint32_t gap_samples,
                   int *suspect) {
    if (suspect) *suspect = 0;
    if (gap_samples < KBM_V47_MIN_GAP_SAMPLES || !gap_p50_us) return 0;
    if (gap_p50_us < 100u) {
        /* Faster than the 125 us high-speed microframe: the stamps
         * were compressed by batching at drain time. That is batch
         * evidence, not a >8k polling claim. */
        if (suspect) *suspect = 1;
        return 0;
    }
    return (int)(1000000u / gap_p50_us);
}

KbmV47Verdict kbm_v47_note_window(KbmV47State *s,
                                  const KbmV47Window *w,
                                  uint64_t now_ns) {
    s->last = *w;
    ++s->windows;
    s->window_hz = kbm_v47_window_hz(w->reports, w->window_ms);
    s->gap_hz = kbm_v47_gap_hz(w->gap_p50_us, w->gap_samples,
                               &s->gap_suspect);
    /* Window rate is a lower bound (idle dilutes it); gap rate is
     * the active interval. The better evidence wins. */
    s->measured_hz = s->window_hz > s->gap_hz ? s->window_hz
                                               : s->gap_hz;

    if (!w->reports) {
        s->verdict = s->last_evidence_ns ? KBM_V47_VERDICT_IDLE
                                         : KBM_V47_VERDICT_UNKNOWN;
        return s->verdict;
    }
    if (w->reports < KBM_V47_MIN_REPORTS ||
        s->measured_hz * 5 < 125 * 4) {
        /* Too little activity to judge the device or the drain. */
        s->verdict = KBM_V47_VERDICT_IDLE;
        return s->verdict;
    }

    ++s->evidence_windows;
    s->last_evidence_ns = now_ns;
    s->class_hz = kbm_v47_classify_hz(s->measured_hz);
    if (s->class_hz > s->peak_class_hz)
        s->peak_class_hz = s->class_hz;

    int nominal = w->nominal_hz;
    int reaches_nominal = nominal > 0 &&
                          s->measured_hz * 5 >= nominal * 4;
    int late_dominant = w->reports >= 64u &&
        (uint64_t)w->poll_late * 100u >=
            (uint64_t)w->reports * KBM_V47_LATE_PCT;
    int batching = w->reports >= 64u &&
                   (w->max_batch >= KBM_V47_BATCH_THRESHOLD ||
                    s->gap_suspect);

    if (late_dominant && !reaches_nominal && s->class_hz <= 1000) {
        /* Completions are found only after the poll timeout and the
         * rate is capped at/below what the timeout allows: the
         * drain, not the device, is the ceiling. */
        s->verdict = KBM_V47_VERDICT_DRAIN;
    } else if (batching) {
        /* Rate may even be reached, but reports arrive coalesced:
         * latency is batched by the drain / one frame in flight. */
        s->verdict = KBM_V47_VERDICT_BATCH;
    } else if (late_dominant && !reaches_nominal) {
        s->verdict = KBM_V47_VERDICT_DRAIN;
    } else if (nominal > 0 && s->measured_hz * 2 < nominal) {
        /* Well below the descriptor rate with no drain/batch
         * evidence: firmware, activity pattern or host scheduling.
         * Named, not blamed on the drain without proof. */
        s->verdict = KBM_V47_VERDICT_BELOW;
    } else if (reaches_nominal && nominal <= 1000) {
        /* A low-rate device delivering its nominal rate: the device
         * is the ceiling (e.g. 125 Hz office mouse), not the LUNA. */
        s->verdict = KBM_V47_VERDICT_DEVICE;
    } else {
        s->verdict = KBM_V47_VERDICT_OK;
    }
    return s->verdict;
}

int kbm_v47_effective_class_hz(const KbmV47State *s, uint64_t now_ns) {
    if (!s->last_evidence_ns || !s->class_hz) return 0;
    if (now_ns < s->last_evidence_ns) return s->class_hz;
    if (now_ns - s->last_evidence_ns > KBM_V47_EVIDENCE_TTL_NS)
        return 0;
    return s->class_hz;
}

int kbm_v47_hs_proven(int nominal_hz, int usb_speed,
                      int effective_class_hz) {
    return usb_speed == 3 || nominal_hz >= 2000 ||
           effective_class_hz >= 2000;
}

int kbm_v47_drain_timeout_ms(KbmV47State *s, int nominal_hz,
                             int usb_speed, uint32_t active_age_ms,
                             int last_service_rc, int sleep_mode,
                             uint64_t now_ns) {
    int eff_class = kbm_v47_effective_class_hz(s, now_ns);
    int high_rate = kbm_v47_hs_proven(nominal_hz, usb_speed,
                                      eff_class) ||
                    nominal_hz >= 1000 || eff_class >= 1000;
    int timeout = KBM_V47_POLL_DEFAULT_MS;
    if (!sleep_mode && high_rate && last_service_rc >= 2) {
        /* Proven backlog: drain it now instead of waiting out the
         * timeout. Each 0 ms iteration handled >= 2 real
         * completions, and the first empty service returns to
         * 1/2 ms — this cannot busy-loop on an idle device. */
        timeout = KBM_V47_POLL_BACKLOG_MS;
        ++s->backlog_drains;
    } else if (!sleep_mode && high_rate &&
               active_age_ms <= KBM_V47_ACTIVE_AGE_MS) {
        timeout = KBM_V47_POLL_FAST_MS;
        ++s->fast_polls;
    }
    if (timeout != s->poll_timeout_ms) {
        s->poll_timeout_ms = timeout;
        ++s->drain_transitions;
    }
    return timeout;
}

void kbm_v47_diag(const KbmV47State *s, uint64_t now_ns,
                  KbmV47Diag *out) {
    memset(out, 0, sizeof(*out));
    out->measured_hz = s->measured_hz;
    out->window_hz = s->window_hz;
    out->gap_hz = s->gap_hz;
    out->class_hz = kbm_v47_effective_class_hz(s, now_ns);
    out->peak_class_hz = s->peak_class_hz;
    out->nominal_hz = s->last.nominal_hz;
    const char *name = kbm_v47_verdict_name(s->verdict);
    size_t n = strlen(name);
    if (n >= sizeof(out->verdict)) n = sizeof(out->verdict) - 1;
    memcpy(out->verdict, name, n);
    out->verdict[n] = '\0';
    out->poll_timeout_ms = s->poll_timeout_ms;
    out->hs_proven = kbm_v47_hs_proven(s->last.nominal_hz,
                                       s->last.usb_speed,
                                       out->class_hz);
    out->sleep_mode = s->last.sleep_mode;
    out->max_batch = s->last.max_batch;
    out->poll_late = s->last.poll_late;
    out->reports_window = s->last.reports;
    out->gap_p50_us = s->last.gap_p50_us;
    out->gap_p95_us = s->last.gap_p95_us;
    out->gap_p99_us = s->last.gap_p99_us;
    out->gap_max_us = s->last.gap_max_us;
    out->evidence_age_ms = s->last_evidence_ns
        ? (int)((now_ns > s->last_evidence_ns
                     ? now_ns - s->last_evidence_ns : 0) / 1000000ull)
        : -1;
    out->drain_transitions = s->drain_transitions;
    out->backlog_drains = s->backlog_drains;
}

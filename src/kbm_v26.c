/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v26 P0: raw-camera hysteresis, one-owner atomic dx/dy
 * accumulator and delivery stats. See kbm_v26.h for the contract.
 * Architecture recreated from PESQUISA-CAMERA-RAW-V26.md; no
 * third-party code.
 */
#include "kbm_v26.h"
#include <stdio.h>
#include <string.h>

static int64_t abs64(int64_t v) { return v < 0 ? -v : v; }

const char *kbm_v26_state_name(KbmV26State s) {
    switch (s) {
    case KBM_V26_RAW:  return "raw";
    case KBM_V26_HOLD: return "hold";
    default:           return "fallback";
    }
}

const char *kbm_v26_reason_name(KbmV26Reason r) {
    switch (r) {
    case KBM_V26_REASON_NONE:             return "none";
    case KBM_V26_REASON_NOT_GTA:          return "not_gta";
    case KBM_V26_REASON_HOOKS_OFF:        return "hooks_off";
    case KBM_V26_REASON_PAUSED:           return "paused";
    case KBM_V26_REASON_OVERLAY:          return "overlay";
    case KBM_V26_REASON_POINTER:          return "pointer";
    case KBM_V26_REASON_WEAPON_WHEEL:     return "weapon_wheel";
    case KBM_V26_REASON_STICK_MODE:       return "stick_mode";
    case KBM_V26_REASON_CALIB:            return "calib";
    case KBM_V26_REASON_MOUSE_DPAD:       return "mouse_dpad";
    case KBM_V26_REASON_HOOK_SILENT_IDLE: return "hook_silent_idle";
    case KBM_V26_REASON_HOOK_SILENT_MENU: return "hook_silent_menu";
    case KBM_V26_REASON_HOOK_UNKNOWN:     return "hook_unknown";
    default:                              return "unknown_reason";
    }
}

int kbm_v26_owner_raw(KbmV26State s) { return s == KBM_V26_RAW || s == KBM_V26_HOLD; }

void kbm_v26_hyst_init(KbmV26Hyst *h) {
    memset(h, 0, sizeof(*h));
    h->state = KBM_V26_FALLBACK;
    h->last_reason = KBM_V26_REASON_HOOK_UNKNOWN;
}

KbmV26Step kbm_v26_hyst_step(KbmV26Hyst *h, const KbmV26Input *in) {
    KbmV26Step st;
    memset(&st, 0, sizeof(st));
    st.prev = h->state;
    st.reason = KBM_V26_REASON_NONE;

    KbmV26State want;
    if (in->explicit_reason != KBM_V26_REASON_NONE) {
        /* Explicit signal (overlay/wheel/pointer/...): fall now. */
        want = KBM_V26_FALLBACK;
        st.reason = in->explicit_reason;
    } else if (in->hook_age_ms >= 0 && in->hook_age_ms <= KBM_V26_FRESH_MS) {
        want = KBM_V26_RAW;
    } else if (kbm_v26_owner_raw(h->state) && in->hook_age_ms >= 0 &&
               in->hook_age_ms <= KBM_V26_HOLD_GUARANTEED_MS) {
        /* Guaranteed window: a frame hitch up to 250 ms never hands
         * the mouse to the stick, moving or not. */
        want = KBM_V26_HOLD;
    } else if (kbm_v26_owner_raw(h->state) && in->hook_age_ms >= 0 &&
               in->hook_age_ms <= KBM_V26_HOLD_MAX_MS &&
               in->mouse_age_ms >= 0 &&
               in->mouse_age_ms <= KBM_V26_HOLD_GUARANTEED_MS) {
        /* Still moving through the silence: keep holding to 500 ms
         * before declaring menu, so a long frame keeps its motion
         * in the camera instead of the stick curve. */
        want = KBM_V26_HOLD;
    } else {
        want = KBM_V26_FALLBACK;
        if (in->hook_age_ms < 0)
            st.reason = KBM_V26_REASON_HOOK_UNKNOWN;
        else if (in->mouse_age_ms >= 0 &&
                 in->mouse_age_ms <= KBM_V26_HOLD_GUARANTEED_MS)
            st.reason = KBM_V26_REASON_HOOK_SILENT_MENU;
        else
            st.reason = KBM_V26_REASON_HOOK_SILENT_IDLE;
    }

    st.state = want;
    st.changed = want != st.prev;
    st.fell = kbm_v26_owner_raw(st.prev) && want == KBM_V26_FALLBACK;
    st.acquired = st.prev == KBM_V26_FALLBACK && want == KBM_V26_RAW;
    if (st.changed) {
        h->since_ms = in->now_ms;
        if (st.fell) ++h->falls;
        if (st.acquired) ++h->acquires;
        if (st.prev == KBM_V26_RAW && want == KBM_V26_HOLD) ++h->holds;
    }
    if (want == KBM_V26_FALLBACK) h->last_reason = st.reason;
    else st.reason = KBM_V26_REASON_NONE;
    h->state = want;
    return st;
}

/* ---- accumulator ------------------------------------------------------- */

void kbm_v26_accum_init(KbmV26Accum *a) {
    memset(a, 0, sizeof(*a));
    pthread_mutex_init(&a->lock, NULL);
}

void kbm_v26_accum_add_ex(KbmV26Accum *a, uint64_t now_ns,
                          int64_t dx_milli, int64_t dy_milli) {
    pthread_mutex_lock(&a->lock);
    if (a->count == KBM_V26_ACCUM_ENTRIES) {
        /* Full: the oldest report is dropped, counted, never silent. */
        const KbmV26Entry *old = &a->ring[a->head];
        a->dropped_overflow_dx += old->dx_milli;
        a->dropped_overflow_dy += old->dy_milli;
        a->head = (a->head + 1) % KBM_V26_ACCUM_ENTRIES;
        --a->count;
    }
    unsigned i = (a->head + a->count) % KBM_V26_ACCUM_ENTRIES;
    a->ring[i].t_ns = now_ns;
    a->ring[i].dx_milli = dx_milli;
    a->ring[i].dy_milli = dy_milli;
    ++a->count;
    a->fed_dx += dx_milli;
    a->fed_dy += dy_milli;
    ++a->reports;
    pthread_mutex_unlock(&a->lock);
}

void kbm_v26_accum_add(KbmV26Accum *a, uint64_t now_ms,
                       int64_t dx_milli, int64_t dy_milli) {
    kbm_v26_accum_add_ex(a, now_ms * 1000000ull, dx_milli, dy_milli);
}

void kbm_v26_accum_drain_ex(KbmV26Accum *a, uint64_t now_ns,
                            int64_t max_age_ns,
                            int64_t *out_dx_milli, int64_t *out_dy_milli,
                            int64_t *dropped_dx_milli,
                            int64_t *dropped_dy_milli,
                            KbmV26DrainInfo *info) {
    int64_t dx = 0, dy = 0, ddx = 0, ddy = 0;
    KbmV26DrainInfo inf;
    memset(&inf, 0, sizeof(inf));
    /* Counts-weighted age: sum(age_us * weight) / sum(weight),
     * weight = |dx|+|dy| milli-counts. Zero-weight batches (all
     * zero reports) fall back to the plain mean age. */
    uint64_t wsum = 0;
    long double wage = 0; /* age_us*weight can pass 64 bits at cap */
    uint64_t age_sum_us = 0;
    pthread_mutex_lock(&a->lock);
    while (a->count) {
        const KbmV26Entry *e = &a->ring[a->head];
        int future = e->t_ns > now_ns;
        uint64_t age_ns = future ? 0 : now_ns - e->t_ns;
        int stale = max_age_ns >= 0 && !future &&
                    age_ns > (uint64_t)max_age_ns;
        if (stale) {
            ddx += e->dx_milli;
            ddy += e->dy_milli;
            ++a->dropped_stale_reports;
            ++inf.stale_reports;
        } else {
            uint32_t age_us = (uint32_t)(age_ns / 1000ull);
            uint64_t w = (uint64_t)(e->dx_milli < 0 ? -e->dx_milli
                                                    : e->dx_milli) +
                         (uint64_t)(e->dy_milli < 0 ? -e->dy_milli
                                                    : e->dy_milli);
            dx += e->dx_milli;
            dy += e->dy_milli;
            if (!inf.reports || age_us > inf.oldest_age_us)
                inf.oldest_age_us = age_us;
            if (!inf.reports || age_us < inf.newest_age_us)
                inf.newest_age_us = age_us;
            if (future) ++inf.future_reports;
            ++inf.reports;
            wsum += w;
            wage += (long double)age_us * (long double)w;
            age_sum_us += age_us;
        }
        a->head = (a->head + 1) % KBM_V26_ACCUM_ENTRIES;
        --a->count;
    }
    a->head = 0;
    a->delivered_dx += dx;
    a->delivered_dy += dy;
    a->dropped_stale_dx += ddx;
    a->dropped_stale_dy += ddy;
    ++a->drains;
    pthread_mutex_unlock(&a->lock);
    if (inf.reports) {
        inf.weighted_age_us = wsum
            ? (uint32_t)(wage / (long double)wsum)
            : (uint32_t)(age_sum_us / inf.reports);
    }
    if (out_dx_milli) *out_dx_milli = dx;
    if (out_dy_milli) *out_dy_milli = dy;
    if (dropped_dx_milli) *dropped_dx_milli = ddx;
    if (dropped_dy_milli) *dropped_dy_milli = ddy;
    if (info) *info = inf;
}

void kbm_v26_accum_drain(KbmV26Accum *a, uint64_t now_ms, int max_age_ms,
                         int64_t *out_dx_milli, int64_t *out_dy_milli,
                         int64_t *dropped_dx_milli, int64_t *dropped_dy_milli) {
    kbm_v26_accum_drain_ex(a, now_ms * 1000000ull,
                           max_age_ms < 0 ? -1
                                          : (int64_t)max_age_ms * 1000000ll,
                           out_dx_milli, out_dy_milli,
                           dropped_dx_milli, dropped_dy_milli, NULL);
}

void kbm_v26_accum_drop_all(KbmV26Accum *a,
                            int64_t *out_dx_milli, int64_t *out_dy_milli) {
    int64_t dx = 0, dy = 0;
    pthread_mutex_lock(&a->lock);
    while (a->count) {
        const KbmV26Entry *e = &a->ring[a->head];
        dx += e->dx_milli;
        dy += e->dy_milli;
        a->head = (a->head + 1) % KBM_V26_ACCUM_ENTRIES;
        --a->count;
    }
    a->head = 0;
    a->dropped_transition_dx += dx;
    a->dropped_transition_dy += dy;
    pthread_mutex_unlock(&a->lock);
    if (out_dx_milli) *out_dx_milli = dx;
    if (out_dy_milli) *out_dy_milli = dy;
}

static void pending_locked(KbmV26Accum *a, int64_t *dx, int64_t *dy) {
    int64_t sx = 0, sy = 0;
    for (unsigned k = 0; k < a->count; ++k) {
        const KbmV26Entry *e = &a->ring[(a->head + k) % KBM_V26_ACCUM_ENTRIES];
        sx += e->dx_milli;
        sy += e->dy_milli;
    }
    *dx = sx;
    *dy = sy;
}

void kbm_v26_accum_pending(KbmV26Accum *a, int64_t *dx_milli, int64_t *dy_milli,
                           unsigned *entries) {
    int64_t dx = 0, dy = 0;
    pthread_mutex_lock(&a->lock);
    pending_locked(a, &dx, &dy);
    if (entries) *entries = a->count;
    pthread_mutex_unlock(&a->lock);
    if (dx_milli) *dx_milli = dx;
    if (dy_milli) *dy_milli = dy;
}

int kbm_v26_accum_conserved(KbmV26Accum *a) {
    int ok;
    pthread_mutex_lock(&a->lock);
    int64_t px, py;
    pending_locked(a, &px, &py);
    ok = a->fed_dx == a->delivered_dx + a->dropped_stale_dx +
             a->dropped_transition_dx + a->dropped_overflow_dx + px &&
         a->fed_dy == a->delivered_dy + a->dropped_stale_dy +
             a->dropped_transition_dy + a->dropped_overflow_dy + py;
    pthread_mutex_unlock(&a->lock);
    return ok;
}

/* ---- delivery stats ---------------------------------------------------- */

void kbm_v26_stats_init(KbmV26Stats *s) { memset(s, 0, sizeof(*s)); }

void kbm_v26_stats_report(KbmV26Stats *s, int raw_owner, unsigned clip_hits) {
    if (raw_owner) ++s->reports_raw;
    else ++s->reports_fallback;
    s->clip127 += clip_hits;
}

void kbm_v26_stats_flush(KbmV26Stats *s, int64_t dx_milli, int64_t dy_milli,
                         int64_t dropped_stale_dx_milli,
                         int64_t dropped_stale_dy_milli) {
    int64_t mag = abs64(dx_milli) + abs64(dy_milli);
    ++s->flushes;
    s->delivered_abs_milli += mag;
    if (mag > s->max_abs_delta_milli) s->max_abs_delta_milli = mag;
    s->dropped_stale_abs_milli +=
        abs64(dropped_stale_dx_milli) + abs64(dropped_stale_dy_milli);
}

void kbm_v26_stats_dropped_transition(KbmV26Stats *s, int64_t dx_milli,
                                      int64_t dy_milli) {
    s->dropped_transition_abs_milli += abs64(dx_milli) + abs64(dy_milli);
}

void kbm_v26_stats_transition(KbmV26Stats *s, const KbmV26Step *step) {
    if (step->acquired) ++s->acquires;
    if (step->prev == KBM_V26_RAW && step->state == KBM_V26_HOLD) ++s->holds;
    if (step->fell && step->reason > KBM_V26_REASON_NONE &&
        step->reason < KBM_V26_REASON_COUNT)
        ++s->falls_by_reason[step->reason];
}

void kbm_v26_stats_game_frames(KbmV26Stats *s, uint64_t n_frames,
                               int64_t delivered_abs_milli, int mouse_moving) {
    if (!n_frames) return;
    s->frames += n_frames;
    if (delivered_abs_milli > 0) {
        if (s->hole_candidate) ++s->holes;
        s->hole_candidate = 0;
        s->last_batch_moved = 1;
    } else if (mouse_moving && s->last_batch_moved) {
        /* Zero delivered while the mouse moved, right after a moving
         * batch: a hole if the next batch moves again. */
        s->hole_candidate = 1;
    } else if (!mouse_moving) {
        s->last_batch_moved = 0;
        s->hole_candidate = 0;
    }
}

void kbm_v26_stats_window_take(KbmV26Stats *s, KbmV26Stats *out) {
    *out = *s;
    int last = s->last_batch_moved, cand = s->hole_candidate;
    memset(s, 0, sizeof(*s));
    s->last_batch_moved = last;
    s->hole_candidate = cand;
}

int kbm_v26_stats_window_active(const KbmV26Stats *s) {
    if (s->reports_raw || s->reports_fallback || s->flushes || s->frames ||
        s->holes || s->clip127 || s->acquires || s->holds)
        return 1;
    for (int r = 1; r < KBM_V26_REASON_COUNT; ++r)
        if (s->falls_by_reason[r]) return 1;
    return 0;
}

int kbm_v26_format_log(char *buf, size_t n, KbmV26State state,
                       const KbmV26Stats *w,
                       int64_t pending_dx_milli, int64_t pending_dy_milli,
                       uint32_t gap_p50_us, uint32_t gap_p95_us) {
    if (!buf || !n) return 0;
    int len = snprintf(buf, n,
        "CAMERA-RAW 5s state=%s reports_raw=%llu reports_fallback=%llu "
        "flushes=%llu frames=%llu holes=%llu delivered_milli=%lld "
        "max_delta_milli=%lld dropped_stale_milli=%lld "
        "dropped_transition_milli=%lld clip127=%llu acquires=%llu holds=%llu "
        "pending_milli=%lld,%lld gap_us p50=%u p95=%u falls=",
        kbm_v26_state_name(state),
        (unsigned long long)w->reports_raw,
        (unsigned long long)w->reports_fallback,
        (unsigned long long)w->flushes,
        (unsigned long long)w->frames,
        (unsigned long long)w->holes,
        (long long)w->delivered_abs_milli,
        (long long)w->max_abs_delta_milli,
        (long long)w->dropped_stale_abs_milli,
        (long long)w->dropped_transition_abs_milli,
        (unsigned long long)w->clip127,
        (unsigned long long)w->acquires,
        (unsigned long long)w->holds,
        (long long)pending_dx_milli, (long long)pending_dy_milli,
        gap_p50_us, gap_p95_us);
    if (len < 0) { buf[0] = 0; return 0; }
    if ((size_t)len >= n) return (int)n - 1;
    int any = 0;
    for (int r = 1; r < KBM_V26_REASON_COUNT; ++r) {
        if (!w->falls_by_reason[r]) continue;
        int k = snprintf(buf + len, n - (size_t)len, "%s%s:%llu",
                         any ? "," : "", kbm_v26_reason_name((KbmV26Reason)r),
                         (unsigned long long)w->falls_by_reason[r]);
        if (k < 0 || (size_t)(len + k) >= n) return (int)n - 1;
        len += k;
        any = 1;
    }
    if (!any) {
        int k = snprintf(buf + len, n - (size_t)len, "none");
        if (k < 0 || (size_t)(len + k) >= n) return (int)n - 1;
        len += k;
    }
    return len;
}

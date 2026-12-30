/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v27 P1: measured zoom/ADS scale, one source. See kbm_v27.h.
 * Architecture recreated from PESQUISA-CAMERA-RAW-V26.md; no
 * third-party code. Integer-only decision path.
 */
#include "kbm_v27.h"
#include <stdio.h>
#include <string.h>

const char *kbm_v27_context_name(KbmV27Context c) {
    switch (c) {
    case KBM_V27_CTX_ADS:     return "ads";
    case KBM_V27_CTX_SCOPE:   return "scope";
    case KBM_V27_CTX_VEHICLE: return "vehicle";
    default:                  return "hip";
    }
}

const char *kbm_v27_source_name(KbmV27Source s) {
    switch (s) {
    case KBM_V27_SRC_GAME_ZOOM: return "game_zoom";
    case KBM_V27_SRC_LOCK_ZERO: return "lock_zero";
    default:                    return "fallback";
    }
}

const char *kbm_v27_reason_name(KbmV27Reason r) {
    switch (r) {
    case KBM_V27_REASON_NONE:             return "none";
    case KBM_V27_REASON_NO_SAMPLE:        return "no_sample";
    case KBM_V27_REASON_STALE_SAMPLE:     return "stale_sample";
    case KBM_V27_REASON_STALE_HOOK:       return "stale_hook";
    case KBM_V27_REASON_OUT_OF_RANGE:     return "out_of_range";
    case KBM_V27_REASON_AXIS_MISMATCH:    return "axis_mismatch";
    case KBM_V27_REASON_PARTIAL_ZERO:     return "partial_zero";
    case KBM_V27_REASON_ZERO_UNCONFIRMED: return "zero_unconfirmed";
    default:                              return "unknown_reason";
    }
}

static int fresh(int age_ms) {
    return age_ms >= 0 && age_ms <= KBM_V27_ZOOM_FRESH_MS;
}

void kbm_v27_lock_init(KbmV27Lock *l) { l->zero_streak = 0; }

int kbm_v27_lock_feed(KbmV27Lock *l, int zoom_valid, int zoom_x_milli,
                      int zoom_y_milli, int sample_age_ms, int hook_age_ms) {
    if (zoom_valid && zoom_x_milli == 0 && zoom_y_milli == 0 &&
        fresh(sample_age_ms) && fresh(hook_age_ms)) {
        if (l->zero_streak < 1000000) ++l->zero_streak;
    } else {
        l->zero_streak = 0;
    }
    return l->zero_streak;
}

static int clamp_pct(int pct) {
    if (pct < KBM_V27_PCT_MIN) return KBM_V27_PCT_MIN;
    if (pct > KBM_V27_PCT_MAX) return KBM_V27_PCT_MAX;
    return pct;
}

KbmV27Decision kbm_v27_decide(const KbmV27Input *in) {
    KbmV27Decision d;
    memset(&d, 0, sizeof(d));
    d.source = KBM_V27_SRC_FALLBACK;
    d.reason = KBM_V27_REASON_NO_SAMPLE;

    /* Gate the measured pair. Order matters for the named reason:
     * existence, freshness, then shape. */
    int usable = 0, lock = 0;
    if (!in->zoom_valid) {
        d.reason = KBM_V27_REASON_NO_SAMPLE;
    } else if (!fresh(in->sample_age_ms)) {
        d.reason = KBM_V27_REASON_STALE_SAMPLE;
    } else if (!fresh(in->hook_age_ms)) {
        d.reason = KBM_V27_REASON_STALE_HOOK;
    } else if (in->zoom_x_milli == 0 && in->zoom_y_milli == 0) {
        if (in->zero_streak >= KBM_V27_LOCK_SAMPLES) lock = 1;
        else d.reason = KBM_V27_REASON_ZERO_UNCONFIRMED;
    } else if (in->zoom_x_milli == 0 || in->zoom_y_milli == 0) {
        d.reason = KBM_V27_REASON_PARTIAL_ZERO;
    } else if (in->zoom_x_milli < KBM_V27_ZOOM_MIN_MILLI ||
               in->zoom_x_milli > KBM_V27_ZOOM_MAX_MILLI ||
               in->zoom_y_milli < KBM_V27_ZOOM_MIN_MILLI ||
               in->zoom_y_milli > KBM_V27_ZOOM_MAX_MILLI) {
        d.reason = KBM_V27_REASON_OUT_OF_RANGE;
    } else if (in->zoom_x_milli > 4 * in->zoom_y_milli ||
               in->zoom_y_milli > 4 * in->zoom_x_milli) {
        d.reason = KBM_V27_REASON_AXIS_MISMATCH;
    } else {
        usable = 1;
        d.reason = KBM_V27_REASON_NONE;
    }
    d.zoom_usable = usable;

    /* Context: vehicle > scope > ADS > hip. Scope needs a usable
     * measured zoom; without one ADS pct is the declared fallback. */
    if (in->in_vehicle) d.context = KBM_V27_CTX_VEHICLE;
    else if (in->ads_active && usable &&
             in->zoom_x_milli <= KBM_V27_SCOPE_MAX_MILLI)
        d.context = KBM_V27_CTX_SCOPE;
    else if (in->ads_active) d.context = KBM_V27_CTX_ADS;
    else d.context = KBM_V27_CTX_HIP;

    d.user_pct = d.context == KBM_V27_CTX_ADS ? clamp_pct(in->ads_pct)
               : d.context == KBM_V27_CTX_SCOPE ? clamp_pct(in->scope_pct)
               : d.context == KBM_V27_CTX_VEHICLE ? clamp_pct(in->vehicle_pct)
               : 100;

    if (lock) {
        d.source = KBM_V27_SRC_LOCK_ZERO;
        d.reason = KBM_V27_REASON_NONE;
        d.scale_x_milli = 0;
        d.scale_y_milli = 0;
    } else if (usable) {
        /* The one zoom source, user preference applied exactly once. */
        d.source = KBM_V27_SRC_GAME_ZOOM;
        d.scale_x_milli = in->zoom_x_milli * d.user_pct / 100;
        d.scale_y_milli = in->zoom_y_milli * d.user_pct / 100;
    } else {
        /* Declared v26 fallback: preference only, no zoom anywhere. */
        d.source = KBM_V27_SRC_FALLBACK;
        d.scale_x_milli = d.user_pct * 10; /* pct -> milli (100% = 1000) */
        d.scale_y_milli = d.user_pct * 10;
    }
    return d;
}

void kbm_v27_apply(const KbmV27Decision *d, int64_t dx_milli, int64_t dy_milli,
                   int64_t *out_dx_micro, int64_t *out_dy_micro) {
    /* milli-counts * milli-scale = micro-counts x1000; int64 headroom:
     * |dx_milli| <= 1e9 per feed chunk, scale <= 8000 -> 8e12. */
    *out_dx_micro = dx_milli * (int64_t)d->scale_x_milli;
    *out_dy_micro = dy_milli * (int64_t)d->scale_y_milli;
}

void kbm_v27_stats_init(KbmV27Stats *s) { memset(s, 0, sizeof(*s)); }

void kbm_v27_stats_flush(KbmV27Stats *s, const KbmV27Input *in,
                         const KbmV27Decision *d,
                         int64_t dx_milli, int64_t dy_milli) {
    if (d->source == KBM_V27_SRC_GAME_ZOOM) ++s->flushes_zoom;
    else if (d->source == KBM_V27_SRC_LOCK_ZERO) {
        ++s->flushes_lock;
        s->lock_dropped_abs_milli += (dx_milli < 0 ? -dx_milli : dx_milli) +
                                     (dy_milli < 0 ? -dy_milli : dy_milli);
    } else {
        ++s->flushes_fallback;
        if (d->reason >= 0 && d->reason < KBM_V27_REASON_COUNT)
            ++s->fallback_by_reason[d->reason];
    }
    s->last_zoom_x_milli = in->zoom_valid ? in->zoom_x_milli : 0;
    s->last_zoom_y_milli = in->zoom_valid ? in->zoom_y_milli : 0;
    s->last_scale_x_milli = d->scale_x_milli;
    s->last_scale_y_milli = d->scale_y_milli;
    s->last_user_pct = d->user_pct;
    s->last_context = d->context;
    s->last_source = d->source;
    s->last_reason = d->reason;
    s->have_last = 1;
}

void kbm_v27_stats_window_take(KbmV27Stats *s, KbmV27Stats *out) {
    *out = *s;
    KbmV27Stats keep = *s; /* last_* survives the window reset */
    memset(s, 0, sizeof(*s));
    s->last_zoom_x_milli = keep.last_zoom_x_milli;
    s->last_zoom_y_milli = keep.last_zoom_y_milli;
    s->last_scale_x_milli = keep.last_scale_x_milli;
    s->last_scale_y_milli = keep.last_scale_y_milli;
    s->last_user_pct = keep.last_user_pct;
    s->last_context = keep.last_context;
    s->last_source = keep.last_source;
    s->last_reason = keep.last_reason;
    s->have_last = keep.have_last;
}

int kbm_v27_stats_window_active(const KbmV27Stats *s) {
    return s->flushes_zoom || s->flushes_fallback || s->flushes_lock;
}

int kbm_v27_format_log(char *buf, size_t n, const KbmV27Stats *w) {
    char reasons[192];
    size_t off = 0;
    reasons[0] = 0;
    for (int r = 1; r < KBM_V27_REASON_COUNT; ++r) {
        if (!w->fallback_by_reason[r]) continue;
        int wrote = snprintf(reasons + off, sizeof(reasons) - off, "%s%s:%llu",
                             off ? "," : "", kbm_v27_reason_name((KbmV27Reason)r),
                             (unsigned long long)w->fallback_by_reason[r]);
        if (wrote < 0 || (size_t)wrote >= sizeof(reasons) - off) break;
        off += (size_t)wrote;
    }
    return snprintf(buf, n,
        "CAMERA-ZOOM 5s ctx=%s source=%s reason=%s zoom_milli=%d,%d "
        "scale_milli=%d,%d user_pct=%d flushes_zoom=%llu "
        "flushes_fallback=%llu flushes_lock=%llu lock_dropped_milli=%lld "
        "fallback=%s",
        kbm_v27_context_name(w->last_context),
        kbm_v27_source_name(w->last_source),
        kbm_v27_reason_name(w->last_reason),
        w->last_zoom_x_milli, w->last_zoom_y_milli,
        w->last_scale_x_milli, w->last_scale_y_milli, w->last_user_pct,
        (unsigned long long)w->flushes_zoom,
        (unsigned long long)w->flushes_fallback,
        (unsigned long long)w->flushes_lock,
        (long long)w->lock_dropped_abs_milli,
        reasons[0] ? reasons : "-");
}

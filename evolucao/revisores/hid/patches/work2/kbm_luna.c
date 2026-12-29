/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_luna.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static long long div_round_ll(long long a, long long b) {
    if (b <= 0) return 0;
    if (a >= 0) return (a + b / 2) / b;
    return -((-a + b / 2) / b);
}

int kbm_luna_calibrate(const KbmLunaCalibrationInput *in, KbmLunaCalibration *out) {
    if (!in || !out) return -1;
    memset(out, 0, sizeof(*out));
    snprintf(out->code, sizeof(out->code), "INVALID_INPUT");
    if (in->current_sens < 1 || in->current_sens > 50 ||
        in->measured_cm_x100 < 100 || in->measured_cm_x100 > 20000 ||
        in->measured_deg < 15 || in->measured_deg > 1440 ||
        in->desired_cm360_x100 < 500 || in->desired_cm360_x100 > 20000 ||
        (in->dpi != 0 && (in->dpi < 100 || in->dpi > 32000)))
        return -1;

    /* current cm/360 = measured_cm * 360 / measured_deg.
     * scale = current_cm360 / desired_cm360. */
    long long current_cm360 = div_round_ll((long long)in->measured_cm_x100 * 360, in->measured_deg);
    long long scale_milli = div_round_ll(current_cm360 * 1000, in->desired_cm360_x100);
    long long rec = div_round_ll((long long)in->current_sens * scale_milli, 1000);
    int clamped_rec = clampi((int)rec, 1, 50);

    out->valid = 1;
    out->clamped = clamped_rec != rec;
    out->current_cm360_x100 = (int)current_cm360;
    out->recommended_sens = clamped_rec;
    out->scale_milli = (int)scale_milli;
    out->recommended_ads_pct = clampi(in->ads_pct ? in->ads_pct : 75, 25, 400);
    out->recommended_yratio = clampi(in->yratio ? in->yratio : 95, 25, 400);
    if (in->dpi > 0) {
        /* counts/360 = DPI * inches per 360; cm -> inch = /2.54. */
        out->counts_per_360 = (int)div_round_ll((long long)in->dpi * in->desired_cm360_x100,
                                                254);
        out->edpi = in->dpi * clamped_rec / 10;
    }
    snprintf(out->code, sizeof(out->code), "%s",
             out->clamped ? "CLAMPED_TO_PROFILE_RANGE" : "OK");
    return 0;
}

void kbm_luna_health_init(KbmLunaHealth *h) {
    if (h) memset(h, 0, sizeof(*h));
}

void kbm_luna_health_report(KbmLunaHealth *h, uint64_t now_ns) {
    if (!h || !now_ns) return;
    if (h->last_ns && now_ns > h->last_ns) {
        uint64_t gap_ms = (now_ns - h->last_ns) / 1000000ull;
        if (gap_ms > 10000) gap_ms = 10000;
        h->ring_ms[h->ring_head] = (uint32_t)gap_ms;
        h->ring_head = (h->ring_head + 1) % KBM_LUNA_HEALTH_RING;
        if (h->ring_n < KBM_LUNA_HEALTH_RING) ++h->ring_n;
        h->total_gap_ms += gap_ms;
        if (gap_ms > h->max_gap_ms) h->max_gap_ms = (uint32_t)gap_ms;
        if (gap_ms > 50) ++h->gaps_over_50ms;
    }
    h->last_ns = now_ns;
    ++h->reports;
}

void kbm_luna_health_snapshot(const KbmLunaHealth *h, uint64_t now_ns,
                              KbmLunaHealthSnapshot *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->age_ms = -1;
    snprintf(out->status, sizeof(out->status), "unknown");
    if (!h) return;
    out->max_gap_ms = h->max_gap_ms;
    out->gaps_over_50ms = h->gaps_over_50ms;
    if (h->last_ns && now_ns >= h->last_ns)
        out->age_ms = (long long)((now_ns - h->last_ns) / 1000000ull);
    if (!h->ring_n) {
        if (out->age_ms > 2000) snprintf(out->status, sizeof(out->status), "silent");
        return;
    }
    uint64_t sum = 0;
    for (unsigned i = 0; i < h->ring_n; ++i) sum += h->ring_ms[i];
    long long avg_x10 = div_round_ll((long long)sum * 10, h->ring_n);
    uint64_t dev = 0;
    for (unsigned i = 0; i < h->ring_n; ++i) {
        long long d = (long long)h->ring_ms[i] * 10 - avg_x10;
        dev += (uint64_t)(d < 0 ? -d : d);
    }
    out->avg_gap_ms_x10 = (int)avg_x10;
    out->jitter_ms_x10 = (int)div_round_ll((long long)dev, h->ring_n);
    if (avg_x10 > 0) out->polling_hz = (int)div_round_ll(10000, avg_x10);
    if (out->age_ms > 2000) snprintf(out->status, sizeof(out->status), "silent");
    else if (h->gaps_over_50ms >= 3) snprintf(out->status, sizeof(out->status), "gappy");
    else if (out->jitter_ms_x10 > 50) snprintf(out->status, sizeof(out->status), "jittery");
    else snprintf(out->status, sizeof(out->status), "ok");
}

KbmLunaStuckAction kbm_luna_stuck_decision(int any_down, uint64_t down_since_ns,
                                           uint64_t last_report_ns, uint64_t now_ns) {
    if (!any_down || !down_since_ns || now_ns <= down_since_ns) return KBM_LUNA_STUCK_NONE;
    uint64_t held_ms = (now_ns - down_since_ns) / 1000000ull;
    if (held_ms < 15000) return KBM_LUNA_STUCK_NONE;
    uint64_t silent_ms = last_report_ns && now_ns > last_report_ns
        ? (now_ns - last_report_ns) / 1000000ull : held_ms;
    if (silent_ms >= 3000) return KBM_LUNA_STUCK_RELEASE;
    return KBM_LUNA_STUCK_WARN;
}

static int starts_ci(const char *s, const char *prefix) {
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) return 0;
        ++s; ++prefix;
    }
    return 1;
}

static int label_value_len(const char *s, size_t *label_len) {
    static const char *labels[] = {"token=", "token:", "authorization:", "api_key=",
                                   "apikey=", "secret=", "password="};
    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i) {
        if (starts_ci(s, labels[i])) {
            *label_len = strlen(labels[i]);
            return 1;
        }
    }
    return 0;
}

static int ipv4_len(const char *s) {
    int parts = 0;
    const char *p = s;
    while (parts < 4) {
        if (!isdigit((unsigned char)*p)) return 0;
        int digits = 0, value = 0;
        while (isdigit((unsigned char)*p) && digits < 3) {
            value = value * 10 + (*p - '0');
            ++p; ++digits;
        }
        if (value > 255 || isdigit((unsigned char)*p)) return 0;
        ++parts;
        if (parts < 4) {
            if (*p != '.') return 0;
            ++p;
        }
    }
    return (int)(p - s);
}

int kbm_luna_redact_diagnostic(const char *in, char *out, size_t out_n) {
    if (!in || !out || out_n == 0) return -1;
    size_t o = 0;
    for (size_t i = 0; in[i];) {
        size_t label_len = 0;
        const char *replacement = NULL;
        size_t skip = 0;
        if (label_value_len(in + i, &label_len)) {
            /* Keep the label, redact the value until whitespace/quote/comma. */
            if (o + label_len + 10 >= out_n) return -1;
            memcpy(out + o, in + i, label_len);
            o += label_len;
            i += label_len;
            while (in[i] == ' ' || in[i] == '\t') {
                if (o + 10 >= out_n) return -1;
                out[o++] = in[i++];
            }
            replacement = "[redacted]";
            while (in[i] && !isspace((unsigned char)in[i]) && in[i] != '"' &&
                   in[i] != '\'' && in[i] != ',' && in[i] != '&')
                ++i;
        } else if ((i == 0 || !(isdigit((unsigned char)in[i - 1]) || in[i - 1] == '.')) &&
                   (skip = (size_t)ipv4_len(in + i)) > 0) {
            replacement = "[ip]";
            i += skip;
        }
        if (replacement) {
            size_t rl = strlen(replacement);
            if (o + rl >= out_n) return -1;
            memcpy(out + o, replacement, rl);
            o += rl;
            continue;
        }
        if (o + 1 >= out_n) return -1;
        out[o++] = in[i++];
    }
    out[o] = 0;
    return (int)o;
}

uint64_t kbm_luna_checksum64(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = 1469598103934665603ull;
    if (!p) return h;
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

int kbm_luna_backup_manifest(const char *version, const char *name,
                             const void *data, size_t len,
                             char *out, size_t out_n) {
    if (!version || !name || !out || out_n == 0) return -1;
    int n = snprintf(out, out_n,
                     "LUNA KBM VI backup manifest\n"
                     "version=%s\n"
                     "name=%s\n"
                     "bytes=%zu\n"
                     "checksum_fnv1a64=%016llx\n"
                     "restore=verify checksum, keep previous folder, never overwrite the only copy\n",
                     version, name, len,
                     (unsigned long long)kbm_luna_checksum64(data, len));
    if (n < 0 || (size_t)n >= out_n) return -1;
    return n;
}

KbmLunaStuckAction kbm_luna_stuck_decision2(int any_down, uint64_t down_since_ns,
                                            uint64_t last_report_ns, uint64_t now_ns,
                                            int stream_healthy) {
    KbmLunaStuckAction a = kbm_luna_stuck_decision(any_down, down_since_ns,
                                                   last_report_ns, now_ns);
    if (a == KBM_LUNA_STUCK_RELEASE && stream_healthy)
        return KBM_LUNA_STUCK_WARN;
    return a;
}

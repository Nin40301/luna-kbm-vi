/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v48 — extended ugen scan range, sliced + cost-measured.
 * See kbm_v48.h for the design. Pure C, no allocation.
 */
#include "kbm_v48.h"
#include <stddef.h>
#include <string.h>

int kbm_v48_coord_at(unsigned index, KbmV48Coord *out) {
    if (!out || index >= KBM_V48_TOTAL_PATHS) return 0;
    if (index < KBM_V48_PRIMARY_PATHS) {
        out->bus = (int)(index / 30u);
        out->dev = KBM_V48_DEV_MIN + (int)(index % 30u);
        out->extended = 0;
        return 1;
    }
    unsigned e = index - KBM_V48_PRIMARY_PATHS;
    if (e < 62u) { /* bus 3, dev 2-63 */
        out->bus = 3;
        out->dev = KBM_V48_DEV_MIN + (int)e;
    } else {       /* bus 0-2, dev 32-63 */
        e -= 62u;
        out->bus = (int)(e / 32u);
        out->dev = 32 + (int)(e % 32u);
    }
    out->extended = 1;
    return 1;
}

int kbm_v48_is_extended(int bus, int dev) {
    if (bus < 0 || bus > KBM_V48_BUS_MAX ||
        dev < KBM_V48_DEV_MIN || dev > KBM_V48_DEV_MAX)
        return 0;
    return bus > KBM_V48_BUS_PRIMARY_MAX ||
           dev > KBM_V48_DEV_PRIMARY_MAX;
}

const char *kbm_v48_verdict_name(KbmV48Verdict verdict) {
    switch (verdict) {
    case KBM_V48_VERDICT_OK:   return "scan_cost_ok";
    case KBM_V48_VERDICT_COST: return "scan_cost_high_backoff";
    default:                   return "unknown_no_pass";
    }
}

void kbm_v48_init(KbmV48State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->slices = KBM_V48_SLICES_DEFAULT;
    s->verdict = KBM_V48_VERDICT_UNKNOWN;
}

unsigned kbm_v48_begin_pass(KbmV48State *s) {
    if (!s) return 0;
    if (s->slices < KBM_V48_SLICES_MIN) s->slices = KBM_V48_SLICES_MIN;
    if (s->slices > KBM_V48_SLICES_MAX) s->slices = KBM_V48_SLICES_MAX;
    s->slice = s->passes % s->slices;
    s->cur_paths = s->cur_probes = s->cur_skips = 0;
    s->cur_finds = s->cur_extended_finds = 0;
    s->in_pass = 1;
    return s->slice;
}

int kbm_v48_next(const KbmV48State *s, unsigned *cursor,
                 KbmV48Coord *out) {
    if (!cursor || !out) return 0;
    unsigned slices = s && s->slices ? s->slices
                                     : KBM_V48_SLICES_DEFAULT;
    unsigned slice = s ? s->slice % slices : 0;
    while (*cursor < KBM_V48_TOTAL_PATHS) {
        unsigned index = (*cursor)++;
        if (index >= KBM_V48_PRIMARY_PATHS) {
            unsigned e = index - KBM_V48_PRIMARY_PATHS;
            if (e % slices != slice) continue;
        }
        return kbm_v48_coord_at(index, out);
    }
    return 0;
}

void kbm_v48_note(KbmV48State *s, int extended, int skipped, int found) {
    if (!s) return;
    s->cur_paths++;
    if (skipped) {
        s->cur_skips++;
        return;
    }
    s->cur_probes++;
    if (found) {
        s->cur_finds++;
        if (extended) s->cur_extended_finds++;
    }
}

KbmV48Verdict kbm_v48_end_pass(KbmV48State *s, uint32_t duration_ms) {
    if (!s) return KBM_V48_VERDICT_UNKNOWN;
    s->last_paths = s->cur_paths;
    s->last_probes = s->cur_probes;
    s->last_skips = s->cur_skips;
    s->last_finds = s->cur_finds;
    s->last_extended_finds = s->cur_extended_finds;
    s->last_duration_ms = duration_ms;
    if (duration_ms > s->max_duration_ms)
        s->max_duration_ms = duration_ms;
    s->total_probes += s->cur_probes;
    s->total_skips += s->cur_skips;
    s->total_finds += s->cur_finds;
    s->total_extended_finds += s->cur_extended_finds;
    s->passes++;
    s->in_pass = 0;

    if (duration_ms > KBM_V48_COST_HIGH_MS) {
        s->fast_streak = 0;
        if (s->slices < KBM_V48_SLICES_MAX) {
            s->slices *= 2;
            if (s->slices > KBM_V48_SLICES_MAX)
                s->slices = KBM_V48_SLICES_MAX;
            s->backoffs++;
        }
        s->verdict = KBM_V48_VERDICT_COST;
    } else {
        s->verdict = KBM_V48_VERDICT_OK;
        if (duration_ms < KBM_V48_COST_LOW_MS) {
            if (++s->fast_streak >= KBM_V48_FAST_STREAK) {
                s->fast_streak = 0;
                if (s->slices > KBM_V48_SLICES_MIN) {
                    s->slices /= 2;
                    if (s->slices < KBM_V48_SLICES_MIN)
                        s->slices = KBM_V48_SLICES_MIN;
                    s->speedups++;
                }
            }
        } else {
            s->fast_streak = 0;
        }
    }
    return s->verdict;
}

unsigned kbm_v48_extended_per_pass(const KbmV48State *s) {
    unsigned slices = s && s->slices ? s->slices
                                     : KBM_V48_SLICES_DEFAULT;
    return (KBM_V48_EXTENDED_PATHS + slices - 1) / slices;
}

void kbm_v48_diag(const KbmV48State *s, KbmV48Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    KbmV48State empty;
    if (!s) { kbm_v48_init(&empty); s = &empty; }
    const char *name = kbm_v48_verdict_name(s->verdict);
    size_t n = strlen(name);
    if (n >= sizeof(out->verdict)) n = sizeof(out->verdict) - 1;
    memcpy(out->verdict, name, n);
    out->passes = s->passes;
    out->slices = s->slices ? s->slices : KBM_V48_SLICES_DEFAULT;
    out->slice = s->slice;
    out->primary_paths = KBM_V48_PRIMARY_PATHS;
    out->extended_paths = KBM_V48_EXTENDED_PATHS;
    out->extended_per_pass = kbm_v48_extended_per_pass(s);
    out->last_paths = s->last_paths;
    out->last_probes = s->last_probes;
    out->last_skips = s->last_skips;
    out->last_finds = s->last_finds;
    out->last_extended_finds = s->last_extended_finds;
    out->last_duration_ms = s->last_duration_ms;
    out->max_duration_ms = s->max_duration_ms;
    out->total_probes = s->total_probes;
    out->total_skips = s->total_skips;
    out->total_finds = s->total_finds;
    out->total_extended_finds = s->total_extended_finds;
    out->backoffs = s->backoffs;
    out->speedups = s->speedups;
}

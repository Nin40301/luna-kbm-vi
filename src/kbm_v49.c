/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v49 — absolute pointer to relative delta. See kbm_v49.h.
 * Pure C11, allocation-free; bit extraction mirrors kbm_hidcompat. */
#include "kbm_v49.h"
#include <string.h>

const char *kbm_v49_reason_name(KbmV49Reason reason) {
    switch (reason) {
    case KBM_V49_REASON_ACTIVE:       return "absolute_active";
    case KBM_V49_REASON_FIRST_SAMPLE: return "first_sample_rebase";
    case KBM_V49_REASON_STALE_REBASE: return "stale_rebase";
    case KBM_V49_REASON_JUMP_REBASE:  return "jump_rebase";
    case KBM_V49_REASON_TIP_RELEASED: return "tip_released";
    case KBM_V49_REASON_RELATIVE:     return "relative_preferred";
    case KBM_V49_REASON_NO_ABSOLUTE:  return "no_absolute_axes";
    case KBM_V49_REASON_UNKNOWN:
    default:                          return "unknown_no_sample";
    }
}

void kbm_v49_init(KbmV49State *s) {
    if (s) memset(s, 0, sizeof(*s));
}

void kbm_v49_reset(KbmV49State *s) {
    if (!s) return;
    s->have_pos = 0;
    s->rem_x = s->rem_y = 0;
    s->last_dx = s->last_dy = 0;
    if (s->reason == KBM_V49_REASON_ACTIVE)
        s->reason = KBM_V49_REASON_UNKNOWN;
}

/* Absolute axis = page 0x01 X/Y, variable, not relative, unsigned
 * logical range with a sane span. A signed absolute axis (some
 * digitizers centre at 0) is also a position: accept it when the
 * logical range is wide and not relative. Narrow signed ranges are
 * relative mice that forgot the relative flag — leave those to the
 * existing decoder, which already sign-extends them. */
static int axis_is_absolute(const KbmHidField *f, int32_t *span_out) {
    if (f->usage_page != 0x01) return 0;
    if (f->usage != 0x30 && f->usage != 0x31) return 0;
    if (f->flags & KBM_HID_FIELD_RELATIVE) return 0;
    if (f->flags & KBM_HID_FIELD_ARRAY) return 0;
    if (f->bit_size < 8 || f->bit_size > 32) return 0;
    int64_t span = (int64_t)f->logical_max - (int64_t)f->logical_min;
    if (span < 511) return 0; /* too narrow to be a position */
    if ((f->flags & KBM_HID_FIELD_SIGNED) && span < 4095) return 0;
    if (span_out) *span_out = span > 0x7fffffffLL ? 0x7fffffff
                                                  : (int32_t)span;
    return 1;
}

static int axis_is_relative(const KbmHidField *f) {
    if (f->usage_page != 0x01) return 0;
    if (f->usage != 0x30 && f->usage != 0x31) return 0;
    if (f->flags & KBM_HID_FIELD_ARRAY) return 0;
    if (f->flags & KBM_HID_FIELD_RELATIVE) return 1;
    /* Unsigned narrow axis: the existing decoder skips it as
     * absolute; signed narrow axis it decodes as relative. */
    return (f->flags & KBM_HID_FIELD_SIGNED) &&
           (int64_t)f->logical_max - f->logical_min < 4095;
}

int kbm_v49_map_has_absolute(const KbmHidReportMap *map,
                             int32_t *span_x, int32_t *span_y) {
    if (span_x) *span_x = 0;
    if (span_y) *span_y = 0;
    if (!map) return 0;
    int have_x = 0, have_y = 0, rel_x = 0, rel_y = 0;
    int32_t sx = 0, sy = 0;
    for (int i = 0; i < map->field_count; i++) {
        const KbmHidField *f = &map->fields[i];
        int32_t span = 0;
        if (axis_is_absolute(f, &span)) {
            if (f->usage == 0x30 && !have_x) { have_x = 1; sx = span; }
            if (f->usage == 0x31 && !have_y) { have_y = 1; sy = span; }
        } else if (axis_is_relative(f)) {
            if (f->usage == 0x30) rel_x = 1;
            if (f->usage == 0x31) rel_y = 1;
        }
    }
    if (rel_x && rel_y) return 0; /* relative pipeline wins */
    if (!have_x || !have_y) return 0;
    if (span_x) *span_x = sx;
    if (span_y) *span_y = sy;
    return 1;
}

static int extract_bits(const uint8_t *report, size_t len,
                        uint32_t bit_off, uint8_t bit_size,
                        uint32_t *out) {
    if (bit_size == 0 || bit_size > 32) return 0;
    if ((size_t)bit_off + bit_size > len * 8) return 0;
    uint32_t v = 0;
    for (int b = 0; b < bit_size; b++) {
        size_t pos = (size_t)bit_off + (size_t)b;
        if (report[pos / 8] & (1u << (pos % 8))) v |= 1u << b;
    }
    *out = v;
    return 1;
}

static int field_in_report(const KbmHidReportMap *map,
                           const KbmHidField *f,
                           const uint8_t *report, size_t len) {
    if (!map->has_report_id) return 1;
    return len >= 1 && report[0] == f->report_id;
}

static int32_t sign_extend(uint32_t v, uint8_t bits) {
    if (bits >= 32) return (int32_t)v;
    if (v & (1u << (bits - 1)))
        return (int32_t)(v | (~0u << bits));
    return (int32_t)v;
}

/* Scale a position delta to virtual counts with remainder carry:
 * counts = (delta * FULL_SWEEP + rem) / span, rem keeps the rest.
 * Truncation toward zero keeps the remainder sign-consistent. */
static int32_t scale_delta(int64_t delta, int32_t span, int64_t *rem) {
    if (span <= 0) return 0;
    int64_t num = delta * KBM_V49_FULL_SWEEP_COUNTS + *rem;
    int64_t counts = num / span;
    *rem = num - counts * span;
    if (counts > 0x7fffffffLL) counts = 0x7fffffffLL;
    if (counts < -0x7fffffffLL) counts = -0x7fffffffLL;
    return (int32_t)counts;
}

int kbm_v49_decode(KbmV49State *s, const KbmHidReportMap *map,
                   const uint8_t *report, size_t len, uint64_t now_ns,
                   int32_t *dx_out, int32_t *dy_out) {
    if (dx_out) *dx_out = 0;
    if (dy_out) *dy_out = 0;
    if (!s || !map || !report || len == 0) return 0;

    const KbmHidField *fx = NULL, *fy = NULL;
    int rel_x = 0, rel_y = 0;
    int tip_present = 0, tip_down = 1, range_present = 0, in_range = 1;
    for (int i = 0; i < map->field_count; i++) {
        const KbmHidField *f = &map->fields[i];
        if (!field_in_report(map, f, report, len)) continue;
        int32_t span = 0;
        if (axis_is_absolute(f, &span)) {
            if (f->usage == 0x30 && !fx) fx = f;
            if (f->usage == 0x31 && !fy) fy = f;
        } else if (axis_is_relative(f)) {
            if (f->usage == 0x30) rel_x = 1;
            if (f->usage == 0x31) rel_y = 1;
        }
        /* Digitizer page 0x0D: 0x42 Tip Switch, 0x32 In Range. */
        if (f->usage_page == 0x0D && f->bit_size == 1 &&
            (f->usage == 0x42 || f->usage == 0x32)) {
            uint32_t v = 0;
            uint32_t off = (uint32_t)f->bit_offset +
                           (map->has_report_id ? 8u : 0u);
            if (extract_bits(report, len, off, 1, &v)) {
                if (f->usage == 0x42) { tip_present = 1; tip_down = !!v; }
                else { range_present = 1; in_range = !!v; }
            }
        }
    }
    if (rel_x && rel_y) {
        ++s->relative_seen;
        s->reason = KBM_V49_REASON_RELATIVE;
        return 0;
    }
    if (!fx || !fy) {
        if (s->reason == KBM_V49_REASON_UNKNOWN)
            s->reason = KBM_V49_REASON_NO_ABSOLUTE;
        return 0;
    }
    uint32_t raw_x = 0, raw_y = 0;
    uint32_t off_x = (uint32_t)fx->bit_offset +
                     (map->has_report_id ? 8u : 0u);
    uint32_t off_y = (uint32_t)fy->bit_offset +
                     (map->has_report_id ? 8u : 0u);
    if (!extract_bits(report, len, off_x, fx->bit_size, &raw_x) ||
        !extract_bits(report, len, off_y, fy->bit_size, &raw_y))
        return 0; /* short report: no position, keep baseline */

    int32_t span_x = 0, span_y = 0;
    axis_is_absolute(fx, &span_x);
    axis_is_absolute(fy, &span_y);
    int64_t pos_x = (fx->flags & KBM_HID_FIELD_SIGNED)
                        ? sign_extend(raw_x, fx->bit_size)
                        : (int64_t)raw_x;
    int64_t pos_y = (fy->flags & KBM_HID_FIELD_SIGNED)
                        ? sign_extend(raw_y, fy->bit_size)
                        : (int64_t)raw_y;
    int clamped = 0;
    if (pos_x < fx->logical_min) { pos_x = fx->logical_min; clamped = 1; }
    if (pos_x > fx->logical_max) { pos_x = fx->logical_max; clamped = 1; }
    if (pos_y < fy->logical_min) { pos_y = fy->logical_min; clamped = 1; }
    if (pos_y > fy->logical_max) { pos_y = fy->logical_max; clamped = 1; }
    if (clamped) ++s->clamped;
    ++s->reports;
    s->range_x = span_x;
    s->range_y = span_y;

    /* Tip lifted / out of range: the next touch is a new baseline. */
    if ((tip_present && !tip_down) || (range_present && !in_range)) {
        if (s->have_pos) ++s->tip_releases;
        s->have_pos = 0;
        s->rem_x = s->rem_y = 0;
        s->last_dx = s->last_dy = 0;
        s->last_ns = now_ns;
        s->reason = KBM_V49_REASON_TIP_RELEASED;
        return 1;
    }

    int rebase = 0;
    KbmV49Reason why = KBM_V49_REASON_ACTIVE;
    if (!s->have_pos) {
        rebase = 1; why = KBM_V49_REASON_FIRST_SAMPLE;
    } else if (span_x != s->span_x || span_y != s->span_y) {
        rebase = 1; why = KBM_V49_REASON_FIRST_SAMPLE;
    } else if (now_ns > s->last_ns &&
               now_ns - s->last_ns > KBM_V49_STALE_NS) {
        rebase = 1; why = KBM_V49_REASON_STALE_REBASE; ++s->stale;
    } else {
        int64_t jx = pos_x - s->last_x, jy = pos_y - s->last_y;
        if (jx < 0) jx = -jx;
        if (jy < 0) jy = -jy;
        if (jx > span_x / KBM_V49_JUMP_DIVISOR ||
            jy > span_y / KBM_V49_JUMP_DIVISOR) {
            rebase = 1; why = KBM_V49_REASON_JUMP_REBASE; ++s->jumps;
        }
    }
    if (rebase) {
        ++s->rebases;
        s->have_pos = 1;
        s->last_x = (int32_t)pos_x;
        s->last_y = (int32_t)pos_y;
        s->span_x = span_x;
        s->span_y = span_y;
        s->rem_x = s->rem_y = 0;
        s->last_dx = s->last_dy = 0;
        s->last_ns = now_ns;
        s->reason = why;
        return 1;
    }

    int32_t dx = scale_delta(pos_x - s->last_x, span_x, &s->rem_x);
    int32_t dy = scale_delta(pos_y - s->last_y, span_y, &s->rem_y);
    s->last_x = (int32_t)pos_x;
    s->last_y = (int32_t)pos_y;
    s->last_ns = now_ns;
    s->last_dx = dx;
    s->last_dy = dy;
    ++s->emitted;
    s->reason = KBM_V49_REASON_ACTIVE;
    if (dx_out) *dx_out = dx;
    if (dy_out) *dy_out = dy;
    return 1;
}

void kbm_v49_diag(const KbmV49State *s, KbmV49Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    KbmV49Reason reason = s ? s->reason : KBM_V49_REASON_UNKNOWN;
    const char *name = kbm_v49_reason_name(reason);
    size_t n = strlen(name);
    if (n >= sizeof(out->reason)) n = sizeof(out->reason) - 1;
    memcpy(out->reason, name, n);
    out->reason[n] = 0;
    if (!s) return;
    out->reports = s->reports;
    out->emitted = s->emitted;
    out->rebases = s->rebases;
    out->jumps = s->jumps;
    out->stale = s->stale;
    out->tip_releases = s->tip_releases;
    out->clamped = s->clamped;
    out->relative_seen = s->relative_seen;
    out->last_dx = s->last_dx;
    out->last_dy = s->last_dy;
    out->range_x = s->range_x;
    out->range_y = s->range_y;
    out->active = s->have_pos && s->reason == KBM_V49_REASON_ACTIVE;
}

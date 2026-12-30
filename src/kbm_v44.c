/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v44 — receiver resync helpers (see kbm_v44.h). */
#include "kbm_v44.h"
#include <string.h>

void kbm_v44_init(KbmV44Resync *st) {
    if (!st) return;
    memset(st, 0, sizeof(*st));
}

KbmV44Action kbm_v44_decide(KbmV44Resync *st, int held,
                            uint64_t last_report_ns, uint64_t now_ns,
                            int stream_healthy) {
    if (!st) return KBM_V44_NONE;
    if (!held) {
        /* Episode over: a later hold starts with a clean streak. */
        st->consec_fail = 0;
        st->escalated = 0;
        return KBM_V44_NONE;
    }
    if (!stream_healthy) return KBM_V44_NONE; /* anti-stuck releases */
    if (!last_report_ns || now_ns <= last_report_ns) return KBM_V44_NONE;
    if (now_ns - last_report_ns <= KBM_V44_SILENCE_NS) return KBM_V44_NONE;
    if (st->consec_fail >= KBM_V44_MAX_CONSEC_FAIL) {
        if (st->escalated) return KBM_V44_NONE;
        st->escalated = 1;
        return KBM_V44_ESCALATE;
    }
    if (st->last_attempt_ns) {
        if (now_ns <= st->last_attempt_ns) return KBM_V44_NONE;
        if (now_ns - st->last_attempt_ns < KBM_V44_RATE_LIMIT_NS)
            return KBM_V44_NONE;
    }
    return KBM_V44_GET_REPORT;
}

void kbm_v44_note_attempt(KbmV44Resync *st, uint64_t now_ns, int ok) {
    if (!st) return;
    ++st->attempts;
    st->last_attempt_ns = now_ns;
    if (ok) {
        ++st->ok;
        st->consec_fail = 0;
        st->escalated = 0;
    } else {
        ++st->fail;
        ++st->consec_fail;
    }
}

void kbm_v44_note_real_report(KbmV44Resync *st) {
    if (!st) return;
    st->consec_fail = 0;
    st->escalated = 0;
    st->last_attempt_ns = 0;
}

uint16_t kbm_v44_get_report_wvalue(uint8_t report_id, uint8_t *b_request) {
    if (b_request) *b_request = 0x01; /* GET_REPORT */
    return (uint16_t)((1u << 8) | report_id); /* type 1 = Input */
}

KbmV44Resp kbm_v44_classify(int ioctl_rc, const uint8_t *buf, int len,
                            int has_report_id) {
    if (ioctl_rc != 0 || len < 0) return KBM_V44_RESP_ERROR;
    if (len == 0) return KBM_V44_RESP_EMPTY;
    if (!buf) return KBM_V44_RESP_ERROR;
    int start = has_report_id ? 1 : 0;
    if (len <= start) return KBM_V44_RESP_EMPTY; /* ID byte only */
    for (int i = start; i < len; ++i)
        if (buf[i]) return KBM_V44_RESP_STATE;
    return KBM_V44_RESP_EMPTY;
}

const char *kbm_v44_resp_name(KbmV44Resp resp) {
    switch (resp) {
    case KBM_V44_RESP_EMPTY: return "released";
    case KBM_V44_RESP_STATE: return "held";
    default: return "error";
    }
}

uint8_t kbm_v44_report_id(const KbmHidReportMap *map, int kind) {
    if (!map || !map->has_report_id) return 0;
    for (int i = 0; i < map->field_count; ++i) {
        const KbmHidField *f = &map->fields[i];
        if (kind == 1 && f->usage_page == 0x07)
            return f->report_id;
        if (kind == 2 &&
            ((f->usage_page == 0x01 && (f->usage == 0x30 || f->usage == 0x31)) ||
             f->usage_page == 0x09))
            return f->report_id;
    }
    return 0;
}

int kbm_v44_zero_mouse_motion(const KbmHidReportMap *map,
                              uint8_t *buf, size_t len) {
    if (!buf || len == 0) return 0;
    if (map && map->has_mouse) {
        int zeroed = 0;
        for (int i = 0; i < map->field_count; ++i) {
            const KbmHidField *f = &map->fields[i];
            if (f->usage_page != 0x01) continue;
            if (f->usage != 0x30 && f->usage != 0x31 && f->usage != 0x38)
                continue; /* X, Y, wheel only; buttons stay */
            size_t bit = (size_t)f->bit_offset +
                         (map->has_report_id ? 8u : 0u);
            size_t bits = (size_t)f->bit_size * f->report_count;
            for (size_t b = 0; b < bits; ++b) {
                size_t p = bit + b;
                if (p / 8 < len)
                    buf[p / 8] &= (uint8_t)~(1u << (p % 8));
            }
            ++zeroed;
        }
        return zeroed; /* proven layout: never guess boot offsets */
    }
    /* Boot layout: [buttons, dx, dy, wheel]. Keep buttons only. */
    int zeroed = 0;
    for (size_t i = 1; i < len; ++i) {
        buf[i] = 0;
        ++zeroed;
    }
    return zeroed;
}

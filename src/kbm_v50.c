/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v50 — large HID descriptor/report caps + verdict.
 * See kbm_v50.h. Pure C, no allocation, no new imports (E04 rule).
 */
#include "kbm_v50.h"
#include <string.h>

const char *kbm_v50_verdict_name(KbmV50Verdict verdict) {
    switch (verdict) {
    case KBM_V50_VERDICT_STANDARD:  return "standard_within_v49_caps";
    case KBM_V50_VERDICT_LARGE_OK:  return "large_accepted_v50";
    case KBM_V50_VERDICT_OVER_CAP:  return "over_v50_cap_refused";
    default:                        return "unknown_no_descriptor";
    }
}

KbmV50Verdict kbm_v50_classify(uint32_t desc_len, uint32_t fields,
                               uint32_t report_bytes) {
    if (desc_len == 0 && fields == 0 && report_bytes == 0)
        return KBM_V50_VERDICT_UNKNOWN;
    if (desc_len > KBM_HID_MAX_DESC_BYTES ||
        fields > KBM_HID_MAX_FIELDS ||
        report_bytes > KBM_HID_MAX_REPORT_BYTES)
        return KBM_V50_VERDICT_OVER_CAP;
    if (desc_len > KBM_V50_OLD_MAX_DESC_BYTES ||
        fields > KBM_V50_OLD_MAX_FIELDS ||
        report_bytes > KBM_V50_OLD_MAX_REPORT_BYTES)
        return KBM_V50_VERDICT_LARGE_OK;
    return KBM_V50_VERDICT_STANDARD;
}

void kbm_v50_init(KbmV50State *s) {
    if (s) memset(s, 0, sizeof(*s));
}

void kbm_v50_record(KbmV50State *s, uint32_t desc_len, uint32_t fields,
                    uint32_t report_bytes, int parse_ok) {
    if (!s) return;
    KbmV50Verdict v = kbm_v50_classify(desc_len, fields, report_bytes);
    s->last_desc_len = desc_len;
    s->last_fields = fields;
    s->last_report = report_bytes;
    if (desc_len > s->max_desc_len) s->max_desc_len = desc_len;
    if (fields > s->max_fields) s->max_fields = fields;
    if (report_bytes > s->max_report) s->max_report = report_bytes;
    if (parse_ok) {
        s->parsed++;
        if (v == KBM_V50_VERDICT_LARGE_OK) s->large_ok++;
        /* A parsed map cannot be over the v50 caps by construction;
         * if the sizes say otherwise the parse truncated something,
         * so keep the honest over-cap verdict. */
        s->verdict = v == KBM_V50_VERDICT_UNKNOWN
                         ? KBM_V50_VERDICT_STANDARD : v;
    } else if (v == KBM_V50_VERDICT_OVER_CAP) {
        s->over_cap++;
        s->verdict = KBM_V50_VERDICT_OVER_CAP;
    } else {
        s->parse_fail++;
        s->verdict = v;
    }
}

void kbm_v50_diag(const KbmV50State *s, KbmV50Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->cap_desc = KBM_HID_MAX_DESC_BYTES;
    out->cap_fields = KBM_HID_MAX_FIELDS;
    out->cap_report = KBM_HID_MAX_REPORT_BYTES;
    KbmV50Verdict v = s ? s->verdict : KBM_V50_VERDICT_UNKNOWN;
    const char *name = kbm_v50_verdict_name(v);
    size_t n = strlen(name);
    if (n >= sizeof(out->verdict)) n = sizeof(out->verdict) - 1;
    memcpy(out->verdict, name, n);
    out->verdict[n] = 0;
    if (!s) return;
    out->parsed = s->parsed;
    out->large_ok = s->large_ok;
    out->over_cap = s->over_cap;
    out->parse_fail = s->parse_fail;
    out->max_desc_len = s->max_desc_len;
    out->max_fields = s->max_fields;
    out->max_report = s->max_report;
    out->last_desc_len = s->last_desc_len;
    out->last_fields = s->last_fields;
    out->last_report = s->last_report;
    out->large_active = v == KBM_V50_VERDICT_LARGE_OK;
}

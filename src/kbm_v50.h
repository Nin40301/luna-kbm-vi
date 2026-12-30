/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v50 — HID amplo: descriptor/report grandes.
 *
 * Gap closed: until v49 a report descriptor over 4096 bytes was
 * rejected outright, a map over 384 expanded fields silently dropped
 * the tail fields, and an input report over 64 bytes was truncated
 * at every stage (parser max_input_bytes, USB_FS buffer, bridge
 * request length). Composite gamer keyboards/mice (NKRO bitmap +
 * consumer + macro collections in one descriptor, MMO mice with
 * long reports) died or lost keys/buttons with no named reason.
 *
 * v50 doubles the three caps end to end (descriptor 8192 B, fields
 * 768, report 128 B) and records every parsed map against the old
 * caps, so the /test page can prove a large device was accepted
 * because of v50 — or name exactly which cap a still-larger device
 * exceeds. Pure C, no allocation.
 */
#pragma once
#include <stdint.h>
#include "kbm_hidcompat.h"

/* Caps before v50 (what v49 accepted). */
#define KBM_V50_OLD_MAX_DESC_BYTES   4096
#define KBM_V50_OLD_MAX_FIELDS       384
#define KBM_V50_OLD_MAX_REPORT_BYTES 64

typedef enum {
    KBM_V50_VERDICT_UNKNOWN = 0, /* no descriptor parsed yet */
    KBM_V50_VERDICT_STANDARD,    /* fits the old v49 caps */
    KBM_V50_VERDICT_LARGE_OK,    /* over an old cap, parsed by v50 */
    KBM_V50_VERDICT_OVER_CAP     /* over a v50 cap: refused/truncated */
} KbmV50Verdict;

/* "unknown_no_descriptor" | "standard_within_v49_caps" |
 * "large_accepted_v50" | "over_v50_cap_refused" */
const char *kbm_v50_verdict_name(KbmV50Verdict verdict);

/* Classify one descriptor/map against old and new caps.
 * desc_len = declared descriptor length, fields = expanded field
 * count (0 when parse failed), report_bytes = max_input_bytes. */
KbmV50Verdict kbm_v50_classify(uint32_t desc_len, uint32_t fields,
                               uint32_t report_bytes);

typedef struct {
    uint32_t parsed;        /* descriptors parsed OK */
    uint32_t large_ok;      /* parsed only thanks to v50 caps */
    uint32_t over_cap;      /* refused/truncated over a v50 cap */
    uint32_t parse_fail;    /* other parse failures */
    uint32_t max_desc_len;  /* largest declared descriptor seen */
    uint32_t max_fields;    /* largest expanded field count seen */
    uint32_t max_report;    /* largest max_input_bytes seen */
    uint32_t last_desc_len;
    uint32_t last_fields;
    uint32_t last_report;
    KbmV50Verdict verdict;  /* verdict of the last recorded map */
} KbmV50State;

void kbm_v50_init(KbmV50State *s);
/* Record one fetch+parse attempt. parse_ok=0 with an over-cap size
 * counts as over_cap; other failures count as parse_fail. */
void kbm_v50_record(KbmV50State *s, uint32_t desc_len, uint32_t fields,
                    uint32_t report_bytes, int parse_ok);

typedef struct {
    char verdict[28];
    uint32_t parsed, large_ok, over_cap, parse_fail;
    uint32_t max_desc_len, max_fields, max_report;
    uint32_t last_desc_len, last_fields, last_report;
    uint32_t cap_desc, cap_fields, cap_report; /* v50 caps in force */
    int large_active; /* last map needed the v50 caps */
} KbmV50Diag;

/* NULL state = zeros + unknown_no_descriptor, caps still reported. */
void kbm_v50_diag(const KbmV50State *s, KbmV50Diag *out);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v42 — HID amplo: interfaces Consumer/media extras + SET_IDLE
 * (roadmap v41–50; pesquisa HID P1 item 6 e P0 item 2).
 *
 * Pure helpers, host-testable, no allocation:
 *  - Consumer page (0x0C) usage -> virtual MEDIA_* key code (0xE8..0xEF,
 *    outside the keyboard usage range so a consumer report can never
 *    clear WASD and a keyboard report can never clear a held media key).
 *  - Decode of a consumer input report from a parsed report map
 *    (variable 1-bit fields and usage arrays, report IDs honoured).
 *  - Eligibility of an extra interface candidate for consumer capture.
 *  - SET_IDLE(0) request parameters (idle rate 0 = report only on
 *    change; inherited idle repeats inflate polling stats and confuse
 *    the anti-stuck watchdog).
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_hidcompat.h"

#define KBM_V42_MAX_CONSUMER_KEYS 8

typedef struct {
    uint8_t keys[KBM_V42_MAX_CONSUMER_KEYS]; /* virtual MEDIA_* codes */
    int count;      /* distinct mapped keys currently down */
    int total;      /* mapped keys seen before the cap (== count, 8 codes) */
    int unknown;    /* consumer usages down with no virtual code */
} KbmV42ConsumerState;

/* Consumer usage -> virtual code, 0 when unmapped (AC Pan 0x0238 is
 * the horizontal wheel and stays with the mouse path, never media). */
uint8_t kbm_v42_consumer_code(uint16_t usage);

/* 1 when the map carries at least one mappable consumer field. */
int kbm_v42_map_has_consumer(const KbmHidReportMap *map);

/* Decode one report. Returns 1 when this report carries consumer
 * fields (state filled, possibly all-released), 0 when it is not a
 * consumer report (no consumer fields / report-ID mismatch),
 * <0 on bad input. Relative fields (knobs) are skipped: a media
 * key is a held state, not a delta. */
int kbm_v42_decode_consumer(const KbmHidReportMap *map,
                            const uint8_t *report, size_t len,
                            KbmV42ConsumerState *out);

/* Extra-interface eligibility BEFORE fetching its descriptor: HID
 * class, interrupt-IN endpoint, report descriptor present, not the
 * chosen keyboard/mouse candidate, not an alt-setting of either,
 * never vendor/other class. The descriptor must still prove
 * consumer-only (kbm_v42_map_consumer_only) before capture. */
int kbm_v42_candidate_maybe_consumer(const KbmHidInventory *inv, int idx);

/* Descriptor proof for capture: mappable consumer fields and no
 * keyboard/mouse function (a secondary NKRO/macro keyboard is not
 * stolen as "consumer"; that stays a later roadmap item). */
int kbm_v42_map_consumer_only(const KbmHidReportMap *map);

/* HID SET_IDLE: bRequest 0x0A, wValue = (duration<<8)|report_id.
 * Duration 0 = indefinite (only report on change), report_id 0 =
 * all reports. Returns wValue; *b_request receives 0x0A. */
uint16_t kbm_v42_set_idle_wvalue(uint8_t duration_4ms, uint8_t report_id,
                                 uint8_t *b_request);

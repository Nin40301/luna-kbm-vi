/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v49 — HID amplo: absolute pointer (trackball/trackpad/
 * tablet/digitizer) as a relative mouse (roadmap v41-50;
 * PESQUISA-HID-GENERICO-PS5-LUNA.md matrix row "Trackball/trackpad
 * absoluto, tablet: Não").
 *
 * Gap closed: until v48 an absolute X/Y field (usage page 0x01,
 * usages 0x30/0x31, NOT relative, unsigned logical range) was
 * deliberately skipped by kbm_hid_decode_mouse_i32 — feeding a
 * position into a delta pipeline would spin the camera. Correct,
 * but the device was dead as a mouse: buttons/wheel decoded, axes
 * never moved anything.
 *
 * v49 converts position to delta statefully, per endpoint:
 *  1. First sample, stale gap (>250 ms), tip/in-range release and
 *     reposition jumps (>25% of the logical span in one report)
 *     rebase without emitting motion — lifting a finger/pen and
 *     putting it down elsewhere never flicks the camera.
 *  2. Delta is normalized by the descriptor logical span: one full
 *     span sweep = KBM_V49_FULL_SWEEP_COUNTS virtual counts, with a
 *     sub-count remainder carried across reports so slow drags on a
 *     0..32767 tablet do not quantize to zero.
 *  3. Relative axes always win: a map/report with relative X/Y is
 *     left to the existing pipeline (reason relative_preferred);
 *     absolute only fills in when no relative axis exists.
 *  4. Out-of-logical-range positions are clamped and counted, never
 *     trusted. Every verdict is named; no sample = unknown.
 * Pure C, no allocation, time injected by the caller.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_hidcompat.h"

/* Virtual counts emitted for one full logical-span sweep. 2048 =
 * roughly a fast full-pad swipe turning most of a 360 at the raw
 * 25 cm/360 calibration; the remainder carry keeps slow motion. */
#define KBM_V49_FULL_SWEEP_COUNTS 2048
/* Silence longer than this rebases instead of emitting the jump. */
#define KBM_V49_STALE_NS 250000000ull /* 250 ms */
/* One-report move larger than span/this = reposition, not motion. */
#define KBM_V49_JUMP_DIVISOR 4

typedef enum {
    KBM_V49_REASON_UNKNOWN = 0,   /* no absolute sample yet */
    KBM_V49_REASON_ACTIVE,        /* delta emitted (may be zero) */
    KBM_V49_REASON_FIRST_SAMPLE,  /* rebased: first position seen */
    KBM_V49_REASON_STALE_REBASE,  /* rebased after silence */
    KBM_V49_REASON_JUMP_REBASE,   /* rebased: reposition jump */
    KBM_V49_REASON_TIP_RELEASED,  /* tip/in-range off: rebased */
    KBM_V49_REASON_RELATIVE,      /* relative axes present: not used */
    KBM_V49_REASON_NO_ABSOLUTE    /* map has no absolute X/Y pair */
} KbmV49Reason;

/* "unknown_no_sample" | "absolute_active" | "first_sample_rebase" |
 * "stale_rebase" | "jump_rebase" | "tip_released" |
 * "relative_preferred" | "no_absolute_axes" */
const char *kbm_v49_reason_name(KbmV49Reason reason);

typedef struct {
    int have_pos;          /* last_x/last_y are a valid baseline */
    int32_t last_x, last_y;
    int32_t span_x, span_y; /* logical spans of the baseline */
    int64_t rem_x, rem_y;   /* sub-count remainder numerators */
    uint64_t last_ns;
    uint32_t reports;       /* absolute reports decoded */
    uint32_t emitted;       /* reports that emitted a delta */
    uint32_t rebases;       /* first/stale/jump/tip rebases */
    uint32_t jumps;         /* reposition jumps suppressed */
    uint32_t stale;         /* stale-gap rebases */
    uint32_t tip_releases;  /* tip/in-range off rebases */
    uint32_t clamped;       /* positions outside logical range */
    uint32_t relative_seen; /* reports left to relative pipeline */
    int32_t last_dx, last_dy;
    int32_t range_x, range_y; /* last logical spans seen, 0 unknown */
    KbmV49Reason reason;
} KbmV49State;

void kbm_v49_init(KbmV49State *s);
/* Forget the baseline (disconnect/reconnect): next sample rebases. */
void kbm_v49_reset(KbmV49State *s);

/* 1 when the map declares an absolute X+Y pair (page 0x01 usages
 * 0x30/0x31, not relative, unsigned, sane logical span) and no
 * relative X/Y pair that would win. Spans may be NULL. */
int kbm_v49_map_has_absolute(const KbmHidReportMap *map,
                             int32_t *span_x, int32_t *span_y);

/* Decode one report's absolute position into a relative delta.
 * Returns 1 when an absolute X/Y pair was present in this report
 * (dx/dy filled, possibly zero after a rebase), 0 when the report
 * carries no absolute pair (wrong report ID, relative-only map,
 * short report). Buttons/wheel stay with the existing decoder. */
int kbm_v49_decode(KbmV49State *s, const KbmHidReportMap *map,
                   const uint8_t *report, size_t len, uint64_t now_ns,
                   int32_t *dx_out, int32_t *dy_out);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    char reason[24]; /* kbm_v49_reason_name */
    uint32_t reports;
    uint32_t emitted;
    uint32_t rebases;
    uint32_t jumps;
    uint32_t stale;
    uint32_t tip_releases;
    uint32_t clamped;
    uint32_t relative_seen;
    int32_t last_dx, last_dy;
    int32_t range_x, range_y;
    int active; /* baseline held and last reason is absolute_active */
} KbmV49Diag;

/* NULL state = zeros + unknown_no_sample, never invented. */
void kbm_v49_diag(const KbmV49State *s, KbmV49Diag *out);

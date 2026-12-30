/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v37: layout-aware keycap labels.
 *
 * Gap closed: v36 labels assume the US legend printed on the key.
 * Bindings are positional (HID usage), so on an ABNT2 board the
 * SEMICOLON position is printed "Ç", on AZERTY the Q position is
 * printed "A" and W is "Z", on QWERTZ Y/Z swap, JIS/ISO differ on
 * punctuation. A renderer/UI fed US labels would tell those players
 * to press a legend their keyboard does not have at that position.
 * This module relabels the v36 plan with the legend of the chosen
 * layout (config keyboard_layout, persisted, default us = v36
 * behaviour), recomputes cap width/font, and keeps every v35/v36
 * gate: toggle OFF, kill switch, triangle without proven E x F,
 * conflicts and too-wide labels still refuse. draw_allowed still
 * requires the proven renderer (0): v37 never fakes a swap.
 *
 * Movement/cluster bindings stay positional; only the printed
 * legend changes. Pure C, no allocation, host-tested.
 */
#pragma once
#include <stddef.h>
#include "kbm_v36.h"

/* Layout ids live in kbm_config.h (KBM_LAYOUT_*). */

/* Printed legend of one internal key name in a layout
 * ("SEMICOLON" -> "Ç" on ABNT2, "Q" -> "A" on AZERTY).
 * Falls back to the v36 US label when the layout prints the same
 * legend. Returns kind, or NONE with label "" when unknown. */
KbmV36Kind kbm_v37_layout_label(int layout, const char *internal,
                                char *label, size_t label_n);
/* 1 when the layout legend differs from the US legend. */
int kbm_v37_is_relabeled(int layout, const char *internal);

typedef struct {
    KbmV36Plan plan;      /* v36 plan with layout labels/sizing */
    int layout;           /* KBM_LAYOUT_* used */
    int relabeled;        /* display label differs from US legend */
    int alt_relabeled;
} KbmV37Plan;

/* Build the layout-aware plan for one v35 resolution. */
int kbm_v37_plan(int layout, const KbmV35Resolution *res,
                 KbmV37Plan *out);

typedef struct {
    size_t total, planned, relabeled, labels_fit, labels_total;
    int max_width_units;
} KbmV37Summary;
KbmV37Summary kbm_v37_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in);

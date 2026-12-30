/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v93 — plug-and-play band: accessibility
 * preset in one button ("preset acessibilidade").
 *
 * Gap closed: TV-readable (v86) and the seven toggle
 * preferences (aim v87, sprint v88, walk v89, crouch
 * v90, weapon wheel v91, cruise v92, brake v94) are eight separate
 * buttons on the test screen. Whoever needs the set has
 * to switch them one by one. v93 is one button that
 * turns the whole set on or off at once, saved through
 * the same atomic config path, with each individual
 * preference state kept in sync so no line lies.
 *
 * This module is pure evaluation: given the live and
 * saved value of each of the eight preferences it names
 * the preset state honestly. Partial never reads as on.
 * It touches neither anti-judder nor prompt icons, adds
 * no engine latch, and the default (all off) is exactly
 * the v93 behaviour. No allocation, no clock.
 */
#pragma once
#include <stdint.h>

#define KBM_V93_COUNT 8
/* Preference order used everywhere in v93. */
enum {
    KBM_V93_TV = 0,        /* v86 tv_readable */
    KBM_V93_AIM,           /* v87 aim_toggle */
    KBM_V93_SPRINT,        /* v88 sprint_toggle */
    KBM_V93_WALK,          /* v89 walk_toggle */
    KBM_V93_CROUCH,        /* v90 crouch_toggle */
    KBM_V93_WHEEL,         /* v91 weapon_wheel_toggle */
    KBM_V93_CRUISE,        /* v92 cruise_toggle */
    KBM_V93_BRAKE          /* v94 brake_toggle */
};

/* Short PT name of preference i ("" when out of range). */
const char *kbm_v93_name_pt(int i);

typedef struct {
    int collected;      /* 1 = provider present (bridge) */
    int live[KBM_V93_COUNT];
    int saved[KBM_V93_COUNT];
    int on_count;       /* live preferences on, 0..8 */
    int saved_on_count; /* saved preferences on, 0..8 */
    int save_pending;   /* any live != saved */
    char missing_pt[192]; /* live-off names, comma separated */
    char verdict[32];   /* preset_all_on|preset_all_off|
                           preset_partial|save_pending|not_collected */
    char next_action_pt[320];
} KbmV93Diag;

/* Fill a snapshot. collected=0 (or NULL arrays) is the
 * honest not_collected shape. */
void kbm_v93_diag(const int *live, const int *saved,
                  int collected, KbmV93Diag *out);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * v33: automatic context/layer arbitration for GTA VI.
 *
 * Pure state machine (host-tested, no PS5 deps). It replaces the ad-hoc
 * decisions that used to live inline in the bridge:
 *
 *  - Vehicle entry needs 300 ms of stable detection (v17 rule, kept).
 *  - Vehicle exit to foot is immediate (doubt = foot: WASD must never
 *    become R2/L2 on foot).
 *  - A brief detection loss (unknown) no longer drops the layer at
 *    once: the last confirmed context is held for a bounded grace
 *    (750 ms), then foot + manual mode. Flicker is counted, not obeyed.
 *  - Menu entry is immediate (menu_mode kills triggers/macros), menu
 *    exit restores the previous vehicle layer only after the vehicle
 *    signal is stable again (200 ms), so a flickering in_menu flag
 *    cannot bounce W between stick and throttle.
 *  - A manual choice (B in vehicle, END/web without detection) is a
 *    PIN scoped to the confirmed context (foot / vehicle class). It
 *    survives unknown flicker, menu, stick mode and overlay, and only
 *    expires on a proven context transition (enter/exit vehicle,
 *    stable class change). Auto detection never silently undoes it.
 *  - Priority: overlay > stick(F7) > menu > manual pin > auto vehicle
 *    > foot. Forced contexts preserve the pin and the vehicle layer.
 *  - Vehicle class 0 (vtable read fail) keeps the current layer; a
 *    new nonzero class must be stable 300 ms before it can reload the
 *    learned layer.
 *
 * The bridge feeds one sample per tick and applies the decision:
 * want_layer/menu_mode/in_vehicle/auto_layer/manual_active. Every
 * decision carries source + reason + confidence for API/HUD/log.
 */
#pragma once
#include <stdint.h>

#define KBM_V33_VEH_ENTER_MS   300
#define KBM_V33_MENU_EXIT_MS   200
#define KBM_V33_CLASS_MS       300
#define KBM_V33_UNKNOWN_GRACE_MS 750

enum {
    KBM_V33_CTX_UNKNOWN = 0,
    KBM_V33_CTX_FOOT,
    KBM_V33_CTX_VEHICLE,
    KBM_V33_CTX_MENU,
    KBM_V33_CTX_FORCED   /* overlay / stick mode */
};
enum {
    KBM_V33_SRC_NONE = 0,
    KBM_V33_SRC_AUTO,    /* game detection */
    KBM_V33_SRC_MANUAL,  /* player pin (B/END/web) */
    KBM_V33_SRC_MENU,
    KBM_V33_SRC_FORCED,
    KBM_V33_SRC_GRACE,   /* holding last confirmed context */
    KBM_V33_SRC_DOUBT    /* doubt = foot */
};

typedef struct {
    uint64_t now_ms;
    int detection_live;   /* hook title + profile has layers */
    int in_vehicle;       /* -1 unknown, 0 foot, 1 vehicle */
    int in_menu;          /* -1 unknown, 0 no, 1 menu/map/pause */
    uint32_t vehicle_class;
    int learned_layer;    /* -1 none; passenger is never learned */
    unsigned layers_mask; /* KBM_LAYER_BIT() the profile defines */
    int overlay;          /* LUNA settings overlay open */
    int stick_mode;       /* F7 */
} KbmV33Input;

typedef struct {
    int want_layer;
    int menu_mode;
    int in_vehicle;       /* engine flag (B cycle allowed) */
    int auto_layer;       /* detection driving */
    int manual_active;    /* pin or manual-without-detection active */
    int context;          /* KBM_V33_CTX_* */
    int source;           /* KBM_V33_SRC_* */
    int confidence;       /* 0..100 */
    int pin_active;
    int pin_layer;
    int changed;          /* want_layer/menu_mode differ from last tick */
    const char *reason;
} KbmV33Decision;

typedef struct {
    int confirmed;        /* FOOT/VEHICLE confirmed context, 0 = none */
    int veh_layer;        /* layer for confirmed vehicle */
    uint32_t veh_class;   /* confirmed class (0 = unknown class) */
    uint64_t veh_since_ms;    /* candidate vehicle entry start, 0 = none */
    uint64_t menu_exit_since_ms;
    uint64_t class_since_ms;
    uint32_t class_candidate;
    uint64_t unknown_since_ms;
    int veh_candidate, menu_exiting, unknown_active;
    int in_menu;          /* menu currently applied */
    int pin_layer;        /* -1 = no pin */
    int pin_context;      /* FOOT or VEHICLE scope of the pin */
    uint32_t pin_class;
    int last_want;
    int last_menu;
    unsigned transitions;
    unsigned flicker_suppressed;
    unsigned pins_expired;
} KbmV33;

void kbm_v33_init(KbmV33 *s);
/* Player explicitly picked a layer (B/END/web). Scope is the current
 * confirmed context; without detection it is a manual layer that auto
 * detection may only replace after a proven transition. */
void kbm_v33_manual_pin(KbmV33 *s, int layer);
void kbm_v33_clear_pin(KbmV33 *s);
KbmV33Decision kbm_v33_step(KbmV33 *s, const KbmV33Input *in);
const char *kbm_v33_context_name(int ctx);
const char *kbm_v33_source_name(int src);

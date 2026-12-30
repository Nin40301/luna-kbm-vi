/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v33.h"
#include "kbm_engine.h"
#include <string.h>

void kbm_v33_init(KbmV33 *s) {
    memset(s, 0, sizeof(*s));
    s->veh_layer = KBM_LAYER_VEHICLE;
    s->pin_layer = -1;
    s->last_want = KBM_LAYER_FOOT;
}
void kbm_v33_manual_pin(KbmV33 *s, int layer) {
    if (layer < 0 || layer > KBM_LAYER_MAX || layer == KBM_LAYER_BOTH) return;
    s->pin_layer = layer;
    s->pin_context = s->confirmed ? s->confirmed : KBM_V33_CTX_FOOT;
    s->pin_class = s->pin_context == KBM_V33_CTX_VEHICLE ? s->veh_class : 0;
    if (s->pin_context == KBM_V33_CTX_VEHICLE) s->veh_layer = layer;
}
void kbm_v33_clear_pin(KbmV33 *s) { s->pin_layer = -1; }

static void expire_pin(KbmV33 *s) {
    if (s->pin_layer >= 0) ++s->pins_expired;
    s->pin_layer = -1;
}
static int learned_ok(const KbmV33Input *in) {
    int l = in->learned_layer;
    if (l == KBM_LAYER_FOOT) return l;             /* wheelchair etc. */
    if (l == KBM_LAYER_PASSENGER) return -1;       /* seat, not class */
    if (l > KBM_LAYER_BOTH && l <= KBM_LAYER_MAX &&
        (in->layers_mask & KBM_LAYER_BIT(l))) return l;
    return -1;
}

KbmV33Decision kbm_v33_step(KbmV33 *s, const KbmV33Input *in) {
    KbmV33Decision d;
    memset(&d, 0, sizeof(d));
    d.want_layer = KBM_LAYER_FOOT;
    d.pin_layer = s->pin_layer;
    d.reason = "auto_foot";

    int live = in->detection_live && in->in_vehicle >= 0;

    /* --- confirmed-context tracking (only from live detection) --- */
    if (live && !in->overlay) {
        if (in->in_vehicle == 0) {
            /* Exit is immediate and proven: pin scoped to vehicle dies. */
            if (s->confirmed == KBM_V33_CTX_VEHICLE) {
                if (s->pin_context == KBM_V33_CTX_VEHICLE) expire_pin(s);
                ++s->transitions;
            }
            s->confirmed = KBM_V33_CTX_FOOT;
            s->veh_candidate = 0;
            s->unknown_active = 0;
            s->class_candidate = 0;
        } else if (in->in_vehicle == 1 && in->in_menu != 1) {
            s->unknown_active = 0;
            if (s->confirmed != KBM_V33_CTX_VEHICLE) {
                if (!s->veh_candidate) { s->veh_candidate = 1; s->veh_since_ms = in->now_ms; }
                if (in->now_ms - s->veh_since_ms >= KBM_V33_VEH_ENTER_MS) {
                    if (s->pin_context == KBM_V33_CTX_FOOT &&
                        s->pin_layer >= 0 && s->confirmed == KBM_V33_CTX_FOOT)
                        expire_pin(s); /* proven entry ends a foot pin */
                    s->confirmed = KBM_V33_CTX_VEHICLE;
                    s->veh_class = in->vehicle_class;
                    int l = learned_ok(in);
                    s->veh_layer = l >= 0 ? l : KBM_LAYER_VEHICLE;
                    if (s->pin_layer >= 0 &&
                        s->pin_context == KBM_V33_CTX_VEHICLE)
                        s->veh_layer = s->pin_layer;
                    ++s->transitions;
                }
            } else {
                /* Stable class change reloads learned layer; class 0
                 * (read fail) never does. A pin for the old class
                 * expires only on the proven new class. */
                uint32_t cls = in->vehicle_class;
                if (cls && s->veh_class && cls != s->veh_class) {
                    if (s->class_candidate != cls) {
                        s->class_candidate = cls;
                        s->class_since_ms = in->now_ms;
                    } else if (in->now_ms - s->class_since_ms >= KBM_V33_CLASS_MS) {
                        s->veh_class = cls;
                        s->class_candidate = 0;
                        if (s->pin_layer >= 0 &&
                            s->pin_context == KBM_V33_CTX_VEHICLE &&
                            s->pin_class && s->pin_class != cls)
                            expire_pin(s);
                        if (s->pin_layer < 0) {
                            int l = learned_ok(in);
                            s->veh_layer = l >= 0 ? l : KBM_LAYER_VEHICLE;
                        }
                        ++s->transitions;
                    }
                } else {
                    s->class_candidate = 0;
                    if (cls && !s->veh_class) s->veh_class = cls;
                }
            }
        }
    }

    /* --- arbitration, highest priority first --- */
    if (in->overlay || in->stick_mode) {
        d.context = KBM_V33_CTX_FORCED;
        d.source = KBM_V33_SRC_FORCED;
        d.reason = in->overlay ? "forced_overlay_foot" : "forced_f7_foot";
        d.confidence = 100;
        d.auto_layer = live;
    } else if (live && in->in_menu == 1) {
        s->in_menu = 1;
        s->menu_exiting = 0;
        d.context = KBM_V33_CTX_MENU;
        d.source = KBM_V33_SRC_MENU;
        d.menu_mode = 1;
        d.reason = "auto_menu_foot";
        d.confidence = 95;
        d.auto_layer = 1;
    } else if (s->in_menu && live && in->in_vehicle == 1 &&
               s->confirmed == KBM_V33_CTX_VEHICLE) {
        /* Menu exit into a vehicle: restore only when stable, so an
         * in_menu flicker cannot bounce the throttle. */
        if (!s->menu_exiting) { s->menu_exiting = 1; s->menu_exit_since_ms = in->now_ms; }
        if (in->now_ms - s->menu_exit_since_ms < KBM_V33_MENU_EXIT_MS) {
            d.context = KBM_V33_CTX_MENU;
            d.source = KBM_V33_SRC_GRACE;
            d.menu_mode = 1;
            d.reason = "menu_exit_stabilizing";
            d.confidence = 60;
            d.auto_layer = 1;
            ++s->flicker_suppressed;
        } else {
            s->in_menu = 0;
            s->menu_exiting = 0;
            goto vehicle;
        }
    } else if (live && s->confirmed == KBM_V33_CTX_VEHICLE &&
               in->in_vehicle == 1) {
        s->in_menu = 0;
    vehicle:
        d.context = KBM_V33_CTX_VEHICLE;
        d.want_layer = s->pin_layer >= 0 &&
                       s->pin_context == KBM_V33_CTX_VEHICLE
                           ? s->pin_layer : s->veh_layer;
        d.source = d.want_layer == s->pin_layer && s->pin_layer >= 0
                       ? KBM_V33_SRC_MANUAL : KBM_V33_SRC_AUTO;
        d.reason = d.source == KBM_V33_SRC_MANUAL ? "manual_pin_vehicle"
                                                  : "auto_vehicle_stable";
        d.confidence = s->veh_class ? 95 : 80;
        d.auto_layer = 1;
        d.in_vehicle = 1;
    } else if (live && in->in_vehicle == 0) {
        s->in_menu = 0;
        d.context = KBM_V33_CTX_FOOT;
        if (s->pin_layer >= 0 && s->pin_context == KBM_V33_CTX_FOOT) {
            d.want_layer = s->pin_layer;
            d.source = KBM_V33_SRC_MANUAL;
            d.reason = "manual_pin_foot";
        } else {
            d.source = KBM_V33_SRC_AUTO;
            d.reason = "auto_foot";
        }
        d.confidence = 95;
        d.auto_layer = 1;
    } else if (live && in->in_vehicle == 1) {
        /* Vehicle candidate, not yet stable: stay foot (v17), or hold
         * a foot pin until entry is proven. */
        d.context = KBM_V33_CTX_FOOT;
        if (s->pin_layer >= 0 && s->pin_context == KBM_V33_CTX_FOOT) {
            d.want_layer = s->pin_layer;
            d.source = KBM_V33_SRC_MANUAL;
            d.reason = "manual_pin_foot_stabilizing";
        } else {
            d.source = KBM_V33_SRC_AUTO;
            d.reason = "vehicle_entry_stabilizing";
        }
        d.confidence = 50;
        d.auto_layer = 1;
        ++s->flicker_suppressed;
    } else {
        /* Detection unknown/lost. Hold the last confirmed context for
         * a bounded grace; a manual pin holds indefinitely (END/web
         * is the player's explicit choice without detection). */
        if (!s->unknown_active) { s->unknown_active = 1; s->unknown_since_ms = in->now_ms; }
        uint64_t unknown_for = in->now_ms - s->unknown_since_ms;
        if (s->pin_layer >= 0) {
            d.context = s->pin_context;
            d.want_layer = s->pin_layer;
            d.source = KBM_V33_SRC_MANUAL;
            d.reason = "manual_pin_no_detection";
            d.confidence = 70;
            d.in_vehicle = s->pin_context == KBM_V33_CTX_VEHICLE;
        } else if (s->confirmed == KBM_V33_CTX_VEHICLE &&
                   unknown_for < KBM_V33_UNKNOWN_GRACE_MS) {
            d.context = KBM_V33_CTX_VEHICLE;
            d.want_layer = s->veh_layer;
            d.source = KBM_V33_SRC_GRACE;
            d.reason = "detection_unknown_grace_vehicle";
            d.confidence = 55;
            d.in_vehicle = 1;
            ++s->flicker_suppressed;
        } else {
            if (s->confirmed == KBM_V33_CTX_VEHICLE) {
                s->confirmed = KBM_V33_CTX_FOOT;
                ++s->transitions;
            }
            d.context = KBM_V33_CTX_FOOT;
            d.source = KBM_V33_SRC_DOUBT;
            d.reason = "detection_lost_foot";
            d.confidence = 40;
        }
    }

    d.pin_active = s->pin_layer >= 0;
    d.pin_layer = s->pin_layer;
    d.manual_active = d.source == KBM_V33_SRC_MANUAL;
    d.changed = d.want_layer != s->last_want || d.menu_mode != s->last_menu;
    s->last_want = d.want_layer;
    s->last_menu = d.menu_mode;
    return d;
}

const char *kbm_v33_context_name(int ctx) {
    switch (ctx) {
    case KBM_V33_CTX_FOOT: return "foot";
    case KBM_V33_CTX_VEHICLE: return "vehicle";
    case KBM_V33_CTX_MENU: return "menu";
    case KBM_V33_CTX_FORCED: return "forced";
    default: return "unknown";
    }
}
const char *kbm_v33_source_name(int src) {
    switch (src) {
    case KBM_V33_SRC_AUTO: return "auto";
    case KBM_V33_SRC_MANUAL: return "manual";
    case KBM_V33_SRC_MENU: return "menu";
    case KBM_V33_SRC_FORCED: return "forced";
    case KBM_V33_SRC_GRACE: return "grace";
    case KBM_V33_SRC_DOUBT: return "doubt_foot";
    default: return "none";
    }
}

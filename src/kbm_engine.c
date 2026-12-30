/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_engine.h"
#include "kbm_keys.h"
#include <string.h>

static int clampi(int n, int lo, int hi) { return n < lo ? lo : (n > hi ? hi : n); }
static void set_layer_reason_except(KbmEngine *e, int layer, const char *reason, uint8_t except_code);

void kbm_mapping_defaults(KbmMapping *m) {
    memset(m, 0, sizeof(*m));
    m->sens = 8;
    m->raw_sens = 8;
    m->raw_cm360_x10 = 250; /* v22 forced GTA raw aim: 25.0 cm/360 @ 800 DPI
                             * (~0.00080 rad/count); other profiles do not
                             * use the raw path, so this is inert for them */
    m->shift_mode = 1;      /* click L3 (v20 intent, without the 100 ms cut bug) */
    m->analog_sat_cps = 3000;
    m->mouse_dpi = 800;
    m->yratio = 100;
    m->smooth_ms = 8;    /* v22: minimum analog-fallback window (W=16 ms) */
    m->deadzone = 0;    /* v0.6 had none and felt right in RE2R */
    m->invert_y = 0;
    m->wheel_ms = 80;
    m->ads_pct = 100;
    m->scope_pct = 100;   /* v27 neutral preference; game zoom is the scale */
    m->vehicle_pct = 100; /* v27 neutral preference */
    m->pointer_sens = 10;
    m->anti_jitter = 0;
    m->y_stabilize = 0;
    m->pedal_accel_ms = 0;  /* instant unless a profile (GTA VI: 160/110) sets it */
    m->pedal_brake_ms = 0;
}

void kbm_init(KbmEngine *e) {
    memset(e, 0, sizeof(*e));
    kbm_mapping_defaults(&e->map);
    e->keyboard_owner = -1;
    e->mouse_owner = -1;
    e->captured = -1;
    e->calib_result = -1;
}

static const uint64_t *layer_table(const KbmEngine *e) {
    if (!e->map.has_layers) return e->map.out;
    switch (e->layer) {
    case KBM_LAYER_VEHICLE: return e->map.out_veh;
    case KBM_LAYER_BIKE:    return e->map.out_bike;
    case KBM_LAYER_AIR:     return e->map.out_air;
    case KBM_LAYER_MOTO:    return e->map.out_moto;
    case KBM_LAYER_PASSENGER: return e->map.out_passenger;
    case KBM_LAYER_SWIM:    return e->map.out_swim;
    case KBM_LAYER_PARACHUTE: return e->map.out_parachute;
    case KBM_LAYER_BOAT:    return e->map.out_boat;
    case KBM_LAYER_MAP:     return e->map.out_map;
    default:                return e->map.out;
    }
}

const char *kbm_layer_name(int layer) {
    switch (layer) {
    case KBM_LAYER_VEHICLE:   return "car";
    case KBM_LAYER_BIKE:      return "bike";
    case KBM_LAYER_AIR:       return "air";
    case KBM_LAYER_MOTO:      return "moto";
    case KBM_LAYER_PASSENGER: return "passenger";
    case KBM_LAYER_SWIM:      return "swim";
    case KBM_LAYER_PARACHUTE: return "parachute";
    case KBM_LAYER_BOAT:      return "boat";
    case KBM_LAYER_MAP:       return "map";
    default:                  return "foot";
    }
}
int kbm_layer_from_name(const char *name) {
    if (!name || !name[0]) return -1;
    static const struct { const char *n; int l; } T[] = {
        {"foot",KBM_LAYER_FOOT},{"car",KBM_LAYER_VEHICLE},{"vehicle",KBM_LAYER_VEHICLE},
        {"both",KBM_LAYER_BOTH},{"bike",KBM_LAYER_BIKE},{"bicycle",KBM_LAYER_BIKE},
        {"bicicleta",KBM_LAYER_BIKE},{"air",KBM_LAYER_AIR},{"aircraft",KBM_LAYER_AIR},
        {"moto",KBM_LAYER_MOTO},{"motorbike",KBM_LAYER_MOTO},{"motorcycle",KBM_LAYER_MOTO},
        {"passenger",KBM_LAYER_PASSENGER},{"passageiro",KBM_LAYER_PASSENGER},
        {"swim",KBM_LAYER_SWIM},{"natacao",KBM_LAYER_SWIM},{"swimming",KBM_LAYER_SWIM},
        {"parachute",KBM_LAYER_PARACHUTE},{"paraquedas",KBM_LAYER_PARACHUTE},
        {"boat",KBM_LAYER_BOAT},{"barco",KBM_LAYER_BOAT},
        {"map",KBM_LAYER_MAP},{"mapa",KBM_LAYER_MAP}};
    for (size_t i = 0; i < sizeof T / sizeof T[0]; ++i)
        if (!strcmp(name, T[i].n)) return T[i].l;
    if (name[0] >= '0' && name[0] <= '9' && !name[1]) return name[0] - '0';
    if (name[0] == '1' && name[1] == '0' && !name[2]) return KBM_LAYER_MAP;
    return -1;
}
/* v32: map layer behaves like the detected menu (no triggers, no weapon
 * macros, scroll zooms) even when chosen manually with END. */
static int menu_like(const KbmEngine *e) {
    return e->menu_mode || e->layer == KBM_LAYER_MAP;
}
/* v32 chords: output for modifier+code in the current layer, 0 = none.
 * Modifier must be physically held (and not suppressed). */
static uint64_t chord_out(const KbmEngine *e, uint8_t code) {
    uint16_t bit = (uint16_t)(KBM_LAYER_BIT(e->layer) | KBM_LAYER_BIT(KBM_LAYER_BOTH));
    if ((e->down[KBM_KEY_LCTRL] && !e->suppress[KBM_KEY_LCTRL]) ||
        (e->down[0xE4] && !e->suppress[0xE4])) {
        if (e->map.chord_ctrl[code] && (e->map.chord_ctrl_layers[code] & bit))
            return e->map.chord_ctrl[code];
    }
    if ((e->down[KBM_KEY_LSHIFT] && !e->suppress[KBM_KEY_LSHIFT]) ||
        (e->down[0xE5] && !e->suppress[0xE5])) {
        if (e->map.chord_shift[code] && (e->map.chord_shift_layers[code] & bit))
            return e->map.chord_shift[code];
    }
    return 0;
}
static int is_modifier_code(uint8_t code) {
    return code == KBM_KEY_LCTRL || code == 0xE4 ||
           code == KBM_KEY_LSHIFT || code == 0xE5;
}

/* v32: two cycles. The vehicle cycle (B while detection says "in a
 * vehicle") only visits drivable modes, boat included; it must never
 * land on swim/parachute/map while driving. The full manual cycle
 * (END without detection, or B from a manual non-vehicle layer) also
 * visits swim -> parachute -> map -> foot. Foot stays in both cycles
 * (wheelchair / manual exit); undefined modes are skipped, so older
 * profiles keep their foot -> car -> bike -> air cycle unchanged. */
static int next_mode_full(const KbmEngine *e, int full) {
    static const int veh[7] = {KBM_LAYER_FOOT, KBM_LAYER_VEHICLE, KBM_LAYER_MOTO,
                               KBM_LAYER_PASSENGER, KBM_LAYER_BIKE, KBM_LAYER_AIR,
                               KBM_LAYER_BOAT};
    static const int all[10] = {KBM_LAYER_FOOT, KBM_LAYER_VEHICLE, KBM_LAYER_MOTO,
                                KBM_LAYER_PASSENGER, KBM_LAYER_BIKE, KBM_LAYER_AIR,
                                KBM_LAYER_BOAT, KBM_LAYER_SWIM, KBM_LAYER_PARACHUTE,
                                KBM_LAYER_MAP};
    const int *order = full ? all : veh;
    int n = full ? 10 : 7, i = 0;
    while (i < n && order[i] != e->layer) ++i;
    if (i >= n) i = 0; /* current layer outside this cycle: start at foot */
    for (int k = 1; k <= n; ++k) {
        int l = order[(i + k) % n];
        if (l == KBM_LAYER_FOOT || (e->map.layers & KBM_LAYER_BIT(l))) return l;
    }
    return KBM_LAYER_FOOT;
}
static int next_mode(const KbmEngine *e) { return next_mode_full(e, 0); }

static int mode_cycle_bound(const KbmEngine *e, uint8_t code) {
    return (e->map.out_veh[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_moto[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_passenger[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_bike[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_air[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_boat[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_swim[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_parachute[code] & KBM_OUT_MODE_CYCLE) ||
           (e->map.out_map[code] & KBM_OUT_MODE_CYCLE);
}
static void macro_trigger_tap(KbmEngine *e, int kind, int slot, uint32_t button,
                              uint8_t code, uint32_t tap_button) {
    if (menu_like(e)) return;
    if (kind == 6 && e->macro_kind && e->macro_kind != 5) e->macro_kind = 0;
    if (!e->macro_kind) {
        e->macro_kind = kind; e->macro_slot = slot; e->macro_button = button;
        e->macro_code = code; e->macro_start_ns = 0; e->macro_tap_button = tap_button;
    } else if ((kind == 1 || kind == 2) && (e->macro_kind == 1 || e->macro_kind == 2)) {
        e->macro_queue += kind == 2 ? 1 : -1;
        if (e->macro_queue > 8) e->macro_queue = 8;
        if (e->macro_queue < -8) e->macro_queue = -8;
    } else if (kind == 1 || kind == 2) {
        e->macro_queue += kind == 2 ? 1 : -1;   /* runs after slot/hold ends */
        if (e->macro_queue > 8) e->macro_queue = 8;
        if (e->macro_queue < -8) e->macro_queue = -8;
    } else if (!e->pending_kind || kind == 5) {
        e->pending_kind = kind; e->pending_slot = slot;
        e->pending_button = button; e->pending_code = code;
        e->pending_tap_button = tap_button;
    }
}
static void macro_trigger(KbmEngine *e, int kind, int slot, uint32_t button, uint8_t code) {
    macro_trigger_tap(e, kind, slot, button, code, 0);
}
static void press_edge(KbmEngine *e, uint8_t code, int now_down) {
    int was = e->down[code];
    e->down[code] = (uint8_t)(now_down ? 1 : 0);
    if (!now_down) { e->suppress[code] = 0; if (code == KBM_KEY_MOUSE2) { e->zoom_queue = 0; e->zoom_next_ns = 0; } return; }
    if (!was && e->calib_active) {             /* dead-zone finder: any key/click stops it */
        e->calib_active = 0;
        e->suppress[code] = 1;
        if (code == 0x29) e->calib_result = -2;   /* Esc */
        else { int v = e->calib_value - KBM_CALIB_REACTION; e->calib_result = v < 0 ? 0 : v; }
        return;
    }
    if (!was && e->capture_armed) {
        e->capture_armed = 0;
        e->captured = code;
        e->suppress[code] = 1;   /* the captured press must not reach the game */
        return;
    }
    if (!was && e->map.has_layers && !e->pointer_mode && !e->menu_mode) {
        uint64_t m = layer_table(e)[code];
        if (e->map.end_manual_only) {
            if (code == 0x4d /* END */ && !e->auto_layer) {
                /* v21 GTA VI manual layer key: END has no game action.
                 * Only when vehicle detection is unavailable; with live
                 * detection the game decides. F never switches layer
                 * (Triangle only), B never switches on foot. */
                set_layer_reason_except(e, next_mode_full(e, 1), "manual_end", code);
                e->manual_layer_active = e->layer != KBM_LAYER_FOOT;
            } else if (e->auto_layer && e->in_vehicle &&
                       ((m & KBM_OUT_MODE_CYCLE) || mode_cycle_bound(e, code))) {
                set_layer_reason_except(e, next_mode(e), "manual_b_in_vehicle", code);
            } else if (!e->auto_layer && e->manual_layer_active &&
                       e->layer != KBM_LAYER_FOOT && (m & KBM_OUT_MODE_CYCLE)) {
                /* v32: B also cycles a manual layer (boat/swim/parachute/
                 * map included); on foot B still never switches. */
                int full = e->layer == KBM_LAYER_SWIM ||
                           e->layer == KBM_LAYER_PARACHUTE ||
                           e->layer == KBM_LAYER_MAP;
                set_layer_reason_except(e, next_mode_full(e, full), "manual_b_layer", code);
                e->manual_layer_active = e->layer != KBM_LAYER_FOOT;
            }
            /* No detection: layer stays where END put it; doubt = foot
             * is enforced by the bridge when detection is lost. */
        } else if (e->auto_layer) {
            if (((m & KBM_OUT_MODE_CYCLE) || mode_cycle_bound(e, code)) && e->in_vehicle)
                set_layer_reason_except(e, next_mode(e), "manual_b_in_vehicle", code);
        } else if (m & KBM_OUT_MODE_TOGGLE) {
            set_layer_reason_except(e, e->layer == KBM_LAYER_FOOT ? KBM_LAYER_VEHICLE : KBM_LAYER_FOOT,
                                    "mode_toggle", code);
        } else if (m & KBM_OUT_MODE_CYCLE) {
            set_layer_reason_except(e, next_mode(e), "mode_cycle", code);
        }
    }
    if (!was && !e->pointer_mode && !e->map.mouse_dpad) {
        uint64_t chord = is_modifier_code(code) ? 0 : chord_out(e, code);
        uint64_t m = chord ? chord : layer_table(e)[code];
        if (m & KBM_OUT_WEAPON_PREV) macro_trigger(e, 1, 0, 0, code);
        if (m & KBM_OUT_WEAPON_NEXT) macro_trigger(e, 2, 0, 0, code);
        for (int i = 0; i < 8; ++i)
            if (m & (KBM_OUT_SLOT_1 << i)) macro_trigger(e, 3, i + 1, 0, code);
        /* v21: HOLD_SOCIAL (old E macro L1->Triangle->Cross->L2) and
         * PULSE_L1 (old vehicle RMB, guarded/sheathed weapon) are legacy
         * bits and deliberately trigger nothing. */
        /* v32 tap-vs-hold: G tap = D-pad right tap (quick partner/
         * grenade), G hold = D-pad right hold; T (vehicle) tap =
         * D-pad up tap, hold = talk. Alt tap = Circle dodge, hold =
         * D-pad right+R1 character switch. U/Y keep v21 immediate
         * hold (tap already sends the D-pad button at once). */
        if (m & KBM_OUT_HOLD_CHAR_SWITCH)
            macro_trigger_tap(e, 8, 0, KBM_BTN_RIGHT|KBM_BTN_R1, code, KBM_BTN_CIRCLE);
        else if (m & KBM_OUT_HOLD_DPAD_RIGHT)
            macro_trigger_tap(e, 8, 0, KBM_BTN_RIGHT, code, KBM_BTN_RIGHT);
        else if (m & KBM_OUT_HOLD_DPAD_UP)
            macro_trigger_tap(e, 8, 0, KBM_BTN_UP, code, KBM_BTN_UP);
        else if (m & KBM_OUT_HOLD_TOUCHPAD) macro_trigger(e, 4, 0, KBM_BTN_TOUCH, code);
        else if (m & KBM_OUT_HOLD_DPAD_LEFT) macro_trigger(e, 4, 0, KBM_BTN_LEFT, code);
        else if (m & KBM_OUT_HOLD_DPAD_DOWN) macro_trigger(e, 4, 0, KBM_BTN_DOWN, code);
        else if (m & KBM_OUT_HOLD_L1_R1) macro_trigger(e, 4, 0, KBM_BTN_L1|KBM_BTN_R1, code);
        else if (m & KBM_OUT_CAMERA_MACRO) macro_trigger(e, 7, 0, KBM_BTN_DOWN|KBM_BTN_SQUARE, code);
    }
    if (code == KBM_KEY_MOUSE2 && e->map.ads_scroll_zoom && (!was || !now_down)) { e->wheel_steps_up = e->wheel_steps_down = 0; e->zoom_queue = 0; e->zoom_next_ns = 0; }
    if (!was && code == KBM_KEY_MOUSE2 && e->map.ads_scroll_zoom) {
        e->wheel_steps_up = e->wheel_steps_down = 0; e->zoom_queue = 0; e->zoom_next_ns = 0;
    }
    if (!was && (layer_table(e)[code] & KBM_BTN_PS)) ++e->ps_presses; /* also in pointer/settings: PS is the escape back to the game */
}

void kbm_calib_start(KbmEngine *e, uint64_t t_ns) {
    e->calib_active = 1;
    e->calib_result = -1;
    e->calib_value = 0;
    e->calib_start = t_ns;
}

static void set_layer_reason_except(KbmEngine *e, int layer, const char *reason, uint8_t except_code) {
    int ok = e->map.has_layers && layer != KBM_LAYER_FOOT && layer != KBM_LAYER_BOTH &&
             layer >= 0 && layer <= KBM_LAYER_MAX && (e->map.layers & KBM_LAYER_BIT(layer));
    int want = ok ? layer : KBM_LAYER_FOOT;
    if (want != e->layer) {
        ++e->layer_seq;
        /* v21 output latched at press: anything held across a context
         * change is suppressed until released and pressed again, so a
         * held W can never become R2 if detection flips wrongly, and
         * accumulated mouse motion is discarded. The key that caused a
         * deliberate mode switch is excepted so its own button (F =
         * Triangle in generic profiles) still reaches the game. */
        kbm_suppress_all(e);
        if (except_code) e->suppress[except_code] = 0;
    }
    if (!(reason && !strcmp(reason, "manual_end")) &&
        !(want == e->layer && reason && !strcmp(reason, "set_layer")))
        e->manual_layer_active = 0;
    e->layer = want;
    e->layer_reason = reason ? reason : "unknown";
}
void kbm_set_layer_reason(KbmEngine *e, int layer, const char *reason) {
    set_layer_reason_except(e, layer, reason, 0);
}
void kbm_set_layer(KbmEngine *e, int layer) { kbm_set_layer_reason(e, layer, "set_layer"); }

/* Several USB devices can offer a keyboard (or mouse) interface: gaming mice
 * have a keyboard interface for their extra buttons, gaming keyboards a mouse
 * one. One device drives the keyboard at a time; another one takes over when
 * it sends a key while the current one has nothing held, so nothing sticks. */
static int keyboard_idle(const KbmEngine *e) {
    for (int c = 0x04; c <= 0xE7; ++c) if (e->down[c]) return 0;
    return 1;
}
static int mouse_idle(const KbmEngine *e) {
    for (int b = 0; b < 8; ++b) if (e->down[KBM_KEY_MOUSE1 + b]) return 0;
    return 1;
}

int kbm_keyboard(KbmEngine *e, int owner, const uint8_t *r, size_t n) {
    if (!r || n < 8 || owner < 0) return 0;
    /* 0x01 = ErrorRollOver: keep previous state. 0x02/0x03 slots are
     * ignored below instead of poisoning the whole report. */
    for (int i = 2; i < 8; ++i) if (r[i] == 1) return 0;
    if (e->keyboard_owner >= 0 && e->keyboard_owner != owner) {
        int any = r[0] != 0;
        for (int i = 2; i < 8; ++i) any |= r[i] >= 4;
        if (!any || !keyboard_idle(e)) return 0;          /* idle chatter, or the other keyboard is busy */
    }
    e->keyboard_owner = owner;
    uint8_t now[256];
    memset(now, 0, sizeof(now));
    for (int b = 0; b < 8; ++b) if (r[0] & (1u << b)) now[0xE0 + b] = 1;
    for (int i = 2; i < 8; ++i) if (r[i] >= 4 && r[i] < 0xE0) now[r[i]] = 1;
    /* v32 chords: releases land first (Ctrl released in the same
     * report that presses Tab is plain Tab, not Ctrl+Tab), then
     * modifier presses, then key presses (Shift+Tab in one HID
     * report is a chord, not Tab then Shift). */
    for (int c = 0x04; c <= 0xE7; ++c)
        if (!now[c] && now[c] != e->down[c]) press_edge(e, (uint8_t)c, 0);
    for (int c = 0xE0; c <= 0xE7; ++c)
        if (now[c] && now[c] != e->down[c]) press_edge(e, (uint8_t)c, 1);
    for (int c = 0x04; c < 0xE0; ++c)
        if (now[c] && now[c] != e->down[c]) press_edge(e, (uint8_t)c, 1);
    return 1;
}

int kbm_mouse_i32(KbmEngine *e, int owner, uint8_t buttons, int32_t dx, int32_t dy, int32_t wheel, uint64_t t_ns) {
    return kbm_mouse_i32_ex(e, owner, buttons, dx, dy, wheel, t_ns, 0);
}

void kbm_clear_mouse_ring(KbmEngine *e) {
    if (!e) return;
    e->ring_n = 0;
    e->ring_head = 0;
    e->stick_carry_x_milli = e->stick_carry_y_milli = 0;
    e->jitter.held_x_milli = e->jitter.held_y_milli = 0;
    e->jitter.stab_held_y_milli = 0;
}

int kbm_mouse_i32_ex(KbmEngine *e, int owner, uint8_t buttons, int32_t dx, int32_t dy, int32_t wheel, uint64_t t_ns, int suppress_motion) {
    if (owner < 0) return 0;
    if (e->mouse_owner >= 0 && e->mouse_owner != owner) {
        int any = buttons || dx || dy || wheel;
        if (!any || !mouse_idle(e)) return 0;
    }
    e->mouse_owner = owner;
    for (int b = 0; b < 8; ++b) {
        int d = (buttons >> b) & 1;
        if (d != e->down[KBM_KEY_MOUSE1 + b]) press_edge(e, (uint8_t)(KBM_KEY_MOUSE1 + b), d);
    }
    if ((dx || dy) && e->map.mouse_dpad && !e->pointer_mode && !suppress_motion) {
        e->dpad_ax += dx; e->dpad_ay += dy;
        e->dpad_last_move = t_ns;
    }
    {
        int fx_milli, fy_milli;
        if (suppress_motion) {
            /* v26: raw aim owns dx/dy. Buttons/wheel above/below still
             * count; the analog ring and jitter state stay clean. */
            fx_milli = fy_milli = 0;
            e->jitter.held_x_milli = e->jitter.held_y_milli = 0;
            e->jitter.stab_held_y_milli = 0;
            e->jitter.prev_x_milli = e->jitter.prev_y_milli = 0;
            e->jitter.prev_sign_x = e->jitter.prev_sign_y = 0;
            e->jitter.last_move_ns = e->jitter.last_y_ns = 0;
        } else if (e->pointer_mode || e->map.mouse_dpad) {
            fx_milli = dx * 1000; fy_milli = dy * 1000;
            e->jitter.held_x_milli = e->jitter.held_y_milli = 0;
            e->jitter.stab_held_y_milli = 0;
            e->jitter.prev_x_milli = e->jitter.prev_y_milli = 0;
            e->jitter.prev_sign_x = e->jitter.prev_sign_y = 0;
            e->jitter.last_move_ns = e->jitter.last_y_ns = 0;
        } else {
            kbm_luna_jitter_configure(&e->jitter, e->map.anti_jitter, e->map.y_stabilize,
                                      e->map.mouse_bias_x_milli, e->map.mouse_bias_y_milli,
                                      e->map.mouse_noise_milli);
            kbm_luna_jitter_feed(&e->jitter, dx, dy, t_ns, &fx_milli, &fy_milli);
        }
        e->jitter_last_x_milli = fx_milli;
        e->jitter_last_y_milli = fy_milli;
        e->jitter_deadband_milli = e->jitter.deadband_milli;
        e->jitter_noise_ema_milli = e->jitter.noise_ema_milli;
        e->jitter_oscillations = e->jitter.oscillations;
        e->jitter_last_osc_ns = e->jitter.last_osc_ns;
        if (fx_milli || fy_milli) {
            unsigned i = e->ring_head;
            e->ring[i].t = t_ns; e->ring[i].dx_milli = fx_milli; e->ring[i].dy_milli = fy_milli;
            e->ring_head = (i + 1) % KBM_MOUSE_RING;
            if (e->ring_n < KBM_MOUSE_RING) ++e->ring_n;
        }
    }
    if (wheel) {
        uint64_t until = t_ns + (uint64_t)e->map.wheel_ms * 1000000ull;
        int32_t w = wheel > 8 ? 8 : wheel < -8 ? -8 : wheel;
        if (w > 0) { e->wheel_down_until = 0; e->wheel_up_until = until; e->wheel_steps_up += w; if (e->wheel_steps_up > 8) e->wheel_steps_up = 8; }
        else { e->wheel_up_until = 0; e->wheel_down_until = until; e->wheel_steps_down += -w; if (e->wheel_steps_down > 8) e->wheel_steps_down = 8; }
        if (e->capture_armed) {
            e->capture_armed = 0;
            e->captured = w > 0 ? KBM_KEY_WHEEL_UP : KBM_KEY_WHEEL_DOWN;
            if (w > 0) { e->wheel_up_until = 0; e->wheel_steps_up = 0; }
            else { e->wheel_down_until = 0; e->wheel_steps_down = 0; }
        }
    }
    return 1;
}

int kbm_mouse(KbmEngine *e, int owner, const uint8_t *r, size_t n, uint64_t t_ns) {
    if (!r || n < 3) return 0;
    return kbm_mouse_i32(e, owner, r[0], (int8_t)r[1], (int8_t)r[2],
                         n >= 4 ? (int8_t)r[3] : 0, t_ns);
}

void kbm_mouse_hwheel(KbmEngine *e, int owner, int32_t hwheel, uint64_t t_ns) {
    if (!e || !hwheel || owner < 0) return;
    if (e->mouse_owner >= 0 && e->mouse_owner != owner && !mouse_idle(e)) return;
    e->mouse_owner = owner;
    uint64_t until = t_ns + (uint64_t)e->map.wheel_ms * 1000000ull;
    if (hwheel > 0) { e->wheel_left_until = 0; e->wheel_right_until = until; }
    else { e->wheel_right_until = 0; e->wheel_left_until = until; }
    if (e->capture_armed) {
        e->capture_armed = 0;
        e->captured = hwheel > 0 ? KBM_KEY_WHEEL_RIGHT : KBM_KEY_WHEEL_LEFT;
        e->wheel_left_until = e->wheel_right_until = 0;
    }
}

void kbm_disconnect(KbmEngine *e, int owner) {
    int touched = 0;
    if (e->keyboard_owner == owner) {
        e->keyboard_owner = -1; touched = 1;
        for (int c = 0x04; c <= 0xE7; ++c) { e->down[c] = 0; e->suppress[c] = 0; }
    }
    if (e->mouse_owner == owner) {
        e->mouse_owner = -1; touched = 1;
        for (int c = KBM_KEY_MOUSE1; c <= KBM_KEY_MOUSE8; ++c) { e->down[c] = 0; e->suppress[c] = 0; }
    }
    /* v21: disconnect discards every accumulated motion/macro/queue
     * and exits manual vehicle layer back on foot. */
    if (touched) {
        e->manual_layer_active = 0;
        if (e->layer != KBM_LAYER_FOOT) kbm_set_layer_reason(e, KBM_LAYER_FOOT, "disconnect_foot");
        kbm_reset_motion(e);
    }
}

void kbm_release_all(KbmEngine *e) {
    if (!e) return;
    e->keyboard_owner = -1;
    e->mouse_owner = -1;
    memset(e->down, 0, sizeof(e->down));
    memset(e->suppress, 0, sizeof(e->suppress));
    e->capture_armed = 0;
    e->calib_active = 0;
    e->manual_layer_active = 0;
    kbm_reset_motion(e);
}

void kbm_suppress_all(KbmEngine *e) {
    if (!e) return;
    for (int c = 0; c < 256; ++c) if (e->down[c]) e->suppress[c] = 1;
    kbm_reset_motion(e);
}

void kbm_cancel_weapon_macro(KbmEngine *e) {
    if (!e) return;
    if (e->macro_kind >= 1 && e->macro_kind <= 3) {
        e->macro_kind = 0; e->macro_start_ns = 0; e->macro_button = 0; e->macro_code = 0;
    }
    if (e->pending_kind >= 1 && e->pending_kind <= 3) {
        e->pending_kind = 0; e->pending_button = 0; e->pending_code = 0;
    }
    e->macro_queue = 0;
    e->wheel_steps_up = e->wheel_steps_down = 0;
    e->zoom_queue = 0; e->zoom_next_ns = 0;
}

void kbm_exit_manual(KbmEngine *e, const char *reason) {
    if (!e) return;
    int was = e->manual_layer_active;
    e->manual_layer_active = 0;
    if (was || e->layer != KBM_LAYER_FOOT)
        kbm_set_layer_reason(e, KBM_LAYER_FOOT, reason ? reason : "manual_exit_foot");
    kbm_suppress_all(e);
}

void kbm_reset_motion(KbmEngine *e) {
    e->dpad_ax = e->dpad_ay = 0;
    e->dpad_mask = 0; e->dpad_until = e->dpad_next = 0;
    e->ring_n = 0;
    e->stick_carry_x_milli = e->stick_carry_y_milli = 0;
    e->pointer_carry_x_milli = e->pointer_carry_y_milli = 0;
    e->trig_l2_milli = e->trig_r2_milli = 0; e->trig_last_ns = 0;
    e->trig_l2_start_ns = e->trig_r2_start_ns = 0;
    e->jitter.held_x_milli = e->jitter.held_y_milli = 0;
    e->jitter.stab_held_y_milli = 0;
    e->jitter.prev_x_milli = e->jitter.prev_y_milli = 0;
    e->jitter.prev_sign_x = e->jitter.prev_sign_y = 0;
    e->jitter.last_move_ns = e->jitter.last_y_ns = 0;
    e->wheel_up_until = e->wheel_down_until = 0;
    e->wheel_left_until = e->wheel_right_until = 0;
    e->macro_kind = 0; e->macro_start_ns = 0; e->macro_queue = 0; e->macro_button = 0; e->macro_code = 0;
    e->pending_kind = 0; e->pending_button = 0; e->pending_code = 0;
    e->macro_tap_button = 0; e->pending_tap_button = 0;
    e->tap_button = 0; e->tap_until_ns = 0;
    e->wheel_steps_up = e->wheel_steps_down = 0;
    e->zoom_queue = 0; e->zoom_next_ns = 0;
    e->run_active = 0; e->run_start_ns = 0;
    e->jitter_last_x_milli = e->jitter_last_y_milli = 0;
    e->wheel_seen_up_until = e->wheel_seen_down_until = 0;
}

int kbm_is_down(const KbmEngine *e, uint8_t code) { return e->down[code] && !e->suppress[code]; }
void kbm_capture_arm(KbmEngine *e) { e->capture_armed = 1; e->captured = -1; }
void kbm_capture_cancel(KbmEngine *e) { e->capture_armed = 0; }


/* Right stick from raw (unclamped) stick units. Radial, like a real stick:
 * the direction is kept, the length is saturated at 127, optionally boosted
 * for small values (curve) and lifted over the game's dead zone (dz).
 * dz = 0 and curve = 0 keep the per-axis behaviour of v0.6-v0.9. */
static void shape_stick_milli(long sx_milli, long sy_milli, int dz, int curve, int *ox, int *oy) {
    if (!sx_milli && !sy_milli) { *ox = *oy = 0; return; }
    /* Radial shaping always: per-axis clamping distorted diagonals when one
     * axis saturated first, which feels like the mouse axes are not square. */
    __int128 sq = (__int128)sx_milli * sx_milli + (__int128)sy_milli * sy_milli;
    long lo = 0, hi = 20000000L;
    while (lo < hi) {
        long mid = lo + (hi - lo + 1) / 2;
        if ((__int128)mid * mid <= sq) lo = mid; else hi = mid - 1;
    }
    long mag = lo;
    if (mag < 1) mag = 1;
    if (!dz && !curve) {
        /* v22 linear fallback: exact vector scaling, no xn quantization
         * step that erased sub-unit axes of slow shallow diagonals.
         * Below saturation this is the identity, so the fractional
         * carry downstream sees the true milli-stick desire. */
        long m = mag > 127000 ? 127000 : mag;
        *ox = (int)(sx_milli * m / mag);
        *oy = (int)(sy_milli * m / mag);
        return;
    }
    long m = mag > 127000 ? 127000 : mag;
    long xn = m * 1024 / 127000;
    /* v21 convex curve (was concave sqrt boost that made the centre
     * nervous and crushed the rest): blend toward xn^2/1024. */
    if (curve) xn += (xn * xn / 1024 - xn) * curve / 100;
    long out_milli = (long)dz * 1000 + xn * (127 - dz) * 1000 / 1024;
    if (out_milli > 127000) out_milli = 127000;
    *ox = (int)(sx_milli * out_milli / mag);
    *oy = (int)(sy_milli * out_milli / mag);
}

/* Emit integer stick units from milli-stick desire with vector fractional
 * carry.  Truncation toward zero (not rounding) keeps the remainder's sign
 * stable: a desired 0.4 unit accumulates 0.4/0.8/1.2 instead of emitting
 * 0/1/0 with a sign-flipping residue, which read as axis jitter.  Saturation
 * clears that axis' carry so a flick does not linger after the mouse stops. */
static void emit_stick_carry(int want_x_milli, int want_y_milli,
                             int32_t *carry_x, int32_t *carry_y,
                             int *out_x, int *out_y) {
    long cx = (long)*carry_x + want_x_milli;
    long cy = (long)*carry_y + want_y_milli;
    long rx = cx / 1000, ry = cy / 1000;
    if (rx > 127) { rx = 127; cx = rx * 1000; }
    if (rx < -127) { rx = -127; cx = rx * 1000; }
    if (ry > 127) { ry = 127; cy = ry * 1000; }
    if (ry < -127) { ry = -127; cy = ry * 1000; }
    *carry_x = (int32_t)(cx - rx * 1000);
    *carry_y = (int32_t)(cy - ry * 1000);
    *out_x = (int)rx;
    *out_y = (int)ry;
}

static int is_mouse_code(int c) { return c >= KBM_KEY_MOUSE1 && c <= KBM_KEY_WHEEL_RIGHT; }

/* Menus: every `step` mouse counts on an axis = one D-pad press on that
 * axis (60 ms down, at most ~9 steps per second).  v17: both axes are
 * honoured together -- a diagonal emits e.g. RIGHT+DOWN and the smaller
 * axis remainder is kept, instead of the dominant axis clearing the other
 * (cardinal snap).  Stale motion is dropped. */
#define KBM_DPAD_PRESS_NS  60000000ull
#define KBM_DPAD_PERIOD_NS 110000000ull
#define KBM_DPAD_IDLE_NS   300000000ull
static uint32_t mouse_dpad_step(KbmEngine *e, uint64_t t_ns) {
    if (e->dpad_mask && t_ns < e->dpad_until) return e->dpad_mask;
    e->dpad_mask = 0;
    if (t_ns > e->dpad_last_move + KBM_DPAD_IDLE_NS) { e->dpad_ax = e->dpad_ay = 0; return 0; }
    if (t_ns < e->dpad_next) return 0;
    int32_t step = 1200 / clampi(e->map.pointer_sens, 1, 50);
    if (step < 8) step = 8;
    int32_t ax = e->dpad_ax < 0 ? -e->dpad_ax : e->dpad_ax, ay = e->dpad_ay < 0 ? -e->dpad_ay : e->dpad_ay;
    if (ax < step && ay < step) return 0;
    e->dpad_mask = 0;
    if (ax >= step) {
        e->dpad_mask |= e->dpad_ax > 0 ? KBM_BTN_RIGHT : KBM_BTN_LEFT;
        e->dpad_ax += e->dpad_ax > 0 ? -step : step;
    }
    if (ay >= step) {
        e->dpad_mask |= e->dpad_ay > 0 ? KBM_BTN_DOWN : KBM_BTN_UP;
        e->dpad_ay += e->dpad_ay > 0 ? -step : step;
    }
    /* never queue more than two steps: a big swipe shouldn't scroll forever */
    if (e->dpad_ax > 2 * step) e->dpad_ax = 2 * step;
    if (e->dpad_ax < -2 * step) e->dpad_ax = -2 * step;
    if (e->dpad_ay > 2 * step) e->dpad_ay = 2 * step;
    if (e->dpad_ay < -2 * step) e->dpad_ay = -2 * step;
    e->dpad_until = t_ns + KBM_DPAD_PRESS_NS;
    e->dpad_next = t_ns + KBM_DPAD_PERIOD_NS;
    return e->dpad_mask;
}

void kbm_frame(KbmEngine *e, uint64_t t_ns, KbmFrame *o) {
    memset(o, 0, sizeof(*o));
    const int ptr = e->pointer_mode;
    const uint64_t *tab = layer_table(e);
    uint64_t mask = 0;
    uint64_t kb_trig = 0;   /* L2/R2 sourced from keyboard keys (pedals) */
    /* v32 chords: a live Ctrl/Shift+key chord replaces the plain key
     * output and silences the modifier's own output (Ctrl crouch /
     * Shift run must not fire behind Ctrl+Tab / Shift+Tab). */
    int chord_ctrl_live = 0, chord_shift_live = 0;
    if (!ptr) for (int c = 0; c < 256; ++c) {
        if (!e->down[c] || e->suppress[c] || is_modifier_code((uint8_t)c)) continue;
        uint16_t bit = (uint16_t)(KBM_LAYER_BIT(e->layer) | KBM_LAYER_BIT(KBM_LAYER_BOTH));
        if (e->map.chord_ctrl[c] && (e->map.chord_ctrl_layers[c] & bit) &&
            ((e->down[KBM_KEY_LCTRL] && !e->suppress[KBM_KEY_LCTRL]) ||
             (e->down[0xE4] && !e->suppress[0xE4]))) chord_ctrl_live = 1;
        if (e->map.chord_shift[c] && (e->map.chord_shift_layers[c] & bit) &&
            ((e->down[KBM_KEY_LSHIFT] && !e->suppress[KBM_KEY_LSHIFT]) ||
             (e->down[0xE5] && !e->suppress[0xE5]))) chord_shift_live = 1;
    }
    for (int c = 0; c < 256; ++c) {
        if (!e->down[c] || e->suppress[c]) continue;
        if (ptr && is_mouse_code(c)) continue;   /* pointer mode owns the mouse */
        if (chord_ctrl_live && (c == KBM_KEY_LCTRL || c == 0xE4)) continue;
        if (chord_shift_live && (c == KBM_KEY_LSHIFT || c == 0xE5)) continue;
        uint64_t chord = (!ptr && !is_modifier_code((uint8_t)c))
                             ? chord_out(e, (uint8_t)c) : 0;
        uint64_t out_c = chord ? chord : tab[c];
        mask |= out_c;
        if (!is_mouse_code(c)) kb_trig |= out_c & (KBM_BTN_L2 | KBM_BTN_R2);
    }
    /* v21 Shift, three modes switchable without recompiling
     * (profile shift_mode): 0 = hold L3 while Shift is held;
     * 1 = one 120 ms L3 click on press; 2 = two L3 clicks on press
     * (120 on / 80 off / 120 on) for sprint. No Cross, so stationary
     * Shift never jumps. The v20 bug cut L3 at 100 ms in every mode. */
    if (!ptr && (mask & KBM_OUT_RUN_PULSE)) {
        if (!e->run_active) { e->run_active = 1; e->run_start_ns = t_ns; }
        uint64_t age_ms = t_ns >= e->run_start_ns ? (t_ns - e->run_start_ns) / 1000000ull : 0;
        int mode = e->map.shift_mode;
        if (mode == 1) { if (age_ms >= 120) mask &= ~KBM_BTN_L3; }
        else if (mode == 2) {
            if (!((age_ms < 120) || (age_ms >= 200 && age_ms < 320))) mask &= ~KBM_BTN_L3;
        }
        /* mode 0 and any unknown value: hold (safe, documented) */
    } else { e->run_active = 0; e->run_start_ns = 0; }
    /* v21: LMB+RMB in a vehicle no longer holds L1 (that opened the
     * loadout, guarded/sheathed the weapon and disabled raw aim).
     * LMB alone is R1 drive-by fire in the profile. */
    if (ptr) {
        if (e->down[KBM_KEY_MOUSE1] && !e->suppress[KBM_KEY_MOUSE1]) mask |= KBM_BTN_CROSS;   /* click */
        if (e->down[KBM_KEY_MOUSE2] && !e->suppress[KBM_KEY_MOUSE2]) mask |= KBM_BTN_CIRCLE;  /* back  */
    } else {
        /* v19 contextual scroll (Miguel: zoom belongs on the wheel, not
         * the arrows).  Aiming = RMB held and mapped to L2 in this layer
         * (foot/bike/air; in a car RMB opens the wheel instead, and S=L2
         * is brake, never aim).  While aiming, scroll is scope/ADS zoom
         * (D-pad up/down, the game's zoom input) and must not swap the
         * weapon; Tab held keeps scroll inside the weapon wheel. */
        int aiming = e->map.ads_scroll_zoom && e->down[KBM_KEY_MOUSE2] && !e->suppress[KBM_KEY_MOUSE2] &&
                     (tab[KBM_KEY_MOUSE2] & KBM_BTN_L2) && !e->down[0x2b];
        if (menu_like(e)) {
            /* Map/pause: scroll zooms the map / navigates (D-pad),
             * never weapon macros. */
            if (e->wheel_up_until > t_ns) mask |= KBM_BTN_UP;
            if (e->wheel_down_until > t_ns) mask |= KBM_BTN_DOWN;
            /* v21: opening map/menu CANCELS weapon macro+queue for
             * good (never pauses/resumes), releasing L1/D-pad. */
            kbm_cancel_weapon_macro(e);
            if (e->macro_kind == 4 || e->macro_kind == 7 || e->macro_kind == 8) {
                e->macro_kind = 0; e->macro_start_ns = 0; e->macro_button = 0; e->macro_code = 0;
            }
            if (e->pending_kind) { e->pending_kind = 0; e->pending_button = 0; e->pending_code = 0; }
        } else if (aiming) {
            if (e->macro_kind >= 1 && e->macro_kind <= 3) e->macro_kind = 0;
            e->macro_queue = 0;
            if (e->pending_kind >= 1 && e->pending_kind <= 3) e->pending_kind = 0;
            e->zoom_queue += e->wheel_steps_up - e->wheel_steps_down;
            if (e->zoom_queue > 8) e->zoom_queue = 8;
            if (e->zoom_queue < -8) e->zoom_queue = -8;
            e->wheel_steps_up = e->wheel_steps_down = 0;
            if (e->zoom_queue && e->zoom_next_ns && t_ns > e->zoom_next_ns + 500000000ull &&
                !e->wheel_steps_up && !e->wheel_steps_down) { e->zoom_queue = 0; e->zoom_next_ns = 0; }
            if (e->zoom_queue && !e->zoom_next_ns && e->wheel_up_until <= t_ns && e->wheel_down_until <= t_ns &&
                !e->wheel_steps_up && !e->wheel_steps_down) e->zoom_queue = 0;
            if (e->zoom_queue && !e->zoom_next_ns) e->zoom_next_ns = t_ns;
            if (e->zoom_queue && t_ns >= e->zoom_next_ns) {
                if (t_ns >= e->zoom_next_ns + 80000000ull) {
                    e->zoom_queue += e->zoom_queue > 0 ? -1 : 1;
                    e->zoom_next_ns = e->zoom_queue ? t_ns + 40000000ull : 0;
                } else mask |= e->zoom_queue > 0 ? KBM_BTN_UP : KBM_BTN_DOWN;
            }
        } else {
            if (e->down[0x2b]) { e->zoom_queue = 0; e->zoom_next_ns = 0; }
            if (e->wheel_up_until > t_ns)   mask |= tab[KBM_KEY_WHEEL_UP];
            if (e->wheel_down_until > t_ns) mask |= tab[KBM_KEY_WHEEL_DOWN];
            if (e->wheel_left_until > t_ns)  mask |= tab[KBM_KEY_WHEEL_LEFT];
            if (e->wheel_right_until > t_ns) mask |= tab[KBM_KEY_WHEEL_RIGHT];
        }
        if (e->map.mouse_dpad) mask |= mouse_dpad_step(e, t_ns);
        /* Every notch counts (delta>1 queues that many steps); direction and
         * kind follow the profile output, so remapped wheel/slot/hold works. */
        if (!e->map.mouse_dpad && !menu_like(e) && !aiming) {
            while (e->wheel_steps_up > 0) {
                e->wheel_steps_up--;
                uint64_t m = tab[KBM_KEY_WHEEL_UP];
                if (m & KBM_OUT_WEAPON_PREV) macro_trigger(e, 1, 0, 0, KBM_KEY_WHEEL_UP);
                else if (m & KBM_OUT_WEAPON_NEXT) macro_trigger(e, 2, 0, 0, KBM_KEY_WHEEL_UP);
                for (int i = 0; i < 8; ++i) if (m & (KBM_OUT_SLOT_1 << i)) macro_trigger(e, 3, i + 1, 0, KBM_KEY_WHEEL_UP);
                if (m & KBM_OUT_HOLD_TOUCHPAD) macro_trigger(e, 4, 0, KBM_BTN_TOUCH, KBM_KEY_WHEEL_UP);
                else if (m & KBM_OUT_HOLD_DPAD_LEFT) macro_trigger(e, 4, 0, KBM_BTN_LEFT, KBM_KEY_WHEEL_UP);
            }
            while (e->wheel_steps_down > 0) {
                e->wheel_steps_down--;
                uint64_t m = tab[KBM_KEY_WHEEL_DOWN];
                if (m & KBM_OUT_WEAPON_NEXT) macro_trigger(e, 2, 0, 0, KBM_KEY_WHEEL_DOWN);
                else if (m & KBM_OUT_WEAPON_PREV) macro_trigger(e, 1, 0, 0, KBM_KEY_WHEEL_DOWN);
                for (int i = 0; i < 8; ++i) if (m & (KBM_OUT_SLOT_1 << i)) macro_trigger(e, 3, i + 1, 0, KBM_KEY_WHEEL_DOWN);
                if (m & KBM_OUT_HOLD_TOUCHPAD) macro_trigger(e, 4, 0, KBM_BTN_TOUCH, KBM_KEY_WHEEL_DOWN);
                else if (m & KBM_OUT_HOLD_DPAD_LEFT) macro_trigger(e, 4, 0, KBM_BTN_LEFT, KBM_KEY_WHEEL_DOWN);
            }
        }
    }
    /* Timed macro sequence.  Weapon step: L1 opens the wheel, D-pad taps
     * inside it, L1 releases to equip.  If Tab/L1 is already held by the
     * player the same mask simply adds the D-pad tap and never releases
     * their L1.  Slot: L1 + right-stick direction.  Hold: button held for
     * hold-menus.  Macro bits themselves never reach the DualSense. */
    int macro_rx = 0, macro_ry = 0, macro_active = 0, macro_center = 0;
    if (!e->macro_kind && e->pending_kind && !menu_like(e)) {
        e->macro_kind = e->pending_kind; e->macro_slot = e->pending_slot;
        e->macro_button = e->pending_button; e->macro_code = e->pending_code;
        e->macro_tap_button = e->pending_tap_button;
        e->macro_start_ns = 0; e->pending_kind = 0;
    }
    if (!e->macro_kind && e->macro_queue && !menu_like(e)) {
        e->macro_kind = e->macro_queue > 0 ? 2 : 1;
        e->macro_queue += e->macro_queue > 0 ? -1 : 1;
        e->macro_start_ns = 0;
    }
    if (e->macro_kind && !ptr && !e->map.mouse_dpad && !menu_like(e)) {
        if (!e->macro_start_ns) e->macro_start_ns = t_ns ? t_ns : 1;
        uint64_t age_ms = t_ns >= e->macro_start_ns ? (t_ns - e->macro_start_ns) / 1000000ull : 0;
        if (e->macro_kind == 1 || e->macro_kind == 2) {
            uint32_t dir = e->macro_kind == 1 ? KBM_BTN_LEFT : KBM_BTN_RIGHT;
            if (age_ms < 40) mask |= KBM_BTN_L1;
            else if (age_ms < 130) mask |= KBM_BTN_L1 | dir;
            else if (age_ms < 190) mask |= KBM_BTN_L1;
            else if (e->macro_queue) {
                e->macro_kind = e->macro_queue > 0 ? 2 : 1;
                e->macro_queue += e->macro_queue > 0 ? -1 : 1;
                e->macro_start_ns = t_ns ? t_ns : 1;
                mask |= KBM_BTN_L1;
            } else e->macro_kind = 0;
            macro_active = e->macro_kind != 0;
            if (macro_active && !e->down[0x2b]) macro_center = 1; /* Tab not held: centre RS */
        } else if (e->macro_kind == 3) {
            static const int slot_xy[8][2] = {
                {0,-127},{90,-90},{127,0},{90,90},{0,127},{-90,90},{-127,0},{-90,-90}
            };
            int i = e->macro_slot - 1;
            if (i < 0 || i > 7) e->macro_kind = 0;
            else if (age_ms < 60) mask |= KBM_BTN_L1;
            else if (age_ms < 240) {
                mask |= KBM_BTN_L1;
                macro_rx = slot_xy[i][0]; macro_ry = slot_xy[i][1]; macro_active = 1;
            } else if (age_ms < 300) mask |= KBM_BTN_L1;
            else e->macro_kind = 0;
            if (e->macro_kind) macro_active = 1;
        } else if (e->macro_kind == 4) {
            /* v21: no secret 300 ms gate by scancode (I/Y/U/Mouse5 taps
             * did nothing). Hold-menus send immediately and stay for at
             * least 650 ms or while the key is held. */
            if (age_ms < 650 || (e->macro_code && e->down[e->macro_code])) {
                mask |= e->macro_button; macro_active = 1;
            } else e->macro_kind = 0;
        } else if (e->macro_kind == 8) {
            /* Delayed hold (G partner, vehicle T talk, Alt character):
             * hold >=350 ms sends the hold button and follows the key;
             * v32 a short tap pulses the tap button for 90 ms instead
             * of sending nothing. Suppressed (layer change) = no tap. */
            if (age_ms < 350) {
                if (e->macro_code && e->down[e->macro_code] && !e->suppress[e->macro_code]) macro_active = 1;
                else {
                    if (e->macro_tap_button && e->macro_code &&
                        !e->suppress[e->macro_code]) {
                        e->tap_button = e->macro_tap_button;
                        e->tap_until_ns = t_ns + 90000000ull;
                    }
                    e->macro_kind = 0;
                }
            } else if (e->macro_code && e->down[e->macro_code] && !e->suppress[e->macro_code]) {
                mask |= e->macro_button; macro_active = 1;
            } else e->macro_kind = 0;
        } else if (e->macro_kind == 7) {
            /* Camera macro, no 300 ms gate: D-pad down + Square tap. */
            if (age_ms < 240) {
                mask |= KBM_BTN_DOWN;
                if (age_ms >= 80 && age_ms < 160) mask |= KBM_BTN_SQUARE;
                macro_active = 1;
            } else e->macro_kind = 0;
        } else e->macro_kind = 0; /* legacy kinds 5/6 never trigger in v21 */
    }
    (void)macro_active;
    if (!ptr && !menu_like(e) && e->tap_button && e->tap_until_ns > t_ns)
        mask |= e->tap_button;   /* v32 tap pulse (G/T/Alt short tap) */

    /* v22: in the game map/pause menu no trigger ever reaches the game
     * (WASD/menu invariant) and any pedal ramp is zeroed. */
    if (menu_like(e)) mask &= ~(uint64_t)(KBM_BTN_L2 | KBM_BTN_R2);
    /* Miguel map fix: the map prompt "D-pad direita abre o indice" needs
     * the real D-pad BUTTON. In a vehicle layer RIGHT fell back to the
     * both-layer move_right (left stick) and D was left-stick too, so
     * neither opened the index. In GTA map/menu context only, arrows
     * and WASD send real D-pad directions (and no left-stick), in every
     * layer; gameplay WASD/arrows are untouched outside menu_mode. */
    if (menu_like(e) && !ptr && e->map.end_manual_only) {
        static const struct { uint8_t code; uint32_t btn; uint64_t ls; } NAV[8] = {
            { KBM_KEY_RIGHT, KBM_BTN_RIGHT, KBM_OUT_LS_RIGHT },
            { KBM_KEY_D,     KBM_BTN_RIGHT, KBM_OUT_LS_RIGHT },
            { KBM_KEY_LEFT,  KBM_BTN_LEFT,  KBM_OUT_LS_LEFT },
            { KBM_KEY_A,     KBM_BTN_LEFT,  KBM_OUT_LS_LEFT },
            { KBM_KEY_UP,    KBM_BTN_UP,    KBM_OUT_LS_UP },
            { KBM_KEY_W,     KBM_BTN_UP,    KBM_OUT_LS_UP },
            { KBM_KEY_DOWN,  KBM_BTN_DOWN,  KBM_OUT_LS_DOWN },
            { KBM_KEY_S,     KBM_BTN_DOWN,  KBM_OUT_LS_DOWN },
        };
        for (int i = 0; i < 8; ++i) {
            if (e->down[NAV[i].code] && !e->suppress[NAV[i].code]) {
                mask |= NAV[i].btn;
                mask &= ~NAV[i].ls;
            }
        }
        /* A/D in the air layer are yaw Square/Circle: in the map they
         * are navigation only, never a yaw button behind the menu. */
        if ((e->down[KBM_KEY_A] && !e->suppress[KBM_KEY_A]) ||
            (e->down[KBM_KEY_D] && !e->suppress[KBM_KEY_D]))
            mask &= ~(uint64_t)(KBM_BTN_SQUARE | KBM_BTN_CIRCLE);
    }
    o->buttons = (uint32_t)(mask & 0xffffffffu);
    /* v22 analog pedal ramp, driver layers only (car/moto/bicycle/air,
     * including END-manual): keyboard W/S engage at 75/90 (past the
     * game's trigger dead zone, no launch delay) and rise linearly to
     * 255 in pedal_accel_ms / pedal_brake_ms (GTA VI default 160/110,
     * 0 = instant).  Pedals are independent (brake+throttle allowed);
     * releasing a pedal, opening the menu, release-all/suppress and
     * layer changes zero it at once.  On foot and as passenger triggers
     * are instant (aim/fire, drive-by), and a mouse-sourced L2/R2 is
     * always instant.  Profiles that do not set pedal_*_ms keep the
     * old digital 0/255 behaviour exactly. */
    {
        int ramp_layer = !ptr && !menu_like(e) &&
            (e->layer == KBM_LAYER_VEHICLE || e->layer == KBM_LAYER_MOTO ||
             e->layer == KBM_LAYER_BIKE || e->layer == KBM_LAYER_AIR ||
             e->layer == KBM_LAYER_BOAT);
        e->trig_last_ns = t_ns;
        struct { uint32_t bit; int ms; int bite; int *milli; uint64_t *start; uint8_t *out; } ped[2] = {
            { KBM_BTN_R2, clampi(e->map.pedal_accel_ms, 0, 400), 75,
              &e->trig_r2_milli, &e->trig_r2_start_ns, &o->r2 },
            { KBM_BTN_L2, clampi(e->map.pedal_brake_ms, 0, 400), 90,
              &e->trig_l2_milli, &e->trig_l2_start_ns, &o->l2 },
        };
        for (int i = 0; i < 2; ++i) {
            int held = (o->buttons & ped[i].bit) != 0;
            int kb_held = (kb_trig & ped[i].bit) != 0;
            if (!held || menu_like(e)) {
                *ped[i].milli = 0; *ped[i].start = 0; *ped[i].out = 0;
            } else if (!ramp_layer || !kb_held || ped[i].ms <= 0) {
                *ped[i].milli = 255000; *ped[i].start = 0; *ped[i].out = 255;
            } else {
                if (!*ped[i].start) *ped[i].start = t_ns ? t_ns : 1;
                uint64_t el_ms = t_ns > *ped[i].start
                    ? (t_ns - *ped[i].start) / 1000000ull : 0;
                long v = el_ms >= (uint64_t)ped[i].ms ? 255
                    : ped[i].bite + (255 - ped[i].bite) * (long)el_ms / ped[i].ms;
                *ped[i].milli = (int)(v * 1000);
                *ped[i].out = (uint8_t)v;
            }
        }
    }

    int up = (mask & KBM_OUT_LS_UP) != 0, dn = (mask & KBM_OUT_LS_DOWN) != 0;
    int lf = (mask & KBM_OUT_LS_LEFT) != 0, rt = (mask & KBM_OUT_LS_RIGHT) != 0;
    int x = rt - lf, y = dn - up;
    int amp = (x && y) ? 90 : 127; /* normalise diagonals */
    o->lx = (uint8_t)(128 + amp * x);
    o->ly = (uint8_t)(128 + amp * y);

    /* Gate1 B2: analog-fallback velocity = boxcar over a floored window
     * with REAL dt. Each report's counts accumulated over the interval
     * since the previous report, so a report straddling the window edge
     * contributes only the fraction of its interval inside the window.
     * Constant velocity reads the same at any polling phase
     * (125/250/500/1000 Hz, host-tested +-5%) instead of rippling as
     * whole reports enter/leave a hard window; integer age_ms triangular
     * weights no longer quantise 500/1000 Hz reports. Interval capped at
     * the window so the first report after an idle gap is not diluted.
     * Raw 1:1 bypasses this path entirely. */
    int win = clampi(e->map.smooth_ms, 4, 60);
    int W = win * 2 < 16 ? 16 : win * 2 > 48 ? 48 : win * 2;
    uint64_t win_ns = (uint64_t)W * 1000000ull;
    int64_t win_start = (int64_t)t_ns - (int64_t)win_ns;
    long long sx = 0, sy = 0;   /* milli-counts inside the window */
    uint64_t prev_t = 0;
    int64_t cover_start = 0; uint64_t cover_last = 0; int have_cover = 0;
    for (unsigned k = 0; k < e->ring_n; ++k) {
        unsigned i = (e->ring_head + KBM_MOUSE_RING - e->ring_n + k) % KBM_MOUSE_RING;
        uint64_t rt = e->ring[i].t;
        if (rt > t_ns) { prev_t = rt; continue; }
        uint64_t interval = prev_t && rt > prev_t ? rt - prev_t : win_ns;
        if (interval > win_ns) interval = win_ns;
        if (!interval) interval = 1;
        int64_t istart = (int64_t)rt - (int64_t)interval;
        int64_t ostart = istart > win_start ? istart : win_start;
        if ((int64_t)rt > ostart) {
            uint64_t overlap = (uint64_t)((int64_t)rt - ostart);
            sx += (long long)e->ring[i].dx_milli * (long long)overlap / (long long)interval;
            sy += (long long)e->ring[i].dy_milli * (long long)overlap / (long long)interval;
            if (!have_cover) { cover_start = ostart; have_cover = 1; }
            cover_last = rt;
        }
        prev_t = rt;
    }
    /* Denominator is the REAL covered dt (first contributing interval
     * start -> last report), not the nominal window: between reports
     * the window has not yet received the in-flight counts, and
     * dividing by W would dip velocity by up to one report per window
     * depending on polling phase. Covered-dt keeps constant velocity
     * constant at 125..1000 Hz; after a stop the tail is bounded by
     * the window (<=48 ms) and then exactly zero. */
    long vx = 0, vy = 0;   /* counts/s */
    if (have_cover && cover_last > (uint64_t)0 && (int64_t)cover_last > cover_start) {
        int64_t cover_ns = (int64_t)cover_last - cover_start;
        vx = (long)(sx * 1000000ll / cover_ns);
        vy = (long)(sy * 1000000ll / cover_ns);
    }

    if (ptr) {
        /* PS5 browser: left stick moves the cursor, right stick scrolls.
         * v17: same radial vector shaping + fractional carry as the camera
         * stick.  Per-axis truncation here discarded the smaller component
         * of a slow diagonal, so the cursor snapped to cardinal axes. */
        long psens = (long)clampi(e->map.pointer_sens, 1, 50) * 100;
        long pstx = vx * psens * 16 / 100;
        long psty = vy * psens * 16 / 100;
        int pwant_x, pwant_y, px, py;
        shape_stick_milli(pstx, psty, 0, 0, &pwant_x, &pwant_y);
        emit_stick_carry(pwant_x, pwant_y, &e->pointer_carry_x_milli,
                         &e->pointer_carry_y_milli, &px, &py);
        if (px || py) {
            o->lx = (uint8_t)(128 + px);
            o->ly = (uint8_t)(128 + py);
        }
        o->rx = 128;
        o->ry = 128;
        if (e->wheel_up_until > t_ns)   o->ry = 128 - 100;
        if (e->wheel_down_until > t_ns) o->ry = 128 + 100;
        return;
    }

    if (e->map.mouse_dpad) { o->rx = 128; o->ry = 128; return; }   /* menus: no camera */

    if (e->calib_active) {                             /* dead-zone finder ramp */
        uint64_t steps = t_ns > e->calib_start ? (t_ns - e->calib_start) / KBM_CALIB_STEP_NS : 0;
        if (steps > KBM_CALIB_MAX) { e->calib_active = 0; e->calib_result = -3; steps = 0; }
        e->calib_value = (int)steps;
        o->rx = (uint8_t)(128 + e->calib_value);
        o->ry = 128;
        return;
    }

    long sens_pct = (long)clampi(e->map.sens, 1, 50) * 100;
    /* v21 ADS only from the physical RMB in an aim context, never from
     * any L2 (T talk, S brake in a car, macros). */
    if (e->down[KBM_KEY_MOUSE2] && !e->suppress[KBM_KEY_MOUSE2] &&
        (tab[KBM_KEY_MOUSE2] & KBM_BTN_L2))
        sens_pct = sens_pct * clampi(e->map.ads_pct, 10, 400) / 100;
    else if (e->layer == KBM_LAYER_VEHICLE || e->layer == KBM_LAYER_MOTO ||
             e->layer == KBM_LAYER_BIKE || e->layer == KBM_LAYER_AIR ||
             e->layer == KBM_LAYER_PASSENGER || e->layer == KBM_LAYER_BOAT)
        /* v27: vehicle preference in the analog fallback too, once.
         * No game zoom exists on this path, so nothing stacks. */
        sens_pct = sens_pct * clampi(e->map.vehicle_pct ? e->map.vehicle_pct : 100, 10, 400) / 100;
    int dz = clampi(e->map.deadzone, 0, 90);
    /* Keep milli-stick precision through Y scaling and radial shaping.
     * Truncating X/Y to whole stick units first made slow diagonal mouse
     * movement stair-step and lose the smaller axis. */
    /* v21 analog fallback saturation is explicit and configurable:
     * at sens 16 the stick reaches full deflection at analog_sat_cps
     * counts/s (default 3000, ~9.5 cm/s at 800 DPI) instead of the old
     * ~500 counts/s wall. Higher sens saturates proportionally sooner.
     * This is still velocity-based analog, never 1:1. */
    long sat_cps = clampi(e->map.analog_sat_cps ? e->map.analog_sat_cps : 3000, 500, 12000);
    long stx = vx * 127000 / sat_cps * sens_pct / 1600;
    long sty = vy * 127000 / sat_cps * sens_pct / 1600 * clampi(e->map.yratio, 25, 400) / 100;
    int rx_milli, ry_milli;
    shape_stick_milli(stx, sty, dz, clampi(e->map.curve, 0, 100), &rx_milli, &ry_milli);
    if (e->map.invert_y) ry_milli = -ry_milli;
    /* Fractional vector carry: a desired 0.4 stick unit is not discarded
     * every frame; it accumulates until it can move the integer DualSense
     * stick, preserving the smaller axis of a shallow diagonal over time. */
    int rx, ry;
    emit_stick_carry(rx_milli, ry_milli, &e->stick_carry_x_milli,
                     &e->stick_carry_y_milli, &rx, &ry);
    o->rx = (uint8_t)(128 + rx);
    o->ry = (uint8_t)(128 + ry);
    if (macro_rx || macro_ry) {   /* number-key wheel slot points the stick */
        o->rx = (uint8_t)(128 + macro_rx);
        o->ry = (uint8_t)(128 + macro_ry);
    } else if (macro_center) { o->rx = 128; o->ry = 128; }
}

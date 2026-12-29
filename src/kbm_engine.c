/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_engine.h"
#include "kbm_keys.h"
#include <string.h>

static int clampi(int n, int lo, int hi) { return n < lo ? lo : (n > hi ? hi : n); }

void kbm_mapping_defaults(KbmMapping *m) {
    memset(m, 0, sizeof(*m));
    m->sens = 8;
    m->raw_sens = 8;
    m->mouse_dpi = 800;
    m->yratio = 100;
    m->smooth_ms = 16;
    m->deadzone = 0;    /* v0.6 had none and felt right in RE2R */
    m->invert_y = 0;
    m->wheel_ms = 80;
    m->ads_pct = 100;
    m->pointer_sens = 10;
    m->anti_jitter = 0;
    m->y_stabilize = 0;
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
    default:                return e->map.out;
    }
}

static int next_mode(const KbmEngine *e) {
    static const int order[4] = {KBM_LAYER_FOOT, KBM_LAYER_VEHICLE, KBM_LAYER_BIKE, KBM_LAYER_AIR};
    int i = 0;
    while (i < 4 && order[i] != e->layer) ++i;
    for (int k = 1; k <= 4; ++k) {
        int l = order[(i + k) % 4];
        if (l == KBM_LAYER_FOOT || (e->map.layers & KBM_LAYER_BIT(l))) return l;
    }
    return KBM_LAYER_FOOT;
}

static void macro_trigger(KbmEngine *e, int kind, int slot, uint32_t button, uint8_t code) {
    if (e->menu_mode) return;
    if (kind == 6 && e->macro_kind && e->macro_kind != 5) e->macro_kind = 0;
    if (!e->macro_kind) {
        e->macro_kind = kind; e->macro_slot = slot; e->macro_button = button;
        e->macro_code = code; e->macro_start_ns = 0;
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
    }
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
        if (e->auto_layer) {
            /* B is point/gesture on foot, mode-cycle in vehicles; when
             * the game says in-vehicle but layer is foot (wheelchair),
             * B must still cycle back to vehicle. */
            if (((m & KBM_OUT_MODE_CYCLE) ||
                 (e->map.has_layers && (e->map.out_veh[code] & KBM_OUT_MODE_CYCLE))) && e->in_vehicle)
                kbm_set_layer_reason(e, next_mode(e), "manual_b_in_vehicle");
        } else if (m & KBM_OUT_MODE_TOGGLE)
            kbm_set_layer_reason(e, e->layer == KBM_LAYER_FOOT ? KBM_LAYER_VEHICLE : KBM_LAYER_FOOT,
                                 "manual_f_no_detection");
        else if (m & KBM_OUT_MODE_CYCLE)
            kbm_set_layer_reason(e, next_mode(e), "manual_b_no_detection");
    }
    if (!was && !e->pointer_mode && !e->map.mouse_dpad) {
        uint64_t m = layer_table(e)[code];
        if (m & KBM_OUT_WEAPON_PREV) macro_trigger(e, 1, 0, 0, code);
        if (m & KBM_OUT_WEAPON_NEXT) macro_trigger(e, 2, 0, 0, code);
        for (int i = 0; i < 8; ++i)
            if (m & (KBM_OUT_SLOT_1 << i)) macro_trigger(e, 3, i + 1, 0, code);
        if (m & KBM_OUT_HOLD_SOCIAL) macro_trigger(e, 5, 0, KBM_BTN_L2, code);
        else if (m & KBM_OUT_HOLD_TOUCHPAD) macro_trigger(e, 4, 0, KBM_BTN_TOUCH, code);
        else if (m & KBM_OUT_HOLD_DPAD_LEFT) macro_trigger(e, 4, 0, KBM_BTN_LEFT, code);
        else if (m & KBM_OUT_HOLD_DPAD_DOWN) macro_trigger(e, 4, 0, KBM_BTN_DOWN, code);
        else if (m & KBM_OUT_HOLD_L1_R1) macro_trigger(e, 4, 0, KBM_BTN_L1|KBM_BTN_R1, code);
        else if (m & KBM_OUT_CAMERA_MACRO) macro_trigger(e, 7, 0, KBM_BTN_DOWN|KBM_BTN_SQUARE, code);
        else if (m & KBM_OUT_PULSE_L1) macro_trigger(e, 6, 0, KBM_BTN_L1, code);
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

void kbm_set_layer_reason(KbmEngine *e, int layer, const char *reason) {
    int ok = e->map.has_layers && layer != KBM_LAYER_FOOT && layer != KBM_LAYER_BOTH &&
             layer >= 0 && layer <= KBM_LAYER_AIR && (e->map.layers & KBM_LAYER_BIT(layer));
    int want = ok ? layer : KBM_LAYER_FOOT;
    if (want != e->layer) { ++e->layer_seq; e->macro_kind = 0; e->macro_queue = 0; e->pending_kind = 0; }
    e->layer = want;
    e->layer_reason = reason ? reason : "unknown";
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
    for (int b = 0; b < 5; ++b) if (e->down[KBM_KEY_MOUSE1 + b]) return 0;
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
    for (int c = 0x04; c <= 0xE7; ++c) if (now[c] != e->down[c]) press_edge(e, (uint8_t)c, now[c]);
    return 1;
}

int kbm_mouse(KbmEngine *e, int owner, const uint8_t *r, size_t n, uint64_t t_ns) {
    if (!r || n < 3 || owner < 0) return 0;
    if (e->mouse_owner >= 0 && e->mouse_owner != owner) {
        int any = (r[0] & 0x1f) || r[1] || r[2] || (n >= 4 && r[3]);
        if (!any || !mouse_idle(e)) return 0;             /* idle report, or a button held on the other mouse */
    }
    e->mouse_owner = owner;
    for (int b = 0; b < 5; ++b) {
        int d = (r[0] >> b) & 1;
        if (d != e->down[KBM_KEY_MOUSE1 + b]) press_edge(e, (uint8_t)(KBM_KEY_MOUSE1 + b), d);
    }
    int dx = (int8_t)r[1], dy = (int8_t)r[2];
    if ((dx || dy) && e->map.mouse_dpad && !e->pointer_mode) {
        e->dpad_ax += dx; e->dpad_ay += dy;
        e->dpad_last_move = t_ns;
    }
    {
        int fx_milli, fy_milli;
        if (e->pointer_mode || e->map.mouse_dpad) {
            fx_milli = dx * 1000; fy_milli = dy * 1000; /* cursor/menu: raw */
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
    if (n >= 4 && r[3]) {
        uint64_t until = t_ns + (uint64_t)e->map.wheel_ms * 1000000ull;
        int8_t w = (int8_t)r[3];
        if (w > 0) { e->wheel_down_until = 0; e->wheel_up_until = until; e->wheel_steps_up += w; if (e->wheel_steps_up > 8) e->wheel_steps_up = 8; }
        else { e->wheel_up_until = 0; e->wheel_down_until = until; e->wheel_steps_down += -w; if (e->wheel_steps_down > 8) e->wheel_steps_down = 8; }
        if (e->capture_armed) {   /* wheel can be captured too */
            e->capture_armed = 0;
            e->captured = w > 0 ? KBM_KEY_WHEEL_UP : KBM_KEY_WHEEL_DOWN;
            if (w > 0) { e->wheel_up_until = 0; e->wheel_steps_up = 0; }
            else { e->wheel_down_until = 0; e->wheel_steps_down = 0; }
        }
    }
    return 1;
}

void kbm_disconnect(KbmEngine *e, int owner) {
    if (e->keyboard_owner == owner) {
        e->keyboard_owner = -1;
        for (int c = 0x04; c <= 0xE7; ++c) { e->down[c] = 0; e->suppress[c] = 0; }
    }
    if (e->mouse_owner == owner) {
        e->mouse_owner = -1;
        for (int c = KBM_KEY_MOUSE1; c <= KBM_KEY_MOUSE5; ++c) { e->down[c] = 0; e->suppress[c] = 0; }
        e->ring_n = 0;
        e->wheel_up_until = e->wheel_down_until = 0; e->wheel_steps_up = e->wheel_steps_down = 0; e->zoom_queue = 0;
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
    kbm_reset_motion(e);
}

void kbm_reset_motion(KbmEngine *e) {
    e->dpad_ax = e->dpad_ay = 0;
    e->dpad_mask = 0; e->dpad_until = e->dpad_next = 0;
    e->ring_n = 0;
    e->stick_carry_x_milli = e->stick_carry_y_milli = 0;
    e->pointer_carry_x_milli = e->pointer_carry_y_milli = 0;
    e->jitter.held_x_milli = e->jitter.held_y_milli = 0;
    e->jitter.stab_held_y_milli = 0;
    e->jitter.prev_x_milli = e->jitter.prev_y_milli = 0;
    e->jitter.prev_sign_x = e->jitter.prev_sign_y = 0;
    e->jitter.last_move_ns = e->jitter.last_y_ns = 0;
    e->wheel_up_until = e->wheel_down_until = 0;
    e->macro_kind = 0; e->macro_start_ns = 0; e->macro_queue = 0;
    e->pending_kind = 0; e->wheel_steps_up = e->wheel_steps_down = 0;
    e->wheel_seen_up_until = e->wheel_seen_down_until = 0;
}

int kbm_is_down(const KbmEngine *e, uint8_t code) { return e->down[code] && !e->suppress[code]; }
void kbm_capture_arm(KbmEngine *e) { e->capture_armed = 1; e->captured = -1; }
void kbm_capture_cancel(KbmEngine *e) { e->capture_armed = 0; }

/* stick units (-127..127) from a velocity in counts/ms.
 * sens_pct = sensitivity * 100 (so ADS multipliers keep precision). */
static long isqrt(long v) {
    long r = 0, b = 1L << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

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
    long m = mag > 127000 ? 127000 : mag;
    long xn = m * 1024 / 127000;
    if (curve) xn += (isqrt(xn * 1024) - xn) * curve / 100;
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

static int is_mouse_code(int c) { return c >= KBM_KEY_MOUSE1 && c <= KBM_KEY_WHEEL_DOWN; }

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
    for (int c = 0; c < 256; ++c) {
        if (!e->down[c] || e->suppress[c]) continue;
        if (ptr && is_mouse_code(c)) continue;   /* pointer mode owns the mouse */
        mask |= tab[c];
    }
    /* v18 run: GTA run/sprint may need Cross held or mashed, and L3
     * alone did not run for Miguel.  Holding Shift (RUN_PULSE) while a
     * movement direction is held pulses Cross 90 ms on / 90 ms off on
     * top of L3; stationary Shift never jumps, releasing Shift or the
     * direction stops the pulses immediately.  Stamina stays the
     * game's business. */
    /* v20: Shift = L3 click hypothesis, no Cross jump/vault. */
    if (!ptr && (mask & KBM_OUT_RUN_PULSE)) {
        if (!e->run_pulse_until) e->run_pulse_until = t_ns + 100000000ull;
        if (t_ns > e->run_pulse_until) mask &= ~KBM_BTN_L3;
    } else e->run_pulse_until = 0;
    if (!ptr && e->layer != KBM_LAYER_FOOT && e->down[KBM_KEY_MOUSE1] && e->down[KBM_KEY_MOUSE2])
        mask |= KBM_BTN_L1; /* drive-by hold */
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
        if (e->menu_mode) {
            /* Map/pause: scroll zooms the map / navigates (D-pad),
             * never weapon macros. */
            if (e->wheel_up_until > t_ns) mask |= KBM_BTN_UP;
            if (e->wheel_down_until > t_ns) mask |= KBM_BTN_DOWN;
            e->wheel_steps_up = e->wheel_steps_down = 0;
            e->macro_kind = 0; e->macro_queue = 0; e->pending_kind = 0;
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
        }
        if (e->map.mouse_dpad) mask |= mouse_dpad_step(e, t_ns);
        /* Every notch counts (delta>1 queues that many steps); direction and
         * kind follow the profile output, so remapped wheel/slot/hold works. */
        if (!e->map.mouse_dpad && !e->menu_mode && !aiming) {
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
    if (!e->macro_kind && e->pending_kind && !e->menu_mode) {
        e->macro_kind = e->pending_kind; e->macro_slot = e->pending_slot;
        e->macro_button = e->pending_button; e->macro_code = e->pending_code;
        e->macro_start_ns = 0; e->pending_kind = 0;
    }
    if (!e->macro_kind && e->macro_queue && !e->menu_mode) {
        e->macro_kind = e->macro_queue > 0 ? 2 : 1;
        e->macro_queue += e->macro_queue > 0 ? -1 : 1;
        e->macro_start_ns = 0;
    }
    if (e->macro_kind && !ptr && !e->map.mouse_dpad && !e->menu_mode) {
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
            int experimental = e->macro_code == 0x0c || e->macro_code == 0x1c || e->macro_code == 0x18;
            if (experimental && age_ms < 300) {
                if (e->macro_code && e->down[e->macro_code]) macro_active = 1;
                else e->macro_kind = 0;
            }
            else if (age_ms < 650 || (e->macro_code && e->down[e->macro_code])) {
                mask |= e->macro_button; macro_active = 1;
            } else e->macro_kind = 0;
        } else if (e->macro_kind == 5) {
            /* v20 E pickup invariant (Miguel: rifle prompt was L1 and
             * E did nothing; other prompts are Triangle/X): tap E
             * pulses L1+Cross with Triangle for 160 ms so one logical
             * interact key covers L1/Triangle/X prompts.  WASD stays
             * left-stick throughout.  Holding E past 650 ms becomes
             * touchpad Talk only, primaries dropped. */
            if (age_ms < 70 || (age_ms >= 140 && age_ms < 650)) mask &= ~KBM_BTN_TRIANGLE;
            if (age_ms < 70) mask |= KBM_BTN_L1;
            else if (age_ms < 140) mask |= KBM_BTN_TRIANGLE;
            else if (age_ms < 210) mask |= KBM_BTN_CROSS;
            if (e->macro_code && e->down[e->macro_code]) {
                if (age_ms >= 650) {
                    uint64_t primary = tab[e->macro_code] &
                        (KBM_BTN_TRIANGLE | KBM_BTN_CROSS | KBM_BTN_L1);
                    for (int c = 0; c < 256; ++c)
                        if (c != e->macro_code && e->down[c] && !e->suppress[c])
                            primary &= ~tab[c];
                    mask &= ~primary;
                    mask |= e->macro_button;
                }
                macro_active = 1;
            } else if (age_ms >= 210) e->macro_kind = 0;
            else macro_active = 1;
        } else if (e->macro_kind == 6) {
            if (age_ms < 80) { mask |= e->macro_button; macro_active = 1; } else e->macro_kind = 0;
        } else if (e->macro_kind == 7) {
            if (age_ms < 300) {
                if (e->macro_code && e->down[e->macro_code]) macro_active = 1;
                else e->macro_kind = 0;
            } else if (age_ms < 650) { mask |= KBM_BTN_DOWN; if (age_ms >= 380 && age_ms < 460) mask |= KBM_BTN_SQUARE; macro_active = 1; }
            else e->macro_kind = 0;
        } else e->macro_kind = 0;
    }
    (void)macro_active;

    o->buttons = (uint32_t)(mask & 0xffffffffu);
    if (o->buttons & KBM_BTN_L2) o->l2 = 255;
    if (o->buttons & KBM_BTN_R2) o->r2 = 255;

    int up = (mask & KBM_OUT_LS_UP) != 0, dn = (mask & KBM_OUT_LS_DOWN) != 0;
    int lf = (mask & KBM_OUT_LS_LEFT) != 0, rt = (mask & KBM_OUT_LS_RIGHT) != 0;
    int x = rt - lf, y = dn - up;
    int amp = (x && y) ? 90 : 127; /* normalise diagonals */
    o->lx = (uint8_t)(128 + amp * x);
    o->ly = (uint8_t)(128 + amp * y);

    /* Mouse velocity over a floored boxcar window (v17).  smooth_ms=12
     * at 125 Hz held only 1-2 reports, so a slow Bresenham diagonal
     * (1,0)/(0,1) alternated cardinal<->diagonal every frame -- "no
     * meio-termo entre X e Y".  Flooring the window at 24 ms (2x the
     * configured smoothing, cap 48) always holds several reports, so
     * both components of a diagonal are present in every frame and the
     * vector angle is continuous.  Normalizing by the window keeps
     * constant-rate velocity (and feel) unchanged; raw aim bypasses
     * this path entirely. */
    int win = clampi(e->map.smooth_ms, 4, 60);
    int W = win * 2 < 24 ? 24 : win * 2 > 48 ? 48 : win * 2;
    uint64_t win_ns = (uint64_t)W * 1000000ull;
    long sx = 0, sy = 0;
    for (unsigned k = 0; k < e->ring_n; ++k) {
        unsigned i = (e->ring_head + KBM_MOUSE_RING - 1 - k) % KBM_MOUSE_RING;
        if (e->ring[i].t + win_ns <= t_ns) break;      /* older than window */
        if (e->ring[i].t > t_ns) continue;
        sx += e->ring[i].dx_milli; sy += e->ring[i].dy_milli;
    }
    long vx = sx / W, vy = sy / W;   /* milli-counts in window -> counts/ms * 1000 */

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
    if (o->buttons & KBM_BTN_L2)                       /* aiming (ADS) */
        sens_pct = sens_pct * clampi(e->map.ads_pct, 25, 400) / 100;
    int dz = clampi(e->map.deadzone, 0, 90);
    /* Keep milli-stick precision through Y scaling and radial shaping.
     * Truncating X/Y to whole stick units first made slow diagonal mouse
     * movement stair-step and lose the smaller axis. */
    long stx = vx * sens_pct * 16 / 100;
    long sty = vy * sens_pct * 16 / 100 * clampi(e->map.yratio, 25, 400) / 100;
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

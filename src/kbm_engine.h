/* SPDX-License-Identifier: GPL-3.0-or-later
 * PS5 Control Hub — configurable keyboard/mouse -> DualSense mapping core.
 * Pure C, no PS5 dependencies (host-tested).
 *
 * Mouse -> right stick is VELOCITY based: counts per millisecond measured over
 * a fixed time window (smooth_ms). The stick value therefore does not depend
 * on how often frames are built (60/120/250 Hz) nor on the game's frame rate.
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "kbm_luna.h"

/* ScePad button bits (low 32 bits of an output mask). */
#define KBM_BTN_L3       0x00000002u
#define KBM_BTN_R3       0x00000004u
#define KBM_BTN_OPTIONS  0x00000008u
#define KBM_BTN_UP       0x00000010u
#define KBM_BTN_RIGHT    0x00000020u
#define KBM_BTN_DOWN     0x00000040u
#define KBM_BTN_LEFT     0x00000080u
#define KBM_BTN_L2       0x00000100u
#define KBM_BTN_R2       0x00000200u
#define KBM_BTN_L1       0x00000400u
#define KBM_BTN_R1       0x00000800u
#define KBM_BTN_TRIANGLE 0x00001000u
#define KBM_BTN_CIRCLE   0x00002000u
#define KBM_BTN_CROSS    0x00004000u
#define KBM_BTN_SQUARE   0x00008000u
#define KBM_BTN_TOUCH    0x00100000u
#define KBM_BTN_CREATE   0x00000001u   /* DualSense Create (Share) */
#define KBM_BTN_PS       0x00010000u   /* Ghostcontrol: PS/home button via VDI */
/* Left-stick directions live above bit 32 of the output mask. */
#define KBM_OUT_LS_UP    (1ull << 32)
#define KBM_OUT_LS_DOWN  (1ull << 33)
#define KBM_OUT_LS_LEFT  (1ull << 34)
#define KBM_OUT_LS_RIGHT (1ull << 35)
/* On key press: on foot <-> car (MODE_TOGGLE), or next mode in the cycle
 * foot -> car -> moto -> passenger -> bicycle -> aircraft -> foot
 * (MODE_CYCLE, skips modes the profile lacks). */
#define KBM_OUT_MODE_TOGGLE (1ull << 36)
#define KBM_OUT_MODE_CYCLE  (1ull << 37)
/* v16 timed macros (engine sequences, not DualSense buttons): weapon-wheel
 * previous/next pulses and number-key wheel slots.  A scroll notch opens the
 * wheel briefly (L1), taps D-pad left/right and releases L1 to equip; with
 * Tab already held it only taps the D-pad inside the open wheel.  Slot macros
 * hold L1 and point the right stick at a wheel position.  Hold macros keep a
 * button down long enough for hold-menus (interaction/trunk, radio off). */
#define KBM_OUT_WEAPON_PREV (1ull << 38)
#define KBM_OUT_WEAPON_NEXT (1ull << 39)
#define KBM_OUT_SLOT_1      (1ull << 40)
#define KBM_OUT_SLOT_2      (1ull << 41)
#define KBM_OUT_SLOT_3      (1ull << 42)
#define KBM_OUT_SLOT_4      (1ull << 43)
#define KBM_OUT_SLOT_5      (1ull << 44)
#define KBM_OUT_SLOT_6      (1ull << 45)
#define KBM_OUT_SLOT_7      (1ull << 46)
#define KBM_OUT_SLOT_8      (1ull << 47)
#define KBM_OUT_HOLD_TOUCHPAD (1ull << 48)
#define KBM_OUT_HOLD_DPAD_LEFT (1ull << 49)
#define KBM_OUT_HOLD_SOCIAL  (1ull << 50)  /* hold key >650ms: touchpad social alias */
#define KBM_OUT_RUN_PULSE    (1ull << 51)
#define KBM_OUT_HOLD_DPAD_DOWN (1ull << 52)
#define KBM_OUT_HOLD_L1_R1   (1ull << 53)
#define KBM_OUT_CAMERA_MACRO (1ull << 54)
#define KBM_OUT_PULSE_L1     (1ull << 55)  /* legacy v20: ignored in v21 (guarded/sheathed weapon in vehicles) */
#define KBM_OUT_HOLD_DPAD_RIGHT (1ull << 56) /* send only after ~350 ms held (partner/detonate) */
#define KBM_OUT_HOLD_DPAD_UP    (1ull << 57) /* send only after ~350 ms held (vehicle talk) */
#define KBM_OUT_HOLD_CHAR_SWITCH (1ull << 58) /* v32 Alt: tap=Circle dodge, hold>=350ms D-pad right+R1 character switch */
#define KBM_OUT_HOLD_DPAD_DOWN_TAP (1ull << 59) /* v40 Z: tap=D-pad down objective, hold>=350ms D-pad down quick navigation */
#define KBM_OUT_TAP_SCAN_HOLD_SUBOPTIONS (1ull << 60) /* v40 Y: tap=D-pad up+R1 Waink scan, hold>=350ms D-pad down sub-options */
#define KBM_OUT_TAP_THROW_HOLD_INSPECT (1ull << 61) /* v40 Mouse3: tap=R3 throw path, hold>=350ms L2+R3 inspect */
#define KBM_OUT_MACRO_MASK  (KBM_OUT_WEAPON_PREV | KBM_OUT_WEAPON_NEXT | \
                             KBM_OUT_SLOT_1 | KBM_OUT_SLOT_2 | KBM_OUT_SLOT_3 | KBM_OUT_SLOT_4 | \
                             KBM_OUT_SLOT_5 | KBM_OUT_SLOT_6 | KBM_OUT_SLOT_7 | KBM_OUT_SLOT_8 | \
                             KBM_OUT_HOLD_TOUCHPAD | KBM_OUT_HOLD_DPAD_LEFT | KBM_OUT_HOLD_SOCIAL | KBM_OUT_RUN_PULSE | KBM_OUT_HOLD_DPAD_DOWN | KBM_OUT_HOLD_L1_R1 | KBM_OUT_CAMERA_MACRO | KBM_OUT_PULSE_L1 | KBM_OUT_HOLD_DPAD_RIGHT | KBM_OUT_HOLD_DPAD_UP | KBM_OUT_HOLD_CHAR_SWITCH | KBM_OUT_HOLD_DPAD_DOWN_TAP | KBM_OUT_TAP_SCAN_HOLD_SUBOPTIONS | KBM_OUT_TAP_THROW_HOLD_INSPECT)

/* Key layers: a profile may bind a key differently on foot and in a vehicle. */
#define KBM_LAYER_FOOT    0
#define KBM_LAYER_VEHICLE 1   /* car (and anything driven like one) */
#define KBM_LAYER_BOTH    2   /* action layer only: applies in every mode */
#define KBM_LAYER_BIKE    3   /* bicycles (PT-BR: bicicleta; never "moto") */
#define KBM_LAYER_AIR     4   /* planes and helicopters */
#define KBM_LAYER_MOTO    5   /* v22 motorbike: vehicle base + lean (Shift/Ctrl) */
#define KBM_LAYER_PASSENGER 6 /* v22 passenger: WASD never R2/L2, LMB=R1 drive-by */
#define KBM_LAYER_SWIM    7   /* v32 swimming/diving: WASD=left stick, never triggers */
#define KBM_LAYER_PARACHUTE 8 /* v32 parachute: A/D steer, Space deploy, F cut away */
#define KBM_LAYER_BOAT    9   /* v32 boat: vehicle base, Space is NOT handbrake */
#define KBM_LAYER_MAP     10  /* v32 map: WASD/arrows=D-pad, scroll zoom, no triggers/macros */
#define KBM_LAYER_MAX     KBM_LAYER_MAP
/* v32 chord modifiers (profile pc syntax "CTRL+TAB" / "SHIFT+TAB") */
#define KBM_MOD_NONE  0
#define KBM_MOD_CTRL  1
#define KBM_MOD_SHIFT 2
#define KBM_LAYER_BIT(l)  (1u << (l))

#define KBM_MOUSE_RING 64

typedef struct {
    uint32_t buttons;
    uint8_t lx, ly, rx, ry, l2, r2;
} KbmFrame;

typedef struct {
    uint64_t out[256];   /* input code -> output mask (on foot / only layer) */
    uint64_t out_veh[256]; /* same, car layer (used when has_layers) */
    uint64_t out_bike[256], out_air[256];
    uint64_t out_moto[256];      /* v22: vehicle table overridden by moto actions */
    uint64_t out_passenger[256]; /* v22: both table overridden by passenger actions */
    uint64_t out_swim[256];      /* v32: both base overridden by swim actions */
    uint64_t out_parachute[256]; /* v32: both base overridden by parachute actions */
    uint64_t out_boat[256];      /* v32: vehicle base overridden by boat actions */
    uint64_t out_map[256];       /* v32: both base overridden by map actions */
    /* v32 chords: modifier+key output, with the layer bitmask it applies
     * in (KBM_LAYER_BIT, BOTH bit = every layer). A live chord suppresses
     * the plain key output and the modifier's own output. */
    uint64_t chord_ctrl[256], chord_shift[256];
    uint16_t chord_ctrl_layers[256], chord_shift_layers[256];
    int has_layers;      /* profile defines vehicle actions */
    unsigned layers;     /* KBM_LAYER_BIT() of the vehicle modes it defines */
    int mouse_dpad; int ads_scroll_zoom; int end_manual_only; /* GTA VI v21: END manual, F/B never switch */      /* menus: mouse movement -> D-pad steps (pointer_sens = speed), no camera */
    int sens;            /* 1..50 analog-stick sensitivity */
    int raw_sens;        /* legacy 1..50 GTA VI 1:1 raw-aim sensitivity */
    int raw_cm360_x10;   /* v21: cm/360 x10 for raw aim (285 = 28.5 cm) */
    int shift_mode;      /* v21: 0 hold L3, 1 click L3, 2 double-click L3 */
    int analog_sat_cps;  /* v21: analog fallback saturation, counts/s at sens 16 */
    int mouse_dpi;       /* DPI informed by the user, 100..32000 */
    int yratio;          /* 25..400 % of X sensitivity */
    int smooth_ms;       /* 4..60 velocity window */
    int deadzone;        /* 0..90 game's right-stick dead zone to jump over (radial) */
    int curve;           /* 0..100 boost for small movements (0 = linear) */
    int invert_y;
    int wheel_ms;        /* how long a wheel notch "holds" its output */
    int ads_pct;         /* v27: 10..400 % user preference while aiming; zoom itself comes from the game (kbm_v27), never stacked */
    int scope_pct;       /* v27: 10..400 % user preference in deep zoom (scope), default 100 */
    int vehicle_pct;     /* v27: 10..400 % user preference for vehicle look-around, default 100 */
    int pointer_sens;    /* 1..50 cursor speed in pointer mode */
    int anti_jitter;     /* 0 off, 1 light, 2 strong (oscillation filter) */
    int y_stabilize;     /* 0..100 tiny-Y reduction while X dominates */
    int mouse_bias_x_milli, mouse_bias_y_milli;
    int mouse_noise_milli;
    int pedal_accel_ms;  /* v22 GTA: W -> R2 ramp 75->255 in this many ms; 0 = instant */
    int pedal_brake_ms;  /* v22 GTA: S -> L2 ramp 90->255 in this many ms; 0 = instant */
    int aim_toggle;      /* v87: 1 = RMB press toggles foot aim (L2 latch); 0 = hold, v86 identity */
    int sprint_toggle;   /* v88: 1 = Shift press toggles foot running (L3/RUN_PULSE latch); 0 = hold, v87 identity */
    int walk_toggle;     /* v89: 1 = W press toggles foot forward (LS_UP latch); 0 = hold, v88 identity */
    int crouch_toggle;   /* v90: 1 = Ctrl press toggles foot crouch (Circle latch); 0 = hold, v89 identity */
    int weapon_wheel_toggle; /* v91: 1 = Tab press toggles weapon wheel (L1 latch); 0 = hold, v90 identity */
    int cruise_toggle;   /* v92: 1 = W press toggles driver throttle (R2 latch, car/moto/boat); 0 = hold, v91 identity */
    int brake_toggle;    /* v94: 1 = S press toggles driver brake/reverse (L2 latch, car/moto/boat); 0 = hold, v93 identity */
} KbmMapping;

typedef struct {
    KbmMapping map;
    uint8_t down[256];       /* raw state of every input code */
    uint8_t suppress[256];   /* ignore until released (used after capture) */
    int keyboard_owner, mouse_owner;
    int consumer_owner;  /* v42: worker owning MEDIA_* codes 0xE8..0xEF */
    struct { uint64_t t; int32_t dx_milli, dy_milli; } ring[KBM_MOUSE_RING];
    unsigned ring_n, ring_head;
    uint64_t wheel_up_until, wheel_down_until;
    uint64_t wheel_left_until, wheel_right_until; /* v30 hwheel (AC Pan) */
    /* capture: next NEW key/mouse-button press is reported instead of mapped */
    /* pointer mode (PS5 browser): mouse -> left stick cursor, LMB = cross,
     * RMB = circle, wheel -> right stick scroll. Keyboard mapping unchanged. */
    int pointer_mode;
    int layer;               /* KBM_LAYER_FOOT / KBM_LAYER_VEHICLE */
    const char *layer_reason; /* why layer last changed (diagnostic code) */
    unsigned layer_seq;      /* increments on every layer change */
    int auto_layer;          /* 1 = the game tells on foot / vehicle (GTA VI): the in/out key doesn't switch,
                              * the vehicle-mode key only cycles modes while in a vehicle */
    int manual_layer_active; /* v21: END/web explicitly put a vehicle layer on (only WASD-trigger exception) */
    int in_vehicle;          /* auto_layer: the game says the player sits in something. The mode key then
                              * cycles car -> bike -> aircraft -> on foot (a wheelchair, issue #2) -> car */
    /* mouse_dpad: accumulated counts and the current D-pad step */
    int32_t dpad_ax, dpad_ay;
    uint64_t dpad_last_move, dpad_until, dpad_next;
    uint32_t dpad_mask;
    /* dead-zone finder: right stick ramps up slowly; the player clicks when the
     * camera starts to move. calib_result: -1 running/none, >=0 measured value,
     * -2 cancelled (Esc), -3 nothing pressed before the end of the ramp. */
    int calib_active, calib_result, calib_value;
    unsigned ps_presses;     /* new presses of a key mapped to the PS button (not in pointer mode) */
    uint64_t calib_start;
    int32_t stick_carry_x_milli, stick_carry_y_milli; /* fractional stick carry */
    int32_t pointer_carry_x_milli, pointer_carry_y_milli;
    KbmLunaJitter jitter;
    int jitter_last_x_milli, jitter_last_y_milli;
    int jitter_deadband_milli, jitter_noise_ema_milli;
    unsigned jitter_oscillations;
    uint64_t jitter_last_osc_ns;
    int capture_armed;
    int captured;            /* -1 none, else code */
    /* v16 macro sequence state (weapon wheel / slots / hold menus) */
    int macro_kind;          /* 0 none, 1 weapon prev, 2 weapon next, 3 slot, 4 hold */
    int macro_slot;          /* 1..8 for kind 3 */
    uint32_t macro_button;   /* held button for kind 4 */
    uint64_t macro_start_ns; /* 0 = pending, starts on next frame */
    int macro_queue;         /* queued weapon steps (+next / -prev), capped */
    uint64_t wheel_seen_up_until, wheel_seen_down_until;
    int menu_mode;           /* game map/pause: wheel navigates, no weapon macros */
    uint8_t macro_code;      /* key that started a hold macro (hold follows it) */
    int pending_kind, pending_slot; uint32_t pending_button; uint8_t pending_code;
    int wheel_steps_up, wheel_steps_down; int zoom_queue; uint64_t zoom_next_ns; uint64_t run_start_ns; int run_active; /* notches / shift state */
    int trig_l2_milli, trig_r2_milli; uint64_t trig_last_ns; /* v22 pedal ramp state */
    uint64_t trig_l2_start_ns, trig_r2_start_ns; /* 0 = pedal not held (ramp layers) */
    uint32_t macro_tap_button, pending_tap_button; /* v32 tap-vs-hold: button pulsed on a short tap */
    uint32_t tap_button; uint64_t tap_until_ns; /* v32 tap pulse in flight */
    int aim_latched;     /* v87 toggle-aim latch (foot only, RMB maps to L2) */
    uint64_t aim_latch_presses, aim_latch_resets; /* v87 diagnostics */
    int sprint_latched;  /* v88 toggle-sprint logical run state (foot only) */
    uint64_t sprint_latch_presses, sprint_latch_resets; /* v88 diagnostics */
    uint8_t sprint_press_code; /* v88: Shift code whose press flipped the latch
                                * and is still held (chord revert); 0 = none */
    int sprint_move_active;    /* v88: movement was active last frame (re-pulse) */
    int walk_latched;    /* v89 toggle-walk logical forward state (foot only) */
    uint64_t walk_latch_presses, walk_latch_resets, walk_latch_cancels; /* v89 diagnostics */
    int crouch_latched;  /* v90 toggle-crouch logical crouch state (foot only) */
    uint64_t crouch_latch_presses, crouch_latch_resets, crouch_latch_cancels; /* v90 diagnostics; cancels = chord reverts */
    uint8_t crouch_press_code; /* v90: Ctrl code whose press flipped the latch
                                * and is still held (chord revert); 0 = none */
    int wheel_latched;   /* v91 toggle weapon wheel logical L1 state */
    uint64_t wheel_latch_presses, wheel_latch_resets, wheel_latch_cancels; /* v91 diagnostics; cancels = chord reverts */
    int wheel_press_held; /* v91: Tab press that flipped the latch is still
                           * held (modifier chord revert); 0 = none */
    int cruise_latched;  /* v92 toggle-cruise logical throttle state (driver layers) */
    uint64_t cruise_latch_presses, cruise_latch_resets, cruise_latch_cancels; /* v92 diagnostics; cancels = brake/handbrake */
    int brake_latched;   /* v94 toggle-brake logical brake/reverse state (driver layers) */
    uint64_t brake_latch_presses, brake_latch_resets, brake_latch_cancels; /* v94 diagnostics; cancels = throttle/handbrake */
} KbmEngine;

void kbm_init(KbmEngine *e);
void kbm_mapping_defaults(KbmMapping *m);  /* params only; out[] cleared */
/* Return 1 on accepted report, 0 rejected/other owner. */
int  kbm_keyboard(KbmEngine *e, int owner, const uint8_t *report, size_t n);
/* v41 NKRO: full decoded key set (count may exceed the 6 boot slots).
 * rollover=1 keeps the previous state, exactly like ErrorRollOver. */
int  kbm_keyboard_keys(KbmEngine *e, int owner, uint8_t modifiers,
                       const uint8_t *keys, int count, int rollover);
/* v42 consumer/media key set (virtual codes 0xE8..0xEF only; other
 * codes are ignored). Merges with the keyboard state instead of
 * replacing it: held WASD survives a media report and vice versa.
 * One consumer owner at a time; another device takes over only
 * when it presses a media key while none is held. */
int  kbm_consumer_keys(KbmEngine *e, int owner,
                       const uint8_t *keys, int count);
int  kbm_mouse(KbmEngine *e, int owner, const uint8_t *report, size_t n, uint64_t t_ns);
/* v21 int32 mouse path: no int8 truncation/carry before engine or raw aim. */
int  kbm_mouse_i32(KbmEngine *e, int owner, uint8_t buttons, int32_t dx, int32_t dy, int32_t wheel, uint64_t t_ns);
/* v26 one-owner mouse: suppress_motion=1 processes buttons/wheel but
 * keeps dx/dy out of the analog ring and dpad accumulator (raw aim
 * owns the motion; nothing is left to replay on a fall). */
int  kbm_mouse_i32_ex(KbmEngine *e, int owner, uint8_t buttons, int32_t dx, int32_t dy, int32_t wheel, uint64_t t_ns, int suppress_motion);
/* v30: horizontal wheel (AC Pan) as bindable WHEEL_LEFT/RIGHT pulses. */
void kbm_mouse_hwheel(KbmEngine *e, int owner, int32_t hwheel, uint64_t t_ns);
/* v26: clear only the analog mouse ring + stick carry (macros, wheel
 * and held keys survive). Called on raw acquire/fall and every tick
 * raw owns the mouse, so the ring is always clean under raw. */
void kbm_clear_mouse_ring(KbmEngine *e);
void kbm_disconnect(KbmEngine *e, int owner);
void kbm_release_all(KbmEngine *e); /* anti-stuck: release every key/button/motion */
/* v21 context change: held inputs are suppressed until released and
 * pressed again; all accumulated mouse motion/macros are discarded. */
void kbm_suppress_all(KbmEngine *e);
/* Exit manual vehicle layer: back on foot, held inputs suppressed, mouse discarded. */
void kbm_exit_manual(KbmEngine *e, const char *reason);
/* Cancel weapon-wheel macro + queue (menu/overlay): never resumes later. */
void kbm_cancel_weapon_macro(KbmEngine *e);
void kbm_reset_motion(KbmEngine *e);
void kbm_set_layer(KbmEngine *e, int layer);
/* v32 layer names: foot|car|bike|air|moto|passenger|swim|parachute|boat|map.
 * kbm_layer_from_name also accepts vehicle/bicycle/aircraft/motorbike/
 * passageiro/natacao/paraquedas/barco/mapa and "0".."10"; -1 unknown. */
const char *kbm_layer_name(int layer);
int kbm_layer_from_name(const char *name);
void kbm_set_layer_reason(KbmEngine *e, int layer, const char *reason);
void kbm_calib_start(KbmEngine *e, uint64_t t_ns);
#define KBM_CALIB_STEP_NS   60000000ull   /* one stick unit every 60 ms */
#define KBM_CALIB_MAX       100           /* ramp end (stick units, 127 = full) */
#define KBM_CALIB_REACTION  4             /* ~240 ms reaction time, subtracted */   /* clamps to foot if the mapping has no layers */
void kbm_frame(KbmEngine *e, uint64_t t_ns, KbmFrame *out);
int  kbm_is_down(const KbmEngine *e, uint8_t code);
/* v87 effective aim: the latch when toggle aim is on and eligible
 * (foot, RMB maps to L2), else the physical RMB. ADS sensitivity,
 * scroll zoom and the raw-aim ADS flag follow this, never a
 * released button while aim is latched. */
int  kbm_aim_is_down(const KbmEngine *e);
/* v87 safety clear of the aim latch. suppress_physical=1 also
 * ignores a currently held RMB until it is released (preference
 * change mid-hold must not reinterpret the hold). */
void kbm_aim_toggle_reset(KbmEngine *e, int suppress_physical);
/* v88 effective running: the latch when toggle sprint is on and
 * eligible (foot, Shift maps to plain L3 or L3+RUN_PULSE), else
 * the physical Shift. */
int  kbm_sprint_is_down(const KbmEngine *e);
/* v88 safety clear of the sprint latch. suppress_physical=1 also
 * ignores a currently held Shift until it is released (preference
 * change mid-hold must not reinterpret the hold). */
void kbm_sprint_toggle_reset(KbmEngine *e, int suppress_physical);
/* v89 effective forward: the latch when toggle walk is on and
 * eligible (foot, W maps to plain LS_UP), else physical W. */
int  kbm_walk_is_down(const KbmEngine *e);
/* v89 safety clear of the walk latch. suppress_physical=1 also
 * ignores a currently held W until it is released (preference
 * change mid-hold must not reinterpret the hold). */
void kbm_walk_toggle_reset(KbmEngine *e, int suppress_physical);
/* v90 effective crouch: the latch when toggle crouch is on and
 * eligible (foot, Ctrl maps to plain Circle), else physical Ctrl. */
int  kbm_crouch_is_down(const KbmEngine *e);
/* v90 safety clear of the crouch latch. suppress_physical=1 also
 * ignores a currently held Ctrl until it is released (preference
 * change mid-hold must not reinterpret the hold). */
void kbm_crouch_toggle_reset(KbmEngine *e, int suppress_physical);
/* v91 effective weapon wheel: the latch when toggle wheel is on
 * and eligible (Tab maps to plain L1), else physical Tab. */
int  kbm_weapon_wheel_is_down(const KbmEngine *e);
/* v91 safety clear of the wheel latch. suppress_physical=1 also
 * ignores a currently held Tab until it is released (preference
 * change mid-hold must not reinterpret the hold). */
void kbm_weapon_wheel_toggle_reset(KbmEngine *e, int suppress_physical);
/* v92 effective throttle: the latch when toggle cruise is on
 * and eligible (car/moto/boat, W maps to plain R2 and S to
 * plain L2), else physical W. */
int  kbm_cruise_is_down(const KbmEngine *e);
/* v92 safety clear of the cruise latch. suppress_physical=1
 * also ignores a currently held W until it is released
 * (preference change mid-hold must not reinterpret it). */
void kbm_cruise_toggle_reset(KbmEngine *e, int suppress_physical);
/* v94 effective brake: the latch when toggle brake is on
 * and eligible (car/moto/boat, S maps to plain L2 and W to
 * plain R2), else physical S. */
int  kbm_brake_is_down(const KbmEngine *e);
/* v94 safety clear of the brake latch. suppress_physical=1
 * also ignores a currently held S until it is released
 * (preference change mid-hold must not reinterpret it). */
void kbm_brake_toggle_reset(KbmEngine *e, int suppress_physical);
void kbm_capture_arm(KbmEngine *e);
void kbm_capture_cancel(KbmEngine *e);

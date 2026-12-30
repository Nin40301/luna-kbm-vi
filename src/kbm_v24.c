/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v24.h"
#include <stdio.h>
#include <string.h>

#define A(ctx,id,key,ps,pad,native) {ctx,id,key,ps,pad,native}
static const KbmV24Action ACTIONS[] = {
 /* On foot / aim: PC logic, WASD is movement only. */
 A(KBM_V24_CTX_FOOT,"move_forward","W","left_stick_up","left_stick",1),
 A(KBM_V24_CTX_FOOT,"move_back","S","left_stick_down","left_stick",1),
 A(KBM_V24_CTX_FOOT,"move_left","A","left_stick_left","left_stick",1),
 A(KBM_V24_CTX_FOOT,"move_right","D","left_stick_right","left_stick",1),
 A(KBM_V24_CTX_FOOT,"run","SHIFT","l3","l3+cross_pulse",1),
 A(KBM_V24_CTX_FOOT,"jump","ESPACO","cross","cross",1),
 A(KBM_V24_CTX_FOOT,"crouch","CTRL","circle","circle",1),
 A(KBM_V24_CTX_FOOT,"interact","E","triangle","triangle",1),
 A(KBM_V24_CTX_FOOT,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_FOOT,"talk","T","l2_hold","l2_hold",1),
 A(KBM_V24_CTX_FOOT,"reload","R","square","square",1),
 A(KBM_V24_CTX_FOOT,"melee_threaten","V","square","square",1),
 A(KBM_V24_CTX_FOOT,"aim","RMB","l2","l2",1),
 A(KBM_V24_CTX_FOOT,"fire","LMB","r2","r2",1),
 A(KBM_V24_CTX_FOOT,"cover","Q","r1","r1",1),
 A(KBM_V24_CTX_FOOT,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_FOOT,"weapon_next","SCROLL_UP","dpad_right","wheel_macro",1),
 A(KBM_V24_CTX_FOOT,"weapon_prev","SCROLL_DOWN","dpad_left","wheel_macro",1),
 A(KBM_V24_CTX_FOOT,"map","M","touchpad","touchpad",1),
 A(KBM_V24_CTX_FOOT,"pause","ESC","options","options",1),
 A(KBM_V24_CTX_FOOT,"phone","SETA_CIMA","dpad_up","dpad_up",1),
 A(KBM_V24_CTX_FOOT,"objective","Z","dpad_down","dpad_down",1),
 A(KBM_V24_CTX_FOOT,"shoulder_swap","X","dpad_left","dpad_left",1),
 A(KBM_V24_CTX_FOOT,"partner_explosives","G_SEGURAR","dpad_right_hold","dpad_right_hold",1),
 A(KBM_V24_CTX_FOOT,"focus","CAPS","l3_r3","l3_r3",1),
 A(KBM_V24_CTX_FOOT,"look_back","C","r3","r3",1),
 A(KBM_V24_CTX_FOOT,"dodge","ALT","circle","circle",1),
 A(KBM_V24_CTX_AIM,"aim","RMB","l2","l2",1),
 A(KBM_V24_CTX_AIM,"fire","LMB","r2","r2",1),
 A(KBM_V24_CTX_AIM,"zoom","SCROLL","dpad_up_down","wheel_macro",1),
 A(KBM_V24_CTX_AIM,"reload","R","square","square",1),
 A(KBM_V24_CTX_AIM,"cover","Q","r1","r1",1),
 A(KBM_V24_CTX_AIM,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_WHEEL,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_WHEEL,"weapon_select","MOUSE","right_stick","right_stick",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_1","1","l1","wheel_macro",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_2","2","l1","wheel_macro",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_3","3","l1","wheel_macro",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_4","4","l1","wheel_macro",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_5","5","l1","wheel_macro",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_6","6","l1","wheel_macro",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_7","7","l1","wheel_macro",1),
 A(KBM_V24_CTX_WHEEL,"weapon_slot_8","8","l1","wheel_macro",1),
 /* Car: same PC keys, different pad outputs (parallel actions). */
 A(KBM_V24_CTX_CAR,"accelerate","W","r2","r2_ramp",1),
 A(KBM_V24_CTX_CAR,"brake_reverse","S","l2","l2_ramp",1),
 A(KBM_V24_CTX_CAR,"steer_left","A","left_stick_left","left_stick",1),
 A(KBM_V24_CTX_CAR,"steer_right","D","left_stick_right","left_stick",1),
 A(KBM_V24_CTX_CAR,"handbrake","ESPACO","cross","cross",1),
 A(KBM_V24_CTX_CAR,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_CAR,"horn","E","l3","l3",1),
 A(KBM_V24_CTX_CAR,"headlights","H","circle","circle",1),
 A(KBM_V24_CTX_CAR,"radio_prev","VIRGULA","dpad_left","dpad_left",1),
 A(KBM_V24_CTX_CAR,"radio_next","PONTO","dpad_right","dpad_right",1),
 A(KBM_V24_CTX_CAR,"trunk_suboptions","U_SEGURAR","dpad_left_hold","dpad_left_hold",1),
 A(KBM_V24_CTX_CAR,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_CAR,"driveby_fire","LMB","r1","r1",1),
 A(KBM_V24_CTX_CAR,"map","M","touchpad","touchpad",1),
 /* Moto / bicycle / boat / air / passenger. */
 A(KBM_V24_CTX_MOTO,"accelerate","W","r2","r2_ramp",1),
 A(KBM_V24_CTX_MOTO,"brake_reverse","S","l2","l2_ramp",1),
 A(KBM_V24_CTX_MOTO,"steer_left","A","left_stick_left","left_stick",1),
 A(KBM_V24_CTX_MOTO,"steer_right","D","left_stick_right","left_stick",1),
 A(KBM_V24_CTX_MOTO,"lean_forward","SHIFT","left_stick_up","left_stick",1),
 A(KBM_V24_CTX_MOTO,"lean_back","CTRL","left_stick_down","left_stick",1),
 A(KBM_V24_CTX_MOTO,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_BICYCLE,"pedal","W","r2","r2_ramp",1),
 A(KBM_V24_CTX_BICYCLE,"pedal_hard","SHIFT","l3","l3",1),
 A(KBM_V24_CTX_BICYCLE,"brake","S","l2","l2",1),
 A(KBM_V24_CTX_BICYCLE,"hop","ESPACO","circle","circle",1),
 A(KBM_V24_CTX_BICYCLE,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_BOAT,"accelerate","W","r2","r2_ramp",1),
 A(KBM_V24_CTX_BOAT,"brake_reverse","S","l2","l2_ramp",1),
 A(KBM_V24_CTX_BOAT,"steer_left","A","left_stick_left","left_stick",1),
 A(KBM_V24_CTX_BOAT,"steer_right","D","left_stick_right","left_stick",1),
 A(KBM_V24_CTX_BOAT,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_HELI,"throttle_up","W","r2","r2",1),
 A(KBM_V24_CTX_HELI,"throttle_down","S","l2","l2",1),
 A(KBM_V24_CTX_HELI,"yaw_left","A","square","square",1),
 A(KBM_V24_CTX_HELI,"yaw_right","D","circle","circle",1),
 A(KBM_V24_CTX_HELI,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_PLANE,"throttle_up","W","r2","r2",1),
 A(KBM_V24_CTX_PLANE,"throttle_down","S","l2","l2",1),
 A(KBM_V24_CTX_PLANE,"yaw_left","A","square","square",1),
 A(KBM_V24_CTX_PLANE,"yaw_right","D","circle","circle",1),
 A(KBM_V24_CTX_PLANE,"landing_gear","G","l3","l3",1),
 A(KBM_V24_CTX_PLANE,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_PASSENGER,"vehicle_enter_exit","F","triangle","triangle",1),
 A(KBM_V24_CTX_PASSENGER,"driveby_fire","LMB","r1","r1",1),
 A(KBM_V24_CTX_PASSENGER,"duck","CTRL","circle","circle",1),
 A(KBM_V24_CTX_PASSENGER,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 /* Menu / map / phone / minigame / PS menu / settings. */
 A(KBM_V24_CTX_MENU,"confirm","ENTER","cross","cross",1),
 A(KBM_V24_CTX_MENU,"back","ESC","circle","circle",1),
 A(KBM_V24_CTX_MENU,"nav_up","SETA_CIMA","dpad_up","dpad_up",1),
 A(KBM_V24_CTX_MENU,"nav_down","SETA_BAIXO","dpad_down","dpad_down",1),
 A(KBM_V24_CTX_MENU,"nav_left","SETA_ESQ","dpad_left","dpad_left",1),
 A(KBM_V24_CTX_MENU,"nav_right","SETA_DIR","dpad_right","dpad_right",1),
 A(KBM_V24_CTX_MAP,"map_index","SETA_DIR","dpad_right","dpad_right",1),
 A(KBM_V24_CTX_MAP,"map_index_d","D","dpad_right","dpad_right",1),
 A(KBM_V24_CTX_MAP,"map_zoom","SCROLL","r2_l2","wheel_macro",1),
 A(KBM_V24_CTX_MAP,"confirm","ENTER","cross","cross",1),
 A(KBM_V24_CTX_MAP,"back","ESC","circle","circle",1),
 A(KBM_V24_CTX_PHONE,"confirm","ENTER","cross","cross",1),
 A(KBM_V24_CTX_PHONE,"back","ESC","circle","circle",1),
 A(KBM_V24_CTX_PHONE,"nav_up","SETA_CIMA","dpad_up","dpad_up",1),
 A(KBM_V24_CTX_PHONE,"nav_down","SETA_BAIXO","dpad_down","dpad_down",1),
 A(KBM_V24_CTX_MINIGAME,"stick_mode","F7","right_stick","right_stick",0),
 A(KBM_V24_CTX_PS_MENU,"confirm","ENTER","cross","cross",0),
 A(KBM_V24_CTX_PS_MENU,"back","ESC","circle","circle",0),
 A(KBM_V24_CTX_PS_MENU,"nav_up","W","dpad_up","dpad_up",0),
 A(KBM_V24_CTX_PS_MENU,"nav_down","S","dpad_down","dpad_down",0),
 A(KBM_V24_CTX_PS_MENU,"nav_left","A","dpad_left","dpad_left",0),
 A(KBM_V24_CTX_PS_MENU,"nav_right","D","dpad_right","dpad_right",0),
 A(KBM_V24_CTX_SETTINGS,"settings_toggle","F10_F11","options","options",0),
 /* v31: coverage expansion — contexts/actions that were missing or
  * thin (research multi-profile §5). Swim/parachute are new contexts;
  * outputs follow the Default scheme notes, PC keys follow GTA V PC
  * logic. Declared in API coverage until proven on console. */
 A(KBM_V24_CTX_SWIM,"swim_forward","W","left_stick_up","left_stick",1),
 A(KBM_V24_CTX_SWIM,"swim_back","S","left_stick_down","left_stick",1),
 A(KBM_V24_CTX_SWIM,"swim_left","A","left_stick_left","left_stick",1),
 A(KBM_V24_CTX_SWIM,"swim_right","D","left_stick_right","left_stick",1),
 A(KBM_V24_CTX_SWIM,"surface","ESPACO","cross","cross",1),
 A(KBM_V24_CTX_SWIM,"dive","Q","r1","r1",1),
 A(KBM_V24_CTX_SWIM,"strafe_aim","RMB","l2","l2",1),
 A(KBM_V24_CTX_PARACHUTE,"deploy","ESPACO","cross","cross",1),
 A(KBM_V24_CTX_PARACHUTE,"cut_away","F","triangle","triangle",1),
 A(KBM_V24_CTX_PARACHUTE,"fire","LMB","r1","r1",1),
 A(KBM_V24_CTX_PARACHUTE,"steer_left","A","left_stick_left","left_stick",1),
 A(KBM_V24_CTX_PARACHUTE,"steer_right","D","left_stick_right","left_stick",1),
 A(KBM_V24_CTX_FOOT,"character_switch","ALT_SEGURAR","dpad_right_hold_r1","dpad_right_hold_r1",1),
 A(KBM_V24_CTX_FOOT,"quick_navigation","Z_SEGURAR","dpad_down_hold","dpad_down_hold",1),
 A(KBM_V24_CTX_FOOT,"waink_scan","Y","dpad_up_hold_r1","dpad_up_hold_r1",1),
 A(KBM_V24_CTX_FOOT,"inspect","MOUSE3","l2_r3","l2_r3",1),
 A(KBM_V24_CTX_FOOT,"reject_call","BACKSPACE","circle","circle",1),
 A(KBM_V24_CTX_CAR,"radio_off","BARRA","dpad_left_hold","dpad_left_hold",1),
 A(KBM_V24_CTX_CAR,"lower_vehicle","COLCHETE_ESQ","dpad_down","dpad_down",1),
 A(KBM_V24_CTX_CAR,"raise_vehicle","COLCHETE_DIR","dpad_up","dpad_up",1),
 A(KBM_V24_CTX_CAR,"talk","T_SEGURAR","dpad_up_hold","dpad_up_hold",1),
 A(KBM_V24_CTX_CAR,"phone","SETA_CIMA","dpad_up","dpad_up",1),
 A(KBM_V24_CTX_CAR,"partner_explosives","G_SEGURAR","dpad_right_hold","dpad_right_hold",1),
 A(KBM_V24_CTX_BOAT,"horn","E","l3","l3",1),
 A(KBM_V24_CTX_BOAT,"headlights","H","circle","circle",1),
 A(KBM_V24_CTX_BOAT,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_BOAT,"driveby_fire","LMB","r1","r1",1),
 A(KBM_V24_CTX_BOAT,"map","M","touchpad","touchpad",1),
 A(KBM_V24_CTX_PASSENGER,"reload","R","square","square",1),
 A(KBM_V24_CTX_PASSENGER,"phone","SETA_CIMA","dpad_up","dpad_up",1),
 A(KBM_V24_CTX_PASSENGER,"partner_explosives","G_SEGURAR","dpad_right_hold","dpad_right_hold",1),
 A(KBM_V24_CTX_PASSENGER,"focus","CAPS","l3_r3","l3_r3",1),
 A(KBM_V24_CTX_PHONE,"nav_left","SETA_ESQ","dpad_left","dpad_left",1),
 A(KBM_V24_CTX_PHONE,"nav_right","SETA_DIR","dpad_right","dpad_right",1),
 A(KBM_V24_CTX_PHONE,"reject_call","BACKSPACE","circle","circle",1),
 A(KBM_V24_CTX_MAP,"waypoint","ENTER","cross","cross",1),
 A(KBM_V24_CTX_MAP,"return_to_player","HOME","l3","l3",1),
 A(KBM_V24_CTX_MAP,"nav_up","W","dpad_up","dpad_up",1),
 A(KBM_V24_CTX_MAP,"nav_down","S","dpad_down","dpad_down",1),
 A(KBM_V24_CTX_MAP,"nav_left","A","dpad_left","dpad_left",1),
 A(KBM_V24_CTX_HELI,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_HELI,"fire","LMB","r1_hold","r1_hold",1),
 A(KBM_V24_CTX_PLANE,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_PLANE,"fire","LMB","r1_hold","r1_hold",1),
 A(KBM_V24_CTX_MOTO,"horn","E","l3","l3",1),
 A(KBM_V24_CTX_MOTO,"headlights","H","circle","circle",1),
 A(KBM_V24_CTX_MOTO,"weapon_wheel","TAB","l1_hold","l1_hold",1),
 A(KBM_V24_CTX_BICYCLE,"bell","E","l3","l3",1),
 A(KBM_V24_CTX_BICYCLE,"weapon_wheel","TAB","l1_hold","l1_hold",1),
};
#undef A

const KbmV24Action *kbm_v24_actions(size_t *count) {
    if (count) *count = sizeof ACTIONS / sizeof ACTIONS[0];
    return ACTIONS;
}
const KbmV24Action *kbm_v24_find_action(KbmV24Context ctx, const char *id) {
    if (!id) return NULL;
    for (size_t i = 0; i < sizeof ACTIONS / sizeof ACTIONS[0]; i++)
        if (ACTIONS[i].context == ctx && !strcmp(ACTIONS[i].action_id, id))
            return &ACTIONS[i];
    return NULL;
}
const KbmV24Action *kbm_v24_resolve_prompt(KbmV24Context ctx,
                                           const char *ps_prompt,
                                           const char *action_signal) {
    if (!ps_prompt) return NULL;
    if (action_signal && action_signal[0]) {
        const KbmV24Action *a = kbm_v24_find_action(ctx, action_signal);
        return (a && !strcmp(a->ps_prompt, ps_prompt)) ? a : NULL;
    }
    const KbmV24Action *found = NULL;
    for (size_t i = 0; i < sizeof ACTIONS / sizeof ACTIONS[0]; i++) {
        if (ACTIONS[i].context != ctx || strcmp(ACTIONS[i].ps_prompt, ps_prompt))
            continue;
        if (found && strcmp(found->pc_key, ACTIONS[i].pc_key))
            return NULL; /* ambiguous: triangle E vs F, square R vs V */
        found = &ACTIONS[i];
    }
    return found;
}
static const char *CTX_NAMES[] = {"foot","aim","wheel","car","moto","bicycle",
    "boat","heli","plane","passenger","menu","map","phone","minigame",
    "ps_menu","settings","swim","parachute"};
const char *kbm_v24_context_name(KbmV24Context ctx) {
    return (ctx >= 0 && ctx < KBM_V24_CTX_COUNT) ? CTX_NAMES[ctx] : "foot";
}
int kbm_v24_context_from_name(const char *name, KbmV24Context *out) {
    if (!name || !out) return -1;
    for (int i = 0; i < KBM_V24_CTX_COUNT; i++)
        if (!strcmp(name, CTX_NAMES[i])) { *out = (KbmV24Context)i; return 0; }
    if (!strcmp(name, "vehicle")) { *out = KBM_V24_CTX_CAR; return 0; }
    if (!strcmp(name, "bike")) { *out = KBM_V24_CTX_MOTO; return 0; }
    if (!strcmp(name, "air")) { *out = KBM_V24_CTX_PLANE; return 0; }
    *out = KBM_V24_CTX_FOOT; /* safest default */
    return 0;
}
const char *kbm_v24_owner_name(KbmV24Owner o) {
    switch (o) {
    case KBM_V24_OWNER_KBM: return "kbm";
    case KBM_V24_OWNER_DUALSENSE: return "dualsense";
    case KBM_V24_OWNER_PS_MENU: return "ps_menu";
    case KBM_V24_OWNER_SETTINGS: return "settings";
    default: return "none";
    }
}
void kbm_v24_arbiter_init(KbmV24Arbiter *a) {
    if (a) { memset(a, 0, sizeof *a); a->owner = KBM_V24_OWNER_KBM; }
}
KbmV24Owner kbm_v24_arbitrate(KbmV24Arbiter *a, uint64_t now_ms,
                              int kbm_event, int pad_event,
                              int ps_menu_open, int settings_open,
                              KbmV24Context context, uint64_t quiet_ms) {
    if (!a) return KBM_V24_OWNER_NONE;
    if (!quiet_ms) quiet_ms = 300;
    if (kbm_event) a->last_kbm_ms = now_ms;
    if (pad_event) a->last_pad_ms = now_ms;
    KbmV24Owner want;
    if (settings_open) want = KBM_V24_OWNER_SETTINGS;
    else if (ps_menu_open) want = KBM_V24_OWNER_PS_MENU;
    else if (pad_event && !kbm_event) want = KBM_V24_OWNER_DUALSENSE;
    else if (kbm_event && (a->owner != KBM_V24_OWNER_DUALSENSE ||
             now_ms - a->last_pad_ms >= quiet_ms)) want = KBM_V24_OWNER_KBM;
    else want = a->owner;
    if (want == KBM_V24_OWNER_PS_MENU || want == KBM_V24_OWNER_SETTINGS)
        context = want == KBM_V24_OWNER_PS_MENU ? KBM_V24_CTX_PS_MENU
                                                : KBM_V24_CTX_SETTINGS;
    a->release_all = 0; a->discard_mouse = 0;
    if (want != a->owner || context != a->context) {
        a->release_all = 1; a->discard_mouse = 1;
        a->owner = want; a->context = context; a->owner_since_ms = now_ms;
    }
    return a->owner;
}
void kbm_v24_raw_init(KbmV24RawMouse *m) { if (m) memset(m, 0, sizeof *m); }
static int64_t clamp_pair(int64_t v, int64_t limit) {
    return v > limit ? limit : v < -limit ? -limit : v;
}
void kbm_v24_raw_add_milli(KbmV24RawMouse *m, int64_t dx, int64_t dy) {
    if (!m) return;
    const int64_t LIM = (int64_t)4000000 * 1000;
    int64_t nx = m->dx_milli + dx, ny = m->dy_milli + dy;
    /* Proportional saturation: never clamp one axis alone (angle kept). */
    int64_t ax = nx < 0 ? -nx : nx, ay = ny < 0 ? -ny : ny;
    int64_t peak = ax > ay ? ax : ay;
    if (peak > LIM) {
        nx = nx * LIM / peak; ny = ny * LIM / peak;
    }
    m->dx_milli = clamp_pair(nx, LIM); m->dy_milli = clamp_pair(ny, LIM);
    m->reports++;
}
void kbm_v24_raw_add(KbmV24RawMouse *m, int dx, int dy) {
    kbm_v24_raw_add_milli(m, (int64_t)dx * 1000, (int64_t)dy * 1000);
}
void kbm_v24_raw_drain(KbmV24RawMouse *m, int scale_milli, int ads_pct,
                       int yratio_pct, int64_t *out_dx, int64_t *out_dy) {
    int64_t dx = 0, dy = 0;
    if (m) {
        if (scale_milli <= 0) scale_milli = 1000;
        if (ads_pct <= 0) ads_pct = 100;
        if (yratio_pct <= 0) yratio_pct = 100;
        dx = m->dx_milli * scale_milli / 1000 * ads_pct / 100;
        dy = m->dy_milli * scale_milli / 1000 * ads_pct / 100 * yratio_pct / 100;
        m->last_drain_dx_milli = dx; m->last_drain_dy_milli = dy;
        m->dx_milli = 0; m->dy_milli = 0; m->drains++;
    }
    if (out_dx) *out_dx = dx;
    if (out_dy) *out_dy = dy;
}
void kbm_v24_raw_discard(KbmV24RawMouse *m) {
    if (!m) return;
    if (m->dx_milli || m->dy_milli) m->discarded++;
    m->dx_milli = 0; m->dy_milli = 0;
}
KbmV24GateDecision kbm_v24_gate_decide(const KbmV24Gate *g) {
    KbmV24GateDecision d = {0, 1, "collect_only", "coleta de evidencia"};
    if (!g) { d.reason = "no_gate"; return d; }
    if (!g->title_id || strcmp(g->title_id, "PPSA38500")) {
        d.reason = "title_mismatch"; d.missing_pt = "title PPSA38500 provado"; return d;
    }
    if (!g->game_version || strcmp(g->game_version, "01.002.001")) {
        d.reason = "version_mismatch"; d.missing_pt = "versao 01.002.001 provada"; return d;
    }
    if (g->firmware < 0x1400u || g->firmware > 0x1442u) {
        d.reason = "firmware_outside"; d.missing_pt = "firmware 14.00-14.42"; return d;
    }
    if (g->signature_unique != 1) {
        d.reason = "signature_not_unique"; d.missing_pt = "assinatura unica do prompt"; return d;
    }
    if (g->prompt_signal_ok != 1) {
        d.reason = "no_prompt_signal"; d.missing_pt = "sinal de acao E x F legivel"; return d;
    }
    if (g->backup_verified != 1) {
        d.reason = "no_backup"; d.missing_pt = "backup do save verificado"; return d;
    }
    if (g->user_approved != 1) {
        d.reason = "not_approved"; d.missing_pt = "aprovacao do Miguel"; return d;
    }
    if (g->kill_switch_ready != 1) {
        d.reason = "no_kill_switch"; d.missing_pt = "kill switch/reversao"; return d;
    }
    if (g->rollback_v23_ready != 1) {
        d.reason = "no_rollback_v23"; d.missing_pt = "PKG v23 preservado p/ rollback"; return d;
    }
    d.inject_allowed = 1; d.collect_only = 0;
    d.reason = "inject_allowed"; d.missing_pt = "";
    return d;
}
void kbm_v24_raw_history_init(KbmV24RawHistory *h) {
    if (h) memset(h, 0, sizeof *h);
}
int kbm_v24_raw_history_feed(KbmV24RawHistory *h, uint64_t at_ms,
                             const char *reason, const char *context,
                             int hook_age_ms, int camtime_age_ms,
                             int zoom_x_milli, int zoom_y_milli,
                             int zoom_valid, int raw_active) {
    if (!h || !reason) return 0;
    if (!strcmp(h->last_reason, reason)) return 0;
    KbmV24RawEvent *e = &h->events[h->head % 64];
    memset(e, 0, sizeof *e);
    e->at_ms = at_ms;
    snprintf(e->reason, sizeof e->reason, "%s", reason);
    snprintf(e->context, sizeof e->context, "%s", context ? context : "");
    e->hook_age_ms = hook_age_ms; e->camtime_age_ms = camtime_age_ms;
    e->zoom_x_milli = zoom_x_milli; e->zoom_y_milli = zoom_y_milli;
    e->zoom_valid = zoom_valid; e->raw_active = raw_active;
    snprintf(h->last_reason, sizeof h->last_reason, "%s", reason);
    h->head++; if (h->count < 64) h->count++;
    return 1;
}
const KbmV24RawEvent *kbm_v24_raw_history_get(const KbmV24RawHistory *h,
                                              unsigned index_from_oldest) {
    if (!h || index_from_oldest >= h->count) return NULL;
    unsigned start = h->count < 64 ? 0 : h->head % 64;
    return &h->events[(start + index_from_oldest) % 64];
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v34.h"
#include "kbm_keys.h"
#include <stdio.h>
#include <string.h>

static void copy_code(char *dst, size_t n, const char *src) {
    if (!n) return;
    snprintf(dst, n, "%s", src ? src : "");
    for (size_t i = 0; dst[i]; ++i)
        if (!((dst[i] >= 'a' && dst[i] <= 'z') ||
              (dst[i] >= '0' && dst[i] <= '9') || dst[i] == '_'))
            dst[i] = '_';
}

int kbm_v34_snapshot(KbmProfile *p, const char *reason) {
    if (!p) return -1;
    for (int i = 0; i < p->n && i < KBM_MAX_ACTIONS; ++i) {
        p->binding_backup_key[i][0] = p->a[i].key[0];
        p->binding_backup_key[i][1] = p->a[i].key[1];
    }
    p->binding_backup_valid = 1;
    ++p->binding_backup_seq;
    copy_code(p->binding_backup_reason, sizeof(p->binding_backup_reason),
              reason && *reason ? reason : "manual");
    copy_code(p->binding_backup_preset, sizeof(p->binding_backup_preset),
              p->binding_preset);
    return p->binding_backup_seq;
}

int kbm_v34_rollback(KbmProfile *p) {
    if (!p || !p->binding_backup_valid) return -1;
    for (int i = 0; i < p->n && i < KBM_MAX_ACTIONS; ++i) {
        for (int s = 0; s < 2; ++s) {
            uint8_t cur = p->a[i].key[s];
            p->a[i].key[s] = p->binding_backup_key[i][s];
            p->binding_backup_key[i][s] = cur;
        }
    }
    char preset[sizeof(p->binding_preset)];
    copy_code(preset, sizeof(preset), p->binding_preset);
    copy_code(p->binding_preset, sizeof(p->binding_preset),
              p->binding_backup_preset);
    copy_code(p->binding_backup_preset, sizeof(p->binding_backup_preset), preset);
    copy_code(p->binding_backup_reason, sizeof(p->binding_backup_reason),
              "rollback");
    ++p->binding_backup_seq;
    return 0;
}

static int conflicts_keys(const KbmProfile *p,
                          const uint8_t keys[KBM_MAX_ACTIONS][2],
                          KbmV34Result *out) {
    int conflicts = 0;
    for (int i = 0; i < p->n; ++i) {
        if (keys[i][0] && keys[i][0] == keys[i][1]) {
            ++conflicts;
            if (out && !out->conflict_action[0]) {
                copy_code(out->conflict_action, sizeof(out->conflict_action),
                          p->a[i].id);
                const char *kn = kbm_key_name(keys[i][0]);
                copy_code(out->conflict_key, sizeof(out->conflict_key),
                          kn ? kn : "?");
            }
        }
        for (int j = i + 1; j < p->n; ++j) {
            if (p->a[i].layer != p->a[j].layer || p->a[i].mod != p->a[j].mod)
                continue;
            for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) {
                if (!keys[i][a] || keys[i][a] != keys[j][b]) continue;
                ++conflicts;
                if (out && !out->conflict_action[0]) {
                    copy_code(out->conflict_action,
                              sizeof(out->conflict_action), p->a[j].id);
                    const char *kn = kbm_key_name(keys[j][b]);
                    copy_code(out->conflict_key, sizeof(out->conflict_key),
                              kn ? kn : "?");
                }
            }
        }
    }
    return conflicts;
}

int kbm_v34_conflicts(const KbmProfile *p, KbmV34Result *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!p) return -1;
    static uint8_t keys[KBM_MAX_ACTIONS][2];
    for (int i = 0; i < p->n && i < KBM_MAX_ACTIONS; ++i) {
        keys[i][0] = p->a[i].key[0];
        keys[i][1] = p->a[i].key[1];
    }
    int n = conflicts_keys(p, keys, out);
    if (out) out->conflicts = n;
    return n;
}

int kbm_v34_context_from_name(const char *name) {
    if (!name || !*name || !strcmp(name, "all")) return -1;
    if (!strcmp(name, "foot")) return KBM_LAYER_FOOT;
    if (!strcmp(name, "vehicle") || !strcmp(name, "car")) return KBM_LAYER_VEHICLE;
    if (!strcmp(name, "both") || !strcmp(name, "always")) return KBM_LAYER_BOTH;
    if (!strcmp(name, "bike")) return KBM_LAYER_BIKE;
    if (!strcmp(name, "air")) return KBM_LAYER_AIR;
    if (!strcmp(name, "moto")) return KBM_LAYER_MOTO;
    if (!strcmp(name, "passenger")) return KBM_LAYER_PASSENGER;
    if (!strcmp(name, "swim")) return KBM_LAYER_SWIM;
    if (!strcmp(name, "parachute")) return KBM_LAYER_PARACHUTE;
    if (!strcmp(name, "boat")) return KBM_LAYER_BOAT;
    if (!strcmp(name, "map")) return KBM_LAYER_MAP;
    return -2;
}

const char *kbm_v34_context_name(int layer) {
    switch (layer) {
    case -1: return "all";
    case KBM_LAYER_FOOT: return "foot";
    case KBM_LAYER_VEHICLE: return "vehicle";
    case KBM_LAYER_BOTH: return "both";
    case KBM_LAYER_BIKE: return "bike";
    case KBM_LAYER_AIR: return "air";
    case KBM_LAYER_MOTO: return "moto";
    case KBM_LAYER_PASSENGER: return "passenger";
    case KBM_LAYER_SWIM: return "swim";
    case KBM_LAYER_PARACHUTE: return "parachute";
    case KBM_LAYER_BOAT: return "boat";
    case KBM_LAYER_MAP: return "map";
    default: return "invalid";
    }
}

static int context_matches(int context, int layer) {
    if (context < 0) return 1;
    if (layer == context) return 1;
    /* Moto/boat inherit the vehicle table in the engine/editor. */
    if ((context == KBM_LAYER_MOTO || context == KBM_LAYER_BOAT) &&
        layer == KBM_LAYER_VEHICLE) return 1;
    return 0;
}

typedef struct { const char *action; int slot; const char *key; } PresetBind;

/* Compact keyboards: no dependence on arrows/numpad/Home for core actions. */
static const PresetBind COMPACT[] = {
    {"phone",0,"N"},{"veh_phone",0,"N"},{"bike_phone",0,"N"},
    {"boat_phone",0,"N"},{"pass_phone",0,"N"},
    {"dpad_left",0,"J"},{"dpad_down",0,"K"},{"dpad_right",0,"L"},
    {"air_pitch_down",0,"SEMICOLON"},{"air_pitch_down",1,""},
    {"air_pitch_up",0,"QUOTE"},{"air_pitch_up",1,""},
    {"air_roll_left",0,"COMMA"},{"air_roll_left",1,""},
    {"air_roll_right",0,"PERIOD"},{"air_roll_right",1,""},
    {"map_nav_up",1,""},{"map_nav_down",1,""},{"map_nav_left",1,""},
    {"map_index",0,"L"},{"map_return",0,"GRAVE"},
    {"move_up",1,""},{"move_down",1,""},{"move_left",1,""},{"move_right",1,""},
};

/* Extra mouse buttons as alternates; conflicting factory alternates move. */
static const PresetBind MOUSE[] = {
    {"look_back",1,""},{"interact",1,"MOUSE4"},
    {"camera",0,"MOUSE6"},{"vehicle",1,"MOUSE5"},
    {"throw_path",0,"MOUSE7"},{"reload",1,"MOUSE3"},
    {"cover",1,"MOUSE8"},{"veh_horn",1,"MOUSE4"},
    {"boat_horn",1,"MOUSE4"},{"bike_bell",1,"MOUSE4"},
    {"swim_interact",1,"MOUSE4"},{"air_interact",1,"MOUSE4"},
    {"map_index",1,"MOUSE5"},
};

/* Left-hand mouse: right-hand keyboard cluster (IJKL movement). */
static const PresetBind LEFT[] = {
    {"move_up",0,"I"},{"move_down",0,"K"},{"move_left",0,"J"},{"move_right",0,"L"},
    {"run",0,"RSHIFT"},{"run",1,""},{"crouch",0,"RCTRL"},
    {"melee",0,"N"},{"reload",0,"U"},{"interact",0,"O"},{"talk",0,"SEMICOLON"},
    {"cover",0,"Y"},{"shoulder",0,"QUOTE"},{"focus",0,"BACKSLASH"},
    {"phone",0,"9"},{"dpad_left",0,"J"},{"dpad_down",0,"K"},{"dpad_right",0,"L"},
    {"partner",0,"H"},{"character_switch",0,"RALT"},{"look_back",0,"MOUSE4"},{"look_back",1,""},
    {"vehicle",0,"P"},{"objective",0,"SLASH"},{"map",0,"COMMA"},{"pause",1,""},
    {"holster",0,"TAB"},{"holster",1,"BACKSPACE"},{"back",1,""},{"inventory",0,"PERIOD"},
    {"veh_accel",0,"I"},{"veh_brake",0,"K"},{"veh_horn",0,"O"},
    {"veh_lights",0,"SEMICOLON"},{"veh_melee",0,"U"},{"veh_indicate_l",0,"Y"},
    {"veh_trunk",0,"GRAVE"},{"veh_radio_prev",0,"MINUS"},
    {"veh_radio_next",0,"EQUAL"},
    {"veh_lower",0,"9"},{"veh_raise",0,"0"},{"veh_shoulder",0,"QUOTE"},
    {"veh_phone",0,"8"},{"veh_talk",0,"MOUSE3"},{"veh_focus",0,"BACKSLASH"},
    {"veh_partner",0,"H"},
    {"bike_pedal",0,"I"},{"bike_sprint",0,"RSHIFT"},{"bike_sprint",1,""},
    {"bike_brake",0,"K"},{"bike_bell",0,"O"},{"bike_melee",0,"U"},
    {"bike_lean_back",0,"RCTRL"},{"bike_radio_prev",0,"MINUS"},
    {"bike_radio_next",0,"EQUAL"},
    {"bike_lower",0,"9"},{"bike_raise",0,"0"},{"bike_shoulder",0,"QUOTE"},
    {"bike_phone",0,"8"},{"bike_focus",0,"BACKSLASH"},{"bike_partner",0,"H"},
    {"moto_accel",0,"I"},{"moto_brake",0,"K"},
    {"moto_lean_fwd",0,"RSHIFT"},{"moto_lean_fwd",1,""},{"moto_lean_back",0,"RCTRL"},
    {"boat_accel",0,"I"},{"boat_brake",0,"K"},{"boat_horn",0,"O"},
    {"boat_lights",0,"SEMICOLON"},{"boat_phone",0,"9"},
    {"boat_talk",0,"MOUSE3"},{"boat_focus",0,"BACKSLASH"},{"boat_partner",0,"H"},
    {"pass_move_up",0,"I"},{"pass_move_down",0,"K"},
    {"pass_move_left",0,"J"},{"pass_move_right",0,"L"},
    {"pass_reload",0,"U"},{"pass_weapon",0,"Y"},{"pass_duck",0,"RCTRL"},
    {"pass_partner",0,"H"},{"pass_phone",0,"9"},{"pass_focus",0,"BACKSLASH"},
    {"swim_forward",0,"I"},{"swim_back",0,"K"},{"swim_left",0,"J"},
    {"swim_right",0,"L"},{"swim_dive",0,"Y"},
    {"swim_sprint",0,"RSHIFT"},{"swim_sprint",1,""},{"swim_interact",0,"O"},
    {"para_left",0,"J"},{"para_right",0,"L"},{"para_forward",0,"I"},
    {"para_brake",0,"K"},{"para_cut",0,"P"},
    {"air_throttle",0,"I"},{"air_brake",0,"K"},{"air_yaw_left",0,"J"},
    {"air_yaw_right",0,"L"},{"air_pitch_down",0,"SEMICOLON"},{"air_pitch_down",1,""},
    {"air_pitch_up",0,"QUOTE"},{"air_pitch_up",1,""},
    {"air_roll_left",0,"COMMA"},{"air_roll_left",1,""},
    {"air_roll_right",0,"PERIOD"},{"air_roll_right",1,""},
    {"air_gear",0,"RSHIFT"},{"air_interact",0,"O"},{"air_gear_key",0,"H"},
    {"air_lower",0,"9"},{"air_raise",0,"0"},{"air_shoulder",0,"MOUSE3"},
    {"air_focus",0,"BACKSLASH"},
    {"map_nav_up",0,"I"},{"map_nav_down",0,"K"},{"map_nav_left",0,"J"},
    {"map_nav_right",0,"L"},{"map_index",0,"SEMICOLON"},
    {"map_back",0,"ESC"},{"map_back",1,""},{"map_close",0,"COMMA"},
    {"map_vehicle_none",0,"P"},
};

static int action_index(const KbmProfile *p, const char *id) {
    for (int i = 0; i < p->n; ++i) if (!strcmp(p->a[i].id, id)) return i;
    return -1;
}

int kbm_v34_apply_preset(KbmProfile *p, const char *preset,
                         int context_layer, KbmV34Result *out) {
    KbmV34Result local;
    if (!out) out = &local;
    memset(out, 0, sizeof(*out));
    if (!p || !preset || context_layer < -1 || context_layer > KBM_LAYER_MAX)
        return -1;
    const PresetBind *table = NULL;
    size_t n_table = 0;
    int factory = !strcmp(preset, "pc");
    if (!factory && !strcmp(preset, "compact")) {
        table = COMPACT; n_table = sizeof(COMPACT) / sizeof(COMPACT[0]);
    } else if (!factory && !strcmp(preset, "mouse")) {
        table = MOUSE; n_table = sizeof(MOUSE) / sizeof(MOUSE[0]);
    } else if (!factory && !strcmp(preset, "left")) {
        table = LEFT; n_table = sizeof(LEFT) / sizeof(LEFT[0]);
    } else if (!factory) return -1;

    static uint8_t keys[KBM_MAX_ACTIONS][2];
    for (int i = 0; i < p->n && i < KBM_MAX_ACTIONS; ++i) {
        keys[i][0] = p->a[i].key[0];
        keys[i][1] = p->a[i].key[1];
    }
    if (factory) {
        for (int i = 0; i < p->n; ++i) {
            if (!context_matches(context_layer, p->a[i].layer)) {
                ++out->skipped_actions;
                continue;
            }
            ++out->applied_actions;
            for (int s = 0; s < 2; ++s) {
                if (keys[i][s] != p->def.key[i][s]) ++out->changed_slots;
                keys[i][s] = p->def.key[i][s];
            }
        }
    } else {
        for (size_t t = 0; t < n_table; ++t) {
            int i = action_index(p, table[t].action);
            if (i < 0 || table[t].slot < 0 || table[t].slot > 1 ||
                !context_matches(context_layer, p->a[i].layer)) {
                ++out->skipped_actions;
                continue;
            }
            int code = kbm_key_from_name(table[t].key);
            if (code < 0 || (code && kbm_key_reserved((uint8_t)code))) {
                ++out->skipped_actions;
                continue;
            }
            if (keys[i][table[t].slot] != (uint8_t)code) ++out->changed_slots;
            keys[i][table[t].slot] = (uint8_t)code;
            ++out->applied_actions;
        }
    }
    out->conflicts = conflicts_keys(p, keys, out);
    if (out->conflicts) return -2; /* atomic: profile untouched */
    for (int i = 0; i < p->n && i < KBM_MAX_ACTIONS; ++i) {
        p->a[i].key[0] = keys[i][0];
        p->a[i].key[1] = keys[i][1];
    }
    copy_code(p->binding_preset, sizeof(p->binding_preset), preset);
    return 0;
}

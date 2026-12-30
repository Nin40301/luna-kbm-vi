/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v39.h"
#include <string.h>

/* v39 supplement: discrete-button prompts with a live profile
 * action that the v35/v38 catalogues never covered. Ambiguity is
 * audited against every other prompt in the same context: map nav
 * up/down share dpad_up/down with map zoom in/out, so they refuse
 * ambiguous_button until a signal distinguishes nav from zoom.
 * hold_ms is 0 (not measured) everywhere; never invented. */
static const KbmV38PromptDef SUPPLEMENT[] = {
    {{"square_air_yaw_left", "square", "air_yaw_left", KBM_LAYER_AIR, 0,
      "Leme do aereo para a esquerda"}, "tap", "none", 0},
    {{"circle_air_yaw_right", "circle", "air_yaw_right", KBM_LAYER_AIR, 0,
      "Leme do aereo para a direita"}, "tap", "none", 0},
    {{"r1_fire_vehicle", "r1", "veh_fire", KBM_LAYER_VEHICLE, 0,
      "Atirar do veiculo"}, "tap", "none", 0},
    {{"r1_fire_passenger", "r1", "pass_fire", KBM_LAYER_PASSENGER, 0,
      "Atirar como passageiro"}, "tap", "none", 0},
    {{"r1_fire_boat", "r1", "boat_fire", KBM_LAYER_BOAT, 0,
      "Atirar do barco"}, "tap", "none", 0},
    {{"r1_fire_parachute", "r1", "para_fire", KBM_LAYER_PARACHUTE, 0,
      "Atirar de paraquedas"}, "tap", "none", 0},
    {{"hold_r1_fire_air", "r1", "air_fire", KBM_LAYER_AIR, 0,
      "Atirar do aereo (segurar)"}, "hold", "none", 0},
    {{"dpad_left_map_nav", "dpad_left", "map_nav_left", KBM_LAYER_MAP, 0,
      "Navegar no mapa para a esquerda"}, "tap", "none", 0},
    {{"dpad_up_map_nav", "dpad_up", "map_nav_up", KBM_LAYER_MAP, 0,
      "Navegar no mapa para cima"}, "tap", "button", 0},
    {{"dpad_down_map_nav", "dpad_down", "map_nav_down", KBM_LAYER_MAP, 0,
      "Navegar no mapa para baixo"}, "tap", "button", 0},
};

const KbmV38PromptDef *kbm_v39_prompts(size_t *count) {
    if (count) *count = sizeof(SUPPLEMENT) / sizeof(SUPPLEMENT[0]);
    return SUPPLEMENT;
}

const KbmV38PromptDef *kbm_v39_prompt_by_id(const char *id) {
    if (!id) return NULL;
    for (size_t i = 0; i < sizeof(SUPPLEMENT) / sizeof(SUPPLEMENT[0]); ++i)
        if (!strcmp(SUPPLEMENT[i].def.id, id)) return &SUPPLEMENT[i];
    return NULL;
}

int kbm_v39_resolve(int layout, const KbmProfile *p,
                    const KbmV38PromptDef *def, const KbmV35Input *in,
                    KbmV38Resolution *out) {
    return kbm_v38_resolve(layout, p, def, in, out);
}

int kbm_v39_resolve_id(int layout, const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV38Resolution *out) {
    const KbmV38PromptDef *def = kbm_v39_prompt_by_id(id);
    if (!def) {
        if (out) {
            memset(out, 0, sizeof(*out));
            out->reason = "action_missing";
            out->reason_pt = "prompt fora do catalogo v39";
        }
        return -1;
    }
    return kbm_v38_resolve(layout, p, def, in, out);
}

/* Inventory action -> live profile action. One row per inventory
 * action that has a catalogue prompt; the prompt itself is found
 * by (profile_action, context layer) in v35/v38/v39, so a catalogue
 * change reclassifies automatically and counts cannot drift. */
typedef struct {
    KbmV24Context ctx;
    const char *action_id;
    const char *profile_action;
} MapRow;
static const MapRow MAP[] = {
    {KBM_V24_CTX_FOOT, "run", "run"},
    {KBM_V24_CTX_FOOT, "jump", "jump"},
    {KBM_V24_CTX_FOOT, "crouch", "crouch"},
    {KBM_V24_CTX_FOOT, "interact", "interact"},
    {KBM_V24_CTX_FOOT, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_FOOT, "talk", "talk"},
    {KBM_V24_CTX_FOOT, "reload", "reload"},
    {KBM_V24_CTX_FOOT, "melee_threaten", "melee"},
    {KBM_V24_CTX_FOOT, "cover", "cover"},
    {KBM_V24_CTX_FOOT, "weapon_wheel", "holster"},
    {KBM_V24_CTX_FOOT, "map", "map"},
    {KBM_V24_CTX_FOOT, "pause", "pause"},
    {KBM_V24_CTX_FOOT, "phone", "phone"},
    {KBM_V24_CTX_FOOT, "objective", "objective"},
    {KBM_V24_CTX_FOOT, "shoulder_swap", "shoulder"},
    {KBM_V24_CTX_FOOT, "partner_explosives", "partner"},
    {KBM_V24_CTX_FOOT, "focus", "focus"},
    {KBM_V24_CTX_FOOT, "look_back", "look_back"},
    {KBM_V24_CTX_FOOT, "character_switch", "character_switch"},
    {KBM_V24_CTX_AIM, "reload", "reload"},
    {KBM_V24_CTX_AIM, "cover", "cover"},
    {KBM_V24_CTX_AIM, "weapon_wheel", "holster"},
    {KBM_V24_CTX_WHEEL, "weapon_wheel", "holster"},
    {KBM_V24_CTX_CAR, "handbrake", "veh_handbrake"},
    {KBM_V24_CTX_CAR, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_CAR, "horn", "veh_horn"},
    {KBM_V24_CTX_CAR, "headlights", "veh_lights"},
    {KBM_V24_CTX_CAR, "radio_prev", "veh_radio_prev"},
    {KBM_V24_CTX_CAR, "radio_next", "veh_radio_next"},
    {KBM_V24_CTX_CAR, "trunk_suboptions", "veh_trunk"},
    {KBM_V24_CTX_CAR, "weapon_wheel", "veh_holster"},
    {KBM_V24_CTX_CAR, "map", "map"},
    {KBM_V24_CTX_CAR, "radio_off", "veh_radio_off"},
    {KBM_V24_CTX_CAR, "lower_vehicle", "veh_lower"},
    {KBM_V24_CTX_CAR, "raise_vehicle", "veh_raise"},
    {KBM_V24_CTX_CAR, "talk", "veh_talk"},
    {KBM_V24_CTX_CAR, "phone", "veh_phone"},
    {KBM_V24_CTX_CAR, "partner_explosives", "veh_partner"},
    {KBM_V24_CTX_MOTO, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_MOTO, "horn", "veh_horn"},
    {KBM_V24_CTX_MOTO, "headlights", "veh_lights"},
    {KBM_V24_CTX_MOTO, "weapon_wheel", "veh_holster"},
    {KBM_V24_CTX_BICYCLE, "hop", "bike_hop"},
    {KBM_V24_CTX_BICYCLE, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_BICYCLE, "bell", "bike_bell"},
    {KBM_V24_CTX_BICYCLE, "weapon_wheel", "bike_holster"},
    {KBM_V24_CTX_BOAT, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_BOAT, "horn", "boat_horn"},
    {KBM_V24_CTX_BOAT, "headlights", "boat_lights"},
    {KBM_V24_CTX_BOAT, "weapon_wheel", "boat_holster"},
    {KBM_V24_CTX_BOAT, "map", "map"},
    {KBM_V24_CTX_HELI, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_HELI, "weapon_wheel", "air_holster"},
    {KBM_V24_CTX_PLANE, "landing_gear", "air_gear_key"},
    {KBM_V24_CTX_PLANE, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_PLANE, "weapon_wheel", "air_holster"},
    {KBM_V24_CTX_PASSENGER, "vehicle_enter_exit", "vehicle"},
    {KBM_V24_CTX_PASSENGER, "duck", "pass_duck"},
    {KBM_V24_CTX_PASSENGER, "weapon_wheel", "pass_holster"},
    {KBM_V24_CTX_PASSENGER, "reload", "pass_reload"},
    {KBM_V24_CTX_PASSENGER, "phone", "pass_phone"},
    {KBM_V24_CTX_PASSENGER, "partner_explosives", "pass_partner"},
    {KBM_V24_CTX_PASSENGER, "focus", "pass_focus"},
    {KBM_V24_CTX_MENU, "confirm", "accept"},
    {KBM_V24_CTX_MENU, "back", "back"},
    {KBM_V24_CTX_MAP, "map_index", "map_index"},
    {KBM_V24_CTX_MAP, "map_index_d", "map_index"},
    {KBM_V24_CTX_MAP, "confirm", "map_waypoint"},
    {KBM_V24_CTX_MAP, "back", "map_back"},
    {KBM_V24_CTX_MAP, "waypoint", "map_waypoint"},
    {KBM_V24_CTX_MAP, "return_to_player", "map_return"},
    {KBM_V24_CTX_PHONE, "confirm", "accept"},
    {KBM_V24_CTX_PHONE, "back", "back"},
    {KBM_V24_CTX_SWIM, "surface", "swim_surface"},
    {KBM_V24_CTX_SWIM, "dive", "swim_dive"},
    {KBM_V24_CTX_PARACHUTE, "deploy", "para_deploy"},
    {KBM_V24_CTX_PARACHUTE, "cut_away", "para_cut"},
    {KBM_V24_CTX_CAR, "driveby_fire", "veh_fire"},
    {KBM_V24_CTX_PASSENGER, "driveby_fire", "pass_fire"},
    {KBM_V24_CTX_BOAT, "driveby_fire", "boat_fire"},
    {KBM_V24_CTX_PARACHUTE, "fire", "para_fire"},
    {KBM_V24_CTX_HELI, "fire", "air_fire"},
    {KBM_V24_CTX_PLANE, "fire", "air_fire"},
    {KBM_V24_CTX_HELI, "yaw_left", "air_yaw_left"},
    {KBM_V24_CTX_HELI, "yaw_right", "air_yaw_right"},
    {KBM_V24_CTX_PLANE, "yaw_left", "air_yaw_left"},
    {KBM_V24_CTX_PLANE, "yaw_right", "air_yaw_right"},
    {KBM_V24_CTX_MAP, "nav_up", "map_nav_up"},
    {KBM_V24_CTX_MAP, "nav_down", "map_nav_down"},
    {KBM_V24_CTX_MAP, "nav_left", "map_nav_left"},
};

/* Real gaps, named with their reason. Everything not mapped, not
 * analog/macro/outside and not listed here is still faltando
 * (no_profile_action): the default is fail-closed, never planned. */
typedef struct {
    KbmV24Context ctx;
    const char *action_id;
    KbmV39Reason reason;
} GapRow;
static const GapRow GAPS[] = {
    {KBM_V24_CTX_FOOT, "dodge", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_FOOT, "quick_navigation", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_FOOT, "waink_scan", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_FOOT, "inspect", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_FOOT, "reject_call", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_PHONE, "reject_call", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_MENU, "nav_up", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_MENU, "nav_down", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_MENU, "nav_left", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_MENU, "nav_right", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_PHONE, "nav_up", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_PHONE, "nav_down", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_PHONE, "nav_left", KBM_V39_R_NO_PROFILE_ACTION},
    {KBM_V24_CTX_PHONE, "nav_right", KBM_V39_R_NO_PROFILE_ACTION},
    /* Inventory says L3, profile bike_sprint says CROSS+stick:
     * only the console settles which prompt the game draws. */
    {KBM_V24_CTX_BICYCLE, "pedal_hard",
     KBM_V39_R_INVENTORY_PROFILE_CONFLICT},
};

/* v24 context -> profile layer the catalogue keys on. Menu/phone
 * accept/back live on the foot layer in the profile; minigame /
 * PS menu / settings are outside the game (-1). */
static int ctx_layer(KbmV24Context ctx) {
    switch (ctx) {
    case KBM_V24_CTX_FOOT: case KBM_V24_CTX_AIM: case KBM_V24_CTX_WHEEL:
    case KBM_V24_CTX_MENU: case KBM_V24_CTX_PHONE:
        return KBM_LAYER_FOOT;
    case KBM_V24_CTX_CAR: return KBM_LAYER_VEHICLE;
    case KBM_V24_CTX_MOTO: return KBM_LAYER_MOTO;
    case KBM_V24_CTX_BICYCLE: return KBM_LAYER_BIKE;
    case KBM_V24_CTX_BOAT: return KBM_LAYER_BOAT;
    case KBM_V24_CTX_HELI: case KBM_V24_CTX_PLANE: return KBM_LAYER_AIR;
    case KBM_V24_CTX_PASSENGER: return KBM_LAYER_PASSENGER;
    case KBM_V24_CTX_MAP: return KBM_LAYER_MAP;
    case KBM_V24_CTX_SWIM: return KBM_LAYER_SWIM;
    case KBM_V24_CTX_PARACHUTE: return KBM_LAYER_PARACHUTE;
    default: return -1;
    }
}

/* Same layer rule as the v35 resolver: exact, BOTH applies
 * everywhere, moto/boat inherit the vehicle table. */
static int layer_applies(int catalog_layer, int context_layer) {
    if (catalog_layer == context_layer) return 1;
    if (catalog_layer == KBM_LAYER_BOTH) return 1;
    if ((context_layer == KBM_LAYER_MOTO ||
         context_layer == KBM_LAYER_BOAT) &&
        catalog_layer == KBM_LAYER_VEHICLE) return 1;
    return 0;
}

static int starts_with(const char *s, const char *prefix) {
    return s && !strncmp(s, prefix, strlen(prefix));
}

const char *kbm_v39_class_name(KbmV39Class cls) {
    switch (cls) {
    case KBM_V39_PLANNED: return "prompt_planejado";
    case KBM_V39_AMBIGUOUS: return "prompt_ambiguo";
    case KBM_V39_NO_PROMPT: return "sem_prompt_por_desenho";
    default: return "faltando";
    }
}

const char *kbm_v39_reason_name(KbmV39Reason reason) {
    switch (reason) {
    case KBM_V39_R_NONE: return "ok";
    case KBM_V39_R_AMBIGUOUS_BUTTON: return "ambiguous_button";
    case KBM_V39_R_NO_EXF_SIGNAL: return "no_exf_signal";
    case KBM_V39_R_ANALOG_STICK: return "analog_stick";
    case KBM_V39_R_ANALOG_AXIS: return "analog_axis";
    case KBM_V39_R_WHEEL_MACRO: return "wheel_macro";
    case KBM_V39_R_OUTSIDE_GAME: return "outside_game";
    case KBM_V39_R_INVENTORY_PROFILE_CONFLICT:
        return "inventory_profile_conflict";
    default: return "no_profile_action";
    }
}

const char *kbm_v39_reason_pt(KbmV39Reason reason) {
    switch (reason) {
    case KBM_V39_R_NONE: return "prompt planejado";
    case KBM_V39_R_AMBIGUOUS_BUTTON:
        return "botao dividido com outra acao; mantem o prompt original";
    case KBM_V39_R_NO_EXF_SIGNAL:
        return "triangulo sem sinal E x F provado; mantem o prompt";
    case KBM_V39_R_ANALOG_STICK:
        return "movimento analogico; nao ha prompt de botao para trocar";
    case KBM_V39_R_ANALOG_AXIS:
        return "gatilho analogico continuo; sem prompt discreto no HUD";
    case KBM_V39_R_WHEEL_MACRO:
        return "scroll/slot da roda; o prompt e a roda (L1), ja planejado";
    case KBM_V39_R_OUTSIDE_GAME:
        return "fora do GTA (menu do PS/configuracoes); nao e prompt do jogo";
    case KBM_V39_R_INVENTORY_PROFILE_CONFLICT:
        return "inventario e perfil discordam do botao; so o console decide";
    default:
        return "sem acao no perfil GTA para resolver a tecla; gap real";
    }
}

int kbm_v39_classify(size_t index, KbmV39Entry *out) {
    size_t n = 0;
    const KbmV24Action *acts = kbm_v24_actions(&n);
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->cls = KBM_V39_MISSING;
    out->reason = KBM_V39_R_NO_PROFILE_ACTION;
    out->prompt_id = "";
    out->catalog = "";
    out->profile_action = "";
    if (index >= n) return -1;
    const KbmV24Action *a = &acts[index];
    out->action = a;

    /* Mapped: find the catalogue prompt for the profile action in
     * this context. Exactly one catalogue may claim it; a second
     * claim is ambiguity, never a guess. */
    const char *profile_action = NULL;
    for (size_t i = 0; i < sizeof(MAP) / sizeof(MAP[0]); ++i)
        if (MAP[i].ctx == a->context &&
            !strcmp(MAP[i].action_id, a->action_id))
            profile_action = MAP[i].profile_action;
    if (profile_action) {
        out->profile_action = profile_action;
        int layer = ctx_layer(a->context);
        const char *found_id = NULL, *found_cat = NULL;
        KbmV39Reason found_reason = KBM_V39_R_NONE;
        int claims = 0;
        size_t n35 = 0;
        const KbmV35PromptDef *p35 = kbm_v35_prompts(&n35);
        for (size_t i = 0; i < n35; ++i) {
            if (strcmp(p35[i].action, profile_action) ||
                !layer_applies(p35[i].context_layer, layer)) continue;
            ++claims; found_id = p35[i].id; found_cat = "v35";
            found_reason = p35[i].needs_exf_signal
                ? KBM_V39_R_NO_EXF_SIGNAL : KBM_V39_R_NONE;
        }
        size_t n38 = 0;
        const KbmV38PromptDef *p38 = kbm_v38_prompts(&n38);
        for (size_t i = 0; i < n38; ++i) {
            if (strcmp(p38[i].def.action, profile_action) ||
                !layer_applies(p38[i].def.context_layer, layer)) continue;
            ++claims; found_id = p38[i].def.id; found_cat = "v38";
            found_reason = !strcmp(p38[i].ambiguity, "button")
                ? KBM_V39_R_AMBIGUOUS_BUTTON : KBM_V39_R_NONE;
        }
        for (size_t i = 0; i < sizeof(SUPPLEMENT) / sizeof(SUPPLEMENT[0]);
             ++i) {
            if (strcmp(SUPPLEMENT[i].def.action, profile_action) ||
                !layer_applies(SUPPLEMENT[i].def.context_layer, layer))
                continue;
            ++claims; found_id = SUPPLEMENT[i].def.id; found_cat = "v39";
            found_reason = !strcmp(SUPPLEMENT[i].ambiguity, "button")
                ? KBM_V39_R_AMBIGUOUS_BUTTON : KBM_V39_R_NONE;
        }
        if (claims == 1) {
            out->prompt_id = found_id;
            out->catalog = found_cat;
            out->reason = found_reason;
            out->cls = found_reason == KBM_V39_R_NONE
                ? KBM_V39_PLANNED : KBM_V39_AMBIGUOUS;
            return 0;
        }
        /* Mapped but no (or two) catalogue claims: real gap. */
        out->cls = KBM_V39_MISSING;
        out->reason = claims > 1 ? KBM_V39_R_AMBIGUOUS_BUTTON
                                 : KBM_V39_R_NO_PROFILE_ACTION;
        return 0;
    }

    /* Named gaps keep their specific reason. */
    for (size_t i = 0; i < sizeof(GAPS) / sizeof(GAPS[0]); ++i)
        if (GAPS[i].ctx == a->context &&
            !strcmp(GAPS[i].action_id, a->action_id)) {
            out->cls = KBM_V39_MISSING;
            out->reason = GAPS[i].reason;
            return 0;
        }

    /* By design: no discrete button prompt to swap. */
    if (!a->native_candidate) {
        out->cls = KBM_V39_NO_PROMPT;
        out->reason = KBM_V39_R_OUTSIDE_GAME;
    } else if (starts_with(a->ps_prompt, "left_stick") ||
               starts_with(a->ps_prompt, "right_stick")) {
        out->cls = KBM_V39_NO_PROMPT;
        out->reason = KBM_V39_R_ANALOG_STICK;
    } else if (!strcmp(a->fallback_pad, "wheel_macro")) {
        out->cls = KBM_V39_NO_PROMPT;
        out->reason = KBM_V39_R_WHEEL_MACRO;
    } else if (!strcmp(a->ps_prompt, "r2") ||
               !strcmp(a->ps_prompt, "l2")) {
        out->cls = KBM_V39_NO_PROMPT;
        out->reason = KBM_V39_R_ANALOG_AXIS;
    }
    /* else: stays faltando / no_profile_action (fail-closed). */
    return 0;
}

KbmV39Summary kbm_v39_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in) {
    KbmV39Summary s;
    memset(&s, 0, sizeof(s));
    size_t n = 0;
    (void)kbm_v24_actions(&n);
    s.total_actions = n;
    for (size_t i = 0; i < n; ++i) {
        KbmV39Entry e;
        if (kbm_v39_classify(i, &e) != 0) continue;
        switch (e.cls) {
        case KBM_V39_PLANNED: ++s.planned; break;
        case KBM_V39_AMBIGUOUS:
            ++s.ambiguous;
            if (e.reason == KBM_V39_R_NO_EXF_SIGNAL) ++s.ambiguous_exf;
            else ++s.ambiguous_button;
            break;
        case KBM_V39_NO_PROMPT:
            ++s.no_prompt;
            if (e.reason == KBM_V39_R_ANALOG_STICK) ++s.no_prompt_stick;
            else if (e.reason == KBM_V39_R_ANALOG_AXIS) ++s.no_prompt_axis;
            else if (e.reason == KBM_V39_R_WHEEL_MACRO) ++s.no_prompt_macro;
            else ++s.no_prompt_outside;
            break;
        default: ++s.missing; break;
        }
    }
    s.classified = s.planned + s.ambiguous + s.no_prompt;

    /* Catalogue prompts no inventory action anchors: the catalogue
     * covers beyond the v24 inventory (focus/phone/partner in
     * vehicle contexts, swim/parachute holster, ...). Counted so
     * the inventory gap is visible, not silently complete. */
    size_t n35 = 0, n38 = 0;
    const KbmV35PromptDef *p35 = kbm_v35_prompts(&n35);
    const KbmV38PromptDef *p38 = kbm_v38_prompts(&n38);
    s.supplement_total = sizeof(SUPPLEMENT) / sizeof(SUPPLEMENT[0]);
    s.coverage_total = n35 + n38 + s.supplement_total;
    for (size_t i = 0; i < n35 + n38 + s.supplement_total; ++i) {
        const char *id = i < n35 ? p35[i].id
            : i < n35 + n38 ? p38[i - n35].def.id
                            : SUPPLEMENT[i - n35 - n38].def.id;
        int anchored = 0;
        for (size_t j = 0; j < n && !anchored; ++j) {
            KbmV39Entry e;
            if (kbm_v39_classify(j, &e) == 0 &&
                !strcmp(e.prompt_id, id))
                anchored = 1;
        }
        if (!anchored) ++s.catalog_unanchored;
    }

    /* Live plan counts follow the v38 summary (toggle/kill/binding
     * gates); structural classification above never moves. */
    KbmV38Summary s38 = kbm_v38_summary(layout, p, in);
    s.coverage_planned = s38.coverage_planned;
    for (size_t i = 0; i < s.supplement_total; ++i) {
        KbmV38Resolution r;
        if (kbm_v38_resolve(layout, p, &SUPPLEMENT[i], in, &r) != 0)
            continue;
        if (r.plan_allowed) {
            ++s.supplement_planned;
            ++s.coverage_planned;
        } else if (!strcmp(r.reason, "ambiguous_button")) {
            ++s.supplement_ambiguous;
        }
    }
    return s;
}

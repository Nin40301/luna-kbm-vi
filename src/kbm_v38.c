/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v38.h"
#include <string.h>

/* Extended catalog: every entry names the profile action behind the
 * PS prompt, so the keycap follows the live binding (v35) and the
 * printed legend of the chosen layout (v37). ambiguity="button"
 * entries share button+context+gesture with another action and
 * refuse until a prompt signal distinguishes them (see header). */
#define P(id, ps, act, ctx, label, gest, amb, ms) \
    { { id, ps, act, ctx, 0, label }, gest, amb, ms }
static const KbmV38PromptDef PROMPTS[] = {
    /* On foot / everywhere */
    P("square_melee", "square", "melee", KBM_LAYER_FOOT,
      "Ameacar/golpe", "tap", "button", 0),
    P("l2_talk_hold", "l2", "talk", KBM_LAYER_FOOT,
      "Falar/conversar (segurar)", "hold", "none", 0),
    P("l3r3_focus", "l3_r3", "focus", KBM_LAYER_FOOT,
      "Modo foco/habilidade", "combo", "none", 0),
    P("dpad_down_objective", "dpad_down", "objective", KBM_LAYER_FOOT,
      "Objetivo/minimapa", "tap", "button", 0),
    P("hold_dpad_right_partner", "hold_dpad_right", "partner",
      KBM_LAYER_FOOT, "Parceiro/explosivos (segurar)", "hold",
      "gesture", 350),
    P("hold_dpad_down_suboptions", "hold_dpad_down", "suboptions",
      KBM_LAYER_FOOT, "Subopcoes (segurar)", "hold", "gesture", 0),
    P("hold_l1r1_inventory", "hold_l1_r1", "inventory", KBM_LAYER_FOOT,
      "Inventario (segurar)", "hold_combo", "none", 0),
    P("hold_character_switch", "hold_character", "character_switch",
      KBM_LAYER_FOOT, "Trocar personagem (segurar Alt)", "hold",
      "none", 0),
    P("options_pause", "options", "pause", KBM_LAYER_FOOT,
      "Pausa/opcoes", "tap", "none", 0),
    P("cross_accept", "cross", "accept", KBM_LAYER_FOOT,
      "Aceitar (menu/celular)", "tap", "button", 0),
    P("circle_back", "circle", "back", KBM_LAYER_FOOT,
      "Voltar (menu/celular)", "tap", "button", 0),
    P("dpad_left_shoulder", "dpad_left", "shoulder", KBM_LAYER_FOOT,
      "Trocar ombro", "tap", "button", 0),
    P("r3_throw_path", "r3", "throw_path", KBM_LAYER_FOOT,
      "Zoom/trajetoria de arremesso", "tap", "button", 0),
    P("r3_look_back", "r3", "look_back", KBM_LAYER_FOOT,
      "Olhar para tras", "tap", "button", 0),
    P("l3_run", "l3", "run", KBM_LAYER_FOOT,
      "Correr/esprintar (segurar)", "hold", "none", 0),
    /* Vehicle */
    P("cross_handbrake_vehicle", "cross", "veh_handbrake",
      KBM_LAYER_VEHICLE, "Freio de mao", "tap", "none", 0),
    P("l3_horn_vehicle", "l3", "veh_horn", KBM_LAYER_VEHICLE,
      "Buzina", "tap", "none", 0),
    P("circle_lights_vehicle", "circle", "veh_lights",
      KBM_LAYER_VEHICLE, "Farois", "tap", "none", 0),
    P("dpad_left_radio_prev_vehicle", "dpad_left", "veh_radio_prev",
      KBM_LAYER_VEHICLE, "Radio anterior", "tap", "button", 0),
    P("dpad_right_radio_next_vehicle", "dpad_right", "veh_radio_next",
      KBM_LAYER_VEHICLE, "Radio seguinte", "tap", "none", 0),
    P("hold_dpad_left_radio_off_vehicle", "hold_dpad_left",
      "veh_radio_off", KBM_LAYER_VEHICLE, "Radio desligar (segurar)",
      "hold", "button", 0),
    P("hold_dpad_left_trunk_vehicle", "hold_dpad_left", "veh_trunk",
      KBM_LAYER_VEHICLE, "Porta-malas/subopcoes (segurar)", "hold",
      "button", 0),
    P("dpad_up_phone_vehicle", "dpad_up", "veh_phone",
      KBM_LAYER_VEHICLE, "Celular no veiculo", "tap", "button", 0),
    P("hold_dpad_up_talk_vehicle", "hold_dpad_up", "veh_talk",
      KBM_LAYER_VEHICLE, "Falar no veiculo (segurar)", "hold",
      "gesture", 0),
    P("l3r3_focus_vehicle", "l3_r3", "veh_focus", KBM_LAYER_VEHICLE,
      "Modo foco no veiculo", "combo", "none", 0),
    P("hold_dpad_right_partner_vehicle", "hold_dpad_right",
      "veh_partner", KBM_LAYER_VEHICLE,
      "Explosivos/parceiro no veiculo (segurar)", "hold", "gesture",
      350),
    P("dpad_down_lower_vehicle", "dpad_down", "veh_lower",
      KBM_LAYER_VEHICLE, "Baixar suspensao", "tap", "button", 0),
    P("dpad_up_raise_vehicle", "dpad_up", "veh_raise",
      KBM_LAYER_VEHICLE, "Subir suspensao", "tap", "button", 0),
    /* Bicycle */
    P("circle_hop_bike", "circle", "bike_hop", KBM_LAYER_BIKE,
      "Salto da bicicleta", "tap", "none", 0),
    P("l3_bell_bike", "l3", "bike_bell", KBM_LAYER_BIKE,
      "Campainha", "tap", "none", 0),
    P("dpad_up_phone_bike", "dpad_up", "bike_phone", KBM_LAYER_BIKE,
      "Celular na bicicleta", "tap", "button", 0),
    P("hold_dpad_right_partner_bike", "hold_dpad_right",
      "bike_partner", KBM_LAYER_BIKE,
      "Explosivos/parceiro na bicicleta (segurar)", "hold", "gesture",
      350),
    P("l3r3_focus_bike", "l3_r3", "bike_focus", KBM_LAYER_BIKE,
      "Modo foco na bicicleta", "combo", "none", 0),
    /* Air */
    P("l3_gear_air", "l3", "air_gear_key", KBM_LAYER_AIR,
      "Trem de pouso", "tap", "none", 0),
    P("l3r3_focus_air", "l3_r3", "air_focus", KBM_LAYER_AIR,
      "Modo foco no aereo", "combo", "none", 0),
    /* Swim / parachute */
    P("r1_dive_swim", "r1", "swim_dive", KBM_LAYER_SWIM,
      "Mergulhar", "tap", "none", 0),
    P("l3_sprint_swim", "l3", "swim_sprint", KBM_LAYER_SWIM,
      "Nadar rapido (segurar)", "hold", "none", 0),
    P("l1_holster_parachute", "l1", "para_holster",
      KBM_LAYER_PARACHUTE, "Roda de armas no paraquedas (segurar)",
      "hold", "none", 0),
    /* Boat */
    P("l3_horn_boat", "l3", "boat_horn", KBM_LAYER_BOAT,
      "Buzina do barco", "tap", "none", 0),
    P("circle_lights_boat", "circle", "boat_lights", KBM_LAYER_BOAT,
      "Luzes do barco", "tap", "none", 0),
    P("hold_dpad_right_partner_boat", "hold_dpad_right",
      "boat_partner", KBM_LAYER_BOAT,
      "Explosivos/parceiro no barco (segurar)", "hold", "gesture",
      350),
    P("dpad_up_phone_boat", "dpad_up", "boat_phone", KBM_LAYER_BOAT,
      "Celular no barco", "tap", "none", 0),
    P("l3r3_focus_boat", "l3_r3", "boat_focus", KBM_LAYER_BOAT,
      "Modo foco no barco", "combo", "none", 0),
    P("hold_dpad_up_talk_boat", "hold_dpad_up", "boat_talk",
      KBM_LAYER_BOAT, "Falar no barco (segurar)", "hold", "gesture",
      0),
    /* Passenger */
    P("circle_duck_passenger", "circle", "pass_duck",
      KBM_LAYER_PASSENGER, "Agachar do passageiro", "tap", "none", 0),
    P("dpad_up_phone_passenger", "dpad_up", "pass_phone",
      KBM_LAYER_PASSENGER, "Celular do passageiro", "tap", "none", 0),
    P("hold_dpad_right_partner_passenger", "hold_dpad_right",
      "pass_partner", KBM_LAYER_PASSENGER,
      "Explosivos/parceiro do passageiro (segurar)", "hold",
      "gesture", 350),
    P("l3r3_focus_passenger", "l3_r3", "pass_focus",
      KBM_LAYER_PASSENGER, "Modo foco do passageiro", "combo", "none",
      0),
    P("square_weapon_passenger", "square", "pass_weapon",
      KBM_LAYER_PASSENGER, "Trocar arma do passageiro", "tap",
      "button", 0),
    /* Map */
    P("l3_map_return", "l3", "map_return", KBM_LAYER_MAP,
      "Voltar ao jogador no mapa", "tap", "none", 0),
    P("dpad_up_map_zoom_in", "dpad_up", "map_zoom_in", KBM_LAYER_MAP,
      "Zoom do mapa +", "tap", "button", 0),
    P("dpad_down_map_zoom_out", "dpad_down", "map_zoom_out",
      KBM_LAYER_MAP, "Zoom do mapa -", "tap", "button", 0),
};
#undef P

const KbmV38PromptDef *kbm_v38_prompts(size_t *count) {
    if (count) *count = sizeof(PROMPTS) / sizeof(PROMPTS[0]);
    return PROMPTS;
}

const KbmV38PromptDef *kbm_v38_prompt_by_id(const char *id) {
    if (!id) return NULL;
    for (size_t i = 0; i < sizeof(PROMPTS) / sizeof(PROMPTS[0]); ++i)
        if (!strcmp(PROMPTS[i].def.id, id)) return &PROMPTS[i];
    return NULL;
}

int kbm_v38_resolve(int layout, const KbmProfile *p,
                    const KbmV38PromptDef *def, const KbmV35Input *in,
                    KbmV38Resolution *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->def = def;
    out->reason = "action_missing";
    out->reason_pt = "prompt fora do catalogo v38";
    if (!def) return -1;
    if (kbm_v35_resolve(p, &def->def, in, &out->res) != 0) return -1;
    kbm_v37_plan(layout, &out->res, &out->plan);
    /* v36 only knows tap/hold by prompt id; the extended gesture
     * (combo/hold_combo/partner hold) is v38's to state. */
    out->plan.plan.gesture = def->gesture;
    out->plan_allowed = out->plan.plan.plan_allowed;
    out->reason = out->plan.plan.reason;
    out->reason_pt = out->plan.plan.reason_pt;
    /* Ambiguity gate last: toggle/kill/binding refusals keep their
     * own reason; an otherwise-plannable ambiguous prompt refuses
     * instead of guessing which action the button means here. */
    if (out->plan_allowed && !strcmp(def->ambiguity, "button")) {
        out->plan_allowed = 0;
        out->plan.plan.plan_allowed = 0;
        out->plan.plan.draw_allowed = 0;
        out->plan.plan.reason = "ambiguous_button";
        out->plan.plan.reason_pt =
            "mesmo botao/contexto/gesto de outra acao; sem sinal do "
            "prompt mantem o icone original";
        out->res.show_allowed = 0;
        out->res.draw_allowed = 0;
        out->res.would_show_key[0] = 0;
        out->res.reason = "ambiguous_button";
        out->res.reason_pt = out->plan.plan.reason_pt;
        out->reason = "ambiguous_button";
        out->reason_pt = out->plan.plan.reason_pt;
    }
    out->draw_allowed = out->plan_allowed && in && in->renderer_ready
                            ? 1 : 0;
    out->plan.plan.draw_allowed = out->draw_allowed;
    return 0;
}

int kbm_v38_resolve_id(int layout, const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV38Resolution *out) {
    const KbmV38PromptDef *def = kbm_v38_prompt_by_id(id);
    if (!def) {
        if (out) {
            memset(out, 0, sizeof(*out));
            out->reason = "action_missing";
            out->reason_pt = "prompt fora do catalogo v38";
        }
        return -1;
    }
    return kbm_v38_resolve(layout, p, def, in, out);
}

KbmV38Summary kbm_v38_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in) {
    KbmV38Summary s;
    memset(&s, 0, sizeof(s));
    size_t n = 0;
    const KbmV38PromptDef *defs = kbm_v38_prompts(&n);
    s.total = n;
    for (size_t i = 0; i < n; ++i) {
        KbmV38Resolution r;
        if (kbm_v38_resolve(layout, p, &defs[i], in, &r) != 0) continue;
        if (r.plan_allowed) ++s.planned;
        if (!strcmp(defs[i].gesture, "hold")) ++s.hold;
        else if (!strcmp(defs[i].gesture, "combo")) ++s.combo;
        else if (!strcmp(defs[i].gesture, "hold_combo"))
            ++s.hold_combo;
        if (!strcmp(defs[i].ambiguity, "gesture"))
            ++s.gesture_distinguished;
        if (!strcmp(r.reason, "ambiguous_button"))
            ++s.ambiguous_refused;
        if (r.res.resolved_key[0]) {
            ++s.labels_total;
            if (r.plan.plan.label_fits) ++s.labels_fit;
            if (r.plan.plan.width_units > s.max_width_units)
                s.max_width_units = r.plan.plan.width_units;
        }
    }
    KbmV37Summary s37 = kbm_v37_summary(layout, p, in);
    s.coverage_total = s37.total + s.total;
    s.coverage_planned = s37.planned + s.planned;
    return s;
}

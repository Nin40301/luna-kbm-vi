/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v35.h"
#include "kbm_keys.h"
#include <stdio.h>
#include <string.h>

/* One prompt at a time, action-first: each entry names the profile
 * action that produces the PS prompt in that context, so the keycap
 * follows whatever key is bound to that action right now. Triangle
 * entries need the proven E x F signal: the same button is interact
 * on foot and enter/exit vehicle, and button alone never decides. */
static const KbmV35PromptDef PROMPTS[] = {
    {"triangle_interact", "triangle", "interact", KBM_LAYER_FOOT, 1,
     "Interagir/pegar item"},
    {"triangle_vehicle", "triangle", "vehicle", KBM_LAYER_BOTH, 1,
     "Entrar/sair do veiculo"},
    {"cross_jump", "cross", "jump", KBM_LAYER_FOOT, 0, "Pular/trepar"},
    {"square_reload", "square", "reload", KBM_LAYER_FOOT, 0,
     "Recarregar"},
    {"circle_crouch", "circle", "crouch", KBM_LAYER_FOOT, 0,
     "Agachar/sigilo"},
    {"r1_cover", "r1", "cover", KBM_LAYER_FOOT, 0, "Cobertura"},
    {"l1_holster", "l1", "holster", KBM_LAYER_FOOT, 0,
     "Roda de armas (segurar)"},
    {"dpad_up_phone", "dpad_up", "phone", KBM_LAYER_FOOT, 0, "Celular"},
    {"dpad_left", "dpad_left", "dpad_left", KBM_LAYER_FOOT, 0,
     "D-pad esquerda"},
    {"dpad_down", "dpad_down", "dpad_down", KBM_LAYER_FOOT, 0,
     "D-pad baixo"},
    {"dpad_right", "dpad_right", "dpad_right", KBM_LAYER_FOOT, 0,
     "D-pad direita"},
    {"touchpad_map", "touchpad", "map", KBM_LAYER_BOTH, 0,
     "Mapa (segurar)"},
    {"l1_holster_vehicle", "l1", "veh_holster", KBM_LAYER_VEHICLE, 0,
     "Roda de armas no veiculo (segurar)"},
    {"square_reload_vehicle", "square", "veh_melee", KBM_LAYER_VEHICLE, 0,
     "Recarregar no veiculo"},
    {"l1_holster_bike", "l1", "bike_holster", KBM_LAYER_BIKE, 0,
     "Roda de armas na bicicleta (segurar)"},
    {"square_reload_bike", "square", "bike_melee", KBM_LAYER_BIKE, 0,
     "Recarregar na bicicleta"},
    {"l1_holster_air", "l1", "air_holster", KBM_LAYER_AIR, 0,
     "Roda de armas no aereo (segurar)"},
    {"dpad_right_air_interact", "dpad_right", "air_interact",
     KBM_LAYER_AIR, 0, "Interagir/contramedidas no aereo"},
    {"l1_holster_passenger", "l1", "pass_holster", KBM_LAYER_PASSENGER, 0,
     "Roda de armas do passageiro (segurar)"},
    {"square_reload_passenger", "square", "pass_reload",
     KBM_LAYER_PASSENGER, 0, "Recarregar do passageiro"},
    {"triangle_swim_interact", "triangle", "swim_interact", KBM_LAYER_SWIM,
     1, "Interagir na agua"},
    {"cross_swim_surface", "cross", "swim_surface", KBM_LAYER_SWIM, 0,
     "Sair a superficie"},
    {"l1_holster_swim", "l1", "swim_holster", KBM_LAYER_SWIM, 0,
     "Roda de armas nadando (segurar)"},
    {"cross_para_deploy", "cross", "para_deploy", KBM_LAYER_PARACHUTE, 0,
     "Abrir paraquedas"},
    {"triangle_para_cut", "triangle", "para_cut", KBM_LAYER_PARACHUTE, 1,
     "Soltar paraquedas"},
    {"l1_holster_boat", "l1", "boat_holster", KBM_LAYER_BOAT, 0,
     "Roda de armas no barco (segurar)"},
    {"dpad_right_map_index", "dpad_right", "map_index", KBM_LAYER_MAP, 0,
     "Abrir indice do mapa"},
    {"cross_map_waypoint", "cross", "map_waypoint", KBM_LAYER_MAP, 0,
     "Waypoint no mapa"},
    {"circle_map_back", "circle", "map_back", KBM_LAYER_MAP, 0,
     "Voltar no mapa"},
    {"touchpad_map_close", "touchpad", "map_close", KBM_LAYER_MAP, 0,
     "Fechar mapa"},
};

const KbmV35PromptDef *kbm_v35_prompts(size_t *count) {
    if (count) *count = sizeof(PROMPTS) / sizeof(PROMPTS[0]);
    return PROMPTS;
}

const KbmV35PromptDef *kbm_v35_prompt_by_id(const char *id) {
    if (!id) return NULL;
    for (size_t i = 0; i < sizeof(PROMPTS) / sizeof(PROMPTS[0]); ++i)
        if (!strcmp(PROMPTS[i].id, id)) return &PROMPTS[i];
    return NULL;
}

const char *kbm_v35_stage_prompt_id(int stage) {
    switch (stage) {
    case 1: return "triangle_vehicle";
    case 2: return "triangle_interact";
    case 3: return "cross_jump";
    case 4: return "square_reload";
    case 5: return "l1_holster";
    case 6: return "dpad_right";
    default: return NULL;
    }
}

/* Keycap text for one bound slot, with chord modifier. "" when unbound
 * or the code has no name (caller distinguishes via the raw code). */
static void keycap(char *dst, size_t n, uint8_t code, uint8_t mod) {
    if (!n) return;
    dst[0] = 0;
    if (!code) return;
    const char *name = kbm_key_name(code);
    if (!name) return;
    const char *prefix = mod == KBM_MOD_CTRL ? "CTRL+" :
                         mod == KBM_MOD_SHIFT ? "SHIFT+" : "";
    snprintf(dst, n, "%s%s", prefix, name);
}

static int layer_applies(int action_layer, int context_layer) {
    if (action_layer == context_layer) return 1;
    if (action_layer == KBM_LAYER_BOTH) return 1;
    /* Moto/boat inherit the vehicle table in the engine. */
    if ((context_layer == KBM_LAYER_MOTO ||
         context_layer == KBM_LAYER_BOAT) &&
        action_layer == KBM_LAYER_VEHICLE) return 1;
    return 0;
}

static void refuse(KbmV35Resolution *out, const char *reason,
                   const char *reason_pt) {
    out->show_allowed = 0;
    out->draw_allowed = 0;
    out->would_show_key[0] = 0;
    out->reason = reason;
    out->reason_pt = reason_pt;
}

int kbm_v35_resolve(const KbmProfile *p, const KbmV35PromptDef *def,
                    const KbmV35Input *in, KbmV35Resolution *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->def = def;
    out->source = "none";
    out->preset = "";
    out->in_current_context = -1;
    refuse(out, "action_missing", "acao do prompt nao existe no perfil");
    if (!p || !def || !in) return -1;
    out->preset = p->binding_preset;
    if (in->current_layer >= 0)
        out->in_current_context =
            layer_applies(def->context_layer, in->current_layer) ||
            def->context_layer == KBM_LAYER_BOTH ? 1 : 0;

    /* Find the action exactly once: a duplicated id is ambiguous and
     * must never be guessed by index. */
    int idx = -1, dup = 0;
    for (int i = 0; i < p->n && i < KBM_MAX_ACTIONS; ++i) {
        if (strcmp(p->a[i].id, def->action)) continue;
        if (idx >= 0) dup = 1;
        idx = i;
    }
    if (idx < 0) return 0;
    if (dup) {
        refuse(out, "ambiguous_action",
               "acao duplicada no perfil; nao adivinhar");
        return 0;
    }
    const KbmAction *a = &p->a[idx];
    if (!layer_applies(a->layer, def->context_layer) &&
        !(def->context_layer == KBM_LAYER_BOTH &&
          a->layer == KBM_LAYER_BOTH)) {
        refuse(out, "context_mismatch",
               "acao esta em outro contexto do perfil");
        return 0;
    }

    keycap(out->factory_key, sizeof(out->factory_key),
           p->def.key[idx][0] ? p->def.key[idx][0] : p->def.key[idx][1],
           a->mod);
    out->changed = a->key[0] != p->def.key[idx][0] ||
                   a->key[1] != p->def.key[idx][1];
    out->source = out->changed ? "binding" : "factory";

    int primary = a->key[0] ? 0 : 1;
    uint8_t code = a->key[primary];
    keycap(out->resolved_key, sizeof(out->resolved_key), code, a->mod);
    keycap(out->alt_key, sizeof(out->alt_key), a->key[1 - primary],
           a->mod);
    if (out->alt_key[0] &&
        !strcmp(out->alt_key, out->resolved_key))
        out->alt_key[0] = 0;

    /* Gate order: kill/toggle win over everything, then binding
     * sanity, then the E x F signal for triangle prompts. */
    if (in->kill_active) {
        refuse(out, "kill_switch", "kill switch ligado; mantem o prompt");
        return 0;
    }
    if (!in->toggle_on) {
        refuse(out, "toggle_off", "icones desligados; mantem o prompt");
        return 0;
    }
    if (!code) {
        refuse(out, "unbound", "acao sem tecla ligada; mantem o prompt");
        return 0;
    }
    if (kbm_key_reserved(code)) {
        refuse(out, "reserved_key",
               "tecla reservada da LUNA; mantem o prompt");
        return 0;
    }
    if (!out->resolved_key[0]) {
        refuse(out, "unknown_key", "tecla sem nome; mantem o prompt");
        return 0;
    }
    /* Hard conflict: another action in the same exact layer+modifier
     * shares the keycap key (v34 definition; intentional shadowing
     * across layers, e.g. F vehicle vs F parachute, is not one). */
    for (int i = 0; i < p->n && i < KBM_MAX_ACTIONS; ++i) {
        if (i == idx || p->a[i].layer != a->layer ||
            p->a[i].mod != a->mod) continue;
        if (p->a[i].key[0] != code && p->a[i].key[1] != code) continue;
        snprintf(out->conflict_action, sizeof(out->conflict_action),
                 "%s", p->a[i].id);
        refuse(out, "binding_conflict",
               "mesma tecla em outra acao do contexto; mantem o prompt");
        return 0;
    }
    if (def->needs_exf_signal && in->prompt_signal_ok != 1) {
        refuse(out, "no_exf_signal",
               "sem sinal E x F provado; triangulo nao decide sozinho");
        return 0;
    }
    out->show_allowed = 1;
    out->draw_allowed = in->renderer_ready ? 1 : 0;
    snprintf(out->would_show_key, sizeof(out->would_show_key), "%s",
             out->resolved_key);
    out->reason = "ok";
    out->reason_pt = in->renderer_ready
        ? "mostraria a tecla atual da acao"
        : "sombra mostraria a tecla atual; renderer ainda nao provado";
    return 0;
}

int kbm_v35_resolve_id(const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV35Resolution *out) {
    const KbmV35PromptDef *def = kbm_v35_prompt_by_id(id);
    if (!def) {
        if (out) {
            memset(out, 0, sizeof(*out));
            out->source = "none";
            out->preset = "";
            out->in_current_context = -1;
            refuse(out, "action_missing", "prompt fora do catalogo v35");
        }
        return -1;
    }
    return kbm_v35_resolve(p, def, in, out);
}

int kbm_v35_shadow_key(const KbmProfile *p, int would_show,
                       const KbmV35Input *in, char *key, size_t key_n,
                       const char **reason) {
    if (key && key_n) key[0] = 0;
    if (reason) *reason = "keep";
    /* KbmPrShow: 0 keep, 1 show E (interact), 2 show F (vehicle). */
    const char *id = would_show == 1 ? "triangle_interact" :
                     would_show == 2 ? "triangle_vehicle" : NULL;
    if (!id) return 0;
    KbmV35Resolution r;
    if (kbm_v35_resolve_id(p, id, in, &r) != 0) return 0;
    if (reason) *reason = r.reason;
    if (!r.show_allowed) return 0;
    if (key && key_n)
        snprintf(key, key_n, "%s", r.would_show_key);
    return 1;
}

KbmV35Summary kbm_v35_summary(const KbmProfile *p,
                              const KbmV35Input *in) {
    KbmV35Summary s;
    memset(&s, 0, sizeof(s));
    size_t n = 0;
    const KbmV35PromptDef *defs = kbm_v35_prompts(&n);
    s.total = n;
    for (size_t i = 0; i < n; ++i) {
        KbmV35Resolution r;
        if (kbm_v35_resolve(p, &defs[i], in, &r) != 0) {
            ++s.refused;
            continue;
        }
        if (r.resolved_key[0]) ++s.resolved;
        if (r.changed) ++s.changed;
        if (r.show_allowed) ++s.show_allowed;
        else ++s.refused;
    }
    return s;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v40.h"
#include <string.h>

/* Supplement for exactly the 15 v39 gaps. ambiguity="button"
 * entries share button+context with another action and refuse;
 * gesture entries are distinguished by tap vs hold in the engine. */
static const KbmV38PromptDef SUPPLEMENT[] = {
    {{"circle_dodge", "circle", "character_switch", KBM_LAYER_FOOT, 0,
      "Esquivar (toque Alt)"}, "tap", "gesture", 0},
    {{"hold_dpad_down_quick_navigation", "hold_dpad_down", "objective",
      KBM_LAYER_FOOT, 0, "Navegacao rapida (segurar Z)"},
     "hold", "gesture", 350},
    {{"tap_dpad_up_r1_waink_scan", "dpad_up_r1", "suboptions",
      KBM_LAYER_FOOT, 0, "Scan Waink (toque Y)"}, "tap", "gesture", 0},
    {{"hold_l2_r3_inspect", "l2_r3", "throw_path", KBM_LAYER_FOOT, 0,
      "Inspecionar (segurar Mouse3)"}, "hold", "gesture", 350},
    {{"circle_reject_call", "circle", "back", KBM_LAYER_FOOT, 0,
      "Recusar ligacao"}, "tap", "button", 0},
    {{"circle_reject_call_phone", "circle", "back", KBM_LAYER_FOOT, 0,
      "Recusar ligacao no celular"}, "tap", "button", 0},
    {{"dpad_up_menu_nav", "dpad_up", "phone", KBM_LAYER_FOOT, 0,
      "Menu: navegar para cima"}, "tap", "button", 0},
    {{"dpad_down_menu_nav", "dpad_down", "dpad_down", KBM_LAYER_FOOT, 0,
      "Menu: navegar para baixo"}, "tap", "button", 0},
    {{"dpad_left_menu_nav", "dpad_left", "dpad_left", KBM_LAYER_FOOT, 0,
      "Menu: navegar para a esquerda"}, "tap", "button", 0},
    {{"dpad_right_menu_nav", "dpad_right", "dpad_right", KBM_LAYER_FOOT, 0,
      "Menu: navegar para a direita"}, "tap", "button", 0},
    {{"dpad_up_phone_nav", "dpad_up", "phone", KBM_LAYER_FOOT, 0,
      "Celular: navegar para cima"}, "tap", "button", 0},
    {{"dpad_down_phone_nav", "dpad_down", "dpad_down", KBM_LAYER_FOOT, 0,
      "Celular: navegar para baixo"}, "tap", "button", 0},
    {{"dpad_left_phone_nav", "dpad_left", "dpad_left", KBM_LAYER_FOOT, 0,
      "Celular: navegar para a esquerda"}, "tap", "button", 0},
    {{"dpad_right_phone_nav", "dpad_right", "dpad_right", KBM_LAYER_FOOT, 0,
      "Celular: navegar para a direita"}, "tap", "button", 0},
    {{"l3_pedal_hard_bike", "l3", "bike_sprint", KBM_LAYER_BIKE, 0,
      "Pedalar forte (confirmar no console)"}, "hold", "button", 0},
};

const KbmV38PromptDef *kbm_v40_prompts(size_t *count) {
    if (count) *count = sizeof(SUPPLEMENT) / sizeof(SUPPLEMENT[0]);
    return SUPPLEMENT;
}
const KbmV38PromptDef *kbm_v40_prompt_by_id(const char *id) {
    if (!id) return NULL;
    for (size_t i = 0; i < sizeof(SUPPLEMENT) / sizeof(SUPPLEMENT[0]); ++i)
        if (!strcmp(SUPPLEMENT[i].def.id, id)) return &SUPPLEMENT[i];
    return NULL;
}
int kbm_v40_resolve(int layout, const KbmProfile *p,
                    const KbmV38PromptDef *def, const KbmV35Input *in,
                    KbmV38Resolution *out) {
    return kbm_v38_resolve(layout, p, def, in, out);
}
int kbm_v40_resolve_id(int layout, const KbmProfile *p, const char *id,
                       const KbmV35Input *in, KbmV38Resolution *out) {
    const KbmV38PromptDef *def = kbm_v40_prompt_by_id(id);
    if (!def) {
        if (out) {
            memset(out, 0, sizeof(*out));
            out->reason = "action_missing";
            out->reason_pt = "prompt fora do catalogo v40";
        }
        return -1;
    }
    return kbm_v38_resolve(layout, p, def, in, out);
}

/* Inventory gap -> v40 supplement prompt id. */
typedef struct { KbmV24Context ctx; const char *action; const char *id; } Gap;
static const Gap GAPS[] = {
    {KBM_V24_CTX_FOOT, "dodge", "circle_dodge"},
    {KBM_V24_CTX_FOOT, "quick_navigation",
     "hold_dpad_down_quick_navigation"},
    {KBM_V24_CTX_FOOT, "waink_scan", "tap_dpad_up_r1_waink_scan"},
    {KBM_V24_CTX_FOOT, "inspect", "hold_l2_r3_inspect"},
    {KBM_V24_CTX_FOOT, "reject_call", "circle_reject_call"},
    {KBM_V24_CTX_PHONE, "reject_call", "circle_reject_call_phone"},
    {KBM_V24_CTX_MENU, "nav_up", "dpad_up_menu_nav"},
    {KBM_V24_CTX_MENU, "nav_down", "dpad_down_menu_nav"},
    {KBM_V24_CTX_MENU, "nav_left", "dpad_left_menu_nav"},
    {KBM_V24_CTX_MENU, "nav_right", "dpad_right_menu_nav"},
    {KBM_V24_CTX_PHONE, "nav_up", "dpad_up_phone_nav"},
    {KBM_V24_CTX_PHONE, "nav_down", "dpad_down_phone_nav"},
    {KBM_V24_CTX_PHONE, "nav_left", "dpad_left_phone_nav"},
    {KBM_V24_CTX_PHONE, "nav_right", "dpad_right_phone_nav"},
    {KBM_V24_CTX_BICYCLE, "pedal_hard", "l3_pedal_hard_bike"},
};

int kbm_v40_classify(size_t index, KbmV40Entry *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->cls = KBM_V39_MISSING;
    out->reason = KBM_V39_R_NO_PROFILE_ACTION;
    out->prompt_id = ""; out->catalog = ""; out->profile_action = "";
    KbmV39Entry e;
    if (kbm_v39_classify(index, &e) != 0) return -1;
    out->action = e.action; out->cls = e.cls; out->reason = e.reason;
    out->prompt_id = e.prompt_id; out->catalog = e.catalog;
    out->profile_action = e.profile_action;
    if (e.cls != KBM_V39_MISSING) return 0;
    for (size_t i = 0; i < sizeof(GAPS) / sizeof(GAPS[0]); ++i) {
        if (GAPS[i].ctx != e.action->context ||
            strcmp(GAPS[i].action, e.action->action_id)) continue;
        const KbmV38PromptDef *def = kbm_v40_prompt_by_id(GAPS[i].id);
        if (!def) return 0;
        out->prompt_id = def->def.id;
        out->catalog = "v40";
        out->profile_action = def->def.action;
        if (!strcmp(def->ambiguity, "button")) {
            out->cls = KBM_V39_AMBIGUOUS;
            out->reason = e.reason ==
                KBM_V39_R_INVENTORY_PROFILE_CONFLICT
                ? e.reason : KBM_V39_R_AMBIGUOUS_BUTTON;
        } else {
            out->cls = KBM_V39_PLANNED;
            out->reason = KBM_V39_R_NONE;
        }
        return 0;
    }
    return 0;
}

KbmV40Summary kbm_v40_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in) {
    KbmV40Summary s; memset(&s, 0, sizeof(s));
    size_t n = 0; (void)kbm_v24_actions(&n);
    s.total_actions = n;
    for (size_t i = 0; i < n; ++i) {
        KbmV40Entry e;
        if (kbm_v40_classify(i, &e) != 0) continue;
        KbmV39Entry e39;
        if (kbm_v39_classify(i, &e39) == 0 &&
            e39.cls == KBM_V39_MISSING && e.cls != KBM_V39_MISSING)
            ++s.gaps_closed;
        switch (e.cls) {
        case KBM_V39_PLANNED: ++s.planned; break;
        case KBM_V39_AMBIGUOUS:
            ++s.ambiguous;
            if (e.reason == KBM_V39_R_NO_EXF_SIGNAL) ++s.ambiguous_exf;
            else ++s.ambiguous_button;
            break;
        case KBM_V39_NO_PROMPT: ++s.no_prompt; break;
        default: ++s.missing; break;
        }
    }
    s.classified = s.planned + s.ambiguous + s.no_prompt;
    KbmV39Summary s39 = kbm_v39_summary(layout, p, in);
    s.supplement_total = sizeof(SUPPLEMENT) / sizeof(SUPPLEMENT[0]);
    s.coverage_total = s39.coverage_total + s.supplement_total;
    s.coverage_planned = s39.coverage_planned;
    s.catalog_unanchored = s39.catalog_unanchored;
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

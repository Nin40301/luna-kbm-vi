/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_prompt_icons.h"
#include <string.h>

static KbmPromptStage clamp_stage(KbmPromptStage s) {
    if (s < KBM_PROMPT_STAGE_COLLECT) return KBM_PROMPT_STAGE_COLLECT;
    if (s > KBM_PROMPT_STAGE_DONE) return KBM_PROMPT_STAGE_DONE;
    return s;
}

const char *kbm_prompt_stage_name(KbmPromptStage s) {
    switch (clamp_stage(s)) {
    case KBM_PROMPT_STAGE_COLLECT: return "collect";
    case KBM_PROMPT_STAGE_TRIANGLE_F: return "triangle_f";
    case KBM_PROMPT_STAGE_E: return "e";
    case KBM_PROMPT_STAGE_SPACE: return "space";
    case KBM_PROMPT_STAGE_R: return "r";
    case KBM_PROMPT_STAGE_TAB: return "tab";
    case KBM_PROMPT_STAGE_DPAD: return "dpad";
    default: return "done";
    }
}
const char *kbm_prompt_stage_ps(KbmPromptStage s) {
    switch (clamp_stage(s)) {
    case KBM_PROMPT_STAGE_TRIANGLE_F: return "triangle";
    case KBM_PROMPT_STAGE_E: return "triangle_l1_cross";
    case KBM_PROMPT_STAGE_SPACE: return "cross";
    case KBM_PROMPT_STAGE_R: return "square";
    case KBM_PROMPT_STAGE_TAB: return "l1";
    case KBM_PROMPT_STAGE_DPAD: return "dpad";
    default: return "";
    }
}
const char *kbm_prompt_stage_pc(KbmPromptStage s) {
    switch (clamp_stage(s)) {
    case KBM_PROMPT_STAGE_TRIANGLE_F: return "F";
    case KBM_PROMPT_STAGE_E: return "E";
    case KBM_PROMPT_STAGE_SPACE: return "ESPACO";
    case KBM_PROMPT_STAGE_R: return "R";
    case KBM_PROMPT_STAGE_TAB: return "TAB";
    case KBM_PROMPT_STAGE_DPAD: return "SETAS";
    default: return "";
    }
}
const char *kbm_prompt_stage_action_pt(KbmPromptStage s) {
    switch (clamp_stage(s)) {
    case KBM_PROMPT_STAGE_TRIANGLE_F: return "Entrar/sair do veiculo";
    case KBM_PROMPT_STAGE_E: return "Interagir/pegar item";
    case KBM_PROMPT_STAGE_SPACE: return "Pular";
    case KBM_PROMPT_STAGE_R: return "Recarregar";
    case KBM_PROMPT_STAGE_TAB: return "Roda de armas";
    case KBM_PROMPT_STAGE_DPAD: return "Navegar/indice do mapa";
    default: return "";
    }
}

uint32_t kbm_prompt_icons_missing_mask(const KbmPromptEvidence *ev) {
    uint32_t m = 0;
    if (!ev) return 0xffu;
    if (strcmp(ev->title_id, KBM_PROMPT_ICONS_TITLE)) m |= KBM_PROMPT_NEED_TITLE;
    if (strcmp(ev->game_version, KBM_PROMPT_ICONS_VERSION)) m |= KBM_PROMPT_NEED_VERSION;
    if (ev->firmware < KBM_PROMPT_ICONS_FW_MIN || ev->firmware > KBM_PROMPT_ICONS_FW_MAX)
        m |= KBM_PROMPT_NEED_FIRMWARE;
    if (ev->prompt_signal_ok != 1) m |= KBM_PROMPT_NEED_SIGNAL;
    if (ev->signature_unique != 1) m |= KBM_PROMPT_NEED_SIGNATURE;
    if (ev->backup_verified != 1) m |= KBM_PROMPT_NEED_BACKUP;
    if (ev->user_approved != 1) m |= KBM_PROMPT_NEED_APPROVAL;
    if (ev->kill_switch_ready != 1) m |= KBM_PROMPT_NEED_KILL;
    return m;
}

KbmPromptDecision kbm_prompt_icons_decide(KbmPromptMode mode,
                                          KbmPromptStage stage,
                                          const KbmPromptEvidence *ev) {
    KbmPromptDecision d;
    memset(&d, 0, sizeof d);
    d.stage = clamp_stage(stage);
    d.ps_prompt = kbm_prompt_stage_ps(d.stage);
    d.pc_key = kbm_prompt_stage_pc(d.stage);
    d.action_pt = kbm_prompt_stage_action_pt(d.stage);
    d.reason = "collect_only";
    d.missing = "coleta automatica de title/versao/firmware";
    if (mode == KBM_PROMPT_MODE_OFF) { d.reason = "off"; d.missing = "ativar icones reais"; return d; }
    if (d.stage == KBM_PROMPT_STAGE_DONE) { d.reason = "done"; d.missing = ""; return d; }
    /* Collection is always allowed and read-only: it is how missing data
     * stops being a question for Miguel. */
    d.collect_only = 1;
    if (mode == KBM_PROMPT_MODE_COLLECT || d.stage == KBM_PROMPT_STAGE_COLLECT)
        return d;
    if (!ev) { d.reason = "no_evidence"; return d; }
    if (strcmp(ev->title_id, KBM_PROMPT_ICONS_TITLE)) {
        d.reason = "title_mismatch"; d.missing = "title ID do GTA coletado automaticamente"; return d;
    }
    if (strcmp(ev->game_version, KBM_PROMPT_ICONS_VERSION)) {
        d.reason = "version_mismatch"; d.missing = "versao exata do GTA coletada automaticamente"; return d;
    }
    if (ev->firmware < KBM_PROMPT_ICONS_FW_MIN || ev->firmware > KBM_PROMPT_ICONS_FW_MAX) {
        d.reason = "firmware_outside"; d.missing = "firmware 14.00-14.42 confirmado"; return d;
    }
    if (ev->user_approved != 1) {
        d.reason = "not_approved"; d.missing = "aprovacao do Miguel para esta etapa"; return d;
    }
    if (ev->kill_switch_ready != 1) {
        d.reason = "no_kill_switch"; d.missing = "kill/reversao definidos antes de comecar"; return d;
    }
    if (mode == KBM_PROMPT_MODE_OVERLAY) {
        if (ev->shellui_overlay_ok != 1) {
            d.reason = "overlay_not_proven";
            d.missing = "Exp2 SceShellUI provado neste firmware/stack";
            return d;
        }
        d.allowed = 1; d.collect_only = 0; d.reason = "overlay_allowed"; d.missing = "";
        return d;
    }
    /* Native glyph swap: the strictest gate. */
    if (ev->backup_verified != 1) {
        d.reason = "no_backup"; d.missing = "backup do save verificado fora do console"; return d;
    }
    if (ev->prompt_signal_ok != 1) {
        d.reason = "no_prompt_signal";
        d.missing = "Exp3 sinal de contexto do prompt (E vs F) legivel";
        return d;
    }
    if (ev->signature_unique != 1) {
        d.reason = "signature_not_unique";
        d.missing = "assinatura unica do prompt nesta versao";
        return d;
    }
    d.allowed = 1; d.collect_only = 0; d.reason = "native_allowed"; d.missing = "";
    return d;
}

KbmPromptCard kbm_prompt_icons_card(KbmPromptMode mode, KbmPromptStage stage,
                                    const KbmPromptEvidence *ev,
                                    int context_matches_stage) {
    KbmPromptCard c;
    memset(&c, 0, sizeof c);
    KbmPromptDecision d = kbm_prompt_icons_decide(mode, stage, ev);
    c.pc_key = d.pc_key;
    c.action_pt = d.action_pt;
    c.icon_file = "";
    /* Bottom-right prompt anchor used by GTA instructional prompts. */
    c.x_permille = 760; c.y_permille = 860; c.w_permille = 64; c.h_permille = 64;
    switch (clamp_stage(stage)) {
    case KBM_PROMPT_STAGE_TRIANGLE_F: c.icon_file = "key_f.png"; break;
    case KBM_PROMPT_STAGE_E: c.icon_file = "key_e.png"; break;
    case KBM_PROMPT_STAGE_SPACE: c.icon_file = "key_space.png"; break;
    case KBM_PROMPT_STAGE_R: c.icon_file = "key_r.png"; break;
    case KBM_PROMPT_STAGE_TAB: c.icon_file = "key_tab.png"; break;
    case KBM_PROMPT_STAGE_DPAD: c.icon_file = "key_arrows.png"; break;
    default: break;
    }
    c.visible = (d.allowed && context_matches_stage && c.icon_file[0]) ? 1 : 0;
    return c;
}

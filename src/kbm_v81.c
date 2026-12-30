/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v81 — one-glance startup readiness (see
 * kbm_v81.h). Pure C, no allocation, string compares only.
 */
#include "kbm_v81.h"
#include <stdio.h>
#include <string.h>

static const char *const kIds[KBM_V81_GATES] = {
    "usb", "keyboard", "mouse", "virtual",
    "physical", "gta", "raw"
};

const char *kbm_v81_gate_id(int gate)
{
    if (gate < 0 || gate >= KBM_V81_GATES) return "";
    return kIds[gate];
}

const char *kbm_v81_state_name(int state)
{
    switch (state) {
    case KBM_V81_OK: return "ok";
    case KBM_V81_WARN: return "warn";
    case KBM_V81_BLOCKED: return "blocked";
    default: return "waiting";
    }
}

static int eq(const char *a, const char *b)
{
    return a && strcmp(a, b) == 0;
}

static void set_verdict(KbmV81Diag *out, const char *verdict,
                        int blocker, const char *action_pt)
{
    snprintf(out->verdict, sizeof(out->verdict), "%s", verdict);
    if (blocker >= 0)
        snprintf(out->blocker_id, sizeof(out->blocker_id),
                 "%s", kIds[blocker]);
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", action_pt);
}

void kbm_v81_evaluate(const KbmV81Input *in, KbmV81Diag *out)
{
    memset(out, 0, sizeof(*out));
    out->gates_total = KBM_V81_GATES;
    if (!in || !in->collected) {
        set_verdict(out, "not_collected", -1,
                    "Sem coleta neste ambiente: abra a LUNA no "
                    "PS5 e siga a tela guiada.");
        return;
    }
    out->collected = 1;

    int gta_running = in->current_title[0] &&
                      in->selected_title[0] &&
                      eq(in->current_title, in->selected_title);
    int other_title = in->current_title[0] && !gta_running;
    int physical_on = in->physical_known &&
                      in->physical_on_count > 0;
    int launching = eq(in->launch_state, "launching") ||
                    eq(in->launch_state, "confirming");
    int manual = eq(in->launch_state, "manual_fallback") ||
                 eq(in->launch_state, "launch_failed");

    out->state[KBM_V81_GATE_USB] =
        in->receiver ? KBM_V81_OK : KBM_V81_WAITING;
    out->state[KBM_V81_GATE_KEYBOARD] =
        in->keyboard_ok ? KBM_V81_OK : KBM_V81_WAITING;
    out->state[KBM_V81_GATE_MOUSE] =
        in->mouse_ok ? KBM_V81_OK : KBM_V81_WAITING;
    out->state[KBM_V81_GATE_VIRTUAL] =
        in->paused ? KBM_V81_BLOCKED
                   : in->virtual_ok ? KBM_V81_OK
                                    : KBM_V81_WAITING;
    /* Physical pad: pre-launch it must be confirmed off.
     * With the GTA already running, a pad still on is a warn
     * (two inputs fighting), and no retroactive Enter is
     * demanded when it is already off/unknown. */
    out->state[KBM_V81_GATE_PHYSICAL] =
        physical_on ? (gta_running ? KBM_V81_WARN
                                   : KBM_V81_WAITING)
        : in->physical_off_confirmed || gta_running
            ? KBM_V81_OK
            : KBM_V81_WAITING;
    out->state[KBM_V81_GATE_GTA] =
        gta_running ? KBM_V81_OK
                    : other_title ? KBM_V81_BLOCKED
                                  : KBM_V81_WAITING;
    out->state[KBM_V81_GATE_RAW] =
        in->raw_active ? KBM_V81_OK
                       : gta_running ? KBM_V81_WARN
                                     : KBM_V81_WAITING;
    for (int i = 0; i < KBM_V81_GATES; i++)
        if (out->state[i] == KBM_V81_OK) out->gates_ok++;
    out->ready_to_play = gta_running && in->keyboard_ok &&
                         in->mouse_ok && in->virtual_ok &&
                         !in->paused;
    out->raw_ready = out->ready_to_play && in->raw_active;

    /* First blocker in play order. */
    if (in->paused || eq(in->status, "paused")) {
        set_verdict(out, "blocked_paused", KBM_V81_GATE_VIRTUAL,
                    "O DualSense virtual está pausado: aperte F6 "
                    "para voltar; não desligue o físico ainda.");
    } else if (!in->receiver) {
        set_verdict(out, "waiting_usb", KBM_V81_GATE_USB,
                    "Procurando teclado e mouse USB: confira os "
                    "dois cabos e deixe o DualSense físico ligado.");
    } else if (!in->keyboard_ok) {
        set_verdict(out, "waiting_keyboard",
                    KBM_V81_GATE_KEYBOARD,
                    "Prove o teclado na tela guiada: aperte W, A, "
                    "S, D, Enter e Esc.");
    } else if (!in->mouse_ok) {
        set_verdict(out, "waiting_mouse", KBM_V81_GATE_MOUSE,
                    "Prove o mouse na tela guiada: mexa para os "
                    "lados e para cima/baixo e clique esquerdo e "
                    "direito.");
    } else if (!in->virtual_ok) {
        set_verdict(out, "waiting_virtual",
                    KBM_V81_GATE_VIRTUAL,
                    "Ativando e provando o DualSense virtual: "
                    "não desligue o físico ainda.");
    } else if (other_title) {
        set_verdict(out, "blocked_other_title",
                    KBM_V81_GATE_GTA,
                    "Outro jogo/app está aberto: feche ele antes; "
                    "a LUNA não fecha outro jogo sozinha.");
    } else if (launching && !gta_running) {
        set_verdict(out, "launching_gta", KBM_V81_GATE_GTA,
                    "Abrindo o GTA VI automaticamente: aguarde "
                    "ele aparecer.");
    } else if (manual && !gta_running) {
        set_verdict(out, "manual_fallback", KBM_V81_GATE_GTA,
                    "A abertura automática não confirmou: abra o "
                    "GTA pelo menu com WASD/setas, Z/X e Enter; "
                    "teclado/mouse continuam ativos.");
    } else if (!gta_running && physical_on) {
        set_verdict(out, "waiting_physical_off",
                    KBM_V81_GATE_PHYSICAL,
                    "Tudo provado, mas o DualSense físico ainda "
                    "está ligado: segure o botão PS dele por "
                    "~10 s até a luz apagar e aperte Enter.");
    } else if (!gta_running && !in->physical_off_confirmed) {
        set_verdict(out, "waiting_physical_off",
                    KBM_V81_GATE_PHYSICAL,
                    "Tudo provado: segure o botão PS do "
                    "DualSense físico por ~10 s até a luz apagar "
                    "e aperte Enter; a LUNA abre o GTA sozinha.");
    } else if (!gta_running) {
        set_verdict(out, "ready_to_launch", KBM_V81_GATE_GTA,
                    "Pronto para abrir: aperte Enter no teclado "
                    "e a LUNA abre o GTA VI automaticamente.");
    } else if (physical_on) {
        set_verdict(out, "ready_physical_on",
                    KBM_V81_GATE_PHYSICAL,
                    "Dá para jogar, mas o DualSense físico ainda "
                    "está ligado e pode brigar com o virtual: "
                    "desligue ele segurando o botão PS por ~10 s.");
    } else if (!in->raw_active) {
        set_verdict(out, "ready_fallback", KBM_V81_GATE_RAW,
                    "Dá para jogar no analógico, mas a mira crua "
                    "1:1 não está ativa: confira a linha da "
                    "câmera/mira e mande foto se persistir.");
    } else {
        set_verdict(out, "ready_raw", -1,
                    "Pronto: GTA aberto, teclado/mouse no virtual "
                    "e mira crua 1:1 ativa. Bom jogo!");
    }
}

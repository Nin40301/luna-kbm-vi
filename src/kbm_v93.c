/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v93 — accessibility preset evaluation.
 * See kbm_v93.h.
 */
#include "kbm_v93.h"
#include <stdio.h>
#include <string.h>

static const char *const kNames[KBM_V93_COUNT] = {
    "TV legível", "mirar por toque", "correr por toque",
    "andar por toque", "agachar por toque",
    "roda de armas por toque", "acelerar por toque",
    "freio por toque"
};

const char *kbm_v93_name_pt(int i) {
    if (i < 0 || i >= KBM_V93_COUNT) return "";
    return kNames[i];
}

void kbm_v93_diag(const int *live, const int *saved,
                  int collected, KbmV93Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!collected || !live || !saved) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem coleta neste ambiente; no PS5 a linha mostra "
                 "quantas das 8 opções de acessibilidade estão ligadas");
        return;
    }
    out->collected = 1;
    size_t moff = 0;
    for (int i = 0; i < KBM_V93_COUNT; i++) {
        out->live[i] = live[i] ? 1 : 0;
        out->saved[i] = saved[i] ? 1 : 0;
        out->on_count += out->live[i];
        out->saved_on_count += out->saved[i];
        if (out->live[i] != out->saved[i]) out->save_pending = 1;
        if (!out->live[i]) {
            int w = snprintf(out->missing_pt + moff,
                             sizeof(out->missing_pt) - moff,
                             "%s%s", moff ? ", " : "", kNames[i]);
            if (w > 0) moff += (size_t)w;
            if (moff >= sizeof(out->missing_pt)) {
                moff = sizeof(out->missing_pt) - 1;
                break;
            }
        }
    }
    if (out->save_pending) {
        snprintf(out->verdict, sizeof(out->verdict), "save_pending");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "preset com %d de 8 ligadas agora, mas salvar falhou; "
                 "a LUNA tenta de novo sozinha e não finge que salvou",
                 out->on_count);
    } else if (out->on_count == KBM_V93_COUNT) {
        snprintf(out->verdict, sizeof(out->verdict), "preset_all_on");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "preset de acessibilidade ligado e salvo: as 8 opções "
                 "(TV legível e os 7 por toque) voltam ligadas no próximo boot");
    } else if (out->on_count == 0) {
        snprintf(out->verdict, sizeof(out->verdict), "preset_all_off");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "preset de acessibilidade desligado e salvo: segurar as "
                 "teclas igual à v93; ligar acende as 8 opções de uma vez");
    } else {
        snprintf(out->verdict, sizeof(out->verdict), "preset_partial");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "preset parcial: %d de 8 ligadas; faltam %s. "
                 "O botão do preset liga ou desliga o conjunto inteiro",
                 out->on_count, out->missing_pt);
    }
}

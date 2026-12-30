/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v89 — toggle walk remembered across boots.
 * See kbm_v89.h.
 */
#include "kbm_v89.h"
#include <stdio.h>
#include <string.h>

void kbm_v89_init(KbmV89State *s, int saved) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->saved = saved ? 1 : 0;
    s->live = s->saved;
    s->restored = 1;
    s->restored_on = s->saved;
}

int kbm_v89_set_live(KbmV89State *s, int on) {
    if (!s) return 0;
    on = on ? 1 : 0;
    if (s->live == on) return 0;
    s->live = on;
    s->restored = 0;
    s->toggles++;
    s->save_pending = s->live != s->saved;
    return 1;
}

void kbm_v89_record_save(KbmV89State *s, int ok) {
    if (!s) return;
    if (ok) {
        s->saved = s->live;
        s->save_pending = 0;
        s->saves_ok++;
    } else {
        /* Never claim saved: the divergence stays named and
         * the dirty-config loop retries the write. */
        s->save_pending = s->live != s->saved;
        s->saves_failed++;
    }
}

void kbm_v89_diag(const KbmV89State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  uint64_t latch_cancels, KbmV89Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem coleta neste ambiente; no PS5 a linha mostra "
                 "se andar por toque ficou salvo e se o andar está travado");
        return;
    }
    out->collected = 1;
    out->saved = s->saved;
    out->live = s->live;
    out->restored = s->restored;
    out->restored_on = s->restored_on;
    out->save_pending = s->save_pending;
    out->latch_active = s->live && latch_active ? 1 : 0;
    out->physical_down = physical_down ? 1 : 0;
    out->latch_presses = latch_presses;
    out->latch_resets = latch_resets;
    out->latch_cancels = latch_cancels;
    out->toggles = s->toggles;
    out->saves_ok = s->saves_ok;
    out->saves_failed = s->saves_failed;
    if (s->save_pending) {
        snprintf(out->verdict, sizeof(out->verdict), "save_pending");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "andar por toque %s agora, mas salvar falhou; a LUNA "
                 "tenta de novo sozinha e não finge que salvou",
                 s->live ? "ligado" : "desligado");
    } else if (s->live && out->latch_active) {
        snprintf(out->verdict, sizeof(out->verdict), "walk_latched");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "andar travado por toque: pode soltar o W; "
                 "apertar o W de novo ou o S para");
    } else if (s->live && s->restored_on && s->restored) {
        snprintf(out->verdict, sizeof(out->verdict), "on_restored");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "andar por toque voltou ligado do boot anterior: "
                 "um toque no W anda, outro toque ou o S para");
    } else if (s->live) {
        snprintf(out->verdict, sizeof(out->verdict), "on_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "andar por toque ligado e salvo: um toque no W "
                 "anda, outro toque ou o S para, também no próximo boot");
    } else {
        snprintf(out->verdict, sizeof(out->verdict), "off_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "andar por toque desligado e salvo: segurar o W "
                 "anda igual à v88; ligar dispensa segurar");
    }
}

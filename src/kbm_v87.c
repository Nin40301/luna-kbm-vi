/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v87 — toggle aim remembered across boots.
 * See kbm_v87.h.
 */
#include "kbm_v87.h"
#include <stdio.h>
#include <string.h>

void kbm_v87_init(KbmV87State *s, int saved) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->saved = saved ? 1 : 0;
    s->live = s->saved;
    s->restored = 1;
    s->restored_on = s->saved;
}

int kbm_v87_set_live(KbmV87State *s, int on) {
    if (!s) return 0;
    on = on ? 1 : 0;
    if (s->live == on) return 0;
    s->live = on;
    s->restored = 0;
    s->toggles++;
    s->save_pending = s->live != s->saved;
    return 1;
}

void kbm_v87_record_save(KbmV87State *s, int ok) {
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

void kbm_v87_diag(const KbmV87State *s, int collected,
                  int latch_active, int physical_down,
                  uint64_t latch_presses, uint64_t latch_resets,
                  KbmV87Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem coleta neste ambiente; no PS5 a linha mostra "
                 "se mirar por toque ficou salvo e se a mira está travada");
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
    out->toggles = s->toggles;
    out->saves_ok = s->saves_ok;
    out->saves_failed = s->saves_failed;
    if (s->save_pending) {
        snprintf(out->verdict, sizeof(out->verdict), "save_pending");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "mirar por toque %s agora, mas salvar falhou; a LUNA "
                 "tenta de novo sozinha e não finge que salvou",
                 s->live ? "ligado" : "desligado");
    } else if (s->live && out->latch_active) {
        snprintf(out->verdict, sizeof(out->verdict), "aim_latched");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "mira travada por toque: pode soltar o botão direito; "
                 "apertar de novo solta a mira");
    } else if (s->live && s->restored_on && s->restored) {
        snprintf(out->verdict, sizeof(out->verdict), "on_restored");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "mirar por toque voltou ligado do boot anterior: "
                 "um toque no botão direito mira, outro solta");
    } else if (s->live) {
        snprintf(out->verdict, sizeof(out->verdict), "on_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "mirar por toque ligado e salvo: um toque no botão "
                 "direito mira, outro solta, também no próximo boot");
    } else {
        snprintf(out->verdict, sizeof(out->verdict), "off_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "mirar por toque desligado e salvo: segurar o botão "
                 "direito mira igual à v86; ligar dispensa segurar");
    }
}

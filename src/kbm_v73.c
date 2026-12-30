/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v73 — anti-judder preference remembered across
 * boots. See kbm_v73.h.
 */
#include "kbm_v73.h"
#include <stdio.h>
#include <string.h>

void kbm_v73_init(KbmV73State *s, int saved) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->saved = saved ? 1 : 0;
    s->live = s->saved;
    s->restored = 1;
    s->restored_on = s->saved;
}

int kbm_v73_set_live(KbmV73State *s, int on) {
    if (!s) return 0;
    on = on ? 1 : 0;
    if (s->live == on) return 0;
    s->live = on;
    s->restored = 0;
    s->toggles++;
    s->save_pending = s->live != s->saved;
    return 1;
}

void kbm_v73_record_save(KbmV73State *s, int ok) {
    if (!s) return;
    if (ok) {
        s->saved = s->live;
        s->save_pending = 0;
        s->saves_ok++;
    } else {
        /* Never claim saved: the divergence stays named and the
         * dirty-config loop retries the write. */
        s->save_pending = s->live != s->saved;
        s->saves_failed++;
    }
}

void kbm_v73_diag(const KbmV73State *s, int collected,
                  KbmV73Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem coleta neste ambiente; no PS5 a linha mostra "
                 "se o anti-judder ficou salvo");
        return;
    }
    out->collected = 1;
    out->saved = s->saved;
    out->live = s->live;
    out->restored = s->restored;
    out->restored_on = s->restored_on;
    out->save_pending = s->save_pending;
    out->toggles = s->toggles;
    out->saves_ok = s->saves_ok;
    out->saves_failed = s->saves_failed;
    if (s->save_pending) {
        snprintf(out->verdict, sizeof(out->verdict), "save_pending");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "anti-judder %s agora, mas salvar falhou; a LUNA "
                 "tenta de novo sozinha e não finge que salvou",
                 s->live ? "ligado" : "desligado");
    } else if (s->live && s->restored_on && s->restored) {
        snprintf(out->verdict, sizeof(out->verdict), "on_restored");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "anti-judder voltou ligado do boot anterior; "
                 "Desligar volta pra mira crua 1:1 e fica salvo");
    } else if (s->live) {
        snprintf(out->verdict, sizeof(out->verdict), "on_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "anti-judder ligado e salvo: volta ligado no "
                 "próximo boot sem abrir ajuste nenhum");
    } else {
        snprintf(out->verdict, sizeof(out->verdict), "off_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "anti-judder desligado e salvo: mira crua 1:1, "
                 "igual à v72; ligar fica lembrado");
    }
}

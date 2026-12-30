/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v86 — TV-readable mode remembered across
 * boots. See kbm_v86.h.
 */
#include "kbm_v86.h"
#include <stdio.h>
#include <string.h>

void kbm_v86_init(KbmV86State *s, int saved) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->saved = saved ? 1 : 0;
    s->live = s->saved;
    s->restored = 1;
    s->restored_on = s->saved;
}

int kbm_v86_set_live(KbmV86State *s, int on) {
    if (!s) return 0;
    on = on ? 1 : 0;
    if (s->live == on) return 0;
    s->live = on;
    s->restored = 0;
    s->toggles++;
    s->save_pending = s->live != s->saved;
    return 1;
}

void kbm_v86_record_save(KbmV86State *s, int ok) {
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

void kbm_v86_diag(const KbmV86State *s, int collected,
                  KbmV86Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->font_pct = KBM_V86_FONT_PCT_OFF;
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "sem coleta neste ambiente; no PS5 a linha mostra "
                 "se o modo TV legível ficou salvo");
        return;
    }
    out->collected = 1;
    out->saved = s->saved;
    out->live = s->live;
    out->restored = s->restored;
    out->restored_on = s->restored_on;
    out->save_pending = s->save_pending;
    out->font_pct = s->live ? KBM_V86_FONT_PCT_ON : KBM_V86_FONT_PCT_OFF;
    out->high_contrast = s->live;
    out->toggles = s->toggles;
    out->saves_ok = s->saves_ok;
    out->saves_failed = s->saves_failed;
    if (s->save_pending) {
        snprintf(out->verdict, sizeof(out->verdict), "save_pending");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "modo TV legível %s agora, mas salvar falhou; a LUNA "
                 "tenta de novo sozinha e não finge que salvou",
                 s->live ? "ligado" : "desligado");
    } else if (s->live && s->restored_on && s->restored) {
        snprintf(out->verdict, sizeof(out->verdict), "on_restored");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "modo TV legível voltou ligado do boot anterior: "
                 "fonte grande e alto contraste sem abrir ajuste");
    } else if (s->live) {
        snprintf(out->verdict, sizeof(out->verdict), "on_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "modo TV legível ligado e salvo: fonte grande e "
                 "alto contraste voltam no próximo boot");
    } else {
        snprintf(out->verdict, sizeof(out->verdict), "off_saved");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "modo TV legível desligado e salvo: tela igual à "
                 "v85; ligar aumenta a fonte e fica lembrado");
    }
}

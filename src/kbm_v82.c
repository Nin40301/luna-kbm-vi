/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v82 — one-button diagnostic (see kbm_v82.h).
 * Pure C, no allocation, string compares only.
 */
#include "kbm_v82.h"
#include <stdio.h>
#include <string.h>

static int present(const char *s)
{
    return s && s[0] && strcmp(s, "not_collected") != 0;
}

static int eq(const char *a, const char *b)
{
    return a && strcmp(a, b) == 0;
}

/* Copy into dst replacing control characters (incl. CR/LF)
 * with spaces, so a verdict/next-step can never break the
 * one-line-per-part share text. */
static void clean(char *dst, size_t n, const char *src,
                  const char *fallback)
{
    if (!src || !src[0]) src = fallback;
    size_t i = 0;
    for (; src[i] && i + 1 < n; i++) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c < 0x20 || c == 0x7f) ? ' ' : (char)c;
    }
    dst[i] = 0;
}

static int startup_ready(const char *v)
{
    return eq(v, "ready_raw") || eq(v, "ready_fallback") ||
           eq(v, "ready_physical_on") ||
           eq(v, "ready_to_launch");
}

void kbm_v82_evaluate(const KbmV82Input *in, KbmV82Diag *out)
{
    memset(out, 0, sizeof(*out));
    if (!in) {
        snprintf(out->verdict, sizeof(out->verdict),
                 "not_collected");
        snprintf(out->next_action_pt,
                 sizeof(out->next_action_pt),
                 "Sem coleta neste ambiente: abra a LUNA no "
                 "PS5 e toque de novo em copiar diagnóstico.");
        snprintf(out->share_text_pt,
                 sizeof(out->share_text_pt),
                 "LUNA KBM VI v82 - diagnostico em 1 botao\n"
                 "veredito: not_collected\n"
                 "proximo passo: %s",
                 out->next_action_pt);
        return;
    }
    out->renderer_ready = in->renderer_ready ? 1 : 0;

    int have_startup = present(in->startup_verdict);
    int have_quality = present(in->quality_verdict);
    int have_combo = present(in->combo_verdict);
    out->collected = (have_startup || have_quality ||
                      have_combo) ? 1 : 0;
    out->share_ready = out->collected;

    char startup[48], blocker[32], quality[48], worst[32];
    char combo[48], snext[224], qnext[224], cnext[224];
    clean(startup, sizeof(startup), in->startup_verdict,
          "not_collected");
    clean(blocker, sizeof(blocker), in->startup_blocker, "-");
    clean(quality, sizeof(quality), in->quality_verdict,
          "not_collected");
    clean(worst, sizeof(worst), in->quality_worst, "-");
    clean(combo, sizeof(combo), in->combo_verdict,
          "not_collected");
    clean(snext, sizeof(snext), in->startup_next_pt,
          "seguir a tela guiada da LUNA");
    clean(qnext, sizeof(qnext), in->quality_next_pt,
          "rodar o teste guiado indicado na tela");
    clean(cnext, sizeof(cnext), in->combo_next_pt,
          "coletar de novo neste combo antes de reaproveitar "
          "prova antiga");

    const char *verdict;
    const char *worst_id = "";
    const char *next;
    if (!out->collected) {
        verdict = "not_collected";
        next = "Sem coleta neste ambiente: abra a LUNA no "
               "PS5 e toque de novo em copiar diagnóstico.";
    } else if (have_startup &&
               !startup_ready(in->startup_verdict)) {
        verdict = "blocked_startup";
        worst_id = blocker[0] != '-' ? blocker : "startup";
        next = snext;
    } else if (eq(in->quality_verdict, "pc_quality_fault")) {
        verdict = "quality_fault";
        worst_id = worst[0] != '-' ? worst : "quality";
        next = qnext;
    } else if (eq(in->combo_verdict,
                  "combo_changed_collect_only")) {
        verdict = "combo_collect_only";
        worst_id = "combo";
        next = cnext;
    } else if (!have_startup || !have_quality ||
               eq(in->startup_verdict, "ready_fallback") ||
               eq(in->startup_verdict, "ready_physical_on") ||
               eq(in->quality_verdict, "pc_quality_warn") ||
               eq(in->quality_verdict,
                  "pc_quality_incomplete")) {
        verdict = "ready_with_warnings";
        worst_id = eq(in->startup_verdict, "ready_fallback")
                       ? "raw"
                   : eq(in->startup_verdict,
                        "ready_physical_on")
                       ? "physical"
                   : (worst[0] != '-' ? worst : "quality");
        next = eq(in->startup_verdict, "ready_fallback") ||
                       eq(in->startup_verdict,
                          "ready_physical_on")
                   ? snext
                   : qnext;
    } else if (!out->renderer_ready) {
        verdict = "playable_icons_pending";
        worst_id = "icons";
        next = "Jogar: partida e qualidade ok. Icones de PC "
               "dentro do GTA ainda dependem da coleta no "
               "console; nao foram trocados ainda.";
    } else {
        verdict = "all_ready";
        next = "Tudo provado: e so jogar.";
    }
    snprintf(out->verdict, sizeof(out->verdict), "%s", verdict);
    snprintf(out->worst_id, sizeof(out->worst_id), "%s",
             worst_id);
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);

    snprintf(out->share_text_pt, sizeof(out->share_text_pt),
             "LUNA KBM VI v82 - diagnostico em 1 botao\n"
             "veredito: %s\n"
             "partida: %s (portoes %d/%d, pode jogar=%s, "
             "mira crua=%s, falta=%s)\n"
             "qualidade PC: %s (limpos %d/%d, pior=%s)\n"
             "combo: %s\n"
             "icones no GTA: %s (renderer_ready=%d)\n"
             "proximo passo: %s",
             out->verdict, startup,
             in->startup_gates_ok, in->startup_gates_total,
             in->ready_to_play ? "sim" : "nao",
             in->raw_ready ? "sim" : "nao", blocker,
             quality, in->quality_clean, in->quality_total,
             worst, combo,
             out->renderer_ready ? "trocados e provados"
                                 : "ainda nao trocados",
             out->renderer_ready, out->next_action_pt);
}

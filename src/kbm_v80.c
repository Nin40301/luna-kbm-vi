/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v80 — consolidated PC-quality verdict (see
 * kbm_v80.h). Pure C, no allocation, string compares only.
 */
#include "kbm_v80.h"
#include <stdio.h>
#include <string.h>

static const char *const kIds[KBM_V80_CHECKS] = {
    "tick", "raw_age", "dpi", "accel", "jitter",
    "click", "scroll", "aim", "flick", "key"
};

/* Worst-first by player impact: a dying aim/click/key switch
 * breaks play now; DPI/age/tick degrade feel. */
static const int kFaultOrder[KBM_V80_CHECKS] = {
    KBM_V80_CHECK_AIM, KBM_V80_CHECK_CLICK, KBM_V80_CHECK_KEY,
    KBM_V80_CHECK_ACCEL, KBM_V80_CHECK_FLICK,
    KBM_V80_CHECK_JITTER, KBM_V80_CHECK_SCROLL,
    KBM_V80_CHECK_DPI, KBM_V80_CHECK_RAW_AGE,
    KBM_V80_CHECK_TICK
};

/* Next guided test to run: hands-on tests first (they need
 * the player), tick/raw-age judge themselves while playing. */
static const int kPendingOrder[KBM_V80_CHECKS] = {
    KBM_V80_CHECK_DPI, KBM_V80_CHECK_ACCEL,
    KBM_V80_CHECK_JITTER, KBM_V80_CHECK_CLICK,
    KBM_V80_CHECK_AIM, KBM_V80_CHECK_SCROLL,
    KBM_V80_CHECK_FLICK, KBM_V80_CHECK_KEY,
    KBM_V80_CHECK_TICK, KBM_V80_CHECK_RAW_AGE
};

const char *kbm_v80_check_id(int check)
{
    if (check < 0 || check >= KBM_V80_CHECKS) return "";
    return kIds[check];
}

const char *kbm_v80_state_name(int state)
{
    switch (state) {
    case KBM_V80_CLEAN: return "clean";
    case KBM_V80_WARN: return "warn";
    case KBM_V80_INCONCLUSIVE: return "inconclusive";
    case KBM_V80_FAULT: return "fault";
    default: return "pending";
    }
}

static int eq(const char *a, const char *b)
{
    return a && strcmp(a, b) == 0;
}

static int has_suffix(const char *s, const char *suffix)
{
    size_t n = strlen(s), m = strlen(suffix);
    return n > m && strcmp(s + n - m, suffix) == 0;
}

int kbm_v80_classify(int check, const char *verdict,
                     int dpi_deviation_pct)
{
    if (!verdict || !verdict[0]) return KBM_V80_PENDING;
    if (eq(verdict, "not_collected") || eq(verdict, "idle") ||
        eq(verdict, "cancelled") || eq(verdict, "measuring") ||
        eq(verdict, "settling") || eq(verdict, "warming_up") ||
        eq(verdict, "waiting_injection") ||
        eq(verdict, "waiting_raw") ||
        eq(verdict, "armed_waiting_move") ||
        strncmp(verdict, "refused_", 8) == 0)
        return KBM_V80_PENDING;
    if (eq(verdict, "inconclusive_repeat"))
        return KBM_V80_INCONCLUSIVE;
    if (check == KBM_V80_CHECK_DPI &&
        (eq(verdict, "measured_ok") || eq(verdict, "applied"))) {
        int dev = dpi_deviation_pct < 0 ? -dpi_deviation_pct
                                        : dpi_deviation_pct;
        return dev <= KBM_V80_DPI_CLEAN_MAX_DEV_PCT
                   ? KBM_V80_CLEAN : KBM_V80_WARN;
    }
    if (eq(verdict, "stable") || eq(verdict, "fresh") ||
        eq(verdict, "linear_ok") || has_suffix(verdict, "_clean"))
        return KBM_V80_CLEAN;
    if (eq(verdict, "wake_late") || eq(verdict, "work_heavy") ||
        eq(verdict, "batched") || eq(verdict, "jitter_low"))
        return KBM_V80_WARN;
    if (eq(verdict, "skipped_deadlines") ||
        eq(verdict, "delayed") || eq(verdict, "stale_dropped") ||
        eq(verdict, "jitter_high") ||
        has_suffix(verdict, "_suspected"))
        return KBM_V80_FAULT;
    return KBM_V80_PENDING; /* unknown verdict: never clean */
}

static const char *fault_action_pt(int check)
{
    switch (check) {
    case KBM_V80_CHECK_AIM:
        return "O botão de mirar está soltando sozinho: limpe ou "
               "troque o mouse, ou passe mirar para um botão são.";
    case KBM_V80_CHECK_CLICK:
        return "O clique esquerdo está duplicando ou soltando "
               "sozinho: limpe ou troque o mouse.";
    case KBM_V80_CHECK_KEY:
        return "A tecla W está falhando: limpe ou troque o "
               "teclado, ou remapeie o movimento para uma tecla sã.";
    case KBM_V80_CHECK_ACCEL:
        return "O mouse tem aceleração escondida: desligue a "
               "aceleração no mouse ou troque de mouse.";
    case KBM_V80_CHECK_FLICK:
        return "O sensor perde movimento no giro rápido: baixe o "
               "DPI no mouse, suba o polling ou troque a superfície.";
    case KBM_V80_CHECK_JITTER:
        return "O mouse treme ou anda parado: troque a superfície/"
               "mousepad e limpe o sensor.";
    case KBM_V80_CHECK_SCROLL:
        return "A roda está pulando para trás ou dobrando: limpe "
               "ou troque o mouse, ou tire arma/zoom da roda.";
    case KBM_V80_CHECK_RAW_AGE:
        return "Movimento velho está chegando na câmera: confira "
               "o polling do mouse e jogue de novo para confirmar.";
    case KBM_V80_CHECK_TICK:
        return "O injetor está pulando batimentos: jogue de novo "
               "e mande foto das linhas v66 e v80.";
    default:
        return "Confira a linha do teste com defeito e mande foto.";
    }
}

static const char *warn_action_pt(int check, int dpi_dev_pct)
{
    switch (check) {
    case KBM_V80_CHECK_DPI:
        (void)dpi_dev_pct;
        return "O DPI medido difere do informado: aplique o DPI "
               "medido na tela do teste para a câmera bater o "
               "cm/360 prometido.";
    case KBM_V80_CHECK_RAW_AGE:
        return "O movimento espera em lote antes da câmera: "
               "mouse de polling baixo; subir o polling ajuda.";
    case KBM_V80_CHECK_TICK:
        return "O batimento da LUNA atrasa um pouco: jogue e "
               "confira se a linha v66 melhora.";
    case KBM_V80_CHECK_JITTER:
        return "Tremor leve com o mouse parado: troque a "
               "superfície e repita o teste de tremor.";
    default:
        return "Confira a linha do teste em alerta.";
    }
}

static const char *pending_action_pt(int check)
{
    switch (check) {
    case KBM_V80_CHECK_DPI:
        return "Falta medir o DPI real: faça o arraste guiado "
               "de DPI na tela do teste.";
    case KBM_V80_CHECK_ACCEL:
        return "Falta o teste de aceleração: arraste lento e "
               "rápido na tela do teste.";
    case KBM_V80_CHECK_JITTER:
        return "Falta o teste de tremor: mão fora do mouse por "
               "3 segundos na tela do teste.";
    case KBM_V80_CHECK_CLICK:
        return "Falta o teste do clique esquerdo na tela do teste.";
    case KBM_V80_CHECK_AIM:
        return "Falta o teste do botão de mirar na tela do teste.";
    case KBM_V80_CHECK_SCROLL:
        return "Falta o teste da roda do mouse na tela do teste.";
    case KBM_V80_CHECK_FLICK:
        return "Falta o teste de flick rápido na tela do teste.";
    case KBM_V80_CHECK_KEY:
        return "Falta o teste da tecla W na tela do teste.";
    case KBM_V80_CHECK_TICK:
    case KBM_V80_CHECK_RAW_AGE:
        return "Jogue cerca de 1 minuto no GTA: cadência e idade "
               "do movimento se medem sozinhas.";
    default:
        return "Complete os testes na tela do teste.";
    }
}

void kbm_v80_evaluate(const KbmV80Input *in, KbmV80Diag *out)
{
    memset(out, 0, sizeof(*out));
    out->total = KBM_V80_CHECKS;
    out->worst_check = -1;
    out->worst_state = KBM_V80_PENDING;
    int any_provider = 0;
    for (int i = 0; i < KBM_V80_CHECKS; i++) {
        const char *v = in ? in->verdict[i] : NULL;
        if (v && v[0] && !eq(v, "not_collected"))
            any_provider = 1;
        int st = kbm_v80_classify(i, v,
                                  in ? in->dpi_deviation_pct : 0);
        out->state[i] = st;
        switch (st) {
        case KBM_V80_CLEAN: out->clean++; break;
        case KBM_V80_WARN: out->warn++; break;
        case KBM_V80_FAULT: out->fault++; break;
        case KBM_V80_INCONCLUSIVE: out->inconclusive++; break;
        default: out->pending++; break;
        }
    }
    out->collected = any_provider;
    out->judged = out->clean + out->warn + out->fault +
                  out->inconclusive;
    if (!any_provider) {
        snprintf(out->verdict, sizeof(out->verdict),
                 "not_collected");
        snprintf(out->next_action_pt,
                 sizeof(out->next_action_pt),
                 "Sem coleta neste ambiente: abra a LUNA no PS5 "
                 "e jogue cerca de 1 minuto.");
        return;
    }
    /* Worst first: fault, then warn, then inconclusive,
     * then the next pending guided test. */
    static const int kSeverity[4] = {
        KBM_V80_FAULT, KBM_V80_WARN, KBM_V80_INCONCLUSIVE,
        KBM_V80_PENDING
    };
    for (int s = 0; s < 4 && out->worst_check < 0; s++) {
        const int *order = (kSeverity[s] == KBM_V80_PENDING)
                               ? kPendingOrder : kFaultOrder;
        for (int i = 0; i < KBM_V80_CHECKS; i++) {
            if (out->state[order[i]] == kSeverity[s]) {
                out->worst_check = order[i];
                out->worst_state = kSeverity[s];
                break;
            }
        }
    }
    if (out->fault > 0) {
        snprintf(out->verdict, sizeof(out->verdict),
                 "pc_quality_fault");
        snprintf(out->next_action_pt,
                 sizeof(out->next_action_pt), "%s",
                 fault_action_pt(out->worst_check));
    } else if (out->warn > 0) {
        snprintf(out->verdict, sizeof(out->verdict),
                 "pc_quality_warn");
        snprintf(out->next_action_pt,
                 sizeof(out->next_action_pt), "%s",
                 warn_action_pt(out->worst_check,
                                in ? in->dpi_deviation_pct : 0));
    } else if (out->inconclusive > 0 || out->pending > 0) {
        snprintf(out->verdict, sizeof(out->verdict),
                 "pc_quality_incomplete");
        if (out->worst_state == KBM_V80_INCONCLUSIVE)
            snprintf(out->next_action_pt,
                     sizeof(out->next_action_pt),
                     "Um teste ficou inconclusivo: repita o teste "
                     "de %s na tela do teste.",
                     kIds[out->worst_check]);
        else
            snprintf(out->next_action_pt,
                     sizeof(out->next_action_pt), "%s",
                     pending_action_pt(out->worst_check));
    } else {
        snprintf(out->verdict, sizeof(out->verdict),
                 "pc_quality_ok");
        out->worst_check = -1;
        out->worst_state = KBM_V80_CLEAN;
        snprintf(out->next_action_pt,
                 sizeof(out->next_action_pt),
                 "Qualidade PC completa e limpa: é só jogar.");
    }
    if (out->worst_check >= 0)
        snprintf(out->worst_id, sizeof(out->worst_id), "%s",
                 kIds[out->worst_check]);
}

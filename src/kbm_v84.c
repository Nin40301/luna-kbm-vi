/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v84 — recovery time (see kbm_v84.h). */
#include "kbm_v84.h"
#include <stdio.h>
#include <string.h>

void kbm_v84_reset(KbmV84State *st)
{
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->last_recovery_s = -1;
}

static void copy_id(char *dst, size_t n, const char *src)
{
    if (!src || !src[0]) src = "unknown";
    snprintf(dst, n, "%s", src);
}

void kbm_v84_sample(KbmV84State *st, const KbmV84Sample *in,
                    KbmV84Diag *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->last_recovery_s = -1;
    if (!st || !in || !in->collected) {
        snprintf(out->verdict, sizeof out->verdict,
                 "not_collected");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "sem amostra do console ainda: abrir a tela "
                 "do teste com a LUNA rodando");
        if (st) {
            out->episodes = st->episodes;
            out->recoveries = st->recoveries;
            /* zero-initialised static state has no proof */
            out->last_recovery_s = st->samples ?
                st->last_recovery_s : -1;
            out->worst_recovery_s = st->worst_recovery_s;
            out->total_down_s = st->total_down_s;
            out->unobserved_episodes = st->unobserved_episodes;
            out->gaps = st->gaps;
            out->restarts = st->restarts;
            out->samples = st->samples;
            snprintf(out->blocker_id, sizeof out->blocker_id,
                     "%s", st->down_blocker_id);
        }
        return;
    }
    out->collected = 1;

    if (st->seen && in->uptime_s < st->last_uptime_s) {
        /* Bridge restarted: new session, never merge. */
        unsigned restarts = st->restarts + 1;
        kbm_v84_reset(st);
        st->restarts = restarts;
    }
    if (!st->seen) {
        st->seen = 1;
        st->last_uptime_s = in->uptime_s;
        st->last_ready_raw = 0;
        st->last_recovery_s = -1;
    }
    uint32_t delta = in->uptime_s - st->last_uptime_s;
    int gap = delta > KBM_V84_GAP_S;
    if (gap) {
        /* Timing across an unobserved gap would be invented:
         * void any open episode, count it, never credit it. */
        st->gaps++;
        if (st->down_active) {
            st->down_active = 0;
            st->unobserved_episodes++;
            st->last_unobserved = 1;
        }
        st->last_ready_raw = 0;
    }

    if (in->ready_raw) {
        st->ever_ready_raw = 1;
        if (st->down_active) {
            uint32_t down = in->uptime_s - st->down_start_s;
            st->down_active = 0;
            st->recoveries++;
            st->last_recovery_s = (int32_t)down;
            if (down > st->worst_recovery_s)
                st->worst_recovery_s = down;
            st->total_down_s += down;
            st->last_unobserved = 0;
        }
    } else if (st->last_ready_raw && !gap) {
        /* Observed loss of ready_raw: episode starts, the
         * first blocker is the named cause. */
        st->down_active = 1;
        st->down_start_s = in->uptime_s;
        st->episodes++;
        copy_id(st->down_blocker_id,
                sizeof st->down_blocker_id,
                in->blocker_id && in->blocker_id[0] ?
                    in->blocker_id : in->startup_verdict);
    }
    st->last_ready_raw = in->ready_raw ? 1 : 0;
    st->last_uptime_s = in->uptime_s;
    st->samples++;

    out->down_now = st->down_active;
    out->current_down_s = st->down_active &&
        in->uptime_s > st->down_start_s ?
        in->uptime_s - st->down_start_s : 0;
    out->episodes = st->episodes;
    out->recoveries = st->recoveries;
    out->last_recovery_s = st->last_recovery_s;
    out->worst_recovery_s = st->worst_recovery_s;
    out->total_down_s = st->total_down_s;
    out->unobserved_episodes = st->unobserved_episodes;
    out->gaps = st->gaps;
    out->restarts = st->restarts;
    out->samples = st->samples;
    snprintf(out->blocker_id, sizeof out->blocker_id, "%s",
             st->down_blocker_id);

    if (st->down_active && out->current_down_s > KBM_V84_SLOW_S) {
        snprintf(out->verdict, sizeof out->verdict, "down_long");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "sem mira crua ha %u s (motivo: %s): seguir a "
                 "linha pronto para jogar v81, nao esta se "
                 "recuperando sozinho",
                 out->current_down_s,
                 st->down_blocker_id[0] ?
                     st->down_blocker_id : "unknown");
    } else if (st->down_active) {
        snprintf(out->verdict, sizeof out->verdict, "down_now");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "mira crua caiu ha %u s (motivo: %s): esperar "
                 "voltar ou seguir a linha pronto para jogar "
                 "v81",
                 out->current_down_s,
                 st->down_blocker_id[0] ?
                     st->down_blocker_id : "unknown");
    } else if (in->ready_raw && st->last_unobserved) {
        snprintf(out->verdict, sizeof out->verdict,
                 "recovery_unobserved");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "voltou, mas a tela ficou fechada no meio: o "
                 "tempo de recuperacao nao foi provado, deixar "
                 "a tela aberta da proxima vez");
    } else if (in->ready_raw && st->recoveries &&
               st->last_recovery_s >= 0 &&
               (uint32_t)st->last_recovery_s <= KBM_V84_FAST_S) {
        snprintf(out->verdict, sizeof out->verdict,
                 "recovered_fast");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "recuperou sozinho em %d s: plug and play "
                 "funcionando, seguir jogando",
                 st->last_recovery_s);
    } else if (in->ready_raw && st->recoveries &&
               st->last_recovery_s > (int32_t)KBM_V84_SLOW_S) {
        snprintf(out->verdict, sizeof out->verdict,
                 "recovered_slow");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "voltou, mas demorou %d s (motivo: %s): se "
                 "repetir, colar o diagnostico em 1 botao v82",
                 st->last_recovery_s,
                 st->down_blocker_id[0] ?
                     st->down_blocker_id : "unknown");
    } else if (in->ready_raw && st->recoveries) {
        snprintf(out->verdict, sizeof out->verdict, "recovered");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "recuperou em %d s: seguir jogando",
                 st->last_recovery_s);
    } else if (in->ready_raw) {
        snprintf(out->verdict, sizeof out->verdict,
                 "ready_no_interruption");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "mira crua ativa e nenhuma queda nesta sessao: "
                 "nada a recuperar");
    } else if (st->ever_ready_raw && st->last_unobserved) {
        snprintf(out->verdict, sizeof out->verdict,
                 "down_unobserved");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "a mira crua caiu e a tela ficou fechada no "
                 "meio (motivo: %s): seguir a linha pronto "
                 "para jogar v81",
                 st->down_blocker_id[0] ?
                     st->down_blocker_id : "unknown");
    } else if (in->ready_to_play) {
        snprintf(out->verdict, sizeof out->verdict,
                 "fallback_session");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "jogavel mas sem mira crua 1:1: recuperacao de "
                 "verdade so conta quando a mira crua volta");
    } else {
        snprintf(out->verdict, sizeof out->verdict,
                 "waiting_ready");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "ainda nao esta pronto para jogar: seguir a "
                 "tela guiada ate a mira crua ativar");
    }
}

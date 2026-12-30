/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v83 — session stability (see kbm_v83.h). */
#include "kbm_v83.h"
#include <stdio.h>
#include <string.h>

void kbm_v83_reset(KbmV83State *st)
{
    if (st) memset(st, 0, sizeof(*st));
}

static void copy_id(char *dst, size_t n, const char *src)
{
    if (!src || !src[0]) src = "unknown";
    snprintf(dst, n, "%s", src);
}

static void finish_streak(KbmV83State *st, uint32_t at_s)
{
    if (!st->streak_active) return;
    if (at_s > st->streak_start_s) {
        uint32_t len = at_s - st->streak_start_s;
        if (len > st->longest_streak_s)
            st->longest_streak_s = len;
    }
    st->streak_active = 0;
}

void kbm_v83_sample(KbmV83State *st, const KbmV83Sample *in,
                    KbmV83Diag *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->goal_s = KBM_V83_GOAL_S;
    if (!st || !in || !in->collected) {
        snprintf(out->verdict, sizeof out->verdict,
                 "not_collected");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "sem amostra do console ainda: abrir a tela "
                 "do teste com a LUNA rodando");
        if (st) {
            out->longest_streak_s = st->longest_streak_s;
            out->total_ready_s = st->total_ready_s;
            out->interruptions = st->interruptions;
            copy_id(out->last_interrupt_id,
                    sizeof out->last_interrupt_id,
                    st->last_interrupt_id[0] ?
                        st->last_interrupt_id : "");
            if (!st->last_interrupt_id[0])
                out->last_interrupt_id[0] = '\0';
            out->gaps = st->gaps;
            out->unobserved_s = st->unobserved_s;
            out->restarts = st->restarts;
            out->samples = st->samples;
        }
        return;
    }
    out->collected = 1;

    if (st->seen && in->uptime_s < st->last_uptime_s) {
        /* Bridge restarted: new session, never merge counters. */
        unsigned restarts = st->restarts + 1;
        kbm_v83_reset(st);
        st->restarts = restarts;
    }
    if (!st->seen) {
        st->seen = 1;
        st->first_uptime_s = in->uptime_s;
        st->last_uptime_s = in->uptime_s;
        st->last_ready_raw = 0;
    }
    uint32_t delta = in->uptime_s - st->last_uptime_s;
    int gap = delta > KBM_V83_GAP_S;
    if (gap) {
        /* Continuity was not observed: the proven streak ends
         * at the last seen sample, the gap is unobserved. */
        finish_streak(st, st->last_uptime_s);
        st->gaps++;
        st->unobserved_s += delta;
        st->last_ready_raw = 0;
    } else if (st->last_ready_raw && delta) {
        st->total_ready_s += delta;
    }

    if (in->ready_raw) {
        st->ever_ready_raw = 1;
        if (!st->streak_active) {
            st->streak_active = 1;
            st->streak_start_s = in->uptime_s;
        }
    } else if (st->last_ready_raw && !gap) {
        /* Observed loss of ready_raw: name the first blocker. */
        finish_streak(st, in->uptime_s);
        st->interruptions++;
        copy_id(st->last_interrupt_id,
                sizeof st->last_interrupt_id,
                in->blocker_id && in->blocker_id[0] ?
                    in->blocker_id : in->startup_verdict);
    } else if (st->streak_active && gap) {
        /* already finished above */
    }
    st->last_ready_raw = in->ready_raw ? 1 : 0;
    st->last_uptime_s = in->uptime_s;
    st->samples++;

    uint32_t streak = 0;
    if (st->streak_active && in->uptime_s > st->streak_start_s)
        streak = in->uptime_s - st->streak_start_s;
    if (streak > st->longest_streak_s)
        st->longest_streak_s = streak;

    out->streak_s = streak;
    out->longest_streak_s = st->longest_streak_s;
    out->total_ready_s = st->total_ready_s;
    out->session_s = in->uptime_s - st->first_uptime_s;
    out->goal_pct = (int)((st->longest_streak_s * 100u) /
                          KBM_V83_GOAL_S);
    if (out->goal_pct > 100) out->goal_pct = 100;
    out->interruptions = st->interruptions;
    snprintf(out->last_interrupt_id,
             sizeof out->last_interrupt_id, "%s",
             st->last_interrupt_id);
    out->gaps = st->gaps;
    out->unobserved_s = st->unobserved_s;
    out->restarts = st->restarts;
    out->samples = st->samples;

    if (in->ready_raw && streak >= KBM_V83_GOAL_S) {
        snprintf(out->verdict, sizeof out->verdict,
                 "stable_30min");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "sessao estavel provada: 30 min seguidos com "
                 "mira crua, sem interrupcao observada");
    } else if (in->ready_raw && streak >= 600u) {
        snprintf(out->verdict, sizeof out->verdict,
                 "stable_10min");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "10 min seguidos estaveis: seguir jogando ate "
                 "30 min para fechar a prova");
    } else if (in->ready_raw && streak >= 60u) {
        snprintf(out->verdict, sizeof out->verdict,
                 "stable_so_far");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "estavel ate aqui: seguir jogando, a meta e "
                 "30 min seguidos sem cair a mira crua");
    } else if (in->ready_raw) {
        snprintf(out->verdict, sizeof out->verdict, "warming_up");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "mira crua ativa agora: o relogio de "
                 "estabilidade comecou, jogar normalmente");
    } else if (st->ever_ready_raw) {
        snprintf(out->verdict, sizeof out->verdict, "interrupted");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "a mira crua caiu (motivo: %s): seguir a linha "
                 "pronto para jogar v81 e depois o relogio "
                 "recomeca",
                 st->last_interrupt_id[0] ?
                     st->last_interrupt_id : "unknown");
    } else if (in->ready_to_play) {
        snprintf(out->verdict, sizeof out->verdict,
                 "fallback_session");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "jogavel mas sem mira crua 1:1: estabilidade "
                 "de verdade so conta com a mira crua ativa");
    } else {
        snprintf(out->verdict, sizeof out->verdict,
                 "waiting_ready");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "ainda nao esta pronto para jogar: seguir a "
                 "tela guiada ate a mira crua ativar");
    }
}

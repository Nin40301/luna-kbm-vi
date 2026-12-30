/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v85 — time to play (see kbm_v85.h). */
#include "kbm_v85.h"
#include <stdio.h>
#include <string.h>

void kbm_v85_reset(KbmV85State *st)
{
    if (!st) return;
    memset(st, 0, sizeof(*st));
    st->time_to_playable_s = -1;
    st->time_to_ready_s = -1;
    st->uptime_at_ready_s = -1;
}

static void copy_id(char *dst, size_t n, const char *src)
{
    if (!src || !src[0]) src = "unknown";
    snprintf(dst, n, "%s", src);
}

static const char *sample_blocker(const KbmV85Sample *in)
{
    if (in->blocker_id && in->blocker_id[0])
        return in->blocker_id;
    if (in->startup_verdict && in->startup_verdict[0])
        return in->startup_verdict;
    return "unknown";
}

static void dwell_add(KbmV85State *st, const char *id,
                      uint32_t delta)
{
    if (!delta) return;
    for (int i = 0; i < KBM_V85_BLOCKERS; i++) {
        if (st->dwell[i].id[0] &&
            strcmp(st->dwell[i].id, id) == 0) {
            st->dwell[i].dwell_s += delta;
            return;
        }
    }
    for (int i = 0; i < KBM_V85_BLOCKERS; i++) {
        if (!st->dwell[i].id[0]) {
            copy_id(st->dwell[i].id, sizeof st->dwell[i].id, id);
            st->dwell[i].dwell_s = delta;
            return;
        }
    }
    st->dwell_other_s += delta;
}

static void fill_common(const KbmV85State *st, KbmV85Diag *out)
{
    out->time_to_playable_s = st->samples ?
        st->time_to_playable_s : -1;
    out->time_to_ready_s = st->samples ?
        st->time_to_ready_s : -1;
    out->uptime_at_ready_s = st->samples ?
        st->uptime_at_ready_s : -1;
    out->gaps = st->gaps;
    out->restarts = st->restarts;
    out->samples = st->samples;
    uint32_t best = st->dwell_other_s;
    if (best) copy_id(out->slowest_blocker_id,
                      sizeof out->slowest_blocker_id, "other");
    for (int i = 0; i < KBM_V85_BLOCKERS; i++) {
        if (st->dwell[i].id[0] &&
            st->dwell[i].dwell_s > best) {
            best = st->dwell[i].dwell_s;
            copy_id(out->slowest_blocker_id,
                    sizeof out->slowest_blocker_id,
                    st->dwell[i].id);
        }
    }
    out->slowest_blocker_s = best;
}

void kbm_v85_sample(KbmV85State *st, const KbmV85Sample *in,
                    KbmV85Diag *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->time_to_playable_s = -1;
    out->time_to_ready_s = -1;
    out->uptime_at_ready_s = -1;
    if (!st || !in || !in->collected) {
        snprintf(out->verdict, sizeof out->verdict,
                 "not_collected");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "sem amostra do console ainda: abrir a tela "
                 "do teste com a LUNA rodando");
        if (st) fill_common(st, out);
        return;
    }
    out->collected = 1;
    out->ready_raw_now = in->ready_raw ? 1 : 0;
    copy_id(out->current_blocker_id,
            sizeof out->current_blocker_id,
            in->ready_raw ? "" : sample_blocker(in));
    if (in->ready_raw) out->current_blocker_id[0] = '\0';

    if (st->seen && in->uptime_s < st->last_uptime_s) {
        /* Bridge restarted: new session, never merge. */
        unsigned restarts = st->restarts + 1;
        kbm_v85_reset(st);
        st->restarts = restarts;
    }
    if (!st->seen) {
        st->seen = 1;
        st->first_uptime_s = in->uptime_s;
        st->last_uptime_s = in->uptime_s;
        st->time_to_playable_s = -1;
        st->time_to_ready_s = -1;
        st->uptime_at_ready_s = -1;
        if (in->ready_raw || in->ready_to_play)
            st->start_unobserved = 1;
    } else {
        uint32_t delta = in->uptime_s - st->last_uptime_s;
        if (delta > KBM_V85_GAP_S) {
            /* Screen closed: nobody saw the startup trip.
             * Dwell is not credited across the gap and any
             * milestone not yet proven stays unproven. */
            st->gaps++;
            if (!st->ever_ready_raw)
                st->start_unobserved = 1;
        } else if (!st->ever_ready_raw && !st->last_ready_raw) {
            /* Observed waiting: the previous sample's first
             * blocker owned this interval. */
            dwell_add(st, st->last_blocker_id[0] ?
                      st->last_blocker_id : "unknown", delta);
        }
    }

    if (in->ready_to_play && !st->ever_playable) {
        st->ever_playable = 1;
        if (!st->start_unobserved)
            st->time_to_playable_s = (int32_t)
                (in->uptime_s - st->first_uptime_s);
    }
    if (in->ready_raw && !st->ever_ready_raw) {
        st->ever_ready_raw = 1;
        st->uptime_at_ready_s = (int32_t)in->uptime_s;
        if (!st->start_unobserved)
            st->time_to_ready_s = (int32_t)
                (in->uptime_s - st->first_uptime_s);
    }
    st->last_ready_raw = in->ready_raw ? 1 : 0;
    copy_id(st->last_blocker_id, sizeof st->last_blocker_id,
            sample_blocker(in));
    st->last_uptime_s = in->uptime_s;
    st->samples++;

    fill_common(st, out);
    out->waiting_observed_s = st->ever_ready_raw &&
        st->time_to_ready_s >= 0 ?
        (uint32_t)st->time_to_ready_s :
        in->uptime_s - st->first_uptime_s;

    if (st->ever_ready_raw && st->time_to_ready_s < 0) {
        snprintf(out->verdict, sizeof out->verdict,
                 "ready_start_unobserved");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "mira crua pronta, mas a partida nao foi "
                 "observada do inicio: abrir a tela do teste "
                 "antes de comecar da proxima vez");
    } else if (st->ever_ready_raw &&
               (uint32_t)st->time_to_ready_s <= KBM_V85_FAST_S) {
        snprintf(out->verdict, sizeof out->verdict,
                 "startup_fast");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "do abrir ate a mira crua foram %d s: plug "
                 "and play funcionando, seguir jogando",
                 st->time_to_ready_s);
    } else if (st->ever_ready_raw &&
               (uint32_t)st->time_to_ready_s > KBM_V85_SLOW_S) {
        snprintf(out->verdict, sizeof out->verdict,
                 "startup_slow");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "demorou %d s ate a mira crua e o portao que "
                 "mais segurou foi %s (%u s): colar o "
                 "diagnostico em 1 botao v82",
                 st->time_to_ready_s,
                 out->slowest_blocker_id[0] ?
                     out->slowest_blocker_id : "unknown",
                 out->slowest_blocker_s);
    } else if (st->ever_ready_raw) {
        snprintf(out->verdict, sizeof out->verdict,
                 "startup_ok");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "mira crua pronta em %d s (portao mais lento: "
                 "%s, %u s): seguir jogando",
                 st->time_to_ready_s,
                 out->slowest_blocker_id[0] ?
                     out->slowest_blocker_id : "unknown",
                 out->slowest_blocker_s);
    } else if (out->waiting_observed_s > KBM_V85_SLOW_S) {
        snprintf(out->verdict, sizeof out->verdict,
                 "waiting_long");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "ha %u s esperando a mira crua (agora: %s): "
                 "seguir a linha pronto para jogar v81 ou "
                 "colar o diagnostico v82",
                 out->waiting_observed_s,
                 out->current_blocker_id[0] ?
                     out->current_blocker_id : "unknown");
    } else {
        snprintf(out->verdict, sizeof out->verdict,
                 "waiting_startup");
        snprintf(out->next_action_pt, sizeof out->next_action_pt,
                 "partida em andamento ha %u s (falta: %s): "
                 "seguir a tela guiada ate a mira crua ativar",
                 out->waiting_observed_s,
                 out->current_blocker_id[0] ?
                     out->current_blocker_id : "unknown");
    }
}

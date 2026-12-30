/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v70 — mouse acceleration linearity test. See kbm_v70.h. */
#include "kbm_v70.h"

#include <stdio.h>
#include <string.h>

static int64_t i64_abs(int64_t v) { return v < 0 ? -v : v; }

static void set_verdict(KbmV70State *s, const char *v) {
    snprintf(s->verdict, sizeof(s->verdict), "%s", v);
}

static int armed(const KbmV70State *s) {
    return s->phase == KBM_V70_ARMED_SLOW ||
           s->phase == KBM_V70_ARMED_FAST;
}
static int measuring(const KbmV70State *s) {
    return s->phase == KBM_V70_MEASURING_SLOW ||
           s->phase == KBM_V70_MEASURING_FAST;
}
static int fast_turn(const KbmV70State *s) {
    return s->phase == KBM_V70_ARMED_FAST ||
           s->phase == KBM_V70_MEASURING_FAST;
}

void kbm_v70_init(KbmV70State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->phase = KBM_V70_IDLE;
    set_verdict(s, "idle");
}

int kbm_v70_start(KbmV70State *s, int distance_cm_x10,
                  uint64_t now_ns) {
    if (!s) return -1;
    kbm_v70_init(s);
    s->distance_cm_x10 = distance_cm_x10;
    if (distance_cm_x10 < KBM_V70_MIN_DISTANCE_CM_X10 ||
        distance_cm_x10 > KBM_V70_MAX_DISTANCE_CM_X10) {
        s->phase = KBM_V70_REFUSED;
        set_verdict(s, "refused_distance");
        return -1;
    }
    s->phase = KBM_V70_ARMED_SLOW;
    s->armed_ns = now_ns;
    set_verdict(s, "armed_slow");
    return 0;
}

void kbm_v70_tick(KbmV70State *s, uint64_t now_ns) {
    if (!s) return;
    if (!armed(s) && !measuring(s)) return;
    uint64_t since = measuring(s) ? s->first_move_ns : s->armed_ns;
    if (now_ns > since && now_ns - since > KBM_V70_TIMEOUT_NS) {
        s->phase = KBM_V70_REFUSED;
        set_verdict(s, "refused_timeout");
    }
}

void kbm_v70_feed(KbmV70State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns) {
    if (!s) return;
    if (!armed(s) && !measuring(s)) return;
    kbm_v70_tick(s, now_ns);
    if (!armed(s) && !measuring(s)) return;
    int64_t adx = dx < 0 ? -(int64_t)dx : dx;
    int64_t ady = dy < 0 ? -(int64_t)dy : dy;
    if (armed(s)) {
        if (adx + ady < 2) return; /* jitter while reaching */
        s->phase = fast_turn(s) ? KBM_V70_MEASURING_FAST
                                : KBM_V70_MEASURING_SLOW;
        s->first_move_ns = now_ns;
        set_verdict(s, fast_turn(s) ? "measuring_fast"
                                    : "measuring_slow");
    }
    s->cur.sum_dx += dx;
    s->cur.sum_dy += dy;
    s->cur.path_x += adx;
    s->cur.reports++;
    s->last_ns = now_ns;
    int sign = dx > 0 ? 1 : dx < 0 ? -1 : 0;
    if (sign) s->last_dx_sign = sign;
}

/* Judge the current drag into *out. Returns NULL when it passes,
 * else the refusal verdict. is_fast selects the speed gates. */
static const char *judge_drag(KbmV70State *s, int is_fast,
                              KbmV70Drag *out) {
    *out = s->cur;
    int64_t counts = i64_abs(s->cur.sum_dx);
    out->counts_x = (int)counts;
    out->sign = s->cur.sum_dx > 0 ? 1 : s->cur.sum_dx < 0 ? -1 : 0;
    out->duration_ms =
        s->first_move_ns && s->last_ns > s->first_move_ns
            ? (uint32_t)((s->last_ns - s->first_move_ns) /
                         1000000ull)
            : 0;
    out->straight_pct =
        s->cur.path_x > 0 ? (int)(counts * 100 / s->cur.path_x) : 0;
    out->drift_pct =
        counts > 0
            ? (int)(i64_abs(s->cur.sum_dy) * 100 / counts)
            : 0;
    if (counts < KBM_V70_MIN_COUNTS)
        return is_fast ? "refused_fast_too_short"
                       : "refused_slow_too_short";
    if (out->straight_pct < KBM_V70_MIN_STRAIGHT_PCT)
        return is_fast ? "refused_fast_not_straight"
                       : "refused_slow_not_straight";
    if (out->drift_pct > KBM_V70_MAX_DRIFT_PCT)
        return is_fast ? "refused_fast_drift" : "refused_slow_drift";
    if (!is_fast && out->duration_ms < KBM_V70_SLOW_MIN_MS)
        return "refused_slow_too_fast";
    if (is_fast && out->duration_ms < KBM_V70_FAST_MIN_MS)
        return "refused_fast_too_fast";
    return NULL;
}

int kbm_v70_stop(KbmV70State *s, uint64_t now_ns) {
    if (!s) return 0;
    if (s->phase == KBM_V70_DONE) return 1;
    if (!armed(s) && !measuring(s)) return 0;
    kbm_v70_tick(s, now_ns);
    if (s->phase == KBM_V70_REFUSED) return 0;

    int is_fast = fast_turn(s);
    KbmV70Drag judged;
    const char *fail = judge_drag(s, is_fast, &judged);
    if (!fail && is_fast) {
        if (judged.sign != s->slow.sign)
            fail = "refused_direction";
        else if (judged.duration_ms == 0 ||
                 (int64_t)s->slow.duration_ms * 100 /
                         (int64_t)judged.duration_ms <
                     KBM_V70_MIN_SPEED_RATIO_X100)
            fail = "refused_speed_ratio";
    }
    if (fail) {
        if (is_fast) s->fast = judged; else s->slow = judged;
        s->phase = KBM_V70_REFUSED;
        set_verdict(s, fail);
        return 0;
    }
    if (!is_fast) {
        s->slow = judged;
        memset(&s->cur, 0, sizeof(s->cur));
        s->first_move_ns = 0;
        s->last_ns = 0;
        s->armed_ns = now_ns;
        s->phase = KBM_V70_ARMED_FAST;
        set_verdict(s, "armed_fast");
        return 1;
    }
    s->fast = judged;
    s->speed_ratio_x100 =
        (int)((int64_t)s->slow.duration_ms * 100 /
              (int64_t)s->fast.duration_ms);
    s->deviation_pct =
        (int)((int64_t)(s->fast.counts_x - s->slow.counts_x) * 100 /
              (int64_t)s->slow.counts_x);
    s->phase = KBM_V70_DONE;
    if (s->deviation_pct >= KBM_V70_ACCEL_MIN_DEV_PCT)
        set_verdict(s, "accel_suspected");
    else if (s->deviation_pct <= -KBM_V70_ACCEL_MIN_DEV_PCT)
        set_verdict(s, "decel_suspected");
    else if (s->deviation_pct <= KBM_V70_LINEAR_MAX_DEV_PCT &&
             s->deviation_pct >= -KBM_V70_LINEAR_MAX_DEV_PCT)
        set_verdict(s, "linear_ok");
    else
        set_verdict(s, "inconclusive_repeat");
    return 1;
}

void kbm_v70_cancel(KbmV70State *s) {
    if (!s) return;
    kbm_v70_init(s);
    set_verdict(s, "cancelled");
}

void kbm_v70_diag(const KbmV70State *s, int collected,
                  KbmV70Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "teste de aceleração só roda no console, com o "
                 "mouse ligado no PS5");
        return;
    }
    out->collected = 1;
    out->phase = (int)s->phase;
    out->distance_cm_x10 = s->distance_cm_x10;
    out->slow_counts = s->slow.counts_x;
    out->fast_counts = s->fast.counts_x;
    out->slow_ms = s->slow.duration_ms;
    out->fast_ms = s->fast.duration_ms;
    out->speed_ratio_x100 = s->speed_ratio_x100;
    out->deviation_pct = s->deviation_pct;
    const KbmV70Drag *last =
        s->fast.counts_x || s->phase == KBM_V70_DONE ||
                s->phase == KBM_V70_REFUSED
            ? (s->fast.reports ? &s->fast : &s->slow)
            : &s->slow;
    if (measuring(s) || armed(s)) {
        /* live straightness/drift of the drag in progress */
        int64_t counts = i64_abs(s->cur.sum_dx);
        out->straight_pct =
            s->cur.path_x > 0
                ? (int)(counts * 100 / s->cur.path_x)
                : 0;
        out->drift_pct =
            counts > 0
                ? (int)(i64_abs(s->cur.sum_dy) * 100 / counts)
                : 0;
        out->reports = s->cur.reports;
    } else {
        out->straight_pct = last->straight_pct;
        out->drift_pct = last->drift_pct;
        out->reports = last->reports;
    }
    snprintf(out->verdict, sizeof(out->verdict), "%s",
             s->verdict[0] ? s->verdict : "idle");

    const char *next;
    if (!strcmp(out->verdict, "idle") ||
        !strcmp(out->verdict, "cancelled"))
        next = "marque uma distância reta (ex.: 10 cm), inicie e "
               "arraste devagar; depois repita rápido, mesma "
               "distância e sentido";
    else if (!strcmp(out->verdict, "armed_slow"))
        next = "arraste DEVAGAR (mais de 1 s) pela distância "
               "marcada, sem voltar, e aperte parar";
    else if (!strcmp(out->verdict, "measuring_slow"))
        next = "continue devagar até o fim da distância e pare";
    else if (!strcmp(out->verdict, "armed_fast"))
        next = "volte ao início e arraste RÁPIDO, mesma distância "
               "e sentido, pelo menos 2x mais rápido, e pare";
    else if (!strcmp(out->verdict, "measuring_fast"))
        next = "continue rápido até o fim da distância e pare";
    else if (!strcmp(out->verdict, "linear_ok"))
        next = "mouse linear: mesmo counts devagar e rápido; a "
               "mira crua 1:1 está honesta e o DPI da v69 vale";
    else if (!strcmp(out->verdict, "accel_suspected"))
        next = "aceleração do mouse suspeita: flick gira mais que "
               "mira lenta; desligue aceleração no mouse se tiver "
               "botão/software, ou troque de mouse";
    else if (!strcmp(out->verdict, "decel_suspected"))
        next = "arraste rápido perde counts (desaceleração/"
               "suavização do sensor ou mouse levantando); repita "
               "sem levantar e, se persistir, é o mouse";
    else if (!strcmp(out->verdict, "inconclusive_repeat"))
        next = "desvio no meio do caminho: repita com distância "
               "maior (20 cm) e marcas bem visíveis";
    else if (!strcmp(out->verdict, "refused_slow_too_fast"))
        next = "o arraste lento foi rápido demais: leve mais de "
               "1 s na distância marcada";
    else if (!strcmp(out->verdict, "refused_speed_ratio"))
        next = "o arraste rápido não foi 2x mais rápido que o "
               "lento: repita puxando bem mais rápido";
    else if (!strcmp(out->verdict, "refused_direction"))
        next = "os dois arrastes precisam do mesmo sentido";
    else if (!strcmp(out->verdict, "refused_timeout"))
        next = "sessão expirou em 30 s; inicie de novo";
    else if (!strcmp(out->verdict, "refused_distance"))
        next = "distância precisa ficar entre 5 e 50 cm";
    else if (strstr(out->verdict, "too_short"))
        next = "arraste a distância inteira marcada; counts "
               "demais faltando para acreditar";
    else if (strstr(out->verdict, "not_straight"))
        next = "arraste num sentido só, sem ir e voltar";
    else if (strstr(out->verdict, "drift"))
        next = "arraste só na horizontal, sem descer/subir junto";
    else if (strstr(out->verdict, "too_fast"))
        next = "arraste rápido demais para medir; um pouco mais "
               "devagar no segundo arraste";
    else
        next = "repita o teste de aceleração";
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);
}

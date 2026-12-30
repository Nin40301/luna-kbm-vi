/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v78 — fast-flick sensor test. See kbm_v78.h. */
#include "kbm_v78.h"

#include <stdio.h>
#include <string.h>

static void set_verdict(KbmV78State *s, const char *v) {
    snprintf(s->verdict, sizeof(s->verdict), "%s", v);
}

static int active(const KbmV78State *s) {
    return s->phase == KBM_V78_GRACE ||
           s->phase == KBM_V78_COLLECTING;
}

static uint32_t ms_between(uint64_t from_ns, uint64_t to_ns) {
    if (to_ns <= from_ns) return 0;
    return (uint32_t)((to_ns - from_ns) / 1000000ull);
}

static int64_t i64abs(int64_t v) { return v < 0 ? -v : v; }

static int refuse(KbmV78State *s, const char *v, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V78_REFUSED;
    s->flick_active = 0;
    set_verdict(s, v);
    return 0;
}

/* Judge a complete session (5 qualified flicks). */
static int judge(KbmV78State *s, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V78_DONE;
    s->flick_active = 0;
    int events = s->clip_flicks + s->reversal_events;
    if (events == 0)
        set_verdict(s, "flick_clean");
    else if (events == 1)
        set_verdict(s, "inconclusive_repeat");
    else if (s->clip_flicks >= 2 && s->reversal_events == 0)
        set_verdict(s, "clipping_suspected");
    else if (s->reversal_events >= 2 && s->clip_flicks == 0)
        set_verdict(s, "spinout_suspected");
    else
        set_verdict(s, "flick_fault_suspected");
    return 1;
}

static void flick_reset(KbmV78State *s) {
    s->flick_active = 0;
    s->flick_first_ns = 0;
    s->flick_last_ns = 0;
    s->flick_dx = 0;
    s->flick_dy = 0;
    s->flick_reports = 0;
    s->flick_sign = 0;
    s->flick_peak = 0;
    s->flick_clip = 0;
    s->flick_reversals = 0;
}

/* Close the segmented flick and classify it. May judge/refuse. */
static void flick_close(KbmV78State *s, uint64_t now_ns) {
    if (!s->flick_active) return;
    int64_t adx = i64abs(s->flick_dx);
    int64_t ady = i64abs(s->flick_dy);
    uint32_t dur = ms_between(s->flick_first_ns, s->flick_last_ns);
    int reports = s->flick_reports;
    int clip = s->flick_clip;
    int reversals = s->flick_reversals;
    int peak = s->flick_peak;
    flick_reset(s);

    if (adx < KBM_V78_FLICK_MIN_COUNTS) {
        s->small_bursts++; /* repositioning: ignored, not judged */
        return;
    }
    if (ady * 100 > adx * KBM_V78_DRIFT_PCT) {
        s->drift_flicks++;
        if (s->drift_flicks >= KBM_V78_DRIFT_REFUSE &&
            s->flicks == 0)
            refuse(s, "refused_drift", now_ns);
        return;
    }
    /* Average speed: duration 0 (all reports in one ms) is as
     * fast as it gets; count it by reports instead. */
    int64_t cps = dur > 0 ? adx * 1000 / (int64_t)dur : adx * 1000;
    if (dur > KBM_V78_FLICK_MAX_MS || cps < KBM_V78_FLICK_MIN_CPS ||
        reports < KBM_V78_FLICK_MIN_REPORTS) {
        s->slow_flicks++;
        if (s->slow_flicks >= KBM_V78_SLOW_REFUSE &&
            s->flicks == 0)
            refuse(s, "refused_too_slow", now_ns);
        return;
    }
    /* Qualified fast flick: its events count. */
    s->flicks++;
    s->total_counts += adx;
    s->clip_reports += clip;
    if (clip >= KBM_V78_CLIP_PER_FLICK) s->clip_flicks++;
    s->reversal_events += reversals;
    if (peak > s->peak_report) s->peak_report = peak;
    if (cps > s->best_cps) s->best_cps = (int)cps;
    if (s->flicks >= KBM_V78_FLICKS_TARGET)
        judge(s, now_ns);
}

void kbm_v78_init(KbmV78State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->phase = KBM_V78_IDLE;
    set_verdict(s, "idle");
}

int kbm_v78_start(KbmV78State *s, uint64_t now_ns) {
    if (!s) return -1;
    kbm_v78_init(s);
    s->start_ns = now_ns;
    s->phase = KBM_V78_GRACE;
    set_verdict(s, "grace");
    return 0;
}

void kbm_v78_tick(KbmV78State *s, uint64_t now_ns) {
    if (!s || !active(s)) return;
    if (s->phase == KBM_V78_GRACE) {
        if (ms_between(s->start_ns, now_ns) < KBM_V78_GRACE_MS)
            return;
        s->phase = KBM_V78_COLLECTING;
        set_verdict(s, "collecting");
        return;
    }
    /* A quiet gap closes the flick being segmented. */
    if (s->flick_active &&
        ms_between(s->flick_last_ns, now_ns) >= KBM_V78_QUIET_MS)
        flick_close(s, now_ns);
    if (!active(s)) return;
    if (ms_between(s->start_ns, now_ns) >
        KBM_V78_GRACE_MS + KBM_V78_SESSION_MAX_MS) {
        if (s->flicks == 0 && s->slow_flicks == 0 &&
            s->drift_flicks == 0)
            refuse(s, "refused_no_flick", now_ns);
        else if (s->slow_flicks > s->flicks)
            refuse(s, "refused_too_slow", now_ns);
        else
            refuse(s, "refused_timeout", now_ns);
    }
}

void kbm_v78_feed(KbmV78State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns) {
    if (!s || !active(s)) return;
    if (s->phase == KBM_V78_GRACE) {
        kbm_v78_tick(s, now_ns);
        if (s->phase == KBM_V78_GRACE) return; /* start click */
    }
    /* Quiet gap before this report closes the previous flick. */
    if (s->flick_active &&
        ms_between(s->flick_last_ns, now_ns) >= KBM_V78_QUIET_MS)
        flick_close(s, now_ns);
    if (!active(s)) return;
    kbm_v78_tick(s, now_ns);
    if (!active(s)) return;

    int32_t adx = dx < 0 ? -dx : dx;
    if (!s->flick_active) {
        if (adx < KBM_V78_START_DX) return; /* not a flick start */
        flick_reset(s);
        s->flick_active = 1;
        s->flick_first_ns = now_ns;
    }
    s->flick_last_ns = now_ns;
    s->flick_dx += dx;
    s->flick_dy += dy;
    s->flick_reports++;
    if (adx > s->flick_peak) s->flick_peak = adx;
    if (dx == 127 || dx == -128) s->flick_clip++;
    if (s->flick_sign == 0 && adx >= KBM_V78_SIGN_DX)
        s->flick_sign = dx > 0 ? 1 : -1;
    else if (s->flick_sign != 0 &&
             ((s->flick_sign > 0 && dx <= -KBM_V78_REVERSAL_DX) ||
              (s->flick_sign < 0 && dx >= KBM_V78_REVERSAL_DX)) &&
             s->flick_peak >= KBM_V78_REVERSAL_PEAK)
        s->flick_reversals++;
}

int kbm_v78_stop(KbmV78State *s, uint64_t now_ns) {
    if (!s) return 0;
    if (s->phase == KBM_V78_DONE) return 1;
    if (!active(s)) return 0;
    kbm_v78_tick(s, now_ns);
    if (s->phase == KBM_V78_DONE) return 1;
    if (s->phase == KBM_V78_REFUSED) return 0;
    if (s->flick_active) flick_close(s, now_ns);
    if (s->phase == KBM_V78_DONE) return 1;
    if (s->phase == KBM_V78_REFUSED) return 0;
    if (s->flicks == 0 && s->slow_flicks >= KBM_V78_SLOW_REFUSE)
        return refuse(s, "refused_too_slow", now_ns);
    if (s->flicks == 0 && s->drift_flicks >= KBM_V78_DRIFT_REFUSE)
        return refuse(s, "refused_drift", now_ns);
    return refuse(s, "refused_incomplete", now_ns);
}

void kbm_v78_cancel(KbmV78State *s) {
    if (!s) return;
    kbm_v78_init(s);
    set_verdict(s, "cancelled");
}

void kbm_v78_diag(const KbmV78State *s, int collected,
                  KbmV78Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->flicks_target = KBM_V78_FLICKS_TARGET;
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "teste de flick rápido só roda no console, com o mouse "
                 "ligado no PS5");
        return;
    }
    out->collected = 1;
    out->phase = (int)s->phase;
    out->flicks = s->flicks;
    out->clip_reports = s->clip_reports;
    out->clip_flicks = s->clip_flicks;
    out->reversal_events = s->reversal_events;
    out->slow_flicks = s->slow_flicks;
    out->peak_report = s->peak_report;
    out->best_cps = s->best_cps;
    out->total_counts = s->total_counts;
    out->duration_ms = s->duration_ms;
    snprintf(out->verdict, sizeof(out->verdict), "%s",
             s->verdict[0] ? s->verdict : "idle");

    const char *next;
    if (!strcmp(out->verdict, "idle") ||
        !strcmp(out->verdict, "cancelled"))
        next = "inicie e faça 5 flicks horizontais rápidos (pode ir "
               "e voltar), com uma pausa curta entre eles";
    else if (!strcmp(out->verdict, "grace") ||
             !strcmp(out->verdict, "collecting"))
        next = "flick horizontal rápido agora; pause um instante e "
               "repita até completar 5";
    else if (!strcmp(out->verdict, "flick_clean"))
        next = "flick limpo: 5 giros rápidos sem perder counts nem "
               "inverter; se a câmera falha no giro, não é o sensor "
               "no flick";
    else if (!strcmp(out->verdict, "clipping_suspected"))
        next = "o mouse está batendo no teto de counts por report no "
               "flick e perdendo movimento: baixe o DPI no mouse ou "
               "suba o polling se ele tiver botão, e repita";
    else if (!strcmp(out->verdict, "spinout_suspected"))
        next = "o sensor inverte no meio do flick rápido (spin-out): "
               "limpe o sensor, troque a superfície/mousepad ou o "
               "mouse, e repita para confirmar";
    else if (!strcmp(out->verdict, "flick_fault_suspected"))
        next = "perdendo counts no teto e invertendo no flick: "
               "baixe o DPI/suba o polling, limpe o sensor ou troque "
               "o mouse";
    else if (!strcmp(out->verdict, "inconclusive_repeat"))
        next = "um evento só pode ser a mão: repita os 5 flicks e "
               "compare";
    else if (!strcmp(out->verdict, "refused_too_slow"))
        next = "os giros foram lentos demais para testar velocidade: "
               "repita com flicks bem rápidos, de uma vez";
    else if (!strcmp(out->verdict, "refused_drift"))
        next = "os flicks saíram na diagonal: repita só na "
               "horizontal, reto";
    else if (!strcmp(out->verdict, "refused_no_flick"))
        next = "nenhum flick chegou: inicie de novo e gire o mouse "
               "rápido na horizontal";
    else if (!strcmp(out->verdict, "refused_timeout"))
        next = "demorou demais entre os flicks: repita, 5 flicks "
               "rápidos com pausa curta";
    else if (!strcmp(out->verdict, "refused_incomplete"))
        next = "teste incompleto: complete os 5 flicks rápidos";
    else
        next = "repita o teste de flick rápido";
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);
}

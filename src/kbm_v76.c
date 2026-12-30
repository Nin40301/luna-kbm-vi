/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v76 — scroll-wheel encoder-health test.
 * See kbm_v76.h. */
#include "kbm_v76.h"

#include <stdio.h>
#include <string.h>

static void set_verdict(KbmV76State *s, const char *v) {
    snprintf(s->verdict, sizeof(s->verdict), "%s", v);
}

static int active(const KbmV76State *s) {
    return s->phase >= KBM_V76_GRACE && s->phase <= KBM_V76_SETTLE;
}

static uint32_t ms_between(uint64_t from_ns, uint64_t to_ns) {
    if (to_ns <= from_ns) return 0;
    return (uint32_t)((to_ns - from_ns) / 1000000ull);
}

static int refuse(KbmV76State *s, const char *v, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V76_REFUSED;
    set_verdict(s, v);
    return 0;
}

/* Judge a complete session (10 + 10 notches + settle watch). */
static int judge(KbmV76State *s, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V76_DONE;
    int extra = s->burst_events + s->multi_reports;
    int events = s->reverse_events + extra;
    if (events == 0)
        set_verdict(s, "scroll_clean");
    else if (events == 1)
        set_verdict(s, "inconclusive_repeat");
    else if (s->reverse_events >= 2 && extra == 0)
        set_verdict(s, "reverse_suspected");
    else if (extra >= 2 && s->reverse_events == 0)
        set_verdict(s, "double_suspected");
    else
        set_verdict(s, "scroll_fault_suspected");
    return 1;
}

void kbm_v76_init(KbmV76State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->phase = KBM_V76_IDLE;
    set_verdict(s, "idle");
}

int kbm_v76_start(KbmV76State *s, uint64_t now_ns) {
    if (!s) return -1;
    kbm_v76_init(s);
    s->start_ns = now_ns;
    s->phase = KBM_V76_GRACE;
    set_verdict(s, "grace");
    return 0;
}

void kbm_v76_tick(KbmV76State *s, uint64_t now_ns) {
    if (!s || !active(s)) return;
    if (s->phase == KBM_V76_GRACE) {
        if (ms_between(s->start_ns, now_ns) < KBM_V76_GRACE_MS)
            return;
        s->phase = KBM_V76_WAIT_FIRST;
        set_verdict(s, "wait_first");
        return;
    }
    if (s->phase == KBM_V76_WAIT_FIRST) {
        if (ms_between(s->start_ns, now_ns) >
            KBM_V76_GRACE_MS + KBM_V76_WAIT_FIRST_MAX_MS)
            refuse(s, "refused_no_scroll", now_ns);
        return;
    }
    if (s->phase == KBM_V76_LEG1 || s->phase == KBM_V76_LEG2) {
        if (ms_between(s->leg_ns, now_ns) > KBM_V76_LEG_MAX_MS)
            refuse(s, "refused_timeout", now_ns);
        return;
    }
    if (s->phase == KBM_V76_SETTLE) {
        if (ms_between(s->settle_ns, now_ns) >= KBM_V76_SETTLE_MS ||
            ms_between(s->leg_ns, now_ns) > KBM_V76_SETTLE_MAX_MS)
            judge(s, now_ns);
        return;
    }
}

/* One intended notch in the current leg. mag 2-3 for a single
 * slow notch is a double-step event, counted once as intended. */
static void count_step(KbmV76State *s, int mag, uint64_t now_ns) {
    if (mag >= 2) s->multi_reports++;
    if (s->last_step_ns) {
        uint32_t gap = ms_between(s->last_step_ns, now_ns);
        if (!s->have_gap || gap < s->min_gap_ms)
            s->min_gap_ms = gap;
        s->have_gap = 1;
    }
    s->last_step_ns = now_ns;
    if (s->phase == KBM_V76_LEG1) {
        s->steps_leg1++;
        if (s->steps_leg1 >= KBM_V76_STEPS_TARGET) {
            s->phase = KBM_V76_LEG2;
            s->leg_ns = now_ns;
            s->last_step_ns = 0; /* reversing is not a step gap */
            set_verdict(s, "leg2");
        }
    } else {
        s->steps_leg2++;
        if (s->steps_leg2 >= KBM_V76_STEPS_TARGET) {
            s->phase = KBM_V76_SETTLE;
            s->leg_ns = now_ns; /* settle-max base */
            s->settle_ns = now_ns;
            set_verdict(s, "settling_scroll");
        }
    }
}

void kbm_v76_feed(KbmV76State *s, int32_t wheel, uint8_t buttons,
                  uint64_t now_ns) {
    if (!s || !active(s)) return;
    if (s->phase == KBM_V76_GRACE) {
        /* The click that started the session and the hand
         * settling on the wheel: ignored, never counted. */
        kbm_v76_tick(s, now_ns);
        return;
    }
    kbm_v76_tick(s, now_ns);
    if (!active(s)) return;
    if (buttons) {
        refuse(s, "refused_button_pressed", now_ns);
        return;
    }
    if (!wheel) return;
    int dir = wheel > 0 ? 1 : -1;
    int64_t mag64 = wheel > 0 ? (int64_t)wheel : -(int64_t)wheel;
    int mag = mag64 > 1000000 ? 1000000 : (int)mag64;
    if (mag > s->max_step) s->max_step = mag;
    if (mag > KBM_V76_STEP_MAX_MAG) {
        /* Spun, not stepped: intent and encoder fault can no
         * longer be separated. */
        refuse(s, "refused_too_fast", now_ns);
        return;
    }

    if (s->phase == KBM_V76_WAIT_FIRST) {
        s->direction1 = dir;
        s->phase = KBM_V76_LEG1;
        s->leg_ns = now_ns;
        set_verdict(s, "leg1");
        count_step(s, mag, now_ns);
        return;
    }
    if (s->phase == KBM_V76_LEG1 || s->phase == KBM_V76_LEG2) {
        int expected = s->phase == KBM_V76_LEG1
            ? s->direction1 : -s->direction1;
        if (dir != expected) {
            /* Against the instructed leg: encoder backwards, or
             * a finger rocking. Counted, never subtracted. */
            s->reverse_events++;
            return;
        }
        if (s->last_step_ns) {
            uint32_t gap = ms_between(s->last_step_ns, now_ns);
            if (gap <= KBM_V76_BURST_MAX_MS) {
                /* Extra step right after the intended one. */
                s->burst_events++;
                return;
            }
            if (gap < KBM_V76_STEP_MIN_GAP_MS) {
                refuse(s, "refused_too_fast", now_ns);
                return;
            }
        }
        count_step(s, mag, now_ns);
        return;
    }
    if (s->phase == KBM_V76_SETTLE) {
        int leg2_dir = -s->direction1;
        if (dir != leg2_dir) {
            s->reverse_events++;
            s->settle_ns = now_ns; /* watch restarts */
            return;
        }
        uint32_t gap = ms_between(s->last_step_ns, now_ns);
        if (gap <= KBM_V76_BURST_MAX_MS) {
            s->burst_events++;
            s->settle_ns = now_ns;
            return;
        }
        /* A deliberate extra notch after the count: the count
         * is no longer the instructed 10 + 10. */
        refuse(s, "refused_extra_steps", now_ns);
        return;
    }
}

int kbm_v76_stop(KbmV76State *s, uint64_t now_ns) {
    if (!s) return 0;
    if (s->phase == KBM_V76_DONE) return 1;
    if (!active(s)) return 0;
    kbm_v76_tick(s, now_ns);
    if (s->phase == KBM_V76_DONE) return 1;
    if (s->phase == KBM_V76_REFUSED) return 0;
    if (s->phase == KBM_V76_SETTLE) return judge(s, now_ns);
    return refuse(s, "refused_incomplete", now_ns);
}

void kbm_v76_cancel(KbmV76State *s) {
    if (!s) return;
    kbm_v76_init(s);
    set_verdict(s, "cancelled");
}

void kbm_v76_diag(const KbmV76State *s, int collected,
                  KbmV76Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->steps_target = KBM_V76_STEPS_TARGET;
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "teste da roda só roda no console, com o mouse "
                 "ligado no PS5");
        return;
    }
    out->collected = 1;
    out->phase = (int)s->phase;
    out->steps_leg1 = s->steps_leg1;
    out->steps_leg2 = s->steps_leg2;
    out->direction1 = s->direction1;
    out->reverse_events = s->reverse_events;
    out->burst_events = s->burst_events;
    out->multi_reports = s->multi_reports;
    out->max_step = s->max_step;
    out->min_gap_ms = s->have_gap ? s->min_gap_ms : 0;
    out->duration_ms = s->duration_ms;
    snprintf(out->verdict, sizeof(out->verdict), "%s",
             s->verdict[0] ? s->verdict : "idle");

    const char *next;
    if (!strcmp(out->verdict, "idle") ||
        !strcmp(out->verdict, "cancelled"))
        next = "inicie e gire a roda devagar (1 estalo por "
               "segundo): 10 estalos num sentido, depois 10 de "
               "volta no sentido contrário";
    else if (!strcmp(out->verdict, "grace") ||
             !strcmp(out->verdict, "wait_first"))
        next = "gire a roda devagar, 1 estalo por segundo, "
               "sempre no mesmo sentido até completar 10";
    else if (!strcmp(out->verdict, "leg1"))
        next = "continue no mesmo sentido, devagar, até "
               "completar 10 estalos";
    else if (!strcmp(out->verdict, "leg2"))
        next = "agora volte: 10 estalos devagar no sentido "
               "contrário";
    else if (!strcmp(out->verdict, "settling_scroll"))
        next = "não gire mais; conferindo se vem estalo extra "
               "sozinho";
    else if (!strcmp(out->verdict, "scroll_clean"))
        next = "roda limpa: 10 + 10 estalos sem extra nem "
               "inversão; se a arma/zoom pula, não é o encoder";
    else if (!strcmp(out->verdict, "reverse_suspected"))
        next = "a roda emite estalo para trás (encoder gasto): "
               "limpe/troque o mouse ou tire arma/zoom da roda "
               "e repita para confirmar";
    else if (!strcmp(out->verdict, "double_suspected"))
        next = "um estalo está virando dois (encoder gasto): "
               "limpe/troque o mouse ou tire arma/zoom da roda "
               "e repita para confirmar";
    else if (!strcmp(out->verdict, "scroll_fault_suspected"))
        next = "estalo para trás e estalo dobrado: encoder "
               "gasto; limpe/troque o mouse ou tire arma/zoom "
               "da roda";
    else if (!strcmp(out->verdict, "inconclusive_repeat"))
        next = "um evento só pode ser o dedo balançando a roda: "
               "repita o teste com calma e compare";
    else if (!strcmp(out->verdict, "refused_too_fast"))
        next = "girou rápido demais para separar do defeito: "
               "repita com 1 estalo por segundo";
    else if (!strcmp(out->verdict, "refused_button_pressed"))
        next = "um botão entrou no teste: repita só girando a "
               "roda, sem apertar botão";
    else if (!strcmp(out->verdict, "refused_no_scroll"))
        next = "ninguém girou a roda: inicie de novo e gire "
               "devagar, 1 estalo por segundo";
    else if (!strcmp(out->verdict, "refused_timeout"))
        next = "demorou demais numa metade do teste: repita, "
               "10 estalos devagar sem parar no meio";
    else if (!strcmp(out->verdict, "refused_extra_steps"))
        next = "estalo extra depois da contagem: repita e pare "
               "nos 10 + 10";
    else if (!strcmp(out->verdict, "refused_incomplete"))
        next = "teste incompleto: complete os 10 estalos num "
               "sentido e os 10 de volta";
    else
        next = "repita o teste da roda";
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v77 — aim-button (right button) health test. See kbm_v77.h. */
#include "kbm_v77.h"

#include <stdio.h>
#include <string.h>

static void set_verdict(KbmV77State *s, const char *v) {
    snprintf(s->verdict, sizeof(s->verdict), "%s", v);
}

static int active(const KbmV77State *s) {
    return s->phase >= KBM_V77_GRACE && s->phase <= KBM_V77_SETTLE;
}

static uint32_t ms_between(uint64_t from_ns, uint64_t to_ns) {
    if (to_ns <= from_ns) return 0;
    return (uint32_t)((to_ns - from_ns) / 1000000ull);
}

static int refuse(KbmV77State *s, const char *v, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V77_REFUSED;
    set_verdict(s, v);
    return 0;
}

/* Judge a complete session (hold + 10 clicks + settle). */
static int judge(KbmV77State *s, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V77_DONE;
    int events = s->bounce_events + s->dropouts;
    if (events == 0)
        set_verdict(s, "aim_clean");
    else if (events == 1)
        set_verdict(s, "inconclusive_repeat");
    else if (s->bounce_events >= 2 && s->dropouts == 0)
        set_verdict(s, "aim_bounce_suspected");
    else if (s->dropouts >= 2 && s->bounce_events == 0)
        set_verdict(s, "aim_dropout_suspected");
    else
        set_verdict(s, "aim_fault_suspected");
    return 1;
}

static void begin_clicks(KbmV77State *s, uint64_t now_ns) {
    s->phase = KBM_V77_CLICKS;
    s->clicks_ns = now_ns;
    s->release_ns = 0; /* hold release is not a click gap base */
    set_verdict(s, "clicks");
}

void kbm_v77_init(KbmV77State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->phase = KBM_V77_IDLE;
    s->last_down = -1;
    set_verdict(s, "idle");
}

int kbm_v77_start(KbmV77State *s, uint64_t now_ns) {
    if (!s) return -1;
    kbm_v77_init(s);
    s->start_ns = now_ns;
    s->phase = KBM_V77_GRACE;
    set_verdict(s, "grace");
    return 0;
}

void kbm_v77_tick(KbmV77State *s, uint64_t now_ns) {
    if (!s || !active(s)) return;
    if (s->phase == KBM_V77_GRACE) {
        if (ms_between(s->start_ns, now_ns) < KBM_V77_GRACE_MS)
            return;
        if (s->last_down == 1) {
            /* Still holding past the grace: that is the hold. */
            s->phase = KBM_V77_HOLDING;
            s->hold_press_ns = now_ns;
            s->press_ns = now_ns;
            set_verdict(s, "holding");
        } else {
            s->phase = KBM_V77_WAIT_HOLD;
            set_verdict(s, "wait_hold");
        }
        return;
    }
    if (s->phase == KBM_V77_WAIT_HOLD) {
        if (ms_between(s->start_ns, now_ns) >
            KBM_V77_GRACE_MS + KBM_V77_WAIT_HOLD_MAX_MS)
            refuse(s, "refused_no_hold", now_ns);
        return;
    }
    if (s->phase == KBM_V77_HOLDING) {
        uint32_t held = ms_between(s->hold_press_ns, now_ns);
        if (s->last_down == 1) {
            if (held >= KBM_V77_HOLD_MS) {
                s->phase = KBM_V77_WAIT_RELEASE;
                set_verdict(s, "wait_release");
            }
        } else if (s->release_ns) {
            uint32_t released_at =
                ms_between(s->hold_press_ns, s->release_ns);
            if (released_at >= KBM_V77_HOLD_EARLY_MS) {
                if (held >= KBM_V77_HOLD_MS)
                    begin_clicks(s, now_ns);
            } else if (ms_between(s->release_ns, now_ns) >
                       KBM_V77_DROPOUT_MAX_MS) {
                /* Let go early and stayed off: not a dropout. */
                refuse(s, "refused_released_early", now_ns);
            }
        }
        return;
    }
    if (s->phase == KBM_V77_CLICKS) {
        if (s->last_down == 1 &&
            ms_between(s->press_ns, now_ns) >
                KBM_V77_CLICK_MAX_HOLD_MS)
            refuse(s, "refused_click_held", now_ns);
        else if (ms_between(s->clicks_ns, now_ns) >
                 KBM_V77_CLICKS_MAX_MS)
            refuse(s, "refused_timeout", now_ns);
        return;
    }
    if (s->phase == KBM_V77_SETTLE) {
        if (s->last_down == 1 &&
            ms_between(s->press_ns, now_ns) >
                KBM_V77_CLICK_MAX_HOLD_MS)
            refuse(s, "refused_click_held", now_ns);
        else if (s->last_down != 1 && s->release_ns &&
                 ms_between(s->release_ns, now_ns) >=
                     KBM_V77_SETTLE_MS)
            judge(s, now_ns);
        return;
    }
}

void kbm_v77_feed(KbmV77State *s, uint8_t buttons, uint64_t now_ns) {
    if (!s || !active(s)) return;
    int down = (buttons & 0x02u) != 0;
    if (s->phase == KBM_V77_GRACE) {
        /* The click that started the session: track, never count.
         * Tick decides at grace end whether a held button is the
         * hold itself. */
        s->last_down = down;
        kbm_v77_tick(s, now_ns);
        return;
    }
    kbm_v77_tick(s, now_ns);
    if (!active(s)) return;
    if (buttons & 0xFDu) {
        refuse(s, "refused_other_button", now_ns);
        return;
    }
    if (down == s->last_down) return; /* duplicate report */
    int was_down = s->last_down == 1;
    s->last_down = down;

    if (s->phase == KBM_V77_WAIT_HOLD) {
        if (down) {
            s->phase = KBM_V77_HOLDING;
            s->hold_press_ns = now_ns;
            s->press_ns = now_ns;
            s->release_ns = 0;
            set_verdict(s, "holding");
        }
        return;
    }
    if (s->phase == KBM_V77_HOLDING) {
        if (!down && was_down) {
            s->release_ns = now_ns;
            if (ms_between(s->hold_press_ns, now_ns) >=
                KBM_V77_HOLD_MS)
                begin_clicks(s, now_ns);
            /* else: dropout or early release; tick/re-press decides */
        } else if (down && !was_down && s->release_ns) {
            uint32_t gap = ms_between(s->release_ns, now_ns);
            uint32_t released_at =
                ms_between(s->hold_press_ns, s->release_ns);
            if (released_at < KBM_V77_HOLD_EARLY_MS) {
                if (gap > KBM_V77_DROPOUT_MAX_MS) {
                    refuse(s, "refused_released_early", now_ns);
                    return;
                }
                s->dropouts++;
                if (gap > s->dropout_max_gap_ms)
                    s->dropout_max_gap_ms = gap;
            }
            s->press_ns = now_ns;
            s->release_ns = 0;
        }
        return;
    }
    if (s->phase == KBM_V77_WAIT_RELEASE) {
        if (!down && was_down) begin_clicks(s, now_ns);
        return;
    }
    if (s->phase == KBM_V77_CLICKS || s->phase == KBM_V77_SETTLE) {
        if (down && !was_down) {
            s->press_ns = now_ns;
            s->press_is_bounce = 0;
            if (s->release_ns) {
                uint32_t gap = ms_between(s->release_ns, now_ns);
                if (!s->have_gap || gap < s->min_gap_ms)
                    s->min_gap_ms = gap;
                s->have_gap = 1;
                if (gap <= KBM_V77_BOUNCE_MAX_MS) {
                    s->bounce_events++;
                    s->press_is_bounce = 1;
                } else if (gap < KBM_V77_CLICK_MIN_GAP_MS) {
                    /* Too fast to separate intent from bounce. */
                    refuse(s, "refused_too_fast", now_ns);
                    return;
                }
            }
            if (s->phase == KBM_V77_SETTLE && !s->press_is_bounce) {
                /* An 11th deliberate click inside the settle watch:
                 * the count is no longer the instructed 10. */
                refuse(s, "refused_too_fast", now_ns);
                return;
            }
        } else if (!down && was_down) {
            uint32_t held = ms_between(s->press_ns, now_ns);
            s->release_ns = now_ns;
            if (s->press_is_bounce) {
                if (held > KBM_V77_CLICK_MIN_GAP_MS) {
                    /* Held like a deliberate click: it was fast
                     * clicking, not switch bounce. */
                    refuse(s, "refused_too_fast", now_ns);
                    return;
                }
                s->press_is_bounce = 0;
                return; /* settle watch restarts from this release */
            }
            s->clicks++;
            if (s->clicks == 1 || held < s->press_min_ms)
                s->press_min_ms = held;
            if (held > s->press_max_ms) s->press_max_ms = held;
            s->press_total_ms += held;
            if (s->clicks >= KBM_V77_CLICKS_TARGET) {
                s->phase = KBM_V77_SETTLE;
                set_verdict(s, "settling_clicks");
            }
        }
        return;
    }
}

int kbm_v77_stop(KbmV77State *s, uint64_t now_ns) {
    if (!s) return 0;
    if (s->phase == KBM_V77_DONE) return 1;
    if (!active(s)) return 0;
    kbm_v77_tick(s, now_ns);
    if (s->phase == KBM_V77_DONE) return 1;
    if (s->phase == KBM_V77_REFUSED) return 0;
    if (s->phase == KBM_V77_SETTLE && s->last_down != 1)
        return judge(s, now_ns);
    return refuse(s, "refused_incomplete", now_ns);
}

void kbm_v77_cancel(KbmV77State *s) {
    if (!s) return;
    kbm_v77_init(s);
    set_verdict(s, "cancelled");
}

void kbm_v77_diag(const KbmV77State *s, int collected,
                  KbmV77Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->clicks_target = KBM_V77_CLICKS_TARGET;
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "teste do botão de mirar só roda no console, com o mouse "
                 "ligado no PS5");
        return;
    }
    out->collected = 1;
    out->phase = (int)s->phase;
    out->clicks = s->clicks;
    out->bounce_events = s->bounce_events;
    out->dropouts = s->dropouts;
    out->dropout_max_gap_ms = s->dropout_max_gap_ms;
    out->min_gap_ms = s->have_gap ? s->min_gap_ms : 0;
    out->press_min_ms = s->press_min_ms;
    out->press_max_ms = s->press_max_ms;
    out->press_avg_ms = s->clicks > 0
        ? (uint32_t)(s->press_total_ms / (uint64_t)s->clicks) : 0;
    out->duration_ms = s->duration_ms;
    snprintf(out->verdict, sizeof(out->verdict), "%s",
             s->verdict[0] ? s->verdict : "idle");

    const char *next;
    if (!strcmp(out->verdict, "idle") ||
        !strcmp(out->verdict, "cancelled"))
        next = "inicie, segure o botão direito (mirar) por uns 3 "
               "segundos, solte e clique com o direito 10 vezes devagar "
               "(1 por segundo)";
    else if (!strcmp(out->verdict, "grace") ||
             !strcmp(out->verdict, "wait_hold"))
        next = "segure o botão direito (mirar) agora e não solte por "
               "uns 3 segundos";
    else if (!strcmp(out->verdict, "holding"))
        next = "continue segurando o botão direito, sem soltar";
    else if (!strcmp(out->verdict, "wait_release"))
        next = "solte o botão; depois clique com o direito 10 vezes devagar "
               "(1 por segundo)";
    else if (!strcmp(out->verdict, "clicks"))
        next = "clique com o direito devagar, 1 por segundo, até completar "
               "10 cliques";
    else if (!strcmp(out->verdict, "settling_clicks"))
        next = "não clique mais; conferindo se vem clique direito extra "
               "sozinho";
    else if (!strcmp(out->verdict, "aim_clean"))
        next = "botão de mirar limpo: segurou firme e 10 cliques sem "
               "extra; se a mira corta, não é o switch direito";
    else if (!strcmp(out->verdict, "aim_bounce_suspected"))
        next = "um clique direito está virando dois (switch gasto): "
               "limpe/troque o mouse ou passe mirar para "
               "um botão são e repita para confirmar";
    else if (!strcmp(out->verdict, "aim_dropout_suspected"))
        next = "o botão direito solta sozinho segurando a mira (switch gasto): "
               "limpe/troque o mouse ou passe mirar para "
               "um botão são e repita para confirmar";
    else if (!strcmp(out->verdict, "aim_fault_suspected"))
        next = "clique direito extra e soltando segurando: switch gasto; "
               "limpe/troque o mouse ou use um botão são para "
               "mirar";
    else if (!strcmp(out->verdict, "inconclusive_repeat"))
        next = "um evento só pode ser o dedo: repita o teste "
               "com calma e compare";
    else if (!strcmp(out->verdict, "refused_released_early"))
        next = "soltou antes dos 3 segundos: inicie de novo e "
               "segure até a tela mandar soltar";
    else if (!strcmp(out->verdict, "refused_too_fast"))
        next = "cliques rápidos demais para separar do defeito: "
               "repita clicando 1 por segundo";
    else if (!strcmp(out->verdict, "refused_other_button"))
        next = "outro botão entrou no teste: repita só com o "
               "botão direito";
    else if (!strcmp(out->verdict, "refused_no_hold"))
        next = "ninguém segurou o botão: inicie de novo e segure "
               "o direito por uns 3 segundos";
    else if (!strcmp(out->verdict, "refused_timeout"))
        next = "demorou demais nos cliques: repita, 10 cliques "
               "devagar sem parar no meio";
    else if (!strcmp(out->verdict, "refused_click_held"))
        next = "um clique virou segurar: repita com cliques "
               "curtos e devagar";
    else if (!strcmp(out->verdict, "refused_incomplete"))
        next = "teste incompleto: segure 3 segundos e complete "
               "os 10 cliques devagar";
    else
        next = "repita o teste do botão de mirar";
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);
}

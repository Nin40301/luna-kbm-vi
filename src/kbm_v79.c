/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v79 — keyboard W health test. See kbm_v79.h. */
#include "kbm_v79.h"

#include <stdio.h>
#include <string.h>

static void set_verdict(KbmV79State *s, const char *v) {
    snprintf(s->verdict, sizeof(s->verdict), "%s", v);
}

static int active(const KbmV79State *s) {
    return s->phase >= KBM_V79_GRACE && s->phase <= KBM_V79_SETTLE;
}

static uint32_t ms_between(uint64_t from_ns, uint64_t to_ns) {
    if (to_ns <= from_ns) return 0;
    return (uint32_t)((to_ns - from_ns) / 1000000ull);
}

static int refuse(KbmV79State *s, const char *v, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V79_REFUSED;
    set_verdict(s, v);
    return 0;
}

/* Judge a complete session (hold + 10 taps + settle). */
static int judge(KbmV79State *s, uint64_t now_ns) {
    s->duration_ms = ms_between(s->start_ns, now_ns);
    s->phase = KBM_V79_DONE;
    int events = s->chatter_events + s->dropouts;
    if (events == 0)
        set_verdict(s, "key_clean");
    else if (events == 1)
        set_verdict(s, "inconclusive_repeat");
    else if (s->chatter_events >= 2 && s->dropouts == 0)
        set_verdict(s, "chatter_suspected");
    else if (s->dropouts >= 2 && s->chatter_events == 0)
        set_verdict(s, "key_dropout_suspected");
    else
        set_verdict(s, "key_fault_suspected");
    return 1;
}

static void begin_taps(KbmV79State *s, uint64_t now_ns) {
    s->phase = KBM_V79_TAPS;
    s->taps_ns = now_ns;
    s->release_ns = 0; /* hold release is not a tap gap base */
    set_verdict(s, "taps");
}

void kbm_v79_init(KbmV79State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->phase = KBM_V79_IDLE;
    s->last_down = -1;
    set_verdict(s, "idle");
}

int kbm_v79_start(KbmV79State *s, uint64_t now_ns) {
    if (!s) return -1;
    kbm_v79_init(s);
    s->start_ns = now_ns;
    s->phase = KBM_V79_GRACE;
    set_verdict(s, "grace");
    return 0;
}

void kbm_v79_tick(KbmV79State *s, uint64_t now_ns) {
    if (!s || !active(s)) return;
    if (s->phase == KBM_V79_GRACE) {
        if (ms_between(s->start_ns, now_ns) < KBM_V79_GRACE_MS)
            return;
        if (s->last_down == 1) {
            /* Still holding past the grace: that is the hold. */
            s->phase = KBM_V79_HOLDING;
            s->hold_press_ns = now_ns;
            s->press_ns = now_ns;
            set_verdict(s, "holding");
        } else {
            s->phase = KBM_V79_WAIT_HOLD;
            set_verdict(s, "wait_hold");
        }
        return;
    }
    if (s->phase == KBM_V79_WAIT_HOLD) {
        if (ms_between(s->start_ns, now_ns) >
            KBM_V79_GRACE_MS + KBM_V79_WAIT_HOLD_MAX_MS)
            refuse(s, "refused_no_hold", now_ns);
        return;
    }
    if (s->phase == KBM_V79_HOLDING) {
        uint32_t held = ms_between(s->hold_press_ns, now_ns);
        if (s->last_down == 1) {
            if (held >= KBM_V79_HOLD_MS) {
                s->phase = KBM_V79_WAIT_RELEASE;
                set_verdict(s, "wait_release");
            }
        } else if (s->release_ns) {
            uint32_t released_at =
                ms_between(s->hold_press_ns, s->release_ns);
            if (released_at >= KBM_V79_HOLD_EARLY_MS) {
                if (held >= KBM_V79_HOLD_MS)
                    begin_taps(s, now_ns);
            } else if (ms_between(s->release_ns, now_ns) >
                       KBM_V79_DROPOUT_MAX_MS) {
                /* Let go early and stayed off: not a dropout. */
                refuse(s, "refused_released_early", now_ns);
            }
        }
        return;
    }
    if (s->phase == KBM_V79_TAPS) {
        if (s->last_down == 1 &&
            ms_between(s->press_ns, now_ns) >
                KBM_V79_TAP_MAX_HOLD_MS)
            refuse(s, "refused_tap_held", now_ns);
        else if (ms_between(s->taps_ns, now_ns) >
                 KBM_V79_TAPS_MAX_MS)
            refuse(s, "refused_timeout", now_ns);
        return;
    }
    if (s->phase == KBM_V79_SETTLE) {
        if (s->last_down == 1 &&
            ms_between(s->press_ns, now_ns) >
                KBM_V79_TAP_MAX_HOLD_MS)
            refuse(s, "refused_tap_held", now_ns);
        else if (s->last_down != 1 && s->release_ns &&
                 ms_between(s->release_ns, now_ns) >=
                     KBM_V79_SETTLE_MS)
            judge(s, now_ns);
        return;
    }
}

void kbm_v79_feed(KbmV79State *s, int w_down, int other_down,
                  uint64_t now_ns) {
    if (!s || !active(s)) return;
    int down = w_down != 0;
    if (s->phase == KBM_V79_GRACE) {
        /* Whatever was down when the session started: track W,
         * never count. Tick decides at grace end whether a held
         * W is the hold itself. */
        s->last_down = down;
        kbm_v79_tick(s, now_ns);
        return;
    }
    kbm_v79_tick(s, now_ns);
    if (!active(s)) return;
    if (other_down) {
        refuse(s, "refused_other_key", now_ns);
        return;
    }
    if (down == s->last_down) return; /* duplicate report */
    int was_down = s->last_down == 1;
    s->last_down = down;

    if (s->phase == KBM_V79_WAIT_HOLD) {
        if (down) {
            s->phase = KBM_V79_HOLDING;
            s->hold_press_ns = now_ns;
            s->press_ns = now_ns;
            s->release_ns = 0;
            set_verdict(s, "holding");
        }
        return;
    }
    if (s->phase == KBM_V79_HOLDING) {
        if (!down && was_down) {
            s->release_ns = now_ns;
            if (ms_between(s->hold_press_ns, now_ns) >=
                KBM_V79_HOLD_MS)
                begin_taps(s, now_ns);
            /* else: dropout or early release; tick/re-press decides */
        } else if (down && !was_down && s->release_ns) {
            uint32_t gap = ms_between(s->release_ns, now_ns);
            uint32_t released_at =
                ms_between(s->hold_press_ns, s->release_ns);
            if (released_at < KBM_V79_HOLD_EARLY_MS) {
                if (gap > KBM_V79_DROPOUT_MAX_MS) {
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
    if (s->phase == KBM_V79_WAIT_RELEASE) {
        if (!down && was_down) begin_taps(s, now_ns);
        return;
    }
    if (s->phase == KBM_V79_TAPS || s->phase == KBM_V79_SETTLE) {
        if (down && !was_down) {
            s->press_ns = now_ns;
            s->press_is_chatter = 0;
            if (s->release_ns) {
                uint32_t gap = ms_between(s->release_ns, now_ns);
                if (!s->have_gap || gap < s->min_gap_ms)
                    s->min_gap_ms = gap;
                s->have_gap = 1;
                if (gap <= KBM_V79_CHATTER_MAX_MS) {
                    s->chatter_events++;
                    s->press_is_chatter = 1;
                } else if (gap < KBM_V79_TAP_MIN_GAP_MS) {
                    /* Too fast to separate intent from chatter. */
                    refuse(s, "refused_too_fast", now_ns);
                    return;
                }
            }
            if (s->phase == KBM_V79_SETTLE && !s->press_is_chatter) {
                /* An 11th deliberate tap inside the settle watch:
                 * the count is no longer the instructed 10. */
                refuse(s, "refused_too_fast", now_ns);
                return;
            }
        } else if (!down && was_down) {
            uint32_t held = ms_between(s->press_ns, now_ns);
            s->release_ns = now_ns;
            if (s->press_is_chatter) {
                if (held > KBM_V79_TAP_MIN_GAP_MS) {
                    /* Held like a deliberate tap: it was fast
                     * tapping, not key chatter. */
                    refuse(s, "refused_too_fast", now_ns);
                    return;
                }
                s->press_is_chatter = 0;
                return; /* settle watch restarts from this release */
            }
            s->taps++;
            if (s->taps == 1 || held < s->press_min_ms)
                s->press_min_ms = held;
            if (held > s->press_max_ms) s->press_max_ms = held;
            s->press_total_ms += held;
            if (s->taps >= KBM_V79_TAPS_TARGET) {
                s->phase = KBM_V79_SETTLE;
                set_verdict(s, "settling_taps");
            }
        }
        return;
    }
}

int kbm_v79_stop(KbmV79State *s, uint64_t now_ns) {
    if (!s) return 0;
    if (s->phase == KBM_V79_DONE) return 1;
    if (!active(s)) return 0;
    kbm_v79_tick(s, now_ns);
    if (s->phase == KBM_V79_DONE) return 1;
    if (s->phase == KBM_V79_REFUSED) return 0;
    if (s->phase == KBM_V79_SETTLE && s->last_down != 1)
        return judge(s, now_ns);
    return refuse(s, "refused_incomplete", now_ns);
}

void kbm_v79_cancel(KbmV79State *s) {
    if (!s) return;
    kbm_v79_init(s);
    set_verdict(s, "cancelled");
}

void kbm_v79_diag(const KbmV79State *s, int collected,
                  KbmV79Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->taps_target = KBM_V79_TAPS_TARGET;
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "teste do teclado só roda no console, com o "
                 "teclado ligado no PS5");
        return;
    }
    out->collected = 1;
    out->phase = (int)s->phase;
    out->taps = s->taps;
    out->chatter_events = s->chatter_events;
    out->dropouts = s->dropouts;
    out->dropout_max_gap_ms = s->dropout_max_gap_ms;
    out->min_gap_ms = s->have_gap ? s->min_gap_ms : 0;
    out->press_min_ms = s->press_min_ms;
    out->press_max_ms = s->press_max_ms;
    out->press_avg_ms = s->taps > 0
        ? (uint32_t)(s->press_total_ms / (uint64_t)s->taps) : 0;
    out->duration_ms = s->duration_ms;
    snprintf(out->verdict, sizeof(out->verdict), "%s",
             s->verdict[0] ? s->verdict : "idle");

    const char *next;
    if (!strcmp(out->verdict, "idle") ||
        !strcmp(out->verdict, "cancelled"))
        next = "inicie, segure o W por uns 3 segundos, solte e "
               "toque o W 10 vezes devagar (1 por segundo)";
    else if (!strcmp(out->verdict, "grace") ||
             !strcmp(out->verdict, "wait_hold"))
        next = "segure o W agora e não solte por uns 3 segundos";
    else if (!strcmp(out->verdict, "holding"))
        next = "continue segurando o W, sem soltar";
    else if (!strcmp(out->verdict, "wait_release"))
        next = "solte o W; depois toque o W 10 vezes devagar "
               "(1 por segundo)";
    else if (!strcmp(out->verdict, "taps"))
        next = "toque o W devagar, 1 por segundo, até completar "
               "10 toques";
    else if (!strcmp(out->verdict, "settling_taps"))
        next = "não toque mais; conferindo se vem toque extra "
               "sozinho";
    else if (!strcmp(out->verdict, "key_clean"))
        next = "tecla W limpa: segurou firme e 10 toques sem "
               "extra; se o personagem para, não é o W";
    else if (!strcmp(out->verdict, "chatter_suspected"))
        next = "um toque no W está virando dois (contato gasto): "
               "limpe/troque o teclado ou remapeie o movimento "
               "para uma tecla sã e repita para confirmar";
    else if (!strcmp(out->verdict, "key_dropout_suspected"))
        next = "o W solta sozinho segurando (contato gasto): "
               "limpe/troque o teclado ou remapeie o movimento "
               "para uma tecla sã e repita para confirmar";
    else if (!strcmp(out->verdict, "key_fault_suspected"))
        next = "toque extra e soltando segurando: contato do W "
               "gasto; limpe/troque o teclado ou remapeie o "
               "movimento para uma tecla sã";
    else if (!strcmp(out->verdict, "inconclusive_repeat"))
        next = "um evento só pode ser o dedo: repita o teste "
               "com calma e compare";
    else if (!strcmp(out->verdict, "refused_released_early"))
        next = "soltou o W antes dos 3 segundos: inicie de novo "
               "e segure até a tela mandar soltar";
    else if (!strcmp(out->verdict, "refused_too_fast"))
        next = "toques rápidos demais para separar do defeito: "
               "repita tocando o W 1 por segundo";
    else if (!strcmp(out->verdict, "refused_other_key"))
        next = "outra tecla entrou no teste: repita só com o W, "
               "sem encostar nas outras";
    else if (!strcmp(out->verdict, "refused_no_hold"))
        next = "ninguém segurou o W: inicie de novo e segure o "
               "W por uns 3 segundos";
    else if (!strcmp(out->verdict, "refused_timeout"))
        next = "demorou demais nos toques: repita, 10 toques "
               "devagar sem parar no meio";
    else if (!strcmp(out->verdict, "refused_tap_held"))
        next = "um toque virou segurar: repita com toques "
               "curtos e devagar";
    else if (!strcmp(out->verdict, "refused_incomplete"))
        next = "teste incompleto: segure o W 3 segundos e "
               "complete os 10 toques devagar";
    else
        next = "repita o teste do teclado";
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v74 — still-mouse jitter test. See kbm_v74.h. */
#include "kbm_v74.h"

#include <stdio.h>
#include <string.h>

static int64_t i64_abs(int64_t v) { return v < 0 ? -v : v; }

static void set_verdict(KbmV74State *s, const char *v) {
    snprintf(s->verdict, sizeof(s->verdict), "%s", v);
}

static int active(const KbmV74State *s) {
    return s->phase == KBM_V74_SETTLING ||
           s->phase == KBM_V74_MEASURING;
}

/* Window length so far, in ms (0 while settling). */
static uint32_t elapsed_ms(const KbmV74State *s, uint64_t now_ns) {
    if (now_ns <= s->measure_ns) return 0;
    return (uint32_t)((now_ns - s->measure_ns) / 1000000ull);
}

/* Judge the window ending at now_ns. Sets phase DONE/REFUSED and
 * the verdict; returns 1 when judged, 0 when refused. */
static int judge(KbmV74State *s, uint64_t now_ns) {
    s->duration_ms = elapsed_ms(s, now_ns);
    int64_t net = i64_abs(s->sum_dx) + i64_abs(s->sum_dy);
    s->net_ratio_pct =
        s->path > 0 ? (int)(net * 100 / s->path) : 0;
    s->counts_per_sec_x10 =
        s->duration_ms > 0
            ? (int)(s->path * 10000 / (int64_t)s->duration_ms)
            : 0;
    if (s->duration_ms < KBM_V74_MIN_MS) {
        s->phase = KBM_V74_REFUSED;
        set_verdict(s, "refused_too_short");
        return 0;
    }
    if (s->duration_ms > KBM_V74_MAX_MS) {
        s->phase = KBM_V74_REFUSED;
        set_verdict(s, "refused_too_long");
        return 0;
    }
    if (s->path > KBM_V74_MOVED_TOTAL) {
        s->phase = KBM_V74_REFUSED;
        set_verdict(s, "refused_moved");
        return 0;
    }
    s->phase = KBM_V74_DONE;
    if (s->path <= KBM_V74_CLEAN_MAX_TOTAL)
        set_verdict(s, "still_clean");
    else if (net >= KBM_V74_DRIFT_MIN_NET &&
             s->net_ratio_pct >= KBM_V74_DRIFT_MIN_RATIO_PCT)
        set_verdict(s, "drift_suspected");
    else if (s->counts_per_sec_x10 <= KBM_V74_LOW_MAX_CPS_X10)
        set_verdict(s, "jitter_low");
    else if (s->counts_per_sec_x10 > KBM_V74_HIGH_MIN_CPS_X10)
        set_verdict(s, "jitter_high");
    else
        set_verdict(s, "inconclusive_repeat");
    return 1;
}

void kbm_v74_init(KbmV74State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->phase = KBM_V74_IDLE;
    set_verdict(s, "idle");
}

int kbm_v74_start(KbmV74State *s, uint64_t now_ns) {
    if (!s) return -1;
    kbm_v74_init(s);
    s->start_ns = now_ns;
    s->measure_ns = now_ns + (uint64_t)KBM_V74_SETTLE_MS * 1000000ull;
    s->phase = KBM_V74_SETTLING;
    set_verdict(s, "settling");
    return 0;
}

void kbm_v74_tick(KbmV74State *s, uint64_t now_ns) {
    if (!s || !active(s)) return;
    if (s->phase == KBM_V74_SETTLING) {
        if (now_ns < s->measure_ns) return;
        s->phase = KBM_V74_MEASURING;
        set_verdict(s, "measuring");
    }
    uint32_t ms = elapsed_ms(s, now_ns);
    if (ms > KBM_V74_MAX_MS)
        judge(s, now_ns); /* refuses refused_too_long by name */
    else if (ms >= KBM_V74_TARGET_MS)
        judge(s, now_ns); /* auto-conclude the ~3 s window */
}

void kbm_v74_feed(KbmV74State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns) {
    if (!s || !active(s)) return;
    kbm_v74_tick(s, now_ns);
    if (!active(s)) return; /* auto-concluded before this report */
    if (s->phase == KBM_V74_SETTLING) return; /* hand leaving */
    int64_t adx = dx < 0 ? -(int64_t)dx : dx;
    int64_t ady = dy < 0 ? -(int64_t)dy : dy;
    int single = (int)(adx + ady);
    s->reports++;
    s->last_ns = now_ns;
    if (single > s->max_single) s->max_single = single;
    if (single >= KBM_V74_MOVED_SINGLE) {
        /* touch-sized report: refuse on the spot, by name */
        s->sum_dx += dx;
        s->sum_dy += dy;
        s->path += single;
        s->noisy_reports++;
        s->duration_ms = elapsed_ms(s, now_ns);
        int64_t net = i64_abs(s->sum_dx) + i64_abs(s->sum_dy);
        s->net_ratio_pct =
            s->path > 0 ? (int)(net * 100 / s->path) : 0;
        s->counts_per_sec_x10 =
            s->duration_ms > 0
                ? (int)(s->path * 10000 / (int64_t)s->duration_ms)
                : 0;
        s->phase = KBM_V74_REFUSED;
        set_verdict(s, "refused_moved");
        return;
    }
    if (single > 0) s->noisy_reports++;
    s->sum_dx += dx;
    s->sum_dy += dy;
    s->path += single;
    int sign_x = dx > 0 ? 1 : dx < 0 ? -1 : 0;
    int sign_y = dy > 0 ? 1 : dy < 0 ? -1 : 0;
    if (sign_x) {
        if (s->last_sign_x && sign_x != s->last_sign_x)
            s->reversals++;
        s->last_sign_x = sign_x;
    }
    if (sign_y) {
        if (s->last_sign_y && sign_y != s->last_sign_y)
            s->reversals++;
        s->last_sign_y = sign_y;
    }
}

int kbm_v74_stop(KbmV74State *s, uint64_t now_ns) {
    if (!s) return 0;
    if (s->phase == KBM_V74_DONE) return 1;
    if (!active(s)) return 0;
    kbm_v74_tick(s, now_ns);
    if (s->phase == KBM_V74_DONE) return 1;
    if (s->phase == KBM_V74_REFUSED) return 0;
    return judge(s, now_ns);
}

void kbm_v74_cancel(KbmV74State *s) {
    if (!s) return;
    kbm_v74_init(s);
    set_verdict(s, "cancelled");
}

void kbm_v74_diag(const KbmV74State *s, int collected,
                  KbmV74Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "teste de tremor só roda no console, com o mouse "
                 "ligado no PS5");
        return;
    }
    out->collected = 1;
    out->phase = (int)s->phase;
    out->total_counts = s->path;
    out->net_dx = s->sum_dx;
    out->net_dy = s->sum_dy;
    out->net_counts = i64_abs(s->sum_dx) + i64_abs(s->sum_dy);
    out->reports = s->reports;
    out->noisy_reports = s->noisy_reports;
    out->max_single = s->max_single;
    out->reversals = s->reversals;
    if (active(s)) {
        /* live window so far, judged at the last report */
        out->duration_ms =
            s->phase == KBM_V74_MEASURING && s->last_ns
                ? elapsed_ms(s, s->last_ns)
                : 0;
        out->net_ratio_pct =
            s->path > 0 ? (int)(out->net_counts * 100 / s->path) : 0;
        out->counts_per_sec_x10 =
            out->duration_ms > 0
                ? (int)(s->path * 10000 / (int64_t)out->duration_ms)
                : 0;
    } else {
        out->duration_ms = s->duration_ms;
        out->net_ratio_pct = s->net_ratio_pct;
        out->counts_per_sec_x10 = s->counts_per_sec_x10;
    }
    snprintf(out->verdict, sizeof(out->verdict), "%s",
             s->verdict[0] ? s->verdict : "idle");

    const char *next;
    if (!strcmp(out->verdict, "idle") ||
        !strcmp(out->verdict, "cancelled"))
        next = "inicie, tire a mão do mouse e não encoste por uns "
               "3 segundos; a LUNA conclui sozinha";
    else if (!strcmp(out->verdict, "settling"))
        next = "tire a mão do mouse agora e não encoste";
    else if (!strcmp(out->verdict, "measuring"))
        next = "não encoste no mouse; medindo o tremor parado";
    else if (!strcmp(out->verdict, "still_clean"))
        next = "mouse parado limpo: nenhum tremor do sensor/"
               "superfície; se a câmera treme, não é daqui";
    else if (!strcmp(out->verdict, "jitter_low"))
        next = "tremor leve parado: troque a superfície/mousepad "
               "e limpe o sensor; repita o teste para confirmar";
    else if (!strcmp(out->verdict, "jitter_high"))
        next = "tremor forte parado: superfície ruim ou sensor "
               "sujo; use mousepad, limpe o sensor, levante menos "
               "o mouse e repita";
    else if (!strcmp(out->verdict, "drift_suspected"))
        next = "o mouse anda sozinho num sentido: superfície/"
               "sensor empurrando counts; troque o mousepad, "
               "limpe o sensor e repita sem encostar";
    else if (!strcmp(out->verdict, "inconclusive_repeat"))
        next = "tremor no meio do caminho: repita sem encostar "
               "nada na mesa e compare";
    else if (!strcmp(out->verdict, "refused_moved"))
        next = "o mouse se mexeu de verdade (encostou nele); "
               "inicie de novo e tire a mão";
    else if (!strcmp(out->verdict, "refused_too_short"))
        next = "janela curta demais: deixe medir os 3 segundos "
               "sem encostar";
    else if (!strcmp(out->verdict, "refused_too_long"))
        next = "janela longa demais: inicie de novo e deixe "
               "concluir sozinho em ~3 segundos";
    else
        next = "repita o teste de tremor do mouse parado";
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);
}

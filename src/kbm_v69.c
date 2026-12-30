/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v69 — measured DPI calibration. See kbm_v69.h. */
#include "kbm_v69.h"

#include <stdio.h>
#include <string.h>

static int64_t i64_abs(int64_t v) { return v < 0 ? -v : v; }

static void set_verdict(KbmV69State *s, const char *v) {
    snprintf(s->verdict, sizeof(s->verdict), "%s", v);
}

void kbm_v69_init(KbmV69State *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->phase = KBM_V69_IDLE;
    set_verdict(s, "idle");
}

int kbm_v69_start(KbmV69State *s, int distance_cm_x10,
                  int informed_dpi, uint64_t now_ns) {
    if (!s) return -1;
    kbm_v69_init(s);
    if (distance_cm_x10 < KBM_V69_MIN_DISTANCE_CM_X10 ||
        distance_cm_x10 > KBM_V69_MAX_DISTANCE_CM_X10) {
        s->phase = KBM_V69_REFUSED;
        s->distance_cm_x10 = distance_cm_x10;
        set_verdict(s, "refused_distance");
        return -1;
    }
    s->phase = KBM_V69_ARMED;
    s->distance_cm_x10 = distance_cm_x10;
    s->informed_dpi = informed_dpi;
    s->armed_ns = now_ns;
    set_verdict(s, "armed_waiting_move");
    return 0;
}

void kbm_v69_tick(KbmV69State *s, uint64_t now_ns) {
    if (!s) return;
    if (s->phase != KBM_V69_ARMED && s->phase != KBM_V69_MEASURING)
        return;
    uint64_t since = s->phase == KBM_V69_MEASURING
                         ? s->first_move_ns
                         : s->armed_ns;
    if (now_ns > since && now_ns - since > KBM_V69_TIMEOUT_NS) {
        s->phase = KBM_V69_REFUSED;
        set_verdict(s, "refused_timeout");
    }
}

void kbm_v69_feed(KbmV69State *s, int32_t dx, int32_t dy,
                  uint64_t now_ns) {
    if (!s) return;
    if (s->phase != KBM_V69_ARMED && s->phase != KBM_V69_MEASURING)
        return;
    kbm_v69_tick(s, now_ns);
    if (s->phase != KBM_V69_ARMED && s->phase != KBM_V69_MEASURING)
        return;
    int64_t adx = dx < 0 ? -(int64_t)dx : dx;
    int64_t ady = dy < 0 ? -(int64_t)dy : dy;
    if (s->phase == KBM_V69_ARMED) {
        if (adx + ady < 2) return; /* jitter while reaching */
        s->phase = KBM_V69_MEASURING;
        s->first_move_ns = now_ns;
        set_verdict(s, "measuring");
    }
    s->sum_dx += dx;
    s->sum_dy += dy;
    s->path_x += adx;
    s->path_y += ady;
    s->reports++;
    s->last_ns = now_ns;
    int sign = dx > 0 ? 1 : dx < 0 ? -1 : 0;
    if (sign && s->last_dx_sign && sign != s->last_dx_sign)
        s->reversals++;
    if (sign) s->last_dx_sign = sign;
}

int kbm_v69_stop(KbmV69State *s, uint64_t now_ns) {
    if (!s) return 0;
    if (s->phase == KBM_V69_DONE) return 1;
    if (s->phase != KBM_V69_ARMED && s->phase != KBM_V69_MEASURING)
        return 0;
    kbm_v69_tick(s, now_ns);
    if (s->phase == KBM_V69_REFUSED) return 0;

    int64_t counts = i64_abs(s->sum_dx);
    s->duration_ms = s->first_move_ns && s->last_ns > s->first_move_ns
                         ? (uint32_t)((s->last_ns - s->first_move_ns) /
                                      1000000ull)
                         : 0;
    s->straight_pct = s->path_x > 0
                          ? (int)(counts * 100 / s->path_x)
                          : 0;
    s->drift_pct = counts > 0
                       ? (int)(i64_abs(s->sum_dy) * 100 / counts)
                       : 0;
    /* counts per inch: counts * 2.54 cm/in / distance_cm,
     * distance_cm = distance_cm_x10 / 10, rounded. */
    int64_t dpi = 0;
    if (s->distance_cm_x10 > 0)
        dpi = (counts * 254 + s->distance_cm_x10 * 5) /
              ((int64_t)s->distance_cm_x10 * 10);
    s->measured_dpi = (int)dpi;

    const char *fail = NULL;
    if (counts < KBM_V69_MIN_COUNTS)
        fail = "refused_too_short";
    else if (s->duration_ms < KBM_V69_MIN_DURATION_MS)
        fail = "refused_too_fast";
    else if (s->straight_pct < KBM_V69_MIN_STRAIGHT_PCT)
        fail = "refused_not_straight";
    else if (s->drift_pct > KBM_V69_MAX_DRIFT_PCT)
        fail = "refused_drift";
    else if (dpi < KBM_V69_MIN_DPI || dpi > KBM_V69_MAX_DPI)
        fail = "refused_dpi_range";
    if (fail) {
        s->phase = KBM_V69_REFUSED;
        set_verdict(s, fail);
        return 0;
    }
    s->phase = KBM_V69_DONE;
    set_verdict(s, "measured_ok");
    return 1;
}

void kbm_v69_cancel(KbmV69State *s) {
    if (!s) return;
    kbm_v69_init(s);
    set_verdict(s, "cancelled");
}

void kbm_v69_mark_applied(KbmV69State *s) {
    if (!s || s->phase != KBM_V69_DONE) return;
    s->applied = 1;
    set_verdict(s, "applied");
}

void kbm_v69_diag(const KbmV69State *s, int collected,
                  int informed_dpi, KbmV69Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->informed_dpi = informed_dpi;
    if (!collected || !s) {
        snprintf(out->verdict, sizeof(out->verdict), "not_collected");
        snprintf(out->next_action_pt, sizeof(out->next_action_pt),
                 "calibração de DPI medido só roda no console, com o "
                 "mouse ligado no PS5");
        return;
    }
    out->collected = 1;
    out->phase = (int)s->phase;
    out->distance_cm_x10 = s->distance_cm_x10;
    out->counts_x = i64_abs(s->sum_dx);
    out->reports = s->reports;
    out->reversals = s->reversals;
    out->measured_dpi = s->measured_dpi;
    out->straight_pct = s->straight_pct;
    out->drift_pct = s->drift_pct;
    out->duration_ms = s->duration_ms;
    out->applied = s->applied;
    if (s->measured_dpi > 0)
        out->suggested_dpi = ((s->measured_dpi + 25) / 50) * 50;
    if (s->measured_dpi > 0 && informed_dpi > 0)
        out->deviation_pct =
            (s->measured_dpi - informed_dpi) * 100 / informed_dpi;
    snprintf(out->verdict, sizeof(out->verdict), "%s",
             s->verdict[0] ? s->verdict : "idle");

    const char *next;
    if (!strcmp(out->verdict, "idle") ||
        !strcmp(out->verdict, "cancelled"))
        next = "meça uma distância reta no mousepad (ex.: 10 cm), "
               "inicie, arraste o mouse só na horizontal e pare";
    else if (!strcmp(out->verdict, "armed_waiting_move"))
        next = "arraste o mouse na horizontal pela distância "
               "informada, sem voltar, e aperte parar";
    else if (!strcmp(out->verdict, "measuring"))
        next = "continue até o fim da distância e aperte parar";
    else if (!strcmp(out->verdict, "measured_ok"))
        next = "confira o DPI medido contra o informado; aplicar "
               "só muda o DPI do cálculo cm/360";
    else if (!strcmp(out->verdict, "applied"))
        next = "DPI medido aplicado; jogue e confira a câmera, "
               "rollback é digitar o DPI antigo";
    else if (!strcmp(out->verdict, "refused_too_short"))
        next = "arraste a distância inteira informada; counts "
               "demais faltando para acreditar";
    else if (!strcmp(out->verdict, "refused_too_fast"))
        next = "arraste mais devagar, levando pelo menos meio "
               "segundo na distância";
    else if (!strcmp(out->verdict, "refused_not_straight"))
        next = "arraste num sentido só, sem ir e voltar";
    else if (!strcmp(out->verdict, "refused_drift"))
        next = "arraste só na horizontal, sem descer/subir junto";
    else if (!strcmp(out->verdict, "refused_timeout"))
        next = "sessão expirou em 30 s; inicie de novo e arraste";
    else if (!strcmp(out->verdict, "refused_distance"))
        next = "distância precisa ficar entre 5 e 50 cm";
    else if (!strcmp(out->verdict, "refused_dpi_range"))
        next = "resultado fora de 100..32000 DPI; confira a "
               "distância informada e repita";
    else
        next = "repita a calibração de DPI medido";
    snprintf(out->next_action_pt, sizeof(out->next_action_pt),
             "%s", next);
}

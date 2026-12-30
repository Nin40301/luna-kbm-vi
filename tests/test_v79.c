/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host tests for kbm_v79 keyboard W health session. */
#include "../src/kbm_v79.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; \
        printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define MS(x) ((uint64_t)(x) * 1000000ull)
/* feed(w_down, other_down, t) shorthands */
#define W(s, t) kbm_v79_feed((s), 1, 0, (t))
#define UP(s, t) kbm_v79_feed((s), 0, 0, (t))

/* Start at t=0, grace passes with W up, hold press at 1000 ms,
 * hold completes at 4000, release at 4100 -> taps phase.
 * Returns the taps-phase start time (4100 ms). */
static uint64_t to_taps(KbmV79State *s) {
    kbm_v79_start(s, 0);
    UP(s, MS(100));
    kbm_v79_tick(s, MS(600));
    CHECK(s->phase == KBM_V79_WAIT_HOLD);
    W(s, MS(1000));
    CHECK(s->phase == KBM_V79_HOLDING);
    kbm_v79_tick(s, MS(4000));
    CHECK(s->phase == KBM_V79_WAIT_RELEASE);
    UP(s, MS(4100));
    CHECK(s->phase == KBM_V79_TAPS);
    return MS(4100);
}

/* One intended tap: press at t, release 100 ms later.
 * Returns release time. */
static uint64_t tap(KbmV79State *s, uint64_t t) {
    W(s, t);
    UP(s, t + MS(100));
    return t + MS(100);
}

static void finish_clean_taps(KbmV79State *s, uint64_t rel,
                              int already) {
    uint64_t t = rel;
    for (int i = already; i < 10; i++)
        t = tap(s, t + MS(600));
    CHECK(s->phase == KBM_V79_SETTLE);
    kbm_v79_tick(s, t + MS(300));
    CHECK(s->phase == KBM_V79_DONE);
}

int main(void) {
    KbmV79State s;
    KbmV79Diag d;

    /* not_collected is honest */
    kbm_v79_diag(NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.taps == 0 && d.chatter_events == 0 && d.dropouts == 0);
    CHECK(d.taps_target == 10);

    /* clean session end to end */
    uint64_t t = to_taps(&s);
    finish_clean_taps(&s, t, 0);
    CHECK(!strcmp(s.verdict, "key_clean"));
    CHECK(s.taps == 10 && s.chatter_events == 0 && s.dropouts == 0);
    CHECK(s.press_min_ms == 100 && s.press_max_ms == 100);
    kbm_v79_diag(&s, 1, &d);
    CHECK(d.collected == 1 && d.press_avg_ms == 100);
    CHECK(d.min_gap_ms == 600);
    CHECK(strstr(d.next_action_pt, "limpa") != NULL);

    /* W activity inside grace is ignored, then real hold;
     * duplicate reports do nothing */
    kbm_v79_start(&s, 0);
    W(&s, MS(100));
    UP(&s, MS(300));
    kbm_v79_tick(&s, MS(600));
    CHECK(s.phase == KBM_V79_WAIT_HOLD);
    CHECK(s.dropouts == 0 && s.taps == 0);
    UP(&s, MS(700));
    W(&s, MS(1000));
    W(&s, MS(1500));
    CHECK(s.phase == KBM_V79_HOLDING && s.dropouts == 0);
    kbm_v79_tick(&s, MS(4000));
    UP(&s, MS(4100));
    finish_clean_taps(&s, MS(4100), 0);
    CHECK(!strcmp(s.verdict, "key_clean"));

    /* still holding W past grace counts as the hold */
    kbm_v79_start(&s, 0);
    W(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    CHECK(s.phase == KBM_V79_HOLDING);
    kbm_v79_tick(&s, MS(3600));
    CHECK(s.phase == KBM_V79_WAIT_RELEASE);
    UP(&s, MS(3700));
    finish_clean_taps(&s, MS(3700), 0);
    CHECK(!strcmp(s.verdict, "key_clean"));

    /* two chatters -> chatter_suspected (120 ms = boundary) */
    t = to_taps(&s);
    uint64_t rel = tap(&s, t + MS(600));
    W(&s, rel + MS(40));           /* chatter 1 */
    UP(&s, rel + MS(70));
    rel = tap(&s, rel + MS(700));
    W(&s, rel + MS(120));          /* chatter 2, boundary */
    UP(&s, rel + MS(150));
    CHECK(s.chatter_events == 2 && s.taps == 2);
    finish_clean_taps(&s, rel + MS(150), 2);
    CHECK(!strcmp(s.verdict, "chatter_suspected"));
    CHECK(s.min_gap_ms == 40);

    /* chatter after tap 10 is caught in the settle watch */
    t = to_taps(&s);
    rel = t;
    for (int i = 0; i < 10; i++) rel = tap(&s, rel + MS(600));
    CHECK(s.phase == KBM_V79_SETTLE);
    W(&s, rel + MS(50));
    UP(&s, rel + MS(80));
    W(&s, rel + MS(120));
    UP(&s, rel + MS(150));
    kbm_v79_tick(&s, rel + MS(450));
    CHECK(s.phase == KBM_V79_DONE);
    CHECK(s.chatter_events == 2);
    CHECK(!strcmp(s.verdict, "chatter_suspected"));

    /* one event only -> inconclusive, never a guess */
    t = to_taps(&s);
    rel = tap(&s, t + MS(600));
    W(&s, rel + MS(40));
    UP(&s, rel + MS(70));
    finish_clean_taps(&s, rel + MS(70), 1);
    CHECK(!strcmp(s.verdict, "inconclusive_repeat"));

    /* two hold dropouts -> key_dropout_suspected */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(1800));
    W(&s, MS(1850));               /* dropout 50 ms */
    UP(&s, MS(2600));
    W(&s, MS(2680));               /* dropout 80 ms */
    CHECK(s.dropouts == 2 && s.dropout_max_gap_ms == 80);
    kbm_v79_tick(&s, MS(4000));
    CHECK(s.phase == KBM_V79_WAIT_RELEASE);
    UP(&s, MS(4100));
    finish_clean_taps(&s, MS(4100), 0);
    CHECK(!strcmp(s.verdict, "key_dropout_suspected"));

    /* one dropout only -> inconclusive */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(2000));
    W(&s, MS(2060));
    kbm_v79_tick(&s, MS(4000));
    UP(&s, MS(4100));
    finish_clean_taps(&s, MS(4100), 0);
    CHECK(!strcmp(s.verdict, "inconclusive_repeat"));

    /* one dropout + one chatter -> key_fault_suspected */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(2000));
    W(&s, MS(2060));
    kbm_v79_tick(&s, MS(4000));
    UP(&s, MS(4100));
    rel = tap(&s, MS(4700));
    W(&s, rel + MS(40));
    UP(&s, rel + MS(70));
    finish_clean_taps(&s, rel + MS(70), 1);
    CHECK(!strcmp(s.verdict, "key_fault_suspected"));

    /* released early and stayed off -> refused by name */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(2000));
    kbm_v79_tick(&s, MS(2400));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_released_early"));

    /* released early, re-press too late -> same refusal */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(2000));
    W(&s, MS(2400));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_released_early"));

    /* dropout gap boundary: 300 ms is a dropout, 301 is early */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(2000));
    W(&s, MS(2300));
    CHECK(s.phase == KBM_V79_HOLDING && s.dropouts == 1);
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(2000));
    W(&s, MS(2301));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_released_early"));

    /* release near the end of the hold is completion, not early */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    UP(&s, MS(3800));              /* 2800 ms held */
    kbm_v79_tick(&s, MS(4000));
    CHECK(s.phase == KBM_V79_TAPS);
    CHECK(s.dropouts == 0);
    finish_clean_taps(&s, MS(4000), 0);
    CHECK(!strcmp(s.verdict, "key_clean"));

    /* tapping too fast to separate -> refused_too_fast;
     * 121 ms and 349 ms gaps are too fast, 350 ms is a tap */
    t = to_taps(&s);
    rel = tap(&s, t + MS(600));
    W(&s, rel + MS(121));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));
    t = to_taps(&s);
    rel = tap(&s, t + MS(600));
    W(&s, rel + MS(349));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));
    t = to_taps(&s);
    rel = tap(&s, t + MS(600));
    rel = tap(&s, rel + MS(350));  /* boundary: slow enough */
    CHECK(s.phase == KBM_V79_TAPS && s.taps == 2);
    finish_clean_taps(&s, rel, 2);
    CHECK(!strcmp(s.verdict, "key_clean"));

    /* chatter-classified press held like a real tap -> too fast */
    t = to_taps(&s);
    rel = tap(&s, t + MS(600));
    W(&s, rel + MS(40));
    CHECK(s.chatter_events == 1);
    UP(&s, rel + MS(540));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));

    /* 11th tap inside the settle watch -> too fast (a tap after
     * the 300 ms watch is already judged clean by tick) */
    t = to_taps(&s);
    rel = t;
    for (int i = 0; i < 10; i++) rel = tap(&s, rel + MS(600));
    CHECK(s.phase == KBM_V79_SETTLE);
    W(&s, rel + MS(200));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));

    /* another key interfering -> refused_other_key, whether it
     * arrives alone, with W, or while W is held */
    t = to_taps(&s);
    kbm_v79_feed(&s, 0, 1, t + MS(600));   /* e.g. A or Shift */
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_other_key"));
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    W(&s, MS(1000));
    kbm_v79_feed(&s, 1, 1, MS(1500));      /* A joins held W */
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_other_key"));

    /* never holding -> refused_no_hold */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    kbm_v79_tick(&s, MS(16000));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_no_hold"));

    /* taps never finished -> refused_timeout */
    t = to_taps(&s);
    rel = tap(&s, t + MS(600));
    kbm_v79_tick(&s, t + MS(46000));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_timeout"));

    /* a tap that becomes a hold -> refused_tap_held
     * (1500 ms boundary still ok, 1501 refuses) */
    t = to_taps(&s);
    W(&s, t + MS(600));
    kbm_v79_tick(&s, t + MS(2100));
    CHECK(s.phase == KBM_V79_TAPS);
    kbm_v79_tick(&s, t + MS(2101));
    CHECK(s.phase == KBM_V79_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_tap_held"));

    /* stop incomplete -> refused_incomplete; stop in settle judges */
    t = to_taps(&s);
    rel = tap(&s, t + MS(600));
    CHECK(kbm_v79_stop(&s, rel + MS(600)) == 0);
    CHECK(!strcmp(s.verdict, "refused_incomplete"));
    t = to_taps(&s);
    rel = t;
    for (int i = 0; i < 10; i++) rel = tap(&s, rel + MS(600));
    CHECK(kbm_v79_stop(&s, rel + MS(100)) == 1);
    CHECK(!strcmp(s.verdict, "key_clean"));

    /* cancel and idle feed are ignored */
    kbm_v79_start(&s, 0);
    kbm_v79_cancel(&s);
    CHECK(s.phase == KBM_V79_IDLE);
    CHECK(!strcmp(s.verdict, "cancelled"));
    W(&s, MS(1000));
    CHECK(s.phase == KBM_V79_IDLE && s.taps == 0);
    kbm_v79_diag(&s, 1, &d);
    CHECK(strstr(d.next_action_pt, "segure o W") != NULL);

    /* intermediate guidance names the W in PT */
    kbm_v79_start(&s, 0);
    UP(&s, MS(100));
    kbm_v79_tick(&s, MS(600));
    kbm_v79_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "wait_hold"));
    CHECK(strstr(d.next_action_pt, "segure o W agora") != NULL);
    W(&s, MS(1000));
    kbm_v79_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "holding"));
    CHECK(strstr(d.next_action_pt, "segurando o W") != NULL);

    /* press duration stats across varied taps */
    t = to_taps(&s);
    rel = t;
    for (int i = 0; i < 10; i++) {
        uint64_t press = rel + MS(600);
        W(&s, press);
        rel = press + MS(50 + i * 10);     /* 50..140 ms */
        UP(&s, rel);
    }
    kbm_v79_tick(&s, rel + MS(300));
    CHECK(!strcmp(s.verdict, "key_clean"));
    kbm_v79_diag(&s, 1, &d);
    CHECK(d.press_min_ms == 50 && d.press_max_ms == 140);
    CHECK(d.press_avg_ms == 95);

    printf("%s: %d checks, %d failures\n",
           failures ? "FAIL" : "PASS", checks, failures);
    return failures ? 1 : 0;
}

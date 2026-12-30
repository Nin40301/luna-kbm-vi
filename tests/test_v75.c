/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host tests for kbm_v75 click-health session. */
#include "../src/kbm_v75.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; \
        printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define MS(x) ((uint64_t)(x) * 1000000ull)
#define DOWN 1u
#define UP 0u

/* Start at t=0, grace passes with button up, hold press at 1000 ms,
 * hold completes at 4000, release at 4100 -> clicks phase.
 * Returns the clicks-phase start time (4100 ms). */
static uint64_t to_clicks(KbmV75State *s) {
    kbm_v75_start(s, 0);
    kbm_v75_feed(s, UP, MS(100));
    kbm_v75_tick(s, MS(600));
    CHECK(s->phase == KBM_V75_WAIT_HOLD);
    kbm_v75_feed(s, DOWN, MS(1000));
    CHECK(s->phase == KBM_V75_HOLDING);
    kbm_v75_tick(s, MS(4000));
    CHECK(s->phase == KBM_V75_WAIT_RELEASE);
    kbm_v75_feed(s, UP, MS(4100));
    CHECK(s->phase == KBM_V75_CLICKS);
    return MS(4100);
}

/* One intended click: press at t, release 100 ms later.
 * Returns release time. */
static uint64_t click(KbmV75State *s, uint64_t t) {
    kbm_v75_feed(s, DOWN, t);
    kbm_v75_feed(s, UP, t + MS(100));
    return t + MS(100);
}

static void finish_clean_clicks(KbmV75State *s, uint64_t rel,
                                int already) {
    uint64_t t = rel;
    for (int i = already; i < 10; i++)
        t = click(s, t + MS(600));
    CHECK(s->phase == KBM_V75_SETTLE);
    kbm_v75_tick(s, t + MS(300));
    CHECK(s->phase == KBM_V75_DONE);
}

int main(void) {
    KbmV75State s;
    KbmV75Diag d;

    /* not_collected is honest */
    kbm_v75_diag(NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.clicks == 0 && d.bounce_events == 0 && d.dropouts == 0);
    CHECK(d.clicks_target == 10);

    /* clean session end to end */
    uint64_t t = to_clicks(&s);
    finish_clean_clicks(&s, t, 0);
    CHECK(!strcmp(s.verdict, "click_clean"));
    CHECK(s.clicks == 10 && s.bounce_events == 0 && s.dropouts == 0);
    CHECK(s.press_min_ms == 100 && s.press_max_ms == 100);
    kbm_v75_diag(&s, 1, &d);
    CHECK(d.collected == 1 && d.press_avg_ms == 100);
    CHECK(d.min_gap_ms == 600);
    CHECK(strstr(d.next_action_pt, "limpo") != NULL);

    /* start click inside grace is ignored, then real hold */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, DOWN, MS(100));
    kbm_v75_feed(&s, UP, MS(300));
    kbm_v75_tick(&s, MS(600));
    CHECK(s.phase == KBM_V75_WAIT_HOLD);
    CHECK(s.dropouts == 0 && s.clicks == 0);
    /* duplicate reports do nothing */
    kbm_v75_feed(&s, UP, MS(700));
    kbm_v75_feed(&s, DOWN, MS(1000));
    kbm_v75_feed(&s, DOWN, MS(1500));
    CHECK(s.phase == KBM_V75_HOLDING && s.dropouts == 0);
    kbm_v75_tick(&s, MS(4000));
    kbm_v75_feed(&s, UP, MS(4100));
    finish_clean_clicks(&s, MS(4100), 0);
    CHECK(!strcmp(s.verdict, "click_clean"));

    /* still holding past grace counts as the hold */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, DOWN, MS(100));
    kbm_v75_tick(&s, MS(600));
    CHECK(s.phase == KBM_V75_HOLDING);
    kbm_v75_tick(&s, MS(3600));
    CHECK(s.phase == KBM_V75_WAIT_RELEASE);
    kbm_v75_feed(&s, UP, MS(3700));
    finish_clean_clicks(&s, MS(3700), 0);
    CHECK(!strcmp(s.verdict, "click_clean"));

    /* two bounces -> bounce_suspected */
    t = to_clicks(&s);
    uint64_t rel = click(&s, t + MS(600));
    kbm_v75_feed(&s, DOWN, rel + MS(40));   /* bounce 1 */
    kbm_v75_feed(&s, UP, rel + MS(70));
    rel = click(&s, rel + MS(700));
    kbm_v75_feed(&s, DOWN, rel + MS(120));  /* bounce 2, boundary */
    kbm_v75_feed(&s, UP, rel + MS(150));
    CHECK(s.bounce_events == 2 && s.clicks == 2);
    finish_clean_clicks(&s, rel + MS(150), 2);
    CHECK(!strcmp(s.verdict, "bounce_suspected"));
    CHECK(s.min_gap_ms == 40);

    /* bounce after click 10 is caught in the settle watch */
    t = to_clicks(&s);
    rel = t;
    for (int i = 0; i < 10; i++) rel = click(&s, rel + MS(600));
    CHECK(s.phase == KBM_V75_SETTLE);
    kbm_v75_feed(&s, DOWN, rel + MS(50));
    kbm_v75_feed(&s, UP, rel + MS(80));
    kbm_v75_feed(&s, DOWN, rel + MS(120));
    kbm_v75_feed(&s, UP, rel + MS(150));
    kbm_v75_tick(&s, rel + MS(450));
    CHECK(s.phase == KBM_V75_DONE);
    CHECK(s.bounce_events == 2);
    CHECK(!strcmp(s.verdict, "bounce_suspected"));

    /* one event only -> inconclusive, never a guess */
    t = to_clicks(&s);
    rel = click(&s, t + MS(600));
    kbm_v75_feed(&s, DOWN, rel + MS(40));
    kbm_v75_feed(&s, UP, rel + MS(70));
    finish_clean_clicks(&s, rel + MS(70), 1);
    CHECK(!strcmp(s.verdict, "inconclusive_repeat"));

    /* two hold dropouts -> hold_dropout_suspected */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, UP, MS(100));
    kbm_v75_tick(&s, MS(600));
    kbm_v75_feed(&s, DOWN, MS(1000));
    kbm_v75_feed(&s, UP, MS(1800));
    kbm_v75_feed(&s, DOWN, MS(1850));       /* dropout 50 ms */
    kbm_v75_feed(&s, UP, MS(2600));
    kbm_v75_feed(&s, DOWN, MS(2680));       /* dropout 80 ms */
    CHECK(s.dropouts == 2 && s.dropout_max_gap_ms == 80);
    kbm_v75_tick(&s, MS(4000));
    CHECK(s.phase == KBM_V75_WAIT_RELEASE);
    kbm_v75_feed(&s, UP, MS(4100));
    finish_clean_clicks(&s, MS(4100), 0);
    CHECK(!strcmp(s.verdict, "hold_dropout_suspected"));

    /* one dropout + one bounce -> click_fault_suspected */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, UP, MS(100));
    kbm_v75_tick(&s, MS(600));
    kbm_v75_feed(&s, DOWN, MS(1000));
    kbm_v75_feed(&s, UP, MS(2000));
    kbm_v75_feed(&s, DOWN, MS(2060));
    kbm_v75_tick(&s, MS(4000));
    kbm_v75_feed(&s, UP, MS(4100));
    rel = click(&s, MS(4700));
    kbm_v75_feed(&s, DOWN, rel + MS(40));
    kbm_v75_feed(&s, UP, rel + MS(70));
    finish_clean_clicks(&s, rel + MS(70), 1);
    CHECK(!strcmp(s.verdict, "click_fault_suspected"));

    /* released early and stayed off -> refused by name */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, UP, MS(100));
    kbm_v75_tick(&s, MS(600));
    kbm_v75_feed(&s, DOWN, MS(1000));
    kbm_v75_feed(&s, UP, MS(2000));
    kbm_v75_tick(&s, MS(2400));
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_released_early"));

    /* released early, re-press too late -> same refusal */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, UP, MS(100));
    kbm_v75_tick(&s, MS(600));
    kbm_v75_feed(&s, DOWN, MS(1000));
    kbm_v75_feed(&s, UP, MS(2000));
    kbm_v75_feed(&s, DOWN, MS(2400));
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_released_early"));

    /* release near the end of the hold is completion, not early */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, UP, MS(100));
    kbm_v75_tick(&s, MS(600));
    kbm_v75_feed(&s, DOWN, MS(1000));
    kbm_v75_feed(&s, UP, MS(3800));         /* 2800 ms held */
    kbm_v75_tick(&s, MS(4000));
    CHECK(s.phase == KBM_V75_CLICKS);
    CHECK(s.dropouts == 0);
    finish_clean_clicks(&s, MS(4000), 0);
    CHECK(!strcmp(s.verdict, "click_clean"));

    /* clicking too fast to separate -> refused_too_fast */
    t = to_clicks(&s);
    rel = click(&s, t + MS(600));
    kbm_v75_feed(&s, DOWN, rel + MS(200));
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));

    /* bounce-classified press held like a real click -> too fast */
    t = to_clicks(&s);
    rel = click(&s, t + MS(600));
    kbm_v75_feed(&s, DOWN, rel + MS(40));
    CHECK(s.bounce_events == 1);
    kbm_v75_feed(&s, UP, rel + MS(540));
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));

    /* another button interfering -> refused_other_button */
    t = to_clicks(&s);
    kbm_v75_feed(&s, 2u, t + MS(600));      /* right button */
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_other_button"));

    /* never holding -> refused_no_hold */
    kbm_v75_start(&s, 0);
    kbm_v75_feed(&s, UP, MS(100));
    kbm_v75_tick(&s, MS(600));
    kbm_v75_tick(&s, MS(16000));
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_no_hold"));

    /* clicks never finished -> refused_timeout */
    t = to_clicks(&s);
    rel = click(&s, t + MS(600));
    kbm_v75_tick(&s, t + MS(46000));
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_timeout"));

    /* a click that becomes a hold -> refused_click_held */
    t = to_clicks(&s);
    kbm_v75_feed(&s, DOWN, t + MS(600));
    kbm_v75_tick(&s, t + MS(2200));
    CHECK(s.phase == KBM_V75_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_click_held"));

    /* stop incomplete -> refused_incomplete; stop in settle judges */
    t = to_clicks(&s);
    rel = click(&s, t + MS(600));
    CHECK(kbm_v75_stop(&s, rel + MS(600)) == 0);
    CHECK(!strcmp(s.verdict, "refused_incomplete"));
    t = to_clicks(&s);
    rel = t;
    for (int i = 0; i < 10; i++) rel = click(&s, rel + MS(600));
    CHECK(kbm_v75_stop(&s, rel + MS(100)) == 1);
    CHECK(!strcmp(s.verdict, "click_clean"));

    /* cancel and idle feed are ignored */
    kbm_v75_start(&s, 0);
    kbm_v75_cancel(&s);
    CHECK(s.phase == KBM_V75_IDLE);
    CHECK(!strcmp(s.verdict, "cancelled"));
    kbm_v75_feed(&s, DOWN, MS(1000));
    CHECK(s.phase == KBM_V75_IDLE && s.clicks == 0);
    kbm_v75_diag(&s, 1, &d);
    CHECK(strstr(d.next_action_pt, "segure") != NULL);

    /* press duration stats across varied clicks */
    t = to_clicks(&s);
    rel = t;
    for (int i = 0; i < 10; i++) {
        uint64_t press = rel + MS(600);
        kbm_v75_feed(&s, DOWN, press);
        rel = press + MS(50 + i * 10);      /* 50..140 ms */
        kbm_v75_feed(&s, UP, rel);
    }
    kbm_v75_tick(&s, rel + MS(300));
    CHECK(!strcmp(s.verdict, "click_clean"));
    kbm_v75_diag(&s, 1, &d);
    CHECK(d.press_min_ms == 50 && d.press_max_ms == 140);
    CHECK(d.press_avg_ms == 95);

    printf("%s: %d checks, %d failures\n",
           failures ? "FAIL" : "PASS", checks, failures);
    return failures ? 1 : 0;
}

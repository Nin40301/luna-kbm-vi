/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host tests for kbm_v76 scroll-wheel encoder-health session. */
#include "../src/kbm_v76.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; \
        printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define MS(x) ((uint64_t)(x) * 1000000ull)

/* Start at t=0 and pass the grace. */
static void begin(KbmV76State *s) {
    kbm_v76_start(s, 0);
    kbm_v76_tick(s, MS(600));
    CHECK(s->phase == KBM_V76_WAIT_FIRST);
}

/* n intended notches of dir, one per second from t0.
 * Returns the last notch time. */
static uint64_t leg(KbmV76State *s, int dir, int n, uint64_t t0) {
    uint64_t t = t0;
    for (int i = 0; i < n; i++) {
        kbm_v76_feed(s, dir, 0, t);
        t += MS(1000);
    }
    return t - MS(1000);
}

/* Finish leg2 cleanly from the first leg2 notch time and judge. */
static void finish_leg2(KbmV76State *s, int dir2, uint64_t t0) {
    uint64_t last = leg(s, dir2, 10, t0);
    CHECK(s->phase == KBM_V76_SETTLE);
    kbm_v76_tick(s, last + MS(500));
    CHECK(s->phase == KBM_V76_DONE);
}

int main(void) {
    KbmV76State s;
    KbmV76Diag d;
    uint64_t last;

    /* not_collected is honest */
    kbm_v76_diag(NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.steps_leg1 == 0 && d.steps_leg2 == 0);
    CHECK(d.steps_target == 10 && d.reverse_events == 0);

    /* clean session, down first */
    begin(&s);
    last = leg(&s, -1, 10, MS(1000));
    CHECK(s.phase == KBM_V76_LEG2);
    CHECK(s.direction1 == -1 && s.steps_leg1 == 10);
    finish_leg2(&s, 1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "scroll_clean"));
    CHECK(s.steps_leg2 == 10 && s.reverse_events == 0);
    CHECK(s.burst_events == 0 && s.multi_reports == 0);
    kbm_v76_diag(&s, 1, &d);
    CHECK(d.collected == 1 && d.min_gap_ms == 1000);
    CHECK(d.max_step == 1 && d.direction1 == -1);
    CHECK(strstr(d.next_action_pt, "limpa") != NULL);

    /* clean session, up first (either direction defines leg 1) */
    begin(&s);
    last = leg(&s, 1, 10, MS(1000));
    CHECK(s.direction1 == 1);
    finish_leg2(&s, -1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "scroll_clean"));

    /* wheel and button inside grace are ignored */
    kbm_v76_start(&s, 0);
    kbm_v76_feed(&s, -1, 1, MS(100));
    kbm_v76_feed(&s, -1, 0, MS(300));
    kbm_v76_tick(&s, MS(600));
    CHECK(s.phase == KBM_V76_WAIT_FIRST);
    CHECK(s.steps_leg1 == 0 && s.direction1 == 0);
    last = leg(&s, -1, 10, MS(1000));
    finish_leg2(&s, 1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "scroll_clean"));

    /* two reverse steps in leg 1: encoder backwards */
    begin(&s);
    leg(&s, -1, 3, MS(1000));                 /* t=1000..3000 */
    kbm_v76_feed(&s, 1, 0, MS(3500));         /* reverse 1 */
    leg(&s, -1, 3, MS(4000));                 /* 4000..6000 */
    kbm_v76_feed(&s, 1, 0, MS(6500));         /* reverse 2 */
    last = leg(&s, -1, 4, MS(7000));          /* 7000..10000 */
    CHECK(s.steps_leg1 == 10 && s.reverse_events == 2);
    finish_leg2(&s, 1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "reverse_suspected"));
    kbm_v76_diag(&s, 1, &d);
    CHECK(strstr(d.next_action_pt, "para trás") != NULL);

    /* one reverse step only: could be a finger */
    begin(&s);
    leg(&s, -1, 5, MS(1000));
    kbm_v76_feed(&s, 1, 0, MS(5500));
    last = leg(&s, -1, 5, MS(6000));
    finish_leg2(&s, 1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "inconclusive_repeat"));

    /* reverse step during leg 2 counts the same */
    begin(&s);
    last = leg(&s, -1, 10, MS(1000));
    leg(&s, 1, 3, last + MS(1000));
    kbm_v76_feed(&s, -1, 0, last + MS(3500));
    kbm_v76_feed(&s, -1, 0, last + MS(4500));
    last = leg(&s, 1, 7, last + MS(5000));
    kbm_v76_tick(&s, last + MS(500));
    CHECK(s.phase == KBM_V76_DONE);
    CHECK(!strcmp(s.verdict, "reverse_suspected"));

    /* two burst extras (<=120 ms after the intended notch) */
    begin(&s);
    leg(&s, -1, 2, MS(1000));                 /* 1000, 2000 */
    kbm_v76_feed(&s, -1, 0, MS(2008));        /* burst 1 */
    leg(&s, -1, 3, MS(3000));                 /* 3000..5000 */
    kbm_v76_feed(&s, -1, 0, MS(5120));        /* burst 2, boundary */
    last = leg(&s, -1, 5, MS(6000));
    CHECK(s.steps_leg1 == 10 && s.burst_events == 2);
    finish_leg2(&s, 1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "double_suspected"));

    /* two multi-step reports (one slow notch, 2-3 steps) */
    begin(&s);
    kbm_v76_feed(&s, -2, 0, MS(1000));
    leg(&s, -1, 4, MS(2000));
    kbm_v76_feed(&s, -3, 0, MS(6000));
    last = leg(&s, -1, 4, MS(7000));
    CHECK(s.steps_leg1 == 10 && s.multi_reports == 2);
    CHECK(s.max_step == 3);
    finish_leg2(&s, 1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "double_suspected"));

    /* one reverse + one burst: fault, not inconclusive */
    begin(&s);
    leg(&s, -1, 2, MS(1000));
    kbm_v76_feed(&s, -1, 0, MS(2008));        /* burst */
    kbm_v76_feed(&s, 1, 0, MS(2500));         /* reverse */
    last = leg(&s, -1, 8, MS(3000));
    finish_leg2(&s, 1, last + MS(1000));
    CHECK(!strcmp(s.verdict, "scroll_fault_suspected"));

    /* burst in the settle watch restarts it and counts */
    begin(&s);
    last = leg(&s, -1, 10, MS(1000));
    last = leg(&s, 1, 10, last + MS(1000));
    CHECK(s.phase == KBM_V76_SETTLE);
    kbm_v76_feed(&s, 1, 0, last + MS(50));    /* settle burst */
    kbm_v76_tick(&s, last + MS(500));
    CHECK(s.phase == KBM_V76_SETTLE);         /* watch restarted */
    kbm_v76_tick(&s, last + MS(550));
    CHECK(s.phase == KBM_V76_DONE);
    CHECK(!strcmp(s.verdict, "inconclusive_repeat"));
    CHECK(s.burst_events == 1);

    /* reverse in the settle watch counts */
    begin(&s);
    last = leg(&s, -1, 10, MS(1000));
    last = leg(&s, 1, 10, last + MS(1000));
    kbm_v76_feed(&s, -1, 0, last + MS(200));
    kbm_v76_feed(&s, -1, 0, last + MS(400));
    kbm_v76_tick(&s, last + MS(900));
    CHECK(s.phase == KBM_V76_DONE);
    CHECK(!strcmp(s.verdict, "reverse_suspected"));

    /* deliberate extra notch after the count refuses */
    begin(&s);
    last = leg(&s, -1, 10, MS(1000));
    last = leg(&s, 1, 10, last + MS(1000));
    kbm_v76_feed(&s, 1, 0, last + MS(400));
    CHECK(s.phase == KBM_V76_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_extra_steps"));

    /* too fast: intended notches 121-349 ms apart refuse;
     * 350 ms is the slowest allowed boundary and passes */
    begin(&s);
    kbm_v76_feed(&s, -1, 0, MS(1000));
    kbm_v76_feed(&s, -1, 0, MS(1121));
    CHECK(s.phase == KBM_V76_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));
    begin(&s);
    kbm_v76_feed(&s, -1, 0, MS(1000));
    kbm_v76_feed(&s, -1, 0, MS(1349));
    CHECK(s.phase == KBM_V76_REFUSED);
    begin(&s);
    for (int i = 0; i < 10; i++)
        kbm_v76_feed(&s, -1, 0, MS(1000 + i * 350));
    CHECK(s.phase == KBM_V76_LEG2);
    for (int i = 0; i < 10; i++)
        kbm_v76_feed(&s, 1, 0, MS(5000 + i * 350));
    kbm_v76_tick(&s, MS(5000 + 9 * 350 + 500));
    CHECK(!strcmp(s.verdict, "scroll_clean"));
    kbm_v76_diag(&s, 1, &d);
    CHECK(d.min_gap_ms == 350);

    /* spun report (>3 steps) refuses, even INT32_MIN safely */
    begin(&s);
    kbm_v76_feed(&s, -4, 0, MS(1000));
    CHECK(s.phase == KBM_V76_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));
    begin(&s);
    kbm_v76_feed(&s, INT32_MIN, 0, MS(1000));
    CHECK(s.phase == KBM_V76_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_fast"));

    /* button pressed mid-test refuses by name */
    begin(&s);
    leg(&s, -1, 2, MS(1000));
    kbm_v76_feed(&s, 0, 4, MS(2500));         /* middle button */
    CHECK(s.phase == KBM_V76_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_button_pressed"));

    /* never scrolling refuses; boundary does not */
    begin(&s);
    kbm_v76_tick(&s, MS(15500));
    CHECK(s.phase == KBM_V76_WAIT_FIRST);
    kbm_v76_tick(&s, MS(15501));
    CHECK(s.phase == KBM_V76_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_no_scroll"));

    /* leg timeout refuses */
    begin(&s);
    leg(&s, -1, 2, MS(1000));
    kbm_v76_tick(&s, MS(1000 + 45001));
    CHECK(s.phase == KBM_V76_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_timeout"));

    /* stop incomplete refuses; stop in settle judges */
    begin(&s);
    leg(&s, -1, 5, MS(1000));
    CHECK(kbm_v76_stop(&s, MS(6000)) == 0);
    CHECK(!strcmp(s.verdict, "refused_incomplete"));
    begin(&s);
    last = leg(&s, -1, 10, MS(1000));
    last = leg(&s, 1, 10, last + MS(1000));
    CHECK(kbm_v76_stop(&s, last + MS(100)) == 1);
    CHECK(!strcmp(s.verdict, "scroll_clean"));

    /* cancel and idle feed are ignored */
    kbm_v76_start(&s, 0);
    kbm_v76_cancel(&s);
    CHECK(s.phase == KBM_V76_IDLE);
    CHECK(!strcmp(s.verdict, "cancelled"));
    kbm_v76_feed(&s, -1, 0, MS(1000));
    CHECK(s.phase == KBM_V76_IDLE && s.steps_leg1 == 0);
    kbm_v76_diag(&s, 1, &d);
    CHECK(strstr(d.next_action_pt, "gire a roda") != NULL);

    printf("%s: %d checks, %d failures\n",
           failures ? "FAIL" : "PASS", checks, failures);
    return failures ? 1 : 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v78 — fast-flick sensor test checks. */
#include "../src/kbm_v78.h"

#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { failures++; \
        printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define MS(x) ((uint64_t)(x) * 1000000ull)

/* One fast flick: `reports` reports of dx each, 8 ms apart
 * (125 Hz generic mouse), starting at *t; then a 500 ms pause
 * so the quiet gap closes it. Returns end time. */
static uint64_t flick(KbmV78State *s, uint64_t t, int32_t dx,
                      int reports) {
    for (int i = 0; i < reports; i++) {
        kbm_v78_feed(s, dx, 0, t);
        t += MS(8);
    }
    t += MS(500);
    kbm_v78_tick(s, t);
    return t;
}

static void start_collecting(KbmV78State *s) {
    kbm_v78_start(s, 0);
    kbm_v78_tick(s, MS(600));
}

int main(void) {
    KbmV78State s;
    KbmV78Diag d;

    /* not_collected shape */
    kbm_v78_diag(NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.flicks_target == 5);

    /* clean: 5 fast flicks alternating direction, dx=60 x25
     * = 1500 counts in 192 ms (~7800 cps), no cap, no reversal */
    start_collecting(&s);
    uint64_t t = MS(1000);
    for (int i = 0; i < 5; i++)
        t = flick(&s, t, i % 2 ? -60 : 60, 25);
    CHECK(s.phase == KBM_V78_DONE);
    CHECK(!strcmp(s.verdict, "flick_clean"));
    CHECK(s.flicks == 5);
    CHECK(s.clip_reports == 0 && s.reversal_events == 0);
    CHECK(s.peak_report == 60);
    CHECK(s.best_cps > 7000 && s.best_cps < 9000);
    CHECK(s.total_counts == 7500);
    kbm_v78_diag(&s, 1, &d);
    CHECK(d.collected == 1 && d.flicks == 5);
    CHECK(strstr(d.next_action_pt, "limpo") != NULL);

    /* clipping: reports pinned at the 127 cap in every flick */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 5; i++)
        t = flick(&s, t, 127, 15); /* 1905 counts, 112 ms */
    CHECK(s.phase == KBM_V78_DONE);
    CHECK(!strcmp(s.verdict, "clipping_suspected"));
    CHECK(s.clip_flicks == 5);
    CHECK(s.clip_reports == 75);
    CHECK(s.peak_report == 127);

    /* negative cap -128 also clips */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 5; i++)
        t = flick(&s, t, -128, 15);
    CHECK(!strcmp(s.verdict, "clipping_suspected"));

    /* spin-out: reversal reports against the flick after speed */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 20; j++) {
            kbm_v78_feed(&s, 70, 0, t); t += MS(8);
        }
        kbm_v78_feed(&s, -40, 0, t); t += MS(8); /* reversal */
        for (int j = 0; j < 5; j++) {
            kbm_v78_feed(&s, 70, 0, t); t += MS(8);
        }
        t += MS(500);
        kbm_v78_tick(&s, t);
    }
    CHECK(s.phase == KBM_V78_DONE);
    CHECK(!strcmp(s.verdict, "spinout_suspected"));
    CHECK(s.reversal_events == 5);
    CHECK(s.clip_flicks == 0);

    /* one reversal only: inconclusive, never a guess */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 4; i++)
        t = flick(&s, t, 60, 25);
    for (int j = 0; j < 20; j++) {
        kbm_v78_feed(&s, 70, 0, t); t += MS(8);
    }
    kbm_v78_feed(&s, -40, 0, t); t += MS(8);
    for (int j = 0; j < 5; j++) {
        kbm_v78_feed(&s, 70, 0, t); t += MS(8);
    }
    t += MS(500);
    kbm_v78_tick(&s, t);
    CHECK(!strcmp(s.verdict, "inconclusive_repeat"));

    /* both faults together */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 12; j++) {
            kbm_v78_feed(&s, 127, 0, t); t += MS(8);
        }
        kbm_v78_feed(&s, -40, 0, t); t += MS(8);
        for (int j = 0; j < 4; j++) {
            kbm_v78_feed(&s, 127, 0, t); t += MS(8);
        }
        t += MS(500);
        kbm_v78_tick(&s, t);
    }
    CHECK(!strcmp(s.verdict, "flick_fault_suspected"));

    /* slow swipes refuse by name after 3, none judged */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 3; i++) {
        /* 1500 counts over ~2 s: big but slow */
        for (int j = 0; j < 25; j++) {
            kbm_v78_feed(&s, 60, 0, t); t += MS(80);
        }
        t += MS(500);
        kbm_v78_tick(&s, t);
    }
    CHECK(s.phase == KBM_V78_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_too_slow"));
    CHECK(s.flicks == 0 && s.slow_flicks == 3);

    /* diagonal flicks refuse by name */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 25; j++) {
            kbm_v78_feed(&s, 60, 60, t); t += MS(8);
        }
        t += MS(500);
        kbm_v78_tick(&s, t);
    }
    CHECK(s.phase == KBM_V78_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_drift"));

    /* small repositioning bursts are ignored, flicks still count */
    start_collecting(&s);
    t = MS(1000);
    t = flick(&s, t, 20, 10); /* 200 counts: ignored */
    CHECK(s.small_bursts == 1 && s.flicks == 0);
    for (int i = 0; i < 5; i++)
        t = flick(&s, t, 60, 25);
    CHECK(!strcmp(s.verdict, "flick_clean"));

    /* grace movement ignored; no flick at all refuses */
    kbm_v78_start(&s, 0);
    kbm_v78_feed(&s, 127, 0, MS(100));
    kbm_v78_tick(&s, MS(600));
    CHECK(s.flicks == 0 && s.clip_reports == 0);
    kbm_v78_tick(&s, MS(70000));
    CHECK(s.phase == KBM_V78_REFUSED);
    CHECK(!strcmp(s.verdict, "refused_no_flick"));

    /* stop incomplete refuses; stop after 5 judges */
    start_collecting(&s);
    t = flick(&s, MS(1000), 60, 25);
    CHECK(kbm_v78_stop(&s, t) == 0);
    CHECK(!strcmp(s.verdict, "refused_incomplete"));

    /* flick closed by the next flick's first report (no tick) */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 25; j++) {
            kbm_v78_feed(&s, 60, 0, t); t += MS(8);
        }
        t += MS(500); /* pause, next feed closes it */
    }
    kbm_v78_feed(&s, 60, 0, t); /* closes flick 5 -> judged */
    CHECK(s.phase == KBM_V78_DONE);
    CHECK(!strcmp(s.verdict, "flick_clean"));

    /* cancel resets to a named idle */
    start_collecting(&s);
    kbm_v78_cancel(&s);
    kbm_v78_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "cancelled"));
    CHECK(d.flicks == 0);

    /* boundary: exactly 1200 counts qualifies; 1175 does not */
    start_collecting(&s);
    t = flick(&s, MS(1000), 60, 20); /* 1200 counts, 152 ms */
    CHECK(s.flicks == 1);
    start_collecting(&s);
    t = flick(&s, MS(1000), 47, 25); /* 1175 counts */
    CHECK(s.flicks == 0 && s.small_bursts == 1);

    /* 2 capped reports in a flick is not a clipped flick */
    start_collecting(&s);
    t = MS(1000);
    for (int i = 0; i < 5; i++) {
        kbm_v78_feed(&s, 127, 0, t); t += MS(8);
        kbm_v78_feed(&s, 127, 0, t); t += MS(8);
        for (int j = 0; j < 20; j++) {
            kbm_v78_feed(&s, 60, 0, t); t += MS(8);
        }
        t += MS(500);
        kbm_v78_tick(&s, t);
    }
    CHECK(!strcmp(s.verdict, "flick_clean"));
    CHECK(s.clip_reports == 10 && s.clip_flicks == 0);

    printf("test_v78: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

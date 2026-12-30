/* LUNA KBM VI v72 host tests: adaptive anti-judder interval. */
#include "../src/kbm_v72.h"
#include "../src/kbm_v71.h"
#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV72Input in(int hz, int cls, unsigned gap, int age) {
    KbmV72Input i;
    i.injector_hz = hz; i.class_hz = cls;
    i.gap_p50_us = gap; i.evidence_age_ms = age;
    return i;
}

int main(void) {
    KbmV72Source src;
    KbmV72Input i;
    KbmV72State s;
    KbmV72Decision d;
    KbmV72Diag dg;
    uint64_t t = 1000000000ull;

    /* candidate: no evidence -> declared 125 Hz assumption */
    i = in(250, 0, 0, -1);
    CHECK(kbm_v72_candidate_us(&i, &src) == 8000);
    CHECK(src == KBM_V72_SRC_ASSUMED_125);
    /* stale evidence never claims measured */
    i = in(250, 1000, 1000, 10001);
    CHECK(kbm_v72_candidate_us(&i, &src) == 8000);
    CHECK(src == KBM_V72_SRC_ASSUMED_125);
    /* fresh gap wins, rounded to the 500 us grid */
    i = in(250, 125, 4100, 100);
    CHECK(kbm_v72_candidate_us(&i, &src) == 4000);
    CHECK(src == KBM_V72_SRC_MEASURED_GAP);
    i = in(250, 0, 7900, 0);
    CHECK(kbm_v72_candidate_us(&i, &src) == 8000);
    /* suspect tiny gap falls back to the class bucket */
    i = in(250, 500, 90, 100);
    CHECK(kbm_v72_candidate_us(&i, &src) == 2000);
    CHECK(src == KBM_V72_SRC_MEASURED_CLASS);
    /* invalid class + no gap -> assumption, not a guess */
    i = in(250, 333, 0, 100);
    CHECK(kbm_v72_candidate_us(&i, &src) == 8000);
    CHECK(src == KBM_V72_SRC_ASSUMED_125);
    /* slow mouse clamps at the 16 ms floor */
    i = in(250, 0, 32000, 100);
    CHECK(kbm_v72_candidate_us(&i, &src) == 16000);

    /* K by interval: fast mouse = identity at 250 Hz injector */
    CHECK(kbm_v71_k_for_interval(250, 4000) == 1);
    CHECK(kbm_v71_k_for_interval(250, 1000) == 1);
    CHECK(kbm_v71_k_for_interval(250, 8000) == 2);
    CHECK(kbm_v71_k_for_interval(250, 16000) == 4);
    CHECK(kbm_v71_k_for_interval(60, 16000) == 1);
    CHECK(kbm_v71_k_for_interval(0, 8000) == 1);
    CHECK(kbm_v71_k_for_interval(250, 0) == 2); /* assumption */

    /* first decision adopts; measured 250 Hz -> K=1 identity */
    kbm_v72_init(&s);
    i = in(250, 250, 4000, 50);
    d = kbm_v72_decide(&s, &i, t);
    CHECK(d.interval_us == 4000 && d.k == 1 && !d.holding);
    CHECK(d.source == KBM_V72_SRC_MEASURED_GAP);
    kbm_v72_diag(&s, 1, &dg);
    CHECK(!strcmp(dg.verdict, "measured_identity"));
    CHECK(!strcmp(dg.source, "measured_gap"));

    /* jitter within 12.5% keeps the adopted interval */
    i = in(250, 250, 4400, 50); /* candidate 4500, within band */
    d = kbm_v72_decide(&s, &i, t + 1000000ull);
    CHECK(d.interval_us == 4000 && !d.holding && s.adoptions == 1);

    /* real change must stay stable 500 ms before adoption */
    i = in(250, 125, 8000, 50);
    d = kbm_v72_decide(&s, &i, t + 2000000ull);
    CHECK(d.interval_us == 4000 && d.holding && d.k == 1);
    d = kbm_v72_decide(&s, &i, t + 2000000ull + 499000000ull);
    CHECK(d.interval_us == 4000 && d.holding);
    d = kbm_v72_decide(&s, &i, t + 2000000ull + 500000000ull);
    CHECK(d.interval_us == 8000 && !d.holding && d.k == 2);
    CHECK(s.adoptions == 2);
    kbm_v72_diag(&s, 1, &dg);
    CHECK(!strcmp(dg.verdict, "measured_spread"));

    /* flapping candidate resets the stability clock */
    i = in(250, 1000, 1000, 50);
    d = kbm_v72_decide(&s, &i, t + 600000000ull);
    CHECK(d.holding && d.interval_us == 8000);
    i = in(250, 500, 2000, 50);
    d = kbm_v72_decide(&s, &i, t + 900000000ull);
    CHECK(d.holding && d.interval_us == 8000);
    d = kbm_v72_decide(&s, &i, t + 900000000ull + 500000000ull);
    CHECK(d.interval_us == 2000 && d.k == 1 && !d.holding);

    /* evidence expiring: assumption is declared, after stability */
    kbm_v72_init(&s);
    i = in(250, 0, 0, -1);
    d = kbm_v72_decide(&s, &i, t);
    CHECK(d.interval_us == 8000 && d.k == 2);
    CHECK(d.source == KBM_V72_SRC_ASSUMED_125);
    kbm_v72_diag(&s, 1, &dg);
    CHECK(!strcmp(dg.verdict, "assumed_125"));
    /* same interval, now measured: provenance upgrades in place */
    i = in(250, 125, 8000, 10);
    d = kbm_v72_decide(&s, &i, t + 1000000ull);
    CHECK(d.interval_us == 8000 && s.adoptions == 1);
    CHECK(d.source == KBM_V72_SRC_MEASURED_GAP);

    /* host shape is honest */
    kbm_v72_diag(NULL, 0, &dg);
    CHECK(!strcmp(dg.verdict, "not_collected") && dg.collected == 0);
    kbm_v72_init(&s);
    kbm_v72_diag(&s, 1, &dg);
    CHECK(!strcmp(dg.verdict, "waiting_raw"));

    /* step_ex: fast interval is exact identity even when enabled */
    {
        KbmV71State a; int64_t ox, oy;
        kbm_v71_init(&a); kbm_v71_set_enabled(&a, 1);
        kbm_v71_step_ex(&a, 250, 4000, t, 37, -11, &ox, &oy);
        CHECK(ox == 37 && oy == -11);
        CHECK(a.pending_x == 0 && a.pending_y == 0);
    }
    /* step_ex: slow interval spreads over K=4, conserving counts,
     * and the 12 ms age cap does not flush it early */
    {
        KbmV71State a; int64_t ox, oy, total = 0; int n;
        kbm_v71_init(&a); kbm_v71_set_enabled(&a, 1);
        kbm_v71_step_ex(&a, 250, 16000, t, 40, 0, &ox, &oy);
        total += ox;
        CHECK(ox == 10);
        /* 13 ms later: still spreading (cap is 20 ms here) */
        kbm_v71_step_ex(&a, 250, 16000, t + 13000000ull, 0, 0, &ox, &oy);
        total += ox;
        CHECK(a.age_flushes == 0);
        for (n = 0; n < 8; n++) {
            kbm_v71_step_ex(&a, 250, 16000,
                            t + 14000000ull + (uint64_t)n * 1000000ull,
                            0, 0, &ox, &oy);
            total += ox;
        }
        kbm_v71_set_enabled(&a, 0);
        kbm_v71_step_ex(&a, 250, 16000, t + 30000000ull, 0, 0, &ox, &oy);
        total += ox;
        CHECK(total == 40);
    }

    printf("test_v72: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

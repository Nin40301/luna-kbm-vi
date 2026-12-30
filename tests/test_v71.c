/* LUNA KBM VI v71 host tests: optional anti-judder. */
#include "../src/kbm_v71.h"
#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main(void) {
    KbmV71State s; KbmV71Diag d; int64_t ox, oy;
    uint64_t t = 1000000000ull;

    /* K by rate */
    CHECK(kbm_v71_k_for_hz(250) == 2);
    CHECK(kbm_v71_k_for_hz(125) == 1);
    CHECK(kbm_v71_k_for_hz(60) == 1);
    CHECK(kbm_v71_k_for_hz(500) == 4);
    CHECK(kbm_v71_k_for_hz(1000) == 4); /* clamped */
    CHECK(kbm_v71_k_for_hz(0) == 1);
    CHECK(kbm_v71_k_for_hz(-5) == 1);

    /* default OFF = exact identity, diag honest */
    kbm_v71_init(&s);
    kbm_v71_step(&s, 250, t, 37, -11, &ox, &oy);
    CHECK(ox == 37 && oy == -11);
    kbm_v71_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "off_raw_1_1") && d.enabled == 0);
    kbm_v71_diag(NULL, 0, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && d.collected == 0);

    /* ON at 250 Hz: 125 Hz batch of 40 spreads 20+10+5+... and
     * zero-input ticks keep releasing; total conserved exactly */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    int64_t total_out = 0;
    kbm_v71_step(&s, 250, t, 40, 0, &ox, &oy); total_out += ox;
    CHECK(ox == 20 && oy == 0);
    t += 4000000ull;
    kbm_v71_step(&s, 250, t, 0, 0, &ox, &oy); total_out += ox;
    CHECK(ox == 10);
    for (int i = 0; i < 40 && s.pending_x; i++) {
        t += 4000000ull;
        kbm_v71_step(&s, 250, t, 0, 0, &ox, &oy); total_out += ox;
    }
    CHECK(total_out == 40 && s.pending_x == 0);
    CHECK(s.input_counts == 40 && s.output_counts == 40);
    kbm_v71_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "on_smoothing") && d.k == 2);

    /* lone count is not starved: lands within K ticks */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    kbm_v71_step(&s, 250, t, 1, 0, &ox, &oy);
    int64_t lone = ox;
    t += 4000000ull;
    kbm_v71_step(&s, 250, t, 0, 0, &ox, &oy); lone += ox;
    CHECK(lone == 1 && s.pending_x == 0);

    /* negative counts conserve too */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    int64_t neg = 0;
    kbm_v71_step(&s, 250, t, -30, 12, &ox, &oy); neg += ox;
    CHECK(ox == -15 && oy == 6);
    for (int i = 0; i < 40 && (s.pending_x || s.pending_y); i++) {
        t += 4000000ull;
        kbm_v71_step(&s, 250, t, 0, 0, &ox, &oy); neg += ox;
    }
    CHECK(neg == -30 && s.pending_x == 0 && s.pending_y == 0);

    /* flick bypass: everything now, no held remainder */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    kbm_v71_step(&s, 250, t, 40, 0, &ox, &oy); /* holds 20 */
    t += 4000000ull;
    kbm_v71_step(&s, 250, t, 300, 0, &ox, &oy);
    CHECK(ox == 320 && s.pending_x == 0 && s.bypass_flick == 1);
    CHECK(!strcmp(s.last_action, "flick_bypass"));

    /* reversal flushes pending instead of counter-pushing */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    kbm_v71_step(&s, 250, t, 40, 0, &ox, &oy);
    t += 4000000ull;
    kbm_v71_step(&s, 250, t, -5, 0, &ox, &oy);
    CHECK(ox == 15 && s.pending_x == 0 && s.reversal_flushes == 1);

    /* age cap: pending older than 12 ms flushes whole */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    kbm_v71_step(&s, 250, t, 40, 0, &ox, &oy);
    kbm_v71_step(&s, 250, t + 13000000ull, 2, 0, &ox, &oy);
    CHECK(ox == 22 && s.pending_x == 0 && s.age_flushes == 1);

    /* turning off releases held counts on the next flush */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    kbm_v71_step(&s, 250, t, 40, 0, &ox, &oy);
    kbm_v71_set_enabled(&s, 0);
    t += 4000000ull;
    kbm_v71_step(&s, 250, t, 3, 0, &ox, &oy);
    CHECK(ox == 23 && s.pending_x == 0 && s.off_flushes == 1);

    /* K=1 rate is identity even when on */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    kbm_v71_step(&s, 60, t, 25, -7, &ox, &oy);
    CHECK(ox == 25 && oy == -7 && s.pending_x == 0);
    kbm_v71_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "on_identity_k1"));

    /* waiting verdict before any smoothing */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    kbm_v71_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "on_waiting") || !strcmp(d.verdict, "on_identity_k1"));

    /* long mixed stream: conservation at the end */
    kbm_v71_init(&s); kbm_v71_set_enabled(&s, 1);
    int64_t in_sum = 0, out_sum = 0;
    for (int i = 0; i < 500; i++) {
        int64_t in = (i % 7) * 3 - 5; /* includes reversals */
        in_sum += in;
        t += 4000000ull;
        kbm_v71_step(&s, 250, t, in, 0, &ox, &oy);
        out_sum += ox;
    }
    kbm_v71_set_enabled(&s, 0);
    t += 4000000ull;
    kbm_v71_step(&s, 250, t, 0, 0, &ox, &oy); out_sum += ox;
    CHECK(out_sum == in_sum && s.pending_x == 0);

    printf("test_v71: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

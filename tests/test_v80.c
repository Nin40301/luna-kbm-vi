/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host tests for kbm_v80 consolidated PC-quality verdict.
 */
#include "../src/kbm_v80.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV80Input all_clean(void)
{
    KbmV80Input in;
    in.verdict[KBM_V80_CHECK_TICK] = "stable";
    in.verdict[KBM_V80_CHECK_RAW_AGE] = "fresh";
    in.verdict[KBM_V80_CHECK_DPI] = "measured_ok";
    in.verdict[KBM_V80_CHECK_ACCEL] = "linear_ok";
    in.verdict[KBM_V80_CHECK_JITTER] = "still_clean";
    in.verdict[KBM_V80_CHECK_CLICK] = "click_clean";
    in.verdict[KBM_V80_CHECK_SCROLL] = "scroll_clean";
    in.verdict[KBM_V80_CHECK_AIM] = "aim_clean";
    in.verdict[KBM_V80_CHECK_FLICK] = "flick_clean";
    in.verdict[KBM_V80_CHECK_KEY] = "key_clean";
    in.dpi_deviation_pct = 3;
    return in;
}

int main(void)
{
    KbmV80Diag d;

    /* classify: clean / warn / fault / inconclusive / pending */
    CHECK(kbm_v80_classify(KBM_V80_CHECK_TICK, "stable", 0)
          == KBM_V80_CLEAN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_TICK, "wake_late", 0)
          == KBM_V80_WARN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_TICK, "work_heavy", 0)
          == KBM_V80_WARN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_TICK,
                           "skipped_deadlines", 0)
          == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_RAW_AGE, "fresh", 0)
          == KBM_V80_CLEAN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_RAW_AGE, "batched", 0)
          == KBM_V80_WARN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_RAW_AGE, "delayed", 0)
          == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_RAW_AGE,
                           "stale_dropped", 0) == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_ACCEL, "linear_ok", 0)
          == KBM_V80_CLEAN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_ACCEL,
                           "accel_suspected", 0) == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_ACCEL,
                           "decel_suspected", 0) == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_JITTER, "jitter_low", 0)
          == KBM_V80_WARN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_JITTER, "jitter_high", 0)
          == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_JITTER,
                           "drift_suspected", 0) == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_AIM,
                           "aim_dropout_suspected", 0)
          == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_KEY,
                           "chatter_suspected", 0) == KBM_V80_FAULT);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_CLICK,
                           "inconclusive_repeat", 0)
          == KBM_V80_INCONCLUSIVE);
    /* pending: never counted clean */
    CHECK(kbm_v80_classify(KBM_V80_CHECK_CLICK, "idle", 0)
          == KBM_V80_PENDING);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_CLICK,
                           "refused_too_fast", 0) == KBM_V80_PENDING);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_CLICK,
                           "not_collected", 0) == KBM_V80_PENDING);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_CLICK, NULL, 0)
          == KBM_V80_PENDING);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_CLICK, "", 0)
          == KBM_V80_PENDING);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_CLICK, "banana", 0)
          == KBM_V80_PENDING);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_TICK, "warming_up", 0)
          == KBM_V80_PENDING);

    /* DPI: deviation gate, both signs, exact boundary */
    CHECK(kbm_v80_classify(KBM_V80_CHECK_DPI, "measured_ok", 10)
          == KBM_V80_CLEAN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_DPI, "measured_ok", -10)
          == KBM_V80_CLEAN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_DPI, "measured_ok", 11)
          == KBM_V80_WARN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_DPI, "measured_ok", -100)
          == KBM_V80_WARN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_DPI, "applied", 0)
          == KBM_V80_CLEAN);
    CHECK(kbm_v80_classify(KBM_V80_CHECK_DPI, "idle", 0)
          == KBM_V80_PENDING);

    /* all clean -> pc_quality_ok */
    KbmV80Input in = all_clean();
    kbm_v80_evaluate(&in, &d);
    CHECK(d.collected == 1 && d.total == 10 && d.judged == 10);
    CHECK(d.clean == 10 && d.warn == 0 && d.fault == 0);
    CHECK(d.pending == 0 && d.inconclusive == 0);
    CHECK(strcmp(d.verdict, "pc_quality_ok") == 0);
    CHECK(d.worst_check == -1 && d.worst_id[0] == '\0');
    CHECK(strstr(d.next_action_pt, "jogar") != NULL);

    /* one fault hides under nine clean: named first */
    in = all_clean();
    in.verdict[KBM_V80_CHECK_AIM] = "aim_dropout_suspected";
    kbm_v80_evaluate(&in, &d);
    CHECK(strcmp(d.verdict, "pc_quality_fault") == 0);
    CHECK(d.fault == 1 && d.clean == 9 && d.judged == 10);
    CHECK(d.worst_check == KBM_V80_CHECK_AIM);
    CHECK(strcmp(d.worst_id, "aim") == 0);
    CHECK(strstr(d.next_action_pt, "mirar") != NULL);

    /* fault priority: aim beats scroll and tick */
    in = all_clean();
    in.verdict[KBM_V80_CHECK_SCROLL] = "reverse_suspected";
    in.verdict[KBM_V80_CHECK_TICK] = "skipped_deadlines";
    in.verdict[KBM_V80_CHECK_AIM] = "aim_bounce_suspected";
    kbm_v80_evaluate(&in, &d);
    CHECK(d.fault == 3 && d.worst_check == KBM_V80_CHECK_AIM);

    /* fault beats warn and pending */
    in = all_clean();
    in.verdict[KBM_V80_CHECK_KEY] = "key_dropout_suspected";
    in.dpi_deviation_pct = 80;
    in.verdict[KBM_V80_CHECK_FLICK] = "idle";
    kbm_v80_evaluate(&in, &d);
    CHECK(strcmp(d.verdict, "pc_quality_fault") == 0);
    CHECK(d.worst_check == KBM_V80_CHECK_KEY);
    CHECK(d.warn == 1 && d.pending == 1);

    /* DPI deviation warn names applying measured DPI */
    in = all_clean();
    in.dpi_deviation_pct = 100;
    kbm_v80_evaluate(&in, &d);
    CHECK(strcmp(d.verdict, "pc_quality_warn") == 0);
    CHECK(d.worst_check == KBM_V80_CHECK_DPI);
    CHECK(strstr(d.next_action_pt, "DPI medido") != NULL);

    /* warn beats incomplete */
    in = all_clean();
    in.verdict[KBM_V80_CHECK_RAW_AGE] = "batched";
    in.verdict[KBM_V80_CHECK_KEY] = "idle";
    kbm_v80_evaluate(&in, &d);
    CHECK(strcmp(d.verdict, "pc_quality_warn") == 0);
    CHECK(d.worst_check == KBM_V80_CHECK_RAW_AGE);

    /* inconclusive: incomplete, repeat named */
    in = all_clean();
    in.verdict[KBM_V80_CHECK_CLICK] = "inconclusive_repeat";
    kbm_v80_evaluate(&in, &d);
    CHECK(strcmp(d.verdict, "pc_quality_incomplete") == 0);
    CHECK(d.inconclusive == 1 && d.judged == 10);
    CHECK(d.worst_check == KBM_V80_CHECK_CLICK);
    CHECK(strstr(d.next_action_pt, "repita") != NULL);

    /* pending guided test: DPI first in pending order */
    in = all_clean();
    in.verdict[KBM_V80_CHECK_KEY] = "idle";
    in.verdict[KBM_V80_CHECK_DPI] = "idle";
    kbm_v80_evaluate(&in, &d);
    CHECK(strcmp(d.verdict, "pc_quality_incomplete") == 0);
    CHECK(d.pending == 2 && d.judged == 8);
    CHECK(d.worst_check == KBM_V80_CHECK_DPI);
    CHECK(strstr(d.next_action_pt, "DPI") != NULL);

    /* refused session is pending, not clean, not fault */
    in = all_clean();
    in.verdict[KBM_V80_CHECK_FLICK] = "refused_too_slow";
    kbm_v80_evaluate(&in, &d);
    CHECK(d.pending == 1 && d.fault == 0 && d.clean == 9);
    CHECK(strcmp(d.verdict, "pc_quality_incomplete") == 0);

    /* fresh console: everything idle/warming -> incomplete,
     * first step is the DPI drag, nothing invented clean */
    for (int i = 0; i < KBM_V80_CHECKS; i++)
        in.verdict[i] = "idle";
    in.verdict[KBM_V80_CHECK_TICK] = "waiting_injection";
    in.verdict[KBM_V80_CHECK_RAW_AGE] = "waiting_raw";
    in.dpi_deviation_pct = 0;
    kbm_v80_evaluate(&in, &d);
    CHECK(d.collected == 1 && d.clean == 0 && d.pending == 10);
    CHECK(strcmp(d.verdict, "pc_quality_incomplete") == 0);
    CHECK(d.worst_check == KBM_V80_CHECK_DPI);

    /* host: no provider at all -> not_collected */
    for (int i = 0; i < KBM_V80_CHECKS; i++)
        in.verdict[i] = "not_collected";
    kbm_v80_evaluate(&in, &d);
    CHECK(d.collected == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    CHECK(d.pending == 10 && d.judged == 0);

    /* NULL input is safe and not_collected */
    kbm_v80_evaluate(NULL, &d);
    CHECK(d.collected == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* ids / state names stable */
    CHECK(strcmp(kbm_v80_check_id(KBM_V80_CHECK_AIM), "aim") == 0);
    CHECK(strcmp(kbm_v80_check_id(-1), "") == 0);
    CHECK(strcmp(kbm_v80_check_id(99), "") == 0);
    CHECK(strcmp(kbm_v80_state_name(KBM_V80_FAULT), "fault") == 0);
    CHECK(strcmp(kbm_v80_state_name(KBM_V80_PENDING),
                 "pending") == 0);
    CHECK(strcmp(kbm_v80_state_name(99), "pending") == 0);

    printf("test_v80: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

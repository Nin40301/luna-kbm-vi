/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v51 promotion-ladder tests: sequential rungs, circular
 * identity refused, AOB exactly-one-hit, no runtime promotion.
 */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v51.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static KbmV51Input base(const char *title, const char *ver, uint32_t fw) {
    KbmV51Input in;
    memset(&in, 0, sizeof in);
    in.title_id = title;
    in.game_version = ver;
    in.firmware = fw;
    in.identity_source = KBM_V51_IDENTITY_SYSTEM;
    in.aob_hits = -1;
    in.expected_bytes_ok = -1;
    in.cave_clean = -1;
    in.writable_ok = -1;
    in.rollback_rehearsed = -1;
    in.console_proof = -1;
    in.profile_key_complete = 0;
    return in;
}
static void full(KbmV51Input *in) {
    in->aob_hits = 1;
    in->expected_bytes_ok = 1;
    in->cave_clean = 1;
    in->writable_ok = 1;
    in->rollback_rehearsed = 1;
    in->console_proof = 1;
    in->profile_key_complete = 1;
}

int main(void) {
    /* Nothing collected: unknown, rung 1 next, collect-only. */
    KbmV51Result r = kbm_v51_evaluate(NULL);
    CHECK(!strcmp(r.verdict, "unknown_combo"));
    CHECK(r.next_step == 1 && r.steps_done_count == 0);
    CHECK(r.collect_only == 1 && r.write_may_be_gated == 0);
    CHECK(r.steps_missing == KBM_V51_STEPS_ALL);

    /* Miguel's exact combo, identity from system only: known but
     * still collecting, next rung is the AOB scan. */
    KbmV51Input in = base("PPSA38500", "01.002.001", 0x1423);
    r = kbm_v51_evaluate(&in);
    CHECK(r.cls == KBM_V31_CLASS_KNOWN);
    CHECK(!strcmp(r.verdict, "known_collecting"));
    CHECK(r.steps_done == KBM_V51_STEP_IDENTITY);
    CHECK(r.next_step == 2 && !strcmp(r.next_step_name, "aob_one_hit"));
    CHECK(r.collect_only == 1 && r.write_may_be_gated == 0);

    /* Circular identity (camera_code_match) never counts as rung 1,
     * even on the known combo with every later rung claimed. */
    in.identity_source = KBM_V51_IDENTITY_CAMERA_MATCH;
    full(&in);
    r = kbm_v51_evaluate(&in);
    CHECK(r.steps_done_count == 0 && r.next_step == 1);
    CHECK(r.out_of_order == 1);
    CHECK(!strcmp(r.verdict, "known_collecting"));
    CHECK(r.write_may_be_gated == 0);

    /* AOB must be exactly one hit: 0, 2 and not-unique all refuse. */
    in = base("PPSA38500", "01.002.001", 0x1423);
    in.aob_hits = 0;
    CHECK(kbm_v51_evaluate(&in).next_step == 2);
    in.aob_hits = 2;
    CHECK(kbm_v51_evaluate(&in).next_step == 2);
    in.aob_hits = -2;
    CHECK(kbm_v51_evaluate(&in).next_step == 2);
    in.aob_hits = 1;
    r = kbm_v51_evaluate(&in);
    CHECK(r.steps_done_count == 2 && r.next_step == 3);

    /* Out-of-order: writable claimed while bytes/cave missing does
     * not advance the ladder and is flagged. */
    in.writable_ok = 1;
    in.console_proof = 1;
    r = kbm_v51_evaluate(&in);
    CHECK(r.steps_done_count == 2 && r.next_step == 3);
    CHECK(r.out_of_order == 1);
    CHECK(!(r.steps_done & KBM_V51_STEP_WRITABLE));

    /* Sequential fill advances one rung at a time. */
    in.expected_bytes_ok = 1;
    CHECK(kbm_v51_evaluate(&in).next_step == 4);
    in.cave_clean = 1;
    /* writable was already proven: once the gap closes it counts,
     * so the next rung is rollback (6), not writable again. */
    CHECK(kbm_v51_evaluate(&in).next_step == 6);
    in.rollback_rehearsed = 1;
    r = kbm_v51_evaluate(&in);
    CHECK(r.steps_done_count == 7 && r.next_step == 0);
    /* Full ladder but profile key incomplete: still collecting. */
    CHECK(!strcmp(r.verdict, "known_collecting"));
    CHECK(r.collect_only == 1 && r.write_may_be_gated == 0);
    in.profile_key_complete = 1;
    r = kbm_v51_evaluate(&in);
    CHECK(!strcmp(r.verdict, "known_proven"));
    CHECK(r.collect_only == 0 && r.write_may_be_gated == 1);

    /* COMPAT combo (01.003.001) with the FULL ladder is only a
     * promotion candidate: never auto-promoted, never writes. */
    in = base("PPSA38500", "01.003.001", 0x1423);
    r = kbm_v51_evaluate(&in);
    CHECK(r.cls == KBM_V31_CLASS_COMPAT);
    CHECK(!strcmp(r.verdict, "compat_collect_only"));
    full(&in);
    r = kbm_v51_evaluate(&in);
    CHECK(!strcmp(r.verdict, "candidate_for_promotion"));
    CHECK(r.collect_only == 1 && r.write_may_be_gated == 0);

    /* REFUSED combo likewise; UNKNOWN combo never even candidates. */
    in = base("PPSA01547", "01.002.001", 0x1423);
    full(&in);
    r = kbm_v51_evaluate(&in);
    CHECK(r.cls == KBM_V31_CLASS_REFUSED);
    CHECK(!strcmp(r.verdict, "candidate_for_promotion"));
    CHECK(r.write_may_be_gated == 0);
    in = base("PPSA99999", "01.002.001", 0x1423);
    full(&in);
    r = kbm_v51_evaluate(&in);
    CHECK(!strcmp(r.verdict, "unknown_combo"));
    CHECK(r.steps_done_count == 0); /* identity rung needs known row */

    /* Unlisted firmware (14.30 does not exist): not known. */
    in = base("PPSA38500", "01.002.001", 0x1430);
    full(&in);
    r = kbm_v51_evaluate(&in);
    CHECK(r.cls != KBM_V31_CLASS_KNOWN);
    CHECK(r.write_may_be_gated == 0);

    /* Diag snapshot mirrors the result; NULL input is honest zeros. */
    KbmV51Diag d;
    kbm_v51_diag(NULL, &d);
    CHECK(!strcmp(d.verdict, "unknown_combo") && d.next_step == 1);
    CHECK(!strcmp(d.cls, "unknown") && d.collect_only == 1);
    in = base("PPSA38500", "01.002.001", 0x1423);
    kbm_v51_diag(&in, &d);
    CHECK(!strcmp(d.verdict, "known_collecting"));
    CHECK(!strcmp(d.next_step_name, "aob_one_hit"));
    CHECK(d.steps_done_count == 1);
    CHECK(!strcmp(kbm_v51_step_name(7), "console_proof"));
    CHECK(!strcmp(kbm_v51_step_name(0), "none"));
    CHECK(!strcmp(kbm_v51_step_name(8), "none"));

    printf("test_v51: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

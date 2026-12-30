/* SPDX-License-Identifier: GPL-3.0-or-later
 * v58 rollback rehearsed (ladder rung 6): complete drain->restore
 * ->quiet->reinstall->resume counts (fresh or found-ours),
 * candidate/blocked/timeout/abort/drift stay unknown, proven
 * restore/reinstall failure is known-no. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v58.h"
#include "../src/kbm_v51.h"

static int checks;
#define CHECK(c) do { ++checks; if (!(c)) { \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static KbmV58Input ok_in(void) {
    KbmV58Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.identity_ok = 1;
    in.provenance = KBM_V58_PROV_FRESH;
    in.drain_ok = in.restore_write_ok = 1;
    in.restore_readback_ok = in.quiet_ok = 1;
    in.reinstall_write_ok = in.reinstall_readback_ok = 1;
    in.resume_ok = in.enabled_off_ok = 1;
    in.failure_stage = KBM_V58_STAGE_NONE;
    in.attempts = 1;
    in.successes = 1;
    in.pid = 4242;
    snprintf(in.title_id, sizeof in.title_id, "PPSA38500");
    return in;
}

int main(void) {
    KbmV58Diag d;
    KbmV58Input in;

    /* Nothing collected: honest unknown. */
    kbm_v58_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.collected == 0 && d.rung6_may_count == 0);
    CHECK(d.rollback_for_ladder == -1 && d.pid == -1);
    in = ok_in(); in.collected = 0;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") &&
          d.rollback_for_ladder == -1);

    /* Complete rehearsal counts rung 6 (fresh install). */
    in = ok_in();
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "rollback_rehearsed"));
    CHECK(d.rung6_may_count == 1 && d.rollback_for_ladder == 1);
    CHECK(d.attempts == 1 && d.successes == 1 && d.pid == 4242);
    CHECK(!strcmp(kbm_v58_provenance_name(d.provenance),
                  "fresh_install"));
    CHECK(!strcmp(kbm_v58_stage_name(d.failure_stage), "none"));

    /* Found-ours also counts: rollback is proven by doing it now. */
    in = ok_in(); in.provenance = KBM_V58_PROV_FOUND_OURS;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "rollback_rehearsed"));
    CHECK(d.rung6_may_count == 1 && d.rollback_for_ladder == 1);

    /* The ladder consumes it as rung 6 evidence (sequential: with
     * rungs 1-5 also proven the next rung becomes console proof,
     * still without gating any write). */
    {
        KbmV51Input l;
        memset(&l, 0, sizeof l);
        l.title_id = "PPSA38500";
        l.game_version = "01.002.001";
        l.firmware = 0x1423;
        l.identity_source = KBM_V51_IDENTITY_SYSTEM;
        l.aob_hits = 1;
        l.expected_bytes_ok = 1;
        l.cave_clean = 1;
        l.writable_ok = 1;
        l.rollback_rehearsed = d.rollback_for_ladder;
        l.console_proof = -1;
        l.profile_key_complete = 0;
        KbmV51Diag lr;
        kbm_v51_diag(&l, &lr);
        CHECK(lr.steps_done_count == 6);
        CHECK(lr.next_step == 7);
        CHECK(lr.write_may_be_gated == 0); /* ladder not full yet */
    }

    /* Candidate/none provenance: never counts, never known-no,
     * even with a perfect or a failing journal. */
    in = ok_in(); in.provenance = KBM_V58_PROV_CANDIDATE;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown"));
    CHECK(d.rung6_may_count == 0 && d.rollback_for_ladder == -1);
    in.restore_write_ok = 0;
    in.failure_stage = KBM_V58_STAGE_RESTORE_WRITE;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown") &&
          d.rollback_for_ladder == -1);
    in = ok_in(); in.provenance = KBM_V58_PROV_NONE;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown") &&
          d.rollback_for_ladder == -1);

    /* Identity drift annuls even a perfect journal. */
    in = ok_in(); in.identity_ok = 0;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "identity_drift"));
    CHECK(d.rung6_may_count == 0 && d.rollback_for_ladder == -1);
    CHECK(d.failure_stage == KBM_V58_STAGE_IDENTITY);

    /* Precheck blocked: nothing attempted, unknown. */
    in = ok_in();
    in.drain_ok = in.restore_write_ok = -1;
    in.failure_stage = KBM_V58_STAGE_PRECHECK;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "blocked_no_rehearsal"));
    CHECK(d.rollback_for_ladder == -1);

    /* Timeouts/aborts prove nothing: unknown, named. */
    in = ok_in(); in.drain_ok = 0;
    in.failure_stage = KBM_V58_STAGE_DRAIN;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "drain_unproven") &&
          d.rollback_for_ladder == -1);
    in = ok_in(); in.quiet_ok = 0;
    in.failure_stage = KBM_V58_STAGE_QUIET_NO_TIME;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "quiet_unproven") &&
          d.rollback_for_ladder == -1);
    in = ok_in(); in.resume_ok = 0;
    in.failure_stage = KBM_V58_STAGE_RESUME;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "resume_unproven") &&
          d.rollback_for_ladder == -1);
    in = ok_in(); in.restore_write_ok = -1;
    in.failure_stage = KBM_V58_STAGE_ABORTED;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aborted_unknown") &&
          d.rollback_for_ladder == -1);

    /* Proven failures are known-no, stage named. */
    {
        static const struct { int stage; } cases[] = {
            { KBM_V58_STAGE_RESTORE_WRITE },
            { KBM_V58_STAGE_RESTORE_READBACK },
            { KBM_V58_STAGE_QUIET_HITS },
            { KBM_V58_STAGE_REINSTALL_WRITE },
            { KBM_V58_STAGE_REINSTALL_READBACK },
        };
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            in = ok_in();
            in.failure_stage = (KbmV58Stage)cases[i].stage;
            if (cases[i].stage == KBM_V58_STAGE_RESTORE_WRITE)
                in.restore_write_ok = 0;
            if (cases[i].stage == KBM_V58_STAGE_RESTORE_READBACK)
                in.restore_readback_ok = 0;
            if (cases[i].stage == KBM_V58_STAGE_QUIET_HITS)
                in.quiet_ok = 0;
            if (cases[i].stage == KBM_V58_STAGE_REINSTALL_WRITE)
                in.reinstall_write_ok = 0;
            if (cases[i].stage == KBM_V58_STAGE_REINSTALL_READBACK)
                in.reinstall_readback_ok = 0;
            kbm_v58_evaluate(&in, &d);
            CHECK(!strcmp(d.verdict, "rollback_failed"));
            CHECK(d.rung6_may_count == 0 &&
                  d.rollback_for_ladder == 0);
            CHECK(d.failure_stage == cases[i].stage);
        }
    }

    /* Incomplete journal (a stage never ran) never counts. */
    in = ok_in(); in.quiet_ok = -1;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "incomplete_unknown"));
    CHECK(d.rung6_may_count == 0 && d.rollback_for_ladder == -1);
    in = ok_in(); in.enabled_off_ok = -1;
    kbm_v58_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "incomplete_unknown") &&
          d.rollback_for_ladder == -1);

    /* Enabled left on at the end is not a rehearsal. */
    in = ok_in(); in.enabled_off_ok = 0;
    in.failure_stage = KBM_V58_STAGE_RESUME;
    kbm_v58_evaluate(&in, &d);
    CHECK(d.rung6_may_count == 0 && d.rollback_for_ladder == -1);

    /* Names are stable for API/UI. */
    CHECK(!strcmp(kbm_v58_provenance_name(KBM_V58_PROV_CANDIDATE),
                  "candidate"));
    CHECK(!strcmp(kbm_v58_provenance_name(KBM_V58_PROV_FOUND_OURS),
                  "found_ours"));
    CHECK(!strcmp(kbm_v58_stage_name(KBM_V58_STAGE_QUIET_HITS),
                  "quiet_hits_advanced"));
    CHECK(!strcmp(kbm_v58_stage_name(999), "none"));

    printf("test_v58: %d checks PASS\n", checks);
    return 0;
}

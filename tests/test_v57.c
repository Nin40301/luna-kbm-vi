/* SPDX-License-Identifier: GPL-3.0-or-later
 * v57 writable proof (ladder rung 5): fresh install counts,
 * found-ours is partial, candidate/blocked/drift stay unknown,
 * proven-layout write failure is known-no. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v57.h"
#include "../src/kbm_v51.h"

static int checks;
#define CHECK(c) do { ++checks; if (!(c)) { \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static KbmV57Input fresh_ok(void) {
    KbmV57Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.identity_ok = 1;
    in.provenance = KBM_V57_PROV_FRESH;
    in.pre_read_ok = in.clean_before_ok = 1;
    in.state_write_ok = in.state_readback_ok = 1;
    in.cave_write_ok = in.cave_readback_ok = 1;
    in.jump_write_ok = in.jump_readback_ok = 1;
    in.state_pa_ok = 1;
    in.failure_stage = KBM_V57_STAGE_NONE;
    in.attempts = 1;
    in.successes = 1;
    in.pid = 4242;
    snprintf(in.title_id, sizeof in.title_id, "PPSA38500");
    return in;
}

int main(void) {
    KbmV57Diag d;

    /* Nothing collected: honest unknown. */
    kbm_v57_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.collected == 0 && d.rung5_may_count == 0);
    CHECK(d.writable_for_ladder == -1 && d.pid == -1);
    KbmV57Input in = fresh_ok();
    in.collected = 0;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && d.writable_for_ladder == -1);

    /* Fresh full sequence counts rung 5. */
    in = fresh_ok();
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "write_proven_fresh"));
    CHECK(d.rung5_may_count == 1 && d.writable_for_ladder == 1);
    CHECK(d.attempts == 1 && d.successes == 1 && d.pid == 4242);
    CHECK(!strcmp(kbm_v57_provenance_name(d.provenance), "fresh_install"));
    CHECK(!strcmp(kbm_v57_stage_name(d.failure_stage), "none"));

    /* The ladder consumes it as rung 5 evidence (sequential: with
     * rungs 1-4 also proven the next rung becomes rollback). */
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
        l.writable_ok = d.writable_for_ladder;
        l.rollback_rehearsed = -1;
        l.console_proof = -1;
        l.profile_key_complete = 0;
        KbmV51Diag lr;
        kbm_v51_diag(&l, &lr);
        CHECK(lr.steps_done_count == 5);
        CHECK(lr.next_step == 6);
        CHECK(lr.write_may_be_gated == 0); /* ladder not full yet */
    }

    /* Found ours: partial, never counts (jump not written now). */
    in = fresh_ok();
    in.provenance = KBM_V57_PROV_FOUND_OURS;
    in.jump_write_ok = -1;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "partial_write_proven"));
    CHECK(d.rung5_may_count == 0 && d.writable_for_ladder == -1);

    /* Candidate probe: perfect journal still counts nothing, and a
     * failure there never becomes known-no. */
    in = fresh_ok();
    in.provenance = KBM_V57_PROV_CANDIDATE;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown"));
    CHECK(d.rung5_may_count == 0 && d.writable_for_ladder == -1);
    in.cave_write_ok = 0;
    in.failure_stage = KBM_V57_STAGE_CAVE_WRITE;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown"));
    CHECK(d.writable_for_ladder == -1);

    /* Identity drift voids even a perfect journal. */
    in = fresh_ok();
    in.identity_ok = 0;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "identity_drift"));
    CHECK(d.rung5_may_count == 0 && d.writable_for_ladder == -1);
    CHECK(d.failure_stage == KBM_V57_STAGE_IDENTITY);

    /* Blocked by foreign cave/state: no write attempted. */
    in = fresh_ok();
    in.clean_before_ok = 0;
    in.state_write_ok = in.state_readback_ok = -1;
    in.cave_write_ok = in.cave_readback_ok = -1;
    in.jump_write_ok = in.jump_readback_ok = -1;
    in.state_pa_ok = -1;
    in.failure_stage = KBM_V57_STAGE_FOREIGN;
    in.successes = 0;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "blocked_no_write_attempted"));
    CHECK(d.writable_for_ladder == -1 && d.rung5_may_count == 0);

    /* Jump without our cave: also blocked, unknown. */
    in.failure_stage = KBM_V57_STAGE_JUMP_WITHOUT_CAVE;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "blocked_no_write_attempted"));
    CHECK(d.writable_for_ladder == -1);

    /* Pre-read failure alone: nothing about writability. */
    in = fresh_ok();
    in.pre_read_ok = 0;
    in.clean_before_ok = -1;
    in.state_write_ok = in.state_readback_ok = -1;
    in.cave_write_ok = in.cave_readback_ok = -1;
    in.jump_write_ok = in.jump_readback_ok = -1;
    in.state_pa_ok = -1;
    in.failure_stage = KBM_V57_STAGE_PRE_READ;
    in.successes = 0;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "pre_read_failed"));
    CHECK(d.writable_for_ladder == -1);

    /* Write/read-back failures in the proven layout: known-no. */
    const struct { int *field; KbmV57Stage stage; } fails[] = {
        { NULL, KBM_V57_STAGE_STATE_WRITE },
        { NULL, KBM_V57_STAGE_CAVE_WRITE },
        { NULL, KBM_V57_STAGE_CAVE_READBACK },
        { NULL, KBM_V57_STAGE_STATE_READBACK },
        { NULL, KBM_V57_STAGE_JUMP_WRITE },
        { NULL, KBM_V57_STAGE_JUMP_READBACK },
        { NULL, KBM_V57_STAGE_STATE_PA },
    };
    for (size_t i = 0; i < sizeof fails / sizeof fails[0]; ++i) {
        in = fresh_ok();
        in.successes = 0;
        in.failure_stage = fails[i].stage;
        switch (fails[i].stage) {
        case KBM_V57_STAGE_STATE_WRITE: in.state_write_ok = 0; break;
        case KBM_V57_STAGE_CAVE_WRITE: in.cave_write_ok = 0; break;
        case KBM_V57_STAGE_CAVE_READBACK: in.cave_readback_ok = 0; break;
        case KBM_V57_STAGE_STATE_READBACK: in.state_readback_ok = 0; break;
        case KBM_V57_STAGE_JUMP_WRITE: in.jump_write_ok = 0; break;
        case KBM_V57_STAGE_JUMP_READBACK: in.jump_readback_ok = 0; break;
        default: in.state_pa_ok = 0; break;
        }
        kbm_v57_evaluate(&in, &d);
        CHECK(!strcmp(d.verdict, "write_failed"));
        CHECK(d.writable_for_ladder == 0 && d.rung5_may_count == 0);
        CHECK(d.failure_stage == (int)fails[i].stage);
    }

    /* Missing stage (-1) in a fresh journal: incomplete, unknown. */
    in = fresh_ok();
    in.state_readback_ok = -1;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "incomplete_journal"));
    CHECK(d.writable_for_ladder == -1 && d.rung5_may_count == 0);
    in = fresh_ok();
    in.jump_write_ok = -1; /* fresh claim without jump write */
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "incomplete_journal"));
    CHECK(d.writable_for_ladder == -1);

    /* Overwritten after a proven install invalidates the proof. */
    in = fresh_ok();
    in.overwritten_after = 1;
    kbm_v57_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "overwritten_after_proof"));
    CHECK(d.writable_for_ladder == 0 && d.rung5_may_count == 0);
    CHECK(d.failure_stage == KBM_V57_STAGE_OVERWRITTEN);
    CHECK(!strcmp(kbm_v57_stage_name(d.failure_stage),
                  "overwritten_after"));

    /* Names are stable for API/UI. */
    CHECK(!strcmp(kbm_v57_provenance_name(KBM_V57_PROV_NONE), "none"));
    CHECK(!strcmp(kbm_v57_provenance_name(KBM_V57_PROV_CANDIDATE),
                  "candidate"));
    CHECK(!strcmp(kbm_v57_provenance_name(KBM_V57_PROV_FOUND_OURS),
                  "found_ours"));
    CHECK(!strcmp(kbm_v57_stage_name(KBM_V57_STAGE_STATE_READBACK),
                  "state_readback"));

    printf("test_v57: %d checks PASS (fresh counts, found-ours "
           "partial, candidate/blocked/drift unknown, write failure "
           "known-no, overwrite invalidates)\n", checks);
    return 0;
}

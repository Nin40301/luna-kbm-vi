/* SPDX-License-Identifier: GPL-3.0-or-later
 * v59 console proof bundle (ladder rung 7): a complete console
 * bundle is ready for Miguel's photo but never proves itself;
 * rung 7 counts only with an externally verified photo/log whose
 * code+digest match this exact evidence. Incomplete/candidate/
 * pid-mismatch/mismatch stay unknown, an earlier known-no stays
 * the earlier rung's verdict, nothing becomes a rung-7 known-no. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v59.h"
#include "../src/kbm_v51.h"

static int checks;
#define CHECK(c) do { ++checks; if (!(c)) { \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

static KbmV59Input ok_in(void) {
    KbmV59Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.provenance = KBM_V59_PROV_CONSOLE;
    snprintf(in.title_id, sizeof in.title_id, "PPSA38500");
    snprintf(in.game_version, sizeof in.game_version, "01.002.001");
    in.firmware = 0x1423;
    in.identity_system = in.aob_one_hit = in.expected_bytes = 1;
    in.cave_clean = in.writable = in.rollback = 1;
    in.profile_key_complete = 1;
    in.context_hash = 0x1111222233334444ull;
    in.cave_hash = 0x5555666677778888ull;
    in.state_hash = 0x9999aaaabbbbccccull;
    in.pid_write = in.pid_rollback = 4242;
    return in;
}

int main(void) {
    KbmV59Diag d;
    KbmV59Input in;

    /* Nothing collected: honest unknown, no code. */
    kbm_v59_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.collected == 0 && d.rung7_may_count == 0);
    CHECK(d.console_proof_for_ladder == -1 && d.pid == -1);
    CHECK(d.digest == 0 && d.proof_code[0] == '\0');
    CHECK(d.missing_mask == KBM_V59_BITS_ALL);
    in = ok_in(); in.collected = 0;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") &&
          d.console_proof_for_ladder == -1);

    /* Complete console bundle: ready for the photo, code issued,
     * but readiness is not proof — ladder stays unknown. */
    in = ok_in();
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ready_for_console_photo"));
    CHECK(d.ready_for_photo == 1 && d.rung7_may_count == 0);
    CHECK(d.console_proof_for_ladder == -1);
    CHECK(d.proven_mask == KBM_V59_BITS_ALL && d.missing_mask == 0);
    CHECK(d.digest != 0 && d.digest == kbm_v59_digest(&in));
    CHECK(strlen(d.proof_code) == 14);
    CHECK(!strncmp(d.proof_code, "LUNA-", 5) &&
          d.proof_code[9] == '-');
    CHECK(d.pid == 4242);
    CHECK(!strcmp(kbm_v59_provenance_name(d.provenance),
                  "console_bundle"));

    /* Digest is deterministic and evidence-sensitive: any field
     * change (hash, pid, rung, combo) changes the bundle. */
    {
        KbmV59Input b = ok_in();
        uint64_t base = kbm_v59_digest(&b);
        CHECK(base == kbm_v59_digest(&b));
        b.context_hash ^= 1;
        CHECK(kbm_v59_digest(&b) != base);
        b = ok_in(); b.pid_write = 4243; b.pid_rollback = 4243;
        CHECK(kbm_v59_digest(&b) != base);
        b = ok_in(); b.rollback = -1;
        CHECK(kbm_v59_digest(&b) != base);
        b = ok_in();
        snprintf(b.game_version, sizeof b.game_version, "01.003.001");
        CHECK(kbm_v59_digest(&b) != base);
        b = ok_in(); b.title_id[0] = '\0';
        CHECK(kbm_v59_digest(&b) == 0);
        CHECK(kbm_v59_digest(NULL) == 0);
    }

    /* Externally verified photo/log matching code+digest: the
     * only path that counts rung 7. */
    in = ok_in();
    kbm_v59_evaluate(&in, &d);
    in.external_photo_verified = 1;
    snprintf(in.presented_code, sizeof in.presented_code, "%s",
             d.proof_code);
    in.presented_digest = d.digest;
    CHECK(kbm_v59_verify(&in, in.presented_code,
                         in.presented_digest) == 1);
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "console_proof_verified"));
    CHECK(d.rung7_may_count == 1 && d.console_proof_for_ladder == 1);
    CHECK(d.ready_for_photo == 1);

    /* The ladder consumes it: full ladder on the known combo,
     * still collect-only logic in v51 (write gate is v31's). */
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
        l.rollback_rehearsed = 1;
        l.console_proof = d.console_proof_for_ladder;
        l.profile_key_complete = 1;
        KbmV51Diag lr;
        kbm_v51_diag(&l, &lr);
        CHECK(lr.steps_done_count == 7);
        CHECK(lr.next_step == 0);
    }

    /* Stale photo / wrong code / wrong digest: unknown, never
     * known-no, even when an external check is claimed. */
    in = ok_in();
    kbm_v59_evaluate(&in, &d);
    in.external_photo_verified = 1;
    snprintf(in.presented_code, sizeof in.presented_code,
             "LUNA-0000-0000");
    in.presented_digest = d.digest;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "proof_mismatch_unknown"));
    CHECK(d.rung7_may_count == 0 && d.console_proof_for_ladder == -1);
    in = ok_in();
    kbm_v59_evaluate(&in, &d);
    in.external_photo_verified = 1;
    snprintf(in.presented_code, sizeof in.presented_code, "%s",
             d.proof_code);
    in.presented_digest = d.digest ^ 1;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "proof_mismatch_unknown"));
    CHECK(d.console_proof_for_ladder == -1);
    CHECK(kbm_v59_verify(&in, NULL, in.presented_digest) == 0);
    CHECK(kbm_v59_verify(&in, in.presented_code, 0) == 0);
    CHECK(kbm_v59_verify(NULL, "LUNA-0000-0000", 1) == 0);

    /* Incomplete bundle: code still issued (photo tieable to this
     * state), missing mask names the gap, never ready. This is
     * today's real state: rung 3 context not frozen yet. */
    in = ok_in(); in.expected_bytes = -1;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "bundle_incomplete"));
    CHECK(d.ready_for_photo == 0 && d.rung7_may_count == 0);
    CHECK(d.console_proof_for_ladder == -1);
    CHECK(d.missing_mask == KBM_V59_BIT_BYTES);
    CHECK(d.digest != 0 && d.proof_code[0] != '\0');
    in = ok_in(); in.profile_key_complete = 0;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "bundle_incomplete"));
    CHECK(d.missing_mask == KBM_V59_BIT_PROFILE);
    in = ok_in(); in.identity_system = -1; in.rollback = -1;
    kbm_v59_evaluate(&in, &d);
    CHECK(d.missing_mask ==
          (KBM_V59_BIT_IDENTITY | KBM_V59_BIT_ROLLBACK));

    /* External claim on an incomplete bundle never counts. */
    in = ok_in(); in.expected_bytes = -1;
    kbm_v59_evaluate(&in, &d);
    in.external_photo_verified = 1;
    snprintf(in.presented_code, sizeof in.presented_code, "%s",
             d.proof_code);
    in.presented_digest = d.digest;
    CHECK(kbm_v59_verify(&in, in.presented_code,
                         in.presented_digest) == 0);
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "bundle_incomplete"));
    CHECK(d.console_proof_for_ladder == -1);

    /* Earlier rung known-no: named, rung 7 stays unknown. */
    in = ok_in(); in.cave_clean = 0;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "evidence_known_no"));
    CHECK(d.ready_for_photo == 0 && d.rung7_may_count == 0);
    CHECK(d.console_proof_for_ladder == -1);
    CHECK(d.missing_mask == KBM_V59_BIT_CAVE);

    /* Journals from two game processes annul readiness. */
    in = ok_in(); in.pid_rollback = 7777;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "pid_mismatch_unknown"));
    CHECK(d.ready_for_photo == 0 && d.pid == -1);
    CHECK(d.console_proof_for_ladder == -1);
    /* One journal pid unknown is not a mismatch. */
    in = ok_in(); in.pid_rollback = -1;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ready_for_console_photo"));
    CHECK(d.pid == 4242);

    /* Candidate/host provenance: never counts, never known-no,
     * no code issued, even complete or failing. */
    in = ok_in(); in.provenance = KBM_V59_PROV_CANDIDATE;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown"));
    CHECK(d.rung7_may_count == 0 && d.console_proof_for_ladder == -1);
    CHECK(d.digest == 0 && d.proof_code[0] == '\0');
    in = ok_in(); in.provenance = KBM_V59_PROV_NONE;
    in.cave_clean = 0;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown"));
    CHECK(d.console_proof_for_ladder == -1);
    CHECK(!strcmp(kbm_v59_provenance_name(KBM_V59_PROV_CANDIDATE),
                  "candidate"));
    CHECK(!strcmp(kbm_v59_provenance_name(KBM_V59_PROV_NONE),
                  "none"));

    /* No exact combo: no bundle, no code. */
    in = ok_in(); in.game_version[0] = '\0';
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "bundle_incomplete"));
    CHECK(d.digest == 0 && d.proof_code[0] == '\0');
    in = ok_in(); in.firmware = 0;
    kbm_v59_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "bundle_incomplete"));
    CHECK(d.console_proof_for_ladder == -1);

    printf("test_v59: %d checks PASS\n", checks);
    return 0;
}

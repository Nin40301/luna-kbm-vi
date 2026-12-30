/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v62 host tests: freeze-readiness check. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v62.h"

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV62Input complete(void) {
    KbmV62Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.firmware = 0x1423;
    snprintf(in.title_id, sizeof in.title_id, "PPSA38500");
    snprintf(in.game_version, sizeof in.game_version, "01.002.001");
    snprintf(in.install, sizeof in.install, "internal_noxo");
    snprintf(in.model, sizeof in.model, "base");
    in.identity_system = 1;
    in.aob_one_hit = 1;
    in.expected_bytes = -1; /* decidable by freezing context */
    in.cave_clean = 1;
    in.writable = 1;
    in.rollback = 1;
    snprintf(in.context_verdict, sizeof in.context_verdict,
             "context_unknown");
    in.context_site_kind = 1;
    in.context_hash = 0x0123456789abcdefULL;
    snprintf(in.kstuff, sizeof in.kstuff,
             "kstuff-ng@1.2.3#0123abcd");
    snprintf(in.elfldr, sizeof in.elfldr,
             "elfldr@0.9#89abcdef");
    in.profile_key_complete = 1;
    in.bundle_ready = 1;
    snprintf(in.photo_code, sizeof in.photo_code, "LUNA-AB12-CD34");
    in.photo_digest = 0xfedcba9876543210ULL;
    in.bundle_pid = 42;
    return in;
}

int main(void) {
    KbmV62Diag d;
    KbmV62Input in;

    /* Nothing collected / NULL: honest not_collected. */
    kbm_v62_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.ready);
    memset(&in, 0, sizeof in);
    kbm_v62_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.collected);

    /* Complete evidence, no external proof_ref (runtime):
     * ready for external check, no candidate row, next action
     * is photo + JSON. Ready is not frozen, not proof. */
    in = complete();
    kbm_v62_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ready_for_external_check"));
    CHECK(d.ready == 1 && d.missing_mask == 0);
    CHECK(d.ready_mask == KBM_V62_BITS_ALL);
    CHECK(d.candidate_row[0] == 0);
    CHECK(!strcmp(d.row_refusal, "proof_ref_external_pending"));
    CHECK(strstr(d.next_action_pt, "foto") != NULL);

    /* With a proof_ref naming the external check, the
     * candidate row is formatted and validates whole. */
    snprintf(in.proof_ref, sizeof in.proof_ref,
             "miguel-foto-2026-12-30");
    kbm_v62_evaluate(&in, &d);
    CHECK(d.ready == 1 && d.candidate_row[0] != 0);
    CHECK(!strcmp(d.row_refusal, "ok"));
    CHECK(strstr(d.candidate_row, "0x1423") != NULL);
    CHECK(strstr(d.candidate_row, "PPSA38500") != NULL);
    CHECK(strstr(d.candidate_row, "LUNA-AB12-CD34") != NULL);
    CHECK(strstr(d.candidate_row, "miguel-foto-2026-12-30")
          != NULL);

    /* Rung 3 already proven also completes rungs. */
    in = complete();
    in.expected_bytes = 1;
    kbm_v62_evaluate(&in, &d);
    CHECK(d.ready == 1);

    /* Hooked context never freezes: context + rungs missing,
     * named, even with a hash collected. */
    in = complete();
    snprintf(in.context_verdict, sizeof in.context_verdict,
             "hooked_context_unknown");
    in.context_site_kind = 2;
    kbm_v62_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "freeze_incomplete") && !d.ready);
    CHECK(d.missing_mask & KBM_V62_BIT_CONTEXT);
    CHECK(d.missing_mask & KBM_V62_BIT_RUNGS);
    CHECK(strstr(d.missing_pt, "contexto") != NULL);
    CHECK(d.candidate_row[0] == 0);

    /* Comm name seen is not a proven stack part. */
    in = complete();
    snprintf(in.kstuff, sizeof in.kstuff, "kstuff-ng");
    kbm_v62_evaluate(&in, &d);
    CHECK(!d.ready && (d.missing_mask & KBM_V62_BIT_KSTUFF));
    CHECK(strstr(d.missing_pt, "kstuff") != NULL);
    CHECK(strstr(d.next_action_pt, "kstuff") != NULL);

    /* Short stack hash refuses. */
    in = complete();
    snprintf(in.elfldr, sizeof in.elfldr, "elfldr@0.9#abc");
    kbm_v62_evaluate(&in, &d);
    CHECK(!d.ready && (d.missing_mask & KBM_V62_BIT_ELFLDR));

    /* Unlisted firmware (14.30) is not a combo. */
    in = complete();
    in.firmware = 0x1430;
    kbm_v62_evaluate(&in, &d);
    CHECK(!d.ready && (d.missing_mask & KBM_V62_BIT_COMBO));

    /* Bundle not ready / pid unknown: photo piece missing. */
    in = complete();
    in.bundle_ready = 0;
    kbm_v62_evaluate(&in, &d);
    CHECK(!d.ready && (d.missing_mask & KBM_V62_BIT_PHOTO));
    in = complete();
    in.bundle_pid = -1;
    kbm_v62_evaluate(&in, &d);
    CHECK(!d.ready && (d.missing_mask & KBM_V62_BIT_PHOTO));

    /* Profile key incomplete named. */
    in = complete();
    in.profile_key_complete = 0;
    kbm_v62_evaluate(&in, &d);
    CHECK(!d.ready && (d.missing_mask & KBM_V62_BIT_PROFILE));

    /* Unknown rung is missing, never known-no. */
    in = complete();
    in.rollback = -1;
    kbm_v62_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "freeze_incomplete"));
    CHECK(d.missing_mask & KBM_V62_BIT_RUNGS);

    /* Known-no rung blocks freezing outright. */
    in = complete();
    in.cave_clean = 0;
    snprintf(in.proof_ref, sizeof in.proof_ref, "foto-x");
    kbm_v62_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "freeze_blocked_known_no"));
    CHECK(!d.ready && d.candidate_row[0] == 0);
    CHECK(!strcmp(d.row_refusal, "known_no_rung"));

    /* Already frozen whole: no second row offered. */
    in = complete();
    in.frozen_applies_mask = KBM_V61_BIT_CONTEXT |
        KBM_V61_BIT_KSTUFF | KBM_V61_BIT_ELFLDR |
        KBM_V61_BIT_PHOTO;
    snprintf(in.proof_ref, sizeof in.proof_ref, "foto-x");
    kbm_v62_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "already_frozen") && !d.ready);
    CHECK(d.candidate_row[0] == 0 && d.missing_mask == 0);

    /* Partially frozen does not claim already_frozen. */
    in.frozen_applies_mask = KBM_V61_BIT_CONTEXT;
    kbm_v62_evaluate(&in, &d);
    CHECK(strcmp(d.verdict, "already_frozen") != 0);

    /* Bad proof_ref (space) refuses the candidate row by name
     * while readiness itself stands. */
    in = complete();
    snprintf(in.proof_ref, sizeof in.proof_ref, "foto do miguel");
    kbm_v62_evaluate(&in, &d);
    CHECK(d.ready == 1 && d.candidate_row[0] == 0);
    CHECK(!strcmp(d.row_refusal, "proof_ref_required"));

    printf("test_v62: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

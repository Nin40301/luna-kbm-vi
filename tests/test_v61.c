/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v61 host tests: frozen-proof registry.
 * Synthetic rows only: the built-in table must stay empty until
 * a real console proof is checked and frozen.
 */
#include "../src/kbm_v61.h"
#include "../src/kbm_v59.h"
#include "../src/kbm_v51.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV61Row ok_row(void) {
    KbmV61Row r;
    memset(&r, 0, sizeof r);
    r.firmware = 0x1423;
    snprintf(r.title_id, sizeof r.title_id, "PPSA38500");
    snprintf(r.game_version, sizeof r.game_version, "01.002.001");
    snprintf(r.install, sizeof r.install, "internal_noxo");
    snprintf(r.model, sizeof r.model, "base");
    r.context_hash = 0x1122334455667788ull;
    snprintf(r.kstuff, sizeof r.kstuff, "kstuff-ng@1.2.3#0123abcd");
    snprintf(r.elfldr, sizeof r.elfldr, "elfldr@0.21#deadbeefcafe");
    snprintf(r.proof_ref, sizeof r.proof_ref, "foto-2026-12-30-miguel");
    return r;
}

static KbmV61Combo ok_combo(void) {
    KbmV61Combo c;
    memset(&c, 0, sizeof c);
    c.firmware = 0x1423;
    snprintf(c.title_id, sizeof c.title_id, "PPSA38500");
    snprintf(c.game_version, sizeof c.game_version, "01.002.001");
    snprintf(c.install, sizeof c.install, "internal_noxo");
    snprintf(c.model, sizeof c.model, "base");
    return c;
}

int main(void) {
    KbmV61Diag d;
    KbmV61Row rows[2];
    KbmV61Combo combo;
    char why[64];

    /* Built-in table: empty and honest today. */
    CHECK(kbm_v61_table_count() == 0);
    CHECK(kbm_v61_table_row(0) == NULL);
    combo = ok_combo();
    kbm_v61_lookup(kbm_v61_table_row(0), kbm_v61_table_count(),
                   &combo, &d);
    CHECK(d.collected == 1);
    CHECK(!strcmp(d.verdict, "not_frozen"));
    CHECK(d.applies_mask == 0 && d.row_index == -1);

    /* Combo unproven: not_collected, never a lookup guess. */
    memset(&combo, 0, sizeof combo);
    rows[0] = ok_row();
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.collected);
    kbm_v61_lookup(rows, 1, NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));

    /* Row validation: whole-row, named refusals. */
    KbmV61Row r = ok_row();
    CHECK(kbm_v61_row_validate(&r, why, sizeof why) == 1);
    r.firmware = 0x1430; /* unlisted firmware */
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    CHECK(!strcmp(why, "firmware_not_listed"));
    r = ok_row(); snprintf(r.title_id, sizeof r.title_id, "PPSA3850");
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    r = ok_row(); snprintf(r.game_version, sizeof r.game_version,
                           "1.2.1");
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    r = ok_row(); snprintf(r.install, sizeof r.install, "usb_magic");
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    r = ok_row(); snprintf(r.model, sizeof r.model, "slim");
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    r = ok_row(); snprintf(r.kstuff, sizeof r.kstuff, "kstuff-ng");
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    CHECK(!strcmp(why, "kstuff_format"));
    r = ok_row(); snprintf(r.elfldr, sizeof r.elfldr,
                           "elfldr@0.21#xyz");
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    r = ok_row(); snprintf(r.photo_code, sizeof r.photo_code,
                           "LUNA-ABCD-1234"); /* digest missing */
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    CHECK(!strcmp(why, "photo_code_digest_pair"));
    r.photo_digest = 0x99;
    CHECK(kbm_v61_row_validate(&r, why, sizeof why) == 1);
    snprintf(r.photo_code, sizeof r.photo_code, "luna-abcd-1234");
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    r = ok_row(); r.proof_ref[0] = 0;
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    CHECK(!strcmp(why, "proof_ref_required"));
    r = ok_row(); r.context_hash = 0; r.kstuff[0] = 0; r.elfldr[0] = 0;
    CHECK(!kbm_v61_row_validate(&r, why, sizeof why));
    CHECK(!strcmp(why, "row_freezes_nothing"));
    CHECK(!kbm_v61_row_validate(NULL, why, sizeof why));

    /* Table validation: duplicates refuse. */
    rows[0] = ok_row(); rows[1] = ok_row();
    CHECK(!kbm_v61_table_validate(rows, 2, why, sizeof why));
    CHECK(!strcmp(why, "duplicate_combo_row"));
    CHECK(kbm_v61_table_validate(rows, 1, why, sizeof why) == 1);
    CHECK(kbm_v61_table_validate(NULL, 0, why, sizeof why) == 1);

    /* Exact lookup applies with all frozen fields. */
    combo = ok_combo();
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "frozen_applies"));
    CHECK(d.row_index == 0);
    CHECK(d.applies_mask == (KBM_V61_BIT_CONTEXT |
                             KBM_V61_BIT_KSTUFF |
                             KBM_V61_BIT_ELFLDR));
    CHECK(d.context_hash == 0x1122334455667788ull);
    CHECK(!strcmp(d.proof_ref, "foto-2026-12-30-miguel"));

    /* Near misses never apply. */
    combo = ok_combo(); combo.firmware = 0x1442;
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "not_frozen"));
    combo = ok_combo();
    snprintf(combo.game_version, sizeof combo.game_version,
             "01.003.001");
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "not_frozen"));
    combo = ok_combo();
    snprintf(combo.install, sizeof combo.install, "external_noxo");
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "frozen_row_refused"));
    CHECK(!strcmp(d.reason, "install_mismatch"));
    combo = ok_combo(); combo.install[0] = 0; /* unknown != match */
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "frozen_row_refused"));
    CHECK(!strcmp(d.reason, "install_unknown"));
    combo = ok_combo(); combo.model[0] = 0;
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.reason, "model_unknown"));

    /* Unconstrained row applies regardless of install/model. */
    rows[0] = ok_row(); rows[0].install[0] = 0; rows[0].model[0] = 0;
    combo = ok_combo(); combo.install[0] = 0; combo.model[0] = 0;
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "frozen_applies"));

    /* Two applicable rows: ambiguous, refuse (never pick). */
    rows[1] = ok_row(); /* constrained twin of rows[0] */
    combo = ok_combo();
    kbm_v61_lookup(rows, 2, &combo, &d);
    CHECK(!strcmp(d.verdict, "frozen_row_refused"));
    CHECK(!strcmp(d.reason, "ambiguous_rows"));

    /* Invalid matching row refuses by name, applies nothing. */
    rows[0] = ok_row(); rows[0].proof_ref[0] = 0;
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(!strcmp(d.verdict, "frozen_row_refused"));
    CHECK(d.applies_mask == 0);

    /* Rung 3: frozen hash decides only context_unknown@orig. */
    rows[0] = ok_row();
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(kbm_v61_context_rung3(&d, "context_unknown", 1,
                                0x1122334455667788ull, -1) == 1);
    CHECK(kbm_v61_context_rung3(&d, "context_unknown", 1,
                                0xdeadbeefull, -1) == 0);
    /* Hooked site: originals unprovable, stays uncounted. */
    CHECK(kbm_v61_context_rung3(&d, "hooked_context_unknown", 2,
                                0x1122334455667788ull, -1) == -1);
    CHECK(kbm_v61_context_rung3(&d, "context_truncated", 1,
                                0x1122334455667788ull, -1) == -1);
    CHECK(kbm_v61_context_rung3(&d, "context_unknown", 1, 0, -1)
          == -1);
    CHECK(kbm_v61_context_rung3(NULL, "context_unknown", 1,
                                0x1122334455667788ull, -1) == -1);

    /* Stack part: only when this console saw that name. */
    CHECK(!strcmp(kbm_v61_stack_part(&d, 0, "kstuff-ng"),
                  "kstuff-ng@1.2.3#0123abcd"));
    CHECK(!strcmp(kbm_v61_stack_part(&d, 0, "KSTUFF"), 
                  "kstuff-ng@1.2.3#0123abcd"));
    CHECK(kbm_v61_stack_part(&d, 0, "elfldr")[0] == 0);
    CHECK(kbm_v61_stack_part(&d, 0, "")[0] == 0);
    CHECK(kbm_v61_stack_part(&d, 0, NULL)[0] == 0);
    CHECK(!strcmp(kbm_v61_stack_part(&d, 1, "elfldr"),
                  "elfldr@0.21#deadbeefcafe"));
    CHECK(kbm_v61_stack_part(&d, 2, "elfldr")[0] == 0);

    /* Integration: frozen photo closes rung 7 only against the
     * identical live bundle; stale evidence mismatches. */
    KbmV59Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.provenance = KBM_V59_PROV_CONSOLE;
    snprintf(in.title_id, sizeof in.title_id, "PPSA38500");
    snprintf(in.game_version, sizeof in.game_version, "01.002.001");
    in.firmware = 0x1423;
    in.identity_system = 1; in.aob_one_hit = 1;
    in.expected_bytes = kbm_v61_context_rung3(
        &d, "context_unknown", 1, 0x1122334455667788ull, -1);
    in.cave_clean = 1; in.writable = 1; in.rollback = 1;
    in.profile_key_complete = 1;
    in.context_hash = 0x1122334455667788ull;
    in.cave_hash = 0xaa; in.state_hash = 0xbb;
    in.pid_write = 42; in.pid_rollback = 42;
    KbmV59Diag b;
    kbm_v59_evaluate(&in, &b);
    CHECK(b.ready_for_photo == 1);
    CHECK(b.console_proof_for_ladder == -1); /* not self-proof */
    /* Freeze that bundle into a row, then present it back. */
    rows[0] = ok_row();
    snprintf(rows[0].photo_code, sizeof rows[0].photo_code, "%s",
             b.proof_code);
    rows[0].photo_digest = b.digest;
    CHECK(kbm_v61_row_validate(&rows[0], why, sizeof why) == 1);
    kbm_v61_lookup(rows, 1, &combo, &d);
    CHECK(d.applies_mask & KBM_V61_BIT_PHOTO);
    in.external_photo_verified = 1;
    snprintf(in.presented_code, sizeof in.presented_code, "%s",
             d.photo_code);
    in.presented_digest = d.photo_digest;
    kbm_v59_evaluate(&in, &b);
    CHECK(b.rung7_may_count == 1);
    CHECK(b.console_proof_for_ladder == 1);
    /* Stale: evidence changed after the photo. */
    in.cave_hash = 0xcc;
    kbm_v59_evaluate(&in, &b);
    CHECK(b.console_proof_for_ladder == -1);

    printf("test_v61: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

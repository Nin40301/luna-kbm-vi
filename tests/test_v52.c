/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v52 system-identity tests: strict param.json evidence for
 * ladder rung 1; circular/user provenance and every inconsistency
 * refuse; proven identity feeds the v51 ladder as SYSTEM.
 */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v52.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static const char *PARAM_MIGUEL =
    "{\n"
    "  \"contentId\": \"UP9000-PPSA38500_00-GTA6ULTIMATE0000\",\n"
    "  \"contentVersion\": \"01.002.001\",\n"
    "  \"localizedParameters\": {\"en-US\": {\"titleName\": \"GTA VI\"}},\n"
    "  \"masterVersion\": \"01.00\",\n"
    "  \"titleId\": \"PPSA38500\"\n"
    "}\n";

static KbmV52Input base(const char *json) {
    KbmV52Input in;
    memset(&in, 0, sizeof in);
    in.param_json = json;
    in.param_json_len = json ? strlen(json) : 0;
    in.firmware = 0x1423;
    in.provenance = KBM_V52_PROVENANCE_SYSTEM_PARAM_JSON;
    in.expected_title_id = "PPSA38500";
    return in;
}

int main(void) {
    /* Nothing collected: rung 1 refused, nothing invented. */
    KbmV52Result r = kbm_v52_evaluate(NULL);
    CHECK(!strcmp(r.verdict, "not_collected"));
    CHECK(r.rung1_may_count == 0);
    CHECK(r.identity_source == KBM_V51_IDENTITY_NONE);
    CHECK(r.fields_found == 0);

    /* Miguel's combo from a system param.json: proven, KNOWN class,
     * and the v51 ladder accepts it as rung 1 (next: AOB). */
    KbmV52Input in = base(PARAM_MIGUEL);
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "system_identity_proven"));
    CHECK(r.rung1_may_count == 1);
    CHECK(r.identity_source == KBM_V51_IDENTITY_SYSTEM);
    CHECK(r.cls == KBM_V31_CLASS_KNOWN);
    CHECK(r.fields_found == KBM_V52_FIELDS_ALL);
    CHECK(!strcmp(r.title_id, "PPSA38500"));
    CHECK(!strcmp(r.game_version, "01.002.001"));
    {
        KbmV51Input l;
        memset(&l, 0, sizeof l);
        l.title_id = r.title_id;
        l.game_version = r.game_version;
        l.firmware = 0x1423;
        l.identity_source = r.identity_source;
        l.aob_hits = -1;
        l.expected_bytes_ok = l.cave_clean = l.writable_ok = -1;
        l.rollback_rehearsed = l.console_proof = -1;
        KbmV51Result lr = kbm_v51_evaluate(&l);
        CHECK(lr.steps_done == KBM_V51_STEP_IDENTITY);
        CHECK(lr.next_step == 2);
        CHECK(lr.collect_only == 1 && lr.write_may_be_gated == 0);
    }

    /* Same bytes, circular or user provenance: never counts. */
    in.provenance = KBM_V52_PROVENANCE_CAMERA_MATCH;
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "provenance_refused") && !r.rung1_may_count);
    in.provenance = KBM_V52_PROVENANCE_USER_CLAIM;
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "provenance_refused") && !r.rung1_may_count);

    /* Duplicate identity key: refuse, never first-match guess. */
    in = base("{\"titleId\":\"PPSA38500\",\"titleId\":\"PPSA01547\","
              "\"contentVersion\":\"01.002.001\","
              "\"contentId\":\"UP9000-PPSA38500_00-GTA6ULTIMATE0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "duplicate_key") && !r.rung1_may_count);

    /* Missing field. */
    in = base("{\"titleId\":\"PPSA38500\","
              "\"contentId\":\"UP9000-PPSA38500_00-GTA6ULTIMATE0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "missing_field"));
    CHECK(r.fields_found == (KBM_V52_FIELD_TITLE | KBM_V52_FIELD_CONTENT));

    /* contentId of another title lending identity: refuse. */
    in = base("{\"titleId\":\"PPSA38500\","
              "\"contentVersion\":\"01.002.001\","
              "\"contentId\":\"UP9000-PPSA01547_00-GTA6STANDARD0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "content_mismatch") && !r.rung1_may_count);

    /* param.json of another title than the running process. */
    in = base(PARAM_MIGUEL);
    in.expected_title_id = "PPSA01547";
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "title_mismatch") && !r.rung1_may_count);

    /* Malformed: escape in value, bad version shape, not an object,
     * non-string value, key buried inside a string value. */
    in = base("{\"titleId\":\"PPSA3850\\u0030\","
              "\"contentVersion\":\"01.002.001\","
              "\"contentId\":\"UP9000-PPSA38500_00-GTA6ULTIMATE0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "malformed") && !r.rung1_may_count);
    in = base("{\"titleId\":\"PPSA38500\","
              "\"contentVersion\":\"1.2.1\","
              "\"contentId\":\"UP9000-PPSA38500_00-GTA6ULTIMATE0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "malformed"));
    in = base("\"titleId\":\"PPSA38500\"");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "malformed"));
    in = base("{\"titleId\":38500,"
              "\"contentVersion\":\"01.002.001\","
              "\"contentId\":\"UP9000-PPSA38500_00-GTA6ULTIMATE0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "malformed"));
    in = base("{\"note\":\"x \\\"titleId\\\": \\\"PPSA38500\\\"\","
              "\"contentVersion\":\"01.002.001\","
              "\"contentId\":\"UP9000-PPSA38500_00-GTA6ULTIMATE0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!r.rung1_may_count);

    /* COMPAT combo identity proves rung 1 but stays collect-only
     * class; unknown version and unlisted firmware refuse. */
    in = base("{\"titleId\":\"PPSA01547\","
              "\"contentVersion\":\"01.003.001\","
              "\"contentId\":\"UP9000-PPSA01547_00-GTA6STANDARD0000\"}");
    in.expected_title_id = "PPSA01547";
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "system_identity_proven"));
    CHECK(r.cls == KBM_V31_CLASS_COMPAT);
    /* Future version: identity itself is proven, matrix class is
     * REFUSED (collect-only) until a row is added with evidence. */
    in = base("{\"titleId\":\"PPSA38500\","
              "\"contentVersion\":\"01.004.000\","
              "\"contentId\":\"UP9000-PPSA38500_00-GTA6ULTIMATE0000\"}");
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "system_identity_proven"));
    CHECK(r.cls == KBM_V31_CLASS_REFUSED);
    /* Title outside the known family: unknown combo refuses. */
    in = base("{\"titleId\":\"PPSA99999\","
              "\"contentVersion\":\"01.002.001\","
              "\"contentId\":\"UP9000-PPSA99999_00-OTHERTITLE000000\"}");
    in.expected_title_id = "PPSA99999";
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "unknown_combo") && !r.rung1_may_count);
    in = base(PARAM_MIGUEL);
    in.firmware = 0x1430; /* in-range but not a listed firmware */
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "firmware_unlisted") && !r.rung1_may_count);
    in.firmware = 0;
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "firmware_unlisted"));

    /* Oversized input refuses before parsing. */
    in = base(PARAM_MIGUEL);
    in.param_json_len = KBM_V52_PARAM_JSON_MAX + 1;
    r = kbm_v52_evaluate(&in);
    CHECK(!strcmp(r.verdict, "malformed") && !r.rung1_may_count);

    /* Diag mirrors the verdict; NULL = not_collected. */
    KbmV52Diag d;
    kbm_v52_diag(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.rung1_may_count == 0 && d.identity_system == 0);
    in = base(PARAM_MIGUEL);
    kbm_v52_diag(&in, &d);
    CHECK(!strcmp(d.verdict, "system_identity_proven"));
    CHECK(d.identity_system == 1 && !strcmp(d.cls, "known"));

    printf("test_v52: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

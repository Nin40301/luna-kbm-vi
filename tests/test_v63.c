/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v63 host tests: combo-change guard. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v63.h"

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV63Snapshot miguel(void) {
    KbmV63Snapshot s;
    memset(&s, 0, sizeof s);
    s.collected = 1;
    s.firmware = 0x1423;
    snprintf(s.title_id, sizeof s.title_id, "PPSA38500");
    snprintf(s.game_version, sizeof s.game_version, "01.002.001");
    snprintf(s.install, sizeof s.install, "internal_noxo");
    snprintf(s.model, sizeof s.model, "base");
    snprintf(s.kstuff, sizeof s.kstuff, "kstuff-ng@1.2.3#0123abcd");
    snprintf(s.elfldr, sizeof s.elfldr, "elfldr@0.9#89abcdef");
    s.context_hash = 0x0123456789abcdefULL;
    return s;
}

int main(void) {
    KbmV63Diag d;
    KbmV63Input in;

    /* Nothing collected / NULL: honest not_collected. */
    kbm_v63_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && d.collect_only);
    memset(&in, 0, sizeof in);
    kbm_v63_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.collected);
    CHECK(d.current_digest == 0 && !d.proof_carryover_allowed);

    /* First snapshot: no baseline, adopt it, no carry-over. */
    memset(&in, 0, sizeof in);
    in.current = miguel();
    kbm_v63_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "no_baseline"));
    CHECK(d.should_adopt_baseline == 1);
    CHECK(!d.proof_carryover_allowed && d.collect_only);
    CHECK(d.current_digest != 0);

    /* Same combo: carry-over allowed, directions same. */
    in.baseline = miguel();
    kbm_v63_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "combo_same"));
    CHECK(d.proof_carryover_allowed == 1 && !d.collect_only);
    CHECK(d.changed_mask == 0 && d.unknown_mask == 0);
    CHECK(!strcmp(d.game_direction, "same"));
    CHECK(!strcmp(d.firmware_direction, "same"));
    CHECK(!d.should_adopt_baseline);

    /* GTA updated: collect-only, upgrade named, no silent adopt. */
    in.current = miguel();
    snprintf(in.current.game_version,
             sizeof in.current.game_version, "01.003.001");
    kbm_v63_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "combo_changed_collect_only"));
    CHECK(d.changed_mask & KBM_V63_BIT_GAMEVER);
    CHECK(!strcmp(d.game_direction, "upgrade"));
    CHECK(!d.proof_carryover_allowed && d.collect_only);
    CHECK(!d.should_adopt_baseline);
    CHECK(strstr(d.changed_pt, "versão do GTA") != NULL);

    /* Acknowledged change adopts baseline, proof still restarts. */
    in.ack_change = 1;
    kbm_v63_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "combo_change_acknowledged"));
    CHECK(d.should_adopt_baseline == 1);
    CHECK(!d.proof_carryover_allowed && d.collect_only);
    in.ack_change = 0;

    /* Downgrade is named as downgrade. */
    in.current = miguel();
    snprintf(in.current.game_version,
             sizeof in.current.game_version, "01.001.000");
    kbm_v63_evaluate(&in, &d);
    CHECK(!strcmp(d.game_direction, "downgrade"));
    CHECK(d.changed_mask & KBM_V63_BIT_GAMEVER);

    /* Firmware moved. */
    in.current = miguel();
    in.current.firmware = 0x1430;
    kbm_v63_evaluate(&in, &d);
    CHECK(d.changed_mask & KBM_V63_BIT_FIRMWARE);
    CHECK(!strcmp(d.firmware_direction, "upgrade"));
    CHECK(!d.proof_carryover_allowed);

    /* Different title/edition. */
    in.current = miguel();
    snprintf(in.current.title_id, sizeof in.current.title_id,
             "PPSA38501");
    kbm_v63_evaluate(&in, &d);
    CHECK(d.changed_mask & KBM_V63_BIT_TITLE);
    CHECK(!d.proof_carryover_allowed);

    /* Install moved / stack changed / context changed. */
    in.current = miguel();
    snprintf(in.current.install, sizeof in.current.install,
             "external_noxo");
    kbm_v63_evaluate(&in, &d);
    CHECK(d.changed_mask & KBM_V63_BIT_INSTALL);
    in.current = miguel();
    snprintf(in.current.kstuff, sizeof in.current.kstuff,
             "kstuff-ng@1.3.0#fedcba98");
    kbm_v63_evaluate(&in, &d);
    CHECK(d.changed_mask & KBM_V63_BIT_KSTUFF);
    in.current = miguel();
    in.current.context_hash = 0xfedcba9876543210ULL;
    kbm_v63_evaluate(&in, &d);
    CHECK(d.changed_mask & KBM_V63_BIT_CONTEXT);
    CHECK(!d.proof_carryover_allowed);

    /* Unknown core field: not changed, but carry-over blocked. */
    in.current = miguel();
    in.current.game_version[0] = '\0';
    kbm_v63_evaluate(&in, &d);
    CHECK(d.changed_mask == 0);
    CHECK(d.unknown_mask & KBM_V63_BIT_GAMEVER);
    CHECK(!d.proof_carryover_allowed && d.collect_only);
    CHECK(!strcmp(d.game_direction, "unknown"));

    /* Unknown non-core field: named unknown, core same carries. */
    in.current = miguel();
    in.current.model[0] = '\0';
    kbm_v63_evaluate(&in, &d);
    CHECK(d.unknown_mask & KBM_V63_BIT_MODEL);
    CHECK(d.changed_mask == 0);
    CHECK(!strcmp(d.verdict, "combo_same"));
    CHECK(d.proof_carryover_allowed == 1);

    /* Unparseable version: changed, direction unknown. */
    in.current = miguel();
    snprintf(in.current.game_version,
             sizeof in.current.game_version, "beta-x");
    kbm_v63_evaluate(&in, &d);
    CHECK(d.changed_mask & KBM_V63_BIT_GAMEVER);
    CHECK(!strcmp(d.game_direction, "unknown"));

    /* Digest: same combo same digest, changed combo differs. */
    KbmV63Input a, b2;
    memset(&a, 0, sizeof a);
    memset(&b2, 0, sizeof b2);
    a.current = miguel();
    b2.current = miguel();
    KbmV63Diag da, db;
    kbm_v63_evaluate(&a, &da);
    kbm_v63_evaluate(&b2, &db);
    CHECK(da.current_digest == db.current_digest);
    b2.current.firmware = 0x1424;
    kbm_v63_evaluate(&b2, &db);
    CHECK(da.current_digest != db.current_digest);

    printf("test_v63: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

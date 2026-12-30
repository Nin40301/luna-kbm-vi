/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v65 host tests: human ack + quarantine. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v65.h"

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV65Input changed(void) {
    KbmV65Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.load_status = KBM_V64_LOAD_LOADED;
    in.baseline_present = 1;
    in.baseline_seq = 3;
    in.baseline_checksum = 0x0123456789abcdefULL;
    in.changed_mask = KBM_V63_BIT_GAMEVER;
    in.current_digest = 0xfedcba9876543210ULL;
    in.current_core_complete = 1;
    return in;
}

int main(void) {
    KbmV65Diag d;
    KbmV65Input in;

    /* Nothing collected, nothing pending: honest. */
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_NO_PROVIDER;
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(!d.ack_ready && !d.quarantine_ready && !d.code[0]);
    kbm_v65_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));

    /* Same combo: no ack needed, no code issued. */
    in = changed();
    in.changed_mask = 0;
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_not_needed"));
    CHECK(!d.ack_ready && !d.code[0]);

    /* Known change: ack ready with a bound code. */
    in = changed();
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_ready"));
    CHECK(d.ack_ready && strlen(d.code) == 9 && d.code[4] == '-');
    char code[16];
    snprintf(code, sizeof code, "%s", d.code);

    /* Deterministic: same state, same code. */
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.code, code));

    /* Correct code applies (case-insensitive). */
    in.pending_action = KBM_V65_ACTION_ACK_CHANGE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", code);
    for (char *p = in.pending_code; *p; p++)
        if (*p >= 'A' && *p <= 'F') *p = (char)(*p - 'A' + 'a');
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_applied") && d.ack_may_apply);

    /* Stale code: state moved after confirmation -> refused. */
    in = changed();
    in.pending_action = KBM_V65_ACTION_ACK_CHANGE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", code);
    in.current_digest ^= 1; /* combo moved again */
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_refused_stale_code"));
    CHECK(!d.ack_may_apply);
    in = changed();
    in.pending_action = KBM_V65_ACTION_ACK_CHANGE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", code);
    in.baseline_seq++; /* someone already acked */
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_refused_stale_code"));
    in = changed();
    in.pending_action = KBM_V65_ACTION_ACK_CHANGE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", code);
    in.changed_mask |= KBM_V63_BIT_FIRMWARE; /* bigger change */
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_refused_stale_code"));

    /* Ack with no change / incomplete core: refused by name. */
    in = changed();
    in.changed_mask = 0;
    in.pending_action = KBM_V65_ACTION_ACK_CHANGE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", code);
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_refused_no_change"));
    in = changed();
    in.current_core_complete = 0;
    kbm_v65_evaluate(&in, &d);
    CHECK(!d.ack_ready && !strcmp(d.verdict, "ack_not_needed"));
    in.pending_action = KBM_V65_ACTION_ACK_CHANGE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", code);
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ack_refused_incomplete_core"));
    CHECK(!d.ack_may_apply);

    /* Corrupt record: quarantine ready even before collecting. */
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_CORRUPT;
    in.record_fingerprint = 0xaaaabbbbccccddddULL;
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "quarantine_ready"));
    CHECK(d.quarantine_ready && strlen(d.code) == 9);
    char qcode[16];
    snprintf(qcode, sizeof qcode, "%s", d.code);
    /* Ack code and quarantine code never collide for an action. */
    CHECK(strcmp(qcode, code) != 0);

    /* Correct quarantine code applies; different record refuses. */
    in.pending_action = KBM_V65_ACTION_QUARANTINE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", qcode);
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "quarantine_applied"));
    CHECK(d.quarantine_may_apply);
    in.record_fingerprint ^= 1;
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "quarantine_refused_stale_code"));
    CHECK(!d.quarantine_may_apply);

    /* Too-big and unreadable records are quarantinable too. */
    in.load_status = KBM_V64_LOAD_TOO_BIG;
    in.pending_action = KBM_V65_ACTION_NONE;
    kbm_v65_evaluate(&in, &d);
    CHECK(d.quarantine_ready);
    in.load_status = KBM_V64_LOAD_IO_ERROR;
    kbm_v65_evaluate(&in, &d);
    CHECK(d.quarantine_ready);

    /* Quarantine of a healthy record: refused, nothing moved. */
    in = changed();
    in.pending_action = KBM_V65_ACTION_QUARANTINE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", qcode);
    kbm_v65_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "quarantine_refused_not_corrupt"));
    CHECK(!d.quarantine_may_apply);

    /* Integration: ack_applied feeds v64 ack=1, seq+1, save. */
    KbmV63Snapshot base, cur;
    memset(&base, 0, sizeof base);
    base.collected = 1;
    base.firmware = 0x1423;
    snprintf(base.title_id, sizeof base.title_id, "PPSA38500");
    snprintf(base.game_version, sizeof base.game_version,
             "01.002.001");
    cur = base;
    snprintf(cur.game_version, sizeof cur.game_version,
             "01.003.001");
    KbmV64Input v64in;
    memset(&v64in, 0, sizeof v64in);
    v64in.load_status = KBM_V64_LOAD_LOADED;
    v64in.baseline_present = 1;
    v64in.baseline_from_disk = 1;
    v64in.baseline = base;
    v64in.baseline_seq = 3;
    v64in.current = cur;
    KbmV64Diag v64d;
    kbm_v64_evaluate(&v64in, &v64d);
    CHECK(!strcmp(v64d.verdict, "baseline_loaded_changed"));
    CHECK(!v64d.should_adopt_baseline);
    in = changed();
    in.baseline_seq = v64d.baseline_seq;
    in.baseline_checksum = v64d.baseline_checksum;
    in.changed_mask = v64d.guard.changed_mask;
    in.current_digest = v64d.guard.current_digest;
    kbm_v65_evaluate(&in, &d);
    CHECK(d.ack_ready);
    in.pending_action = KBM_V65_ACTION_ACK_CHANGE;
    snprintf(in.pending_code, sizeof in.pending_code, "%s", d.code);
    kbm_v65_evaluate(&in, &d);
    CHECK(d.ack_may_apply);
    v64in.ack_change = d.ack_may_apply;
    kbm_v64_evaluate(&v64in, &v64d);
    CHECK(!strcmp(v64d.verdict, "combo_change_acknowledged"));
    CHECK(v64d.should_adopt_baseline && v64d.should_save_baseline);
    CHECK(v64d.baseline_seq == 4);
    CHECK(!v64d.guard.proof_carryover_allowed);

    printf("test_v65: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v64 host tests: persistent combo baseline. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v64.h"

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
    KbmV64Diag d;
    KbmV64Input in;
    char rec[KBM_V64_RECORD_MAX], reason[64];
    KbmV64Record out;

    /* Codec round-trip: exact fields survive. */
    KbmV63Snapshot s = miguel();
    int n = kbm_v64_encode(&s, 1, rec, sizeof rec);
    CHECK(n > 0 && rec[n] == '\0');
    CHECK(kbm_v64_decode(rec, (size_t)n, &out, reason,
                         sizeof reason) == 0);
    CHECK(out.seq == 1 && out.checksum != 0);
    CHECK(out.snapshot.firmware == 0x1423);
    CHECK(!strcmp(out.snapshot.title_id, "PPSA38500"));
    CHECK(!strcmp(out.snapshot.game_version, "01.002.001"));
    CHECK(!strcmp(out.snapshot.install, "internal_noxo"));
    CHECK(out.snapshot.context_hash == s.context_hash);
    CHECK(out.snapshot.collected == 1);

    /* Unknown optional parts round-trip as unknown. */
    s.install[0] = s.model[0] = s.kstuff[0] = s.elfldr[0] = '\0';
    s.context_hash = 0;
    n = kbm_v64_encode(&s, 7, rec, sizeof rec);
    CHECK(n > 0);
    CHECK(kbm_v64_decode(rec, (size_t)n, &out, reason,
                         sizeof reason) == 0);
    CHECK(out.seq == 7 && out.snapshot.install[0] == '\0');
    s = miguel();
    n = kbm_v64_encode(&s, 1, rec, sizeof rec);
    CHECK(n > 0);

    /* Encode refuses incomplete core / malformed fields. */
    KbmV63Snapshot bad = miguel();
    bad.game_version[0] = '\0';
    CHECK(kbm_v64_encode(&bad, 1, rec, sizeof rec) < 0);
    bad = miguel(); bad.firmware = 0x14a3; /* non-BCD nibble */
    CHECK(kbm_v64_encode(&bad, 1, rec, sizeof rec) < 0);
    bad = miguel();
    snprintf(bad.install, sizeof bad.install, "internal noxo");
    CHECK(kbm_v64_encode(&bad, 1, rec, sizeof rec) < 0);
    bad = miguel();
    snprintf(bad.title_id, sizeof bad.title_id, "PPSA 38500");
    CHECK(kbm_v64_encode(&bad, 1, rec, sizeof rec) < 0);
    CHECK(kbm_v64_encode(&s, 0, rec, sizeof rec) < 0);
    CHECK(kbm_v64_encode(&s, 1, rec, 16) < 0);

    /* Decode refuses tampering, truncation, junk, reordering. */
    n = kbm_v64_encode(&s, 1, rec, sizeof rec);
    char tampered[KBM_V64_RECORD_MAX];
    memcpy(tampered, rec, (size_t)n + 1);
    char *p = strstr(tampered, "01.002.001");
    CHECK(p != NULL);
    p[9] = '2'; /* GTA version flipped after checksum */
    CHECK(kbm_v64_decode(tampered, (size_t)n, &out, reason,
                         sizeof reason) < 0);
    CHECK(!strcmp(reason, "checksum_mismatch"));
    CHECK(kbm_v64_decode(rec, (size_t)n - 5, &out, reason,
                         sizeof reason) < 0);
    memcpy(tampered, rec, (size_t)n + 1);
    tampered[n] = 'x';
    CHECK(kbm_v64_decode(tampered, (size_t)n + 1, &out, reason,
                         sizeof reason) < 0);
    CHECK(kbm_v64_decode("hello\n", 6, &out, reason,
                         sizeof reason) < 0);
    CHECK(kbm_v64_decode(rec, KBM_V64_RECORD_MAX, &out, reason,
                         sizeof reason) < 0);
    CHECK(kbm_v64_decode(NULL, 0, &out, reason,
                         sizeof reason) < 0);

    /* First boot, no record: adopt core-complete + save. */
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_NOT_FOUND;
    in.current = miguel();
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_adopted_persist"));
    CHECK(d.should_adopt_baseline && d.should_save_baseline);
    CHECK(d.baseline_seq == 1 && d.baseline_checksum != 0);
    CHECK(!d.persisted); /* caller saves, then marks it */
    CHECK(!d.guard.proof_carryover_allowed && d.guard.collect_only);

    /* Incomplete core is never adopted/persisted. */
    in.current = miguel();
    in.current.game_version[0] = '\0';
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_waiting_core"));
    CHECK(!d.should_adopt_baseline && !d.should_save_baseline);
    CHECK(d.guard.collect_only && !d.guard.proof_carryover_allowed);

    /* No store (host): memory-only baseline, honest. */
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_NO_PROVIDER;
    in.current = miguel();
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_adopted_memory_only"));
    CHECK(d.should_adopt_baseline && !d.should_save_baseline);

    /* Next boot, loaded baseline, same combo: carry-over. */
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_LOADED;
    in.baseline_present = 1;
    in.baseline_from_disk = 1;
    in.baseline = miguel();
    in.baseline_seq = 1;
    in.current = miguel();
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_loaded_same"));
    CHECK(d.persisted && d.baseline_from_disk);
    CHECK(d.guard.proof_carryover_allowed && !d.guard.collect_only);
    CHECK(!d.should_save_baseline && !d.should_adopt_baseline);

    /* Changed while powered off: detected, baseline kept. */
    in.current = miguel();
    snprintf(in.current.game_version,
             sizeof in.current.game_version, "01.003.001");
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_loaded_changed"));
    CHECK(d.guard.changed_mask & KBM_V63_BIT_GAMEVER);
    CHECK(!strcmp(d.guard.game_direction, "upgrade"));
    CHECK(!d.should_adopt_baseline && !d.should_save_baseline);
    CHECK(!d.guard.proof_carryover_allowed && d.guard.collect_only);

    /* Firmware changed while off: same treatment. */
    in.current = miguel();
    in.current.firmware = 0x1430;
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_loaded_changed"));
    CHECK(d.guard.changed_mask & KBM_V63_BIT_FIRMWARE);

    /* Current identity incomplete vs loaded baseline: wait,
     * neither carry over nor replace the baseline. */
    in.current = miguel();
    in.current.game_version[0] = '\0';
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_waiting_current_core"));
    CHECK(!d.guard.proof_carryover_allowed);
    CHECK(!d.should_adopt_baseline && !d.should_save_baseline);

    /* Explicit ack adopts + saves with seq+1, proof restarts. */
    in.current = miguel();
    snprintf(in.current.game_version,
             sizeof in.current.game_version, "01.003.001");
    in.ack_change = 1;
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "combo_change_acknowledged"));
    CHECK(d.should_adopt_baseline && d.should_save_baseline);
    CHECK(d.baseline_seq == 2 && !d.persisted);
    CHECK(!d.guard.proof_carryover_allowed);
    in.ack_change = 0;

    /* Corrupt/unreadable record: collect-only, never replaced. */
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_CORRUPT;
    in.current = miguel();
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_corrupt_collect_only"));
    CHECK(!d.should_adopt_baseline && !d.should_save_baseline);
    CHECK(d.guard.collect_only && !d.guard.proof_carryover_allowed);
    in.load_status = KBM_V64_LOAD_TOO_BIG;
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_corrupt_collect_only"));
    in.load_status = KBM_V64_LOAD_IO_ERROR;
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "baseline_unreadable_collect_only"));
    CHECK(!d.should_save_baseline);

    /* Save failed earlier: same combo retries the save. */
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_NOT_FOUND;
    in.baseline_present = 1;
    in.baseline = miguel();
    in.baseline_seq = 1;
    in.save_failed = 1;
    in.current = miguel();
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "combo_same"));
    CHECK(d.should_save_baseline && !d.persisted);
    in.save_failed = 0;
    in.baseline_persisted = 1;
    kbm_v64_evaluate(&in, &d);
    CHECK(!d.should_save_baseline && d.persisted);

    /* Nothing collected / NULL: honest. */
    kbm_v64_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    memset(&in, 0, sizeof in);
    in.load_status = KBM_V64_LOAD_LOADED;
    in.baseline_present = 1;
    in.baseline_from_disk = 1;
    in.baseline = miguel();
    in.baseline_seq = 1;
    kbm_v64_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && d.persisted);
    CHECK(d.baseline_checksum != 0);
    CHECK(!strcmp(kbm_v64_load_status_name(KBM_V64_LOAD_LOADED),
                  "loaded"));

    printf("test_v64: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

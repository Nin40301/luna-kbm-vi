/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v60 host tests: profile-key collection.
 */
#include "../src/kbm_v60.h"
#include "../src/kbm_v51.h"
#include "../src/kbm_v59.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV60Input ok_in(void) {
    KbmV60Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.firmware = 0x1423;
    snprintf(in.title_id, sizeof in.title_id, "PPSA38500");
    snprintf(in.game_version, sizeof in.game_version, "01.002.001");
    snprintf(in.install.value, sizeof in.install.value,
             "internal_noxo");
    in.install.provenance = KBM_V60_PROV_OBSERVED;
    snprintf(in.model.value, sizeof in.model.value, "base");
    in.model.provenance = KBM_V60_PROV_OBSERVED;
    snprintf(in.kstuff.value, sizeof in.kstuff.value,
             "kstuff-ng@1.2.3#0123abcd");
    in.kstuff.provenance = KBM_V60_PROV_FROZEN;
    snprintf(in.elfldr.value, sizeof in.elfldr.value,
             "elfldr@0.21#deadbeefcafe");
    in.elfldr.provenance = KBM_V60_PROV_OBSERVED;
    return in;
}

int main(void) {
    KbmV60Diag d;
    KbmV60Input in;

    /* Nothing collected: honest not_collected, all missing. */
    kbm_v60_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.complete_for_ladder == 0);
    CHECK(d.missing_mask == KBM_V60_BITS_ALL);
    CHECK(d.digest == 0);
    memset(&in, 0, sizeof in);
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.collected);

    /* Complete key: every part proven, feeds ladder + v59. */
    in = ok_in();
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "profile_key_complete"));
    CHECK(d.complete_for_ladder == 1);
    CHECK(d.proven_mask == KBM_V60_BITS_ALL);
    CHECK(d.missing_mask == 0);
    CHECK(!strcmp(d.install, "internal_noxo"));
    CHECK(!strcmp(d.model, "base"));
    CHECK(d.digest != 0);
    {
        KbmV51Input l;
        memset(&l, 0, sizeof l);
        l.title_id = "PPSA38500"; l.game_version = "01.002.001";
        l.firmware = 0x1423;
        l.identity_source = KBM_V51_IDENTITY_SYSTEM;
        l.aob_hits = 1; l.expected_bytes_ok = 1; l.cave_clean = 1;
        l.writable_ok = 1; l.rollback_rehearsed = 1;
        l.console_proof = 1;
        l.profile_key_complete = d.complete_for_ladder;
        KbmV51Result r = kbm_v51_evaluate(&l);
        CHECK(r.steps_done_count == 7);
        CHECK(!strcmp(r.verdict, "known_proven"));
        l.profile_key_complete = 0;
        r = kbm_v51_evaluate(&l);
        CHECK(strcmp(r.verdict, "known_proven") != 0);
    }

    /* Digest deterministic + sensitive to a proven part. */
    {
        KbmV60Diag d2;
        kbm_v60_evaluate(&in, &d2);
        CHECK(d2.digest == d.digest);
        KbmV60Input in2 = ok_in();
        snprintf(in2.model.value, sizeof in2.model.value, "pro");
        kbm_v60_evaluate(&in2, &d2);
        CHECK(d2.digest != d.digest);
        CHECK(d2.complete_for_ladder == 1);
    }

    /* Presence is not proof: comm names lack version+hash. */
    in = ok_in();
    snprintf(in.kstuff.value, sizeof in.kstuff.value, "kstuff.elf");
    snprintf(in.elfldr.value, sizeof in.elfldr.value, "elfldr");
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "profile_key_incomplete"));
    CHECK(d.complete_for_ladder == 0);
    CHECK(d.present_mask & KBM_V60_BIT_KSTUFF);
    CHECK(d.present_mask & KBM_V60_BIT_ELFLDR);
    CHECK(d.missing_mask & KBM_V60_BIT_KSTUFF);
    CHECK(d.missing_mask & KBM_V60_BIT_ELFLDR);
    CHECK(!strcmp(d.kstuff_seen, "kstuff.elf"));
    CHECK(d.kstuff[0] == 0 && d.elfldr[0] == 0);
    CHECK(strstr(d.missing_pt, "kstuff versao+hash") != NULL);
    CHECK(strstr(d.missing_pt, "elfldr versao+hash") != NULL);

    /* User claim / inference never count, even well-formed. */
    in = ok_in();
    in.model.provenance = KBM_V60_PROV_USER;
    in.install.provenance = KBM_V60_PROV_INFERRED;
    kbm_v60_evaluate(&in, &d);
    CHECK(d.complete_for_ladder == 0);
    CHECK(d.missing_mask & KBM_V60_BIT_MODEL);
    CHECK(d.missing_mask & KBM_V60_BIT_INSTALL);
    CHECK(!strcmp(d.model_seen, "base") && d.model[0] == 0);

    /* Today's real state: combo + install only. */
    memset(&in, 0, sizeof in);
    in.collected = 1; in.firmware = 0x1423;
    snprintf(in.title_id, sizeof in.title_id, "PPSA38500");
    snprintf(in.game_version, sizeof in.game_version, "01.002.001");
    snprintf(in.install.value, sizeof in.install.value, "internal");
    in.install.provenance = KBM_V60_PROV_OBSERVED;
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "profile_key_incomplete"));
    CHECK(d.proven_mask == (KBM_V60_BIT_FW | KBM_V60_BIT_TITLE |
                            KBM_V60_BIT_VERSION | KBM_V60_BIT_INSTALL));
    CHECK(strstr(d.missing_pt, "modelo") != NULL);

    /* Malformed: separator injection, unknown install/model with
     * strong provenance, bad title/version shapes. */
    in = ok_in();
    snprintf(in.kstuff.value, sizeof in.kstuff.value,
             "kstuff@1#0123abcd|evil");
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "profile_key_refused_format"));
    CHECK(d.complete_for_ladder == 0);
    in = ok_in();
    snprintf(in.install.value, sizeof in.install.value, "usb_stick");
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "profile_key_refused_format"));
    in = ok_in();
    snprintf(in.model.value, sizeof in.model.value, "slim");
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "profile_key_refused_format"));
    in = ok_in();
    snprintf(in.title_id, sizeof in.title_id, "XXXX38500");
    kbm_v60_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "profile_key_refused_format"));
    CHECK(d.missing_mask & KBM_V60_BIT_TITLE);
    in = ok_in();
    snprintf(in.game_version, sizeof in.game_version, "1.2.1");
    kbm_v60_evaluate(&in, &d);
    CHECK(d.missing_mask & KBM_V60_BIT_VERSION);

    /* Stack format edges. */
    in = ok_in();
    snprintf(in.kstuff.value, sizeof in.kstuff.value,
             "kstuff@1.2#abc123"); /* hash too short */
    kbm_v60_evaluate(&in, &d);
    CHECK(d.missing_mask & KBM_V60_BIT_KSTUFF);
    CHECK(strcmp(d.verdict, "profile_key_refused_format") != 0);
    in = ok_in();
    snprintf(in.elfldr.value, sizeof in.elfldr.value,
             "elfldr@x#0123abcd"); /* version without digit */
    kbm_v60_evaluate(&in, &d);
    CHECK(d.missing_mask & KBM_V60_BIT_ELFLDR);

    /* Install derivation from v53 source + v54 text state. */
    {
        char buf[64];
        kbm_v60_install_from_source(2, 1, buf, sizeof buf);
        CHECK(!strcmp(buf, "internal_noxo"));
        kbm_v60_install_from_source(2, 2, buf, sizeof buf);
        CHECK(!strcmp(buf, "internal_xo"));
        kbm_v60_install_from_source(4, 0, buf, sizeof buf);
        CHECK(!strcmp(buf, "external"));
        kbm_v60_install_from_source(1, 1, buf, sizeof buf);
        CHECK(!strcmp(buf, "sandbox_noxo"));
        kbm_v60_install_from_source(0, 1, buf, sizeof buf);
        CHECK(buf[0] == 0); /* appmeta: location unproven */
        kbm_v60_install_from_source(-1, 1, buf, sizeof buf);
        CHECK(buf[0] == 0);
        kbm_v60_install_from_source(99, 1, buf, sizeof buf);
        CHECK(buf[0] == 0);
    }

    /* Model classification: explicit token only. */
    {
        char buf[16];
        kbm_v60_classify_model_raw("PS5 Pro", buf, sizeof buf);
        CHECK(!strcmp(buf, "pro"));
        kbm_v60_classify_model_raw("base", buf, sizeof buf);
        CHECK(!strcmp(buf, "base"));
        kbm_v60_classify_model_raw("AMD Custom CPU", buf, sizeof buf);
        CHECK(buf[0] == 0);
        kbm_v60_classify_model_raw("professional", buf, sizeof buf);
        CHECK(buf[0] == 0); /* not a bounded token */
        kbm_v60_classify_model_raw("base pro", buf, sizeof buf);
        CHECK(buf[0] == 0); /* both: refuse */
        kbm_v60_classify_model_raw("", buf, sizeof buf);
        CHECK(buf[0] == 0);
        kbm_v60_classify_model_raw(NULL, buf, sizeof buf);
        CHECK(buf[0] == 0);
    }

    /* Comm presence matchers. */
    CHECK(kbm_v60_comm_is_kstuff("kstuff.elf") == 1);
    CHECK(kbm_v60_comm_is_kstuff("KSTUFF") == 1);
    CHECK(kbm_v60_comm_is_kstuff("eboot.bin") == 0);
    CHECK(kbm_v60_comm_is_elfldr("elfldr") == 1);
    CHECK(kbm_v60_comm_is_elfldr("ps5-elfldr") == 1);
    CHECK(kbm_v60_comm_is_elfldr(NULL) == 0);
    CHECK(kbm_v60_comm_is_kstuff("") == 0);

    /* Probe default + provenance names. */
    {
        KbmV60ProbeDiag p;
        kbm_v60_probe_default(&p);
        CHECK(p.collected == 0 && p.proc_scanned == -1);
        CHECK(!strcmp(kbm_v60_provenance_name(KBM_V60_PROV_OBSERVED),
                      "observed"));
        CHECK(!strcmp(kbm_v60_provenance_name(99), "none"));
    }

    printf("test_v60: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

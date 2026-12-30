/* LUNA v31: compatibility matrix Fase 0 + coverage accounting. */
#include "../src/kbm_v31.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { checks++; assert(x); } while (0)

int main(void) {
    /* Matrix is complete data: 3 titles x 5 versions. */
    size_t n = 0;
    const KbmV31MatrixRow *rows = kbm_v31_matrix(&n);
    CHECK(n == 15);
    const char *titles[3] = { "PPSA38500", "PPSA01547", "PPSA29660" };
    const char *vers[5] = { "01.002.000", "01.002.001", "01.002.002",
                            "01.003.000", "01.003.001" };
    for (int t = 0; t < 3; t++)
        for (int v = 0; v < 5; v++) {
            int found = 0;
            for (size_t i = 0; i < n; i++)
                if (!strcmp(rows[i].title_id, titles[t]) &&
                    !strcmp(rows[i].game_version, vers[v]))
                    found++;
            CHECK(found == 1); /* exactly one row per combo */
        }

    /* Discrete firmware: listed values pass, in-range holes refuse.
     * This is the v25 range bug (0x1400-0x1442 accepted 14.30). */
    CHECK(kbm_v31_fw_listed(0x1423));
    CHECK(kbm_v31_fw_listed(0x1400) && kbm_v31_fw_listed(0x1442));
    CHECK(!kbm_v31_fw_listed(0x1430)); /* does not exist in list */
    CHECK(!kbm_v31_fw_listed(0x1421) && !kbm_v31_fw_listed(0x1441));
    CHECK(!kbm_v31_fw_listed(0));
    CHECK(!strcmp(kbm_v31_fw_stack(0x1423), "14xx_no_tf"));
    CHECK(!strcmp(kbm_v31_fw_stack(0x1360), "classic_tf_le_13_60"));
    CHECK(!strcmp(kbm_v31_fw_stack(0x1430), "unlisted"));
    CHECK(!strcmp(kbm_v31_fw_stack(0), "not_collected"));

    /* The single proven combo, exact. */
    KbmV31Classification k =
        kbm_v31_classify("PPSA38500", "01.002.001", 0x1423);
    CHECK(k.cls == KBM_V31_CLASS_KNOWN && k.row && !k.collect_only);
    CHECK(k.write_may_be_gated == 1);
    CHECK(!strcmp(kbm_v31_class_name(k.cls), "known"));

    /* Same title+version, other firmware: never "known". */
    KbmV31Classification c1 =
        kbm_v31_classify("PPSA38500", "01.002.001", 0x1442);
    CHECK(c1.cls == KBM_V31_CLASS_COMPAT && c1.collect_only);
    CHECK(c1.write_may_be_gated == 0);
    KbmV31Classification c2 =
        kbm_v31_classify("PPSA38500", "01.002.001", 0);
    CHECK(c2.cls == KBM_V31_CLASS_COMPAT && c2.collect_only);
    KbmV31Classification r1 =
        kbm_v31_classify("PPSA38500", "01.002.001", 0x1430);
    CHECK(r1.cls == KBM_V31_CLASS_REFUSED && r1.collect_only);

    /* Compat rows collect only; unlisted FW refuses even compat. */
    CHECK(kbm_v31_classify("PPSA38500", "01.003.001", 0x1423).cls ==
          KBM_V31_CLASS_COMPAT);
    CHECK(kbm_v31_classify("PPSA01547", "01.003.001", 0x1423).cls ==
          KBM_V31_CLASS_COMPAT);
    CHECK(kbm_v31_classify("PPSA01547", "01.003.001", 0x1430).cls ==
          KBM_V31_CLASS_REFUSED);

    /* Refused combos are named, not "unknown_title" (v25 gap). */
    KbmV31Classification r2 =
        kbm_v31_classify("PPSA01547", "01.002.001", 0x1423);
    CHECK(r2.cls == KBM_V31_CLASS_REFUSED && r2.row);
    CHECK(kbm_v31_classify("PPSA38500", "01.003.000", 0x1423).cls ==
          KBM_V31_CLASS_REFUSED);

    /* PPSA29660: unknown on every version, never writes. */
    for (int v = 0; v < 5; v++) {
        KbmV31Classification u =
            kbm_v31_classify("PPSA29660", vers[v], 0x1423);
        CHECK(u.cls == KBM_V31_CLASS_UNKNOWN && u.collect_only);
        CHECK(u.write_may_be_gated == 0);
    }

    /* Future version / unknown title / missing data fail closed. */
    CHECK(kbm_v31_classify("PPSA38500", "01.004.001", 0x1423).cls ==
          KBM_V31_CLASS_REFUSED);
    CHECK(kbm_v31_classify("PPSA99999", "01.002.001", 0x1423).cls ==
          KBM_V31_CLASS_UNKNOWN);
    CHECK(kbm_v31_classify("", "01.002.001", 0x1423).collect_only);
    CHECK(kbm_v31_classify("PPSA38500", "", 0x1423).collect_only);
    CHECK(kbm_v31_classify(NULL, NULL, 0).cls == KBM_V31_CLASS_UNKNOWN);

    /* Profile key: partial identity can never look complete. */
    char key[256];
    int complete = -1;
    CHECK(kbm_v31_profile_key(key, sizeof key, 0x1423, "PPSA38500",
                              "01.002.001", "", "", "", "",
                              &complete) > 0);
    CHECK(complete == 0 && strstr(key, "fw=14.23"));
    CHECK(strstr(key, "install=?") && strstr(key, "kstuff=?"));
    CHECK(kbm_v31_profile_key(key, sizeof key, 0x1423, "PPSA38500",
                              "01.002.001", "fpkg", "base",
                              "kstuff-x", "elfldr-y", &complete) > 0);
    CHECK(complete == 1 && strstr(key, "install=fpkg"));
    CHECK(kbm_v31_profile_key(key, 16, 0x1423, "PPSA38500",
                              "01.002.001", "a", "b", "c", "d",
                              NULL) < 0);

    /* Coverage accounting measures the action table honestly. */
    KbmV31Coverage cov = kbm_v31_action_coverage();
    CHECK(cov.total_actions >= 112);
    CHECK(cov.contexts_present >= 16);
    CHECK(cov.ambiguous_prompts >= 2); /* triangle E/F, square R/V */
    CHECK(kbm_v31_missing_contexts_pt()[0]);

    /* Authoritative decision: compat never writes, even ack+all=1. */
    KbmV31GateInput all = { 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    KbmV31Classification compat =
        kbm_v31_classify("PPSA01547", "01.003.001", 0x1423);
    KbmV31Decision dc = kbm_v31_decide(&compat, 1, &all);
    CHECK(dc.write_allowed == 0 && dc.collect_only == 1);
    KbmV31Classification unk =
        kbm_v31_classify("PPSA29660", "01.003.001", 0x1423);
    CHECK(kbm_v31_decide(&unk, 1, &all).write_allowed == 0);
    /* Known but incomplete key (production today): collect only. */
    CHECK(kbm_v31_decide(&k, 0, &all).write_allowed == 0);
    /* Known + complete + all evidence: active; renderer off: armed. */
    KbmV31Decision da = kbm_v31_decide(&k, 1, &all);
    CHECK(da.write_allowed == 1 && !strcmp(da.state, "active"));
    KbmV31GateInput nor = all; nor.renderer_ready = 0;
    KbmV31Decision dr = kbm_v31_decide(&k, 1, &nor);
    CHECK(dr.write_allowed == 0 && !strcmp(dr.state, "armed"));
    KbmV31GateInput off = all; off.toggle_on = 0;
    CHECK(!strcmp(kbm_v31_decide(&k, 1, &off).state, "off"));
    KbmV31GateInput nosig = all; nosig.prompt_signal_ok = -1;
    CHECK(kbm_v31_decide(&k, 1, &nosig).write_allowed == 0);

    /* Candidate selection: hook proven-only, collect family/ambiguous. */
    KbmV31Candidate cands[] = { { 10, "PPSA01547" }, { 11, "PPSA99999" } };
    CHECK(kbm_v31_select_candidate(cands, 2, 0) == -1);
    CHECK(kbm_v31_select_candidate(cands, 2, 1) == 10);
    KbmV31Candidate amb[] = { { 10, "PPSA38500" }, { 12, "PPSA29660" } };
    CHECK(kbm_v31_select_candidate(amb, 2, 0) == 10);
    CHECK(kbm_v31_select_candidate(amb, 2, 1) == -1);
    CHECK(kbm_v31_is_family_title("PPSA29660"));
    CHECK(!kbm_v31_is_family_title("ppsa38500"));

    printf("PASS test_v31 (%d checks, actions=%zu contexts=%zu "
           "thin=%zu ambiguous=%zu)\n",
           checks, cov.total_actions, cov.contexts_present,
           cov.thin_contexts, cov.ambiguous_prompts);
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v39.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

int main(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    KbmProfile *g = kbm_config_profile(&c, "gta6");
    CHECK(g);
    size_t n = 0;
    const KbmV24Action *acts = kbm_v24_actions(&n);
    CHECK(n == 161);

    /* Every inventory action classified exactly once, with a class
     * and reason that agree; planned/ambiguous name a real catalogue
     * prompt, no-prompt/missing name none. */
    size_t planned = 0, amb = 0, nop = 0, miss = 0;
    for (size_t i = 0; i < n; ++i) {
        KbmV39Entry e;
        CHECK(kbm_v39_classify(i, &e) == 0);
        CHECK(e.action == &acts[i]);
        CHECK(e.cls >= KBM_V39_PLANNED && e.cls <= KBM_V39_MISSING);
        CHECK(kbm_v39_class_name(e.cls)[0]);
        CHECK(kbm_v39_reason_name(e.reason)[0]);
        CHECK(kbm_v39_reason_pt(e.reason)[0]);
        /* Deterministic: classifying again gives the same answer. */
        KbmV39Entry e2;
        CHECK(kbm_v39_classify(i, &e2) == 0);
        CHECK(e2.cls == e.cls && e2.reason == e.reason);
        CHECK(!strcmp(e2.prompt_id, e.prompt_id));
        if (e.cls == KBM_V39_PLANNED) {
            ++planned;
            CHECK(e.reason == KBM_V39_R_NONE);
            CHECK(e.prompt_id[0] && e.profile_action[0]);
        } else if (e.cls == KBM_V39_AMBIGUOUS) {
            ++amb;
            CHECK(e.reason == KBM_V39_R_AMBIGUOUS_BUTTON ||
                  e.reason == KBM_V39_R_NO_EXF_SIGNAL);
            CHECK(e.prompt_id[0] && e.profile_action[0]);
        } else if (e.cls == KBM_V39_NO_PROMPT) {
            ++nop;
            CHECK(e.reason == KBM_V39_R_ANALOG_STICK ||
                  e.reason == KBM_V39_R_ANALOG_AXIS ||
                  e.reason == KBM_V39_R_WHEEL_MACRO ||
                  e.reason == KBM_V39_R_OUTSIDE_GAME);
            CHECK(!e.prompt_id[0]);
        } else {
            ++miss;
            CHECK(e.reason == KBM_V39_R_NO_PROFILE_ACTION ||
                  e.reason == KBM_V39_R_INVENTORY_PROFILE_CONFLICT);
            CHECK(!e.prompt_id[0]);
        }
        /* The named prompt really exists in the named catalogue and
         * is for the named profile action. */
        if (e.prompt_id[0]) {
            if (!strcmp(e.catalog, "v35")) {
                const KbmV35PromptDef *d =
                    kbm_v35_prompt_by_id(e.prompt_id);
                CHECK(d && !strcmp(d->action, e.profile_action));
                CHECK((e.reason == KBM_V39_R_NO_EXF_SIGNAL) ==
                      (d->needs_exf_signal != 0));
            } else if (!strcmp(e.catalog, "v38")) {
                const KbmV38PromptDef *d =
                    kbm_v38_prompt_by_id(e.prompt_id);
                CHECK(d && !strcmp(d->def.action, e.profile_action));
                CHECK((e.reason == KBM_V39_R_AMBIGUOUS_BUTTON) ==
                      !strcmp(d->ambiguity, "button"));
            } else {
                CHECK(!strcmp(e.catalog, "v39"));
                const KbmV38PromptDef *d =
                    kbm_v39_prompt_by_id(e.prompt_id);
                CHECK(d && !strcmp(d->def.action, e.profile_action));
                CHECK((e.reason == KBM_V39_R_AMBIGUOUS_BUTTON) ==
                      !strcmp(d->ambiguity, "button"));
            }
        }
    }
    CHECK(planned == 64 && amb == 26 && nop == 56 && miss == 15);
    CHECK(planned + amb + nop + miss == n);

    /* Summary agrees with the per-action audit and the catalogues:
     * 82 v35+v38 prompts + 10 supplement = 92, 69 live-planned. */
    KbmV35Input in = {1, 0, -1, KBM_LAYER_FOOT, 0};
    KbmV39Summary s = kbm_v39_summary(KBM_LAYOUT_US, g, &in);
    CHECK(s.total_actions == 161 && s.classified == 146);
    CHECK(s.planned == planned && s.ambiguous == amb);
    CHECK(s.ambiguous_button == 16 && s.ambiguous_exf == 10);
    CHECK(s.no_prompt == nop && s.missing == miss);
    CHECK(s.no_prompt_stick == 19 && s.no_prompt_axis == 17);
    CHECK(s.no_prompt_macro == 12 && s.no_prompt_outside == 8);
    CHECK(s.supplement_total == 10 && s.supplement_planned == 8);
    CHECK(s.supplement_ambiguous == 2);
    CHECK(s.coverage_total == 92 && s.coverage_planned == 69);
    CHECK(s.catalog_unanchored == 26);
    size_t n35 = 0, n38 = 0, n39 = 0;
    (void)kbm_v35_prompts(&n35);
    (void)kbm_v38_prompts(&n38);
    const KbmV38PromptDef *supp = kbm_v39_prompts(&n39);
    CHECK(n35 == 30 && n38 == 52 && n39 == 10);
    CHECK(s.coverage_total == n35 + n38 + n39);
    KbmV38Summary s38 = kbm_v38_summary(KBM_LAYOUT_US, g, &in);
    CHECK(s.coverage_planned ==
          s38.coverage_planned + s.supplement_planned);

    /* Supplement: unique ids, no overlap with v35/v38, every action
     * exists in the profile with a real key, labels fit, ambiguous
     * map nav refuses even with a proven renderer. */
    for (size_t i = 0; i < n39; ++i) {
        CHECK(!kbm_v35_prompt_by_id(supp[i].def.id));
        CHECK(!kbm_v38_prompt_by_id(supp[i].def.id));
        CHECK(supp[i].hold_ms == 0); /* never invented */
        for (size_t j = i + 1; j < n39; ++j)
            CHECK(strcmp(supp[i].def.id, supp[j].def.id));
        KbmV38Resolution r;
        CHECK(kbm_v39_resolve(KBM_LAYOUT_US, g, &supp[i], &in, &r) == 0);
        CHECK(r.res.resolved_key[0] && r.plan.plan.display_label[0]);
        CHECK(r.plan.plan.label_fits && !r.draw_allowed);
        if (!strcmp(supp[i].ambiguity, "button")) {
            CHECK(!r.plan_allowed && !strcmp(r.reason, "ambiguous_button"));
            CHECK(!r.res.would_show_key[0]);
        } else {
            CHECK(r.plan_allowed && !strcmp(r.reason, "ok"));
        }
    }
    KbmV35Input ready = {1, 0, 1, KBM_LAYER_FOOT, 1};
    KbmV38Resolution r;
    CHECK(kbm_v39_resolve_id(KBM_LAYOUT_US, g, "dpad_up_map_nav",
                             &ready, &r) == 0);
    CHECK(!r.plan_allowed && !r.draw_allowed);
    CHECK(kbm_v39_resolve_id(KBM_LAYOUT_US, g, "r1_fire_vehicle",
                             &ready, &r) == 0);
    CHECK(r.plan_allowed && r.draw_allowed);
    CHECK(!strcmp(r.plan.plan.display_label, "LMB"));
    CHECK(kbm_v39_resolve_id(KBM_LAYOUT_US, g, "square_air_yaw_left",
                             &in, &r) == 0);
    CHECK(!strcmp(r.plan.plan.display_label, "A"));

    /* Structural classification does not move with toggle/kill/
     * layout; only the live plan counts do. */
    const KbmV35Input variants[] = {
        {0, 0, -1, KBM_LAYER_FOOT, 0},  /* toggle OFF */
        {1, 1, -1, KBM_LAYER_FOOT, 0},  /* kill switch */
        {1, 0, 1, KBM_LAYER_MAP, 0},    /* E x F proven, map layer */
    };
    const int layouts[] = {KBM_LAYOUT_US, KBM_LAYOUT_ABNT2,
        KBM_LAYOUT_AZERTY, KBM_LAYOUT_QWERTZ, KBM_LAYOUT_JIS,
        KBM_LAYOUT_ISO};
    for (size_t v = 0; v < sizeof(variants) / sizeof(variants[0]); ++v) {
        KbmV39Summary vs =
            kbm_v39_summary(KBM_LAYOUT_US, g, &variants[v]);
        CHECK(vs.planned == 64 && vs.ambiguous == 26);
        CHECK(vs.no_prompt == 56 && vs.missing == 15);
        CHECK(vs.classified == 146 && vs.coverage_total == 92);
    }
    KbmV35Input off = {0, 0, -1, KBM_LAYER_FOOT, 0};
    KbmV39Summary so = kbm_v39_summary(KBM_LAYOUT_US, g, &off);
    CHECK(so.supplement_planned == 0 && so.coverage_planned == 0);
    for (size_t li = 0; li < sizeof(layouts) / sizeof(layouts[0]); ++li) {
        KbmV39Summary ls = kbm_v39_summary(layouts[li], g, &in);
        CHECK(ls.planned == 64 && ls.missing == 15);
        CHECK(ls.supplement_planned == 8 && ls.coverage_planned == 69);
        for (size_t i = 0; i < n39; ++i) {
            CHECK(kbm_v39_resolve(layouts[li], g, &supp[i], &in, &r) == 0);
            CHECK(r.plan.plan.label_fits);
        }
    }

    /* Named gaps stay gaps with their reason (never invented). */
    int saw_conflict = 0, saw_dodge = 0;
    for (size_t i = 0; i < n; ++i) {
        KbmV39Entry e;
        CHECK(kbm_v39_classify(i, &e) == 0);
        if (!strcmp(e.action->action_id, "pedal_hard")) {
            saw_conflict = 1;
            CHECK(e.cls == KBM_V39_MISSING);
            CHECK(e.reason == KBM_V39_R_INVENTORY_PROFILE_CONFLICT);
        }
        if (!strcmp(e.action->action_id, "dodge")) {
            saw_dodge = 1;
            CHECK(e.cls == KBM_V39_MISSING);
        }
        /* Triangle actions are ambiguous without E x F, never planned. */
        if (!strcmp(e.action->ps_prompt, "triangle"))
            CHECK(e.cls == KBM_V39_AMBIGUOUS &&
                  e.reason == KBM_V39_R_NO_EXF_SIGNAL);
        /* Analog/macro/outside rows are never planned or missing. */
        if (!e.action->native_candidate)
            CHECK(e.cls == KBM_V39_NO_PROMPT &&
                  e.reason == KBM_V39_R_OUTSIDE_GAME);
    }
    CHECK(saw_conflict && saw_dodge);

    /* Bad args fail closed. */
    KbmV39Entry e;
    CHECK(kbm_v39_classify(n, &e) == -1 && e.cls == KBM_V39_MISSING);
    CHECK(kbm_v39_classify(0, NULL) == -1);
    CHECK(kbm_v39_resolve_id(KBM_LAYOUT_US, g, "nope", &in, &r) == -1);
    CHECK(!strcmp(r.reason, "action_missing"));
    CHECK(!kbm_v39_prompt_by_id(NULL));

    printf("test_v39: %d checks PASS (acoes 146/161 classificadas, "
           "faltando=15, cobertura=%zu/%zu)\n",
           checks, s.coverage_planned, s.coverage_total);
    return 0;
}

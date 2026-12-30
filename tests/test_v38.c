/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v38.h"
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
    const KbmV38PromptDef *defs = kbm_v38_prompts(&n);
    CHECK(n == 52);
    /* Unique ids, no overlap with the v35 catalog, valid fields. */
    for (size_t i = 0; i < n; ++i) {
        CHECK(defs[i].def.id && defs[i].def.action);
        CHECK(!kbm_v35_prompt_by_id(defs[i].def.id));
        CHECK(!strcmp(defs[i].gesture, "tap") ||
              !strcmp(defs[i].gesture, "hold") ||
              !strcmp(defs[i].gesture, "combo") ||
              !strcmp(defs[i].gesture, "hold_combo"));
        CHECK(!strcmp(defs[i].ambiguity, "none") ||
              !strcmp(defs[i].ambiguity, "gesture") ||
              !strcmp(defs[i].ambiguity, "button"));
        CHECK(defs[i].hold_ms == 0 || defs[i].hold_ms == 350);
        for (size_t j = i + 1; j < n; ++j)
            CHECK(strcmp(defs[i].def.id, defs[j].def.id));
    }
    CHECK(kbm_v38_prompt_by_id("hold_l1r1_inventory"));
    CHECK(!kbm_v38_prompt_by_id("nope"));
    CHECK(!kbm_v38_prompt_by_id(NULL));

    /* Factory, toggle ON, no E x F signal: 35 planned, 17 ambiguous
     * refused, every label fits; coverage 61/82 with v35-v37. */
    KbmV35Input in = {1, 0, -1, KBM_LAYER_FOOT, 0};
    KbmV38Summary s = kbm_v38_summary(KBM_LAYOUT_US, g, &in);
    CHECK(s.total == 52 && s.planned == 35);
    CHECK(s.hold == 15 && s.combo == 6 && s.hold_combo == 1);
    CHECK(s.gesture_distinguished == 8 && s.ambiguous_refused == 17);
    CHECK(s.labels_fit == 52 && s.labels_total == 52);
    CHECK(s.coverage_total == 82 && s.coverage_planned == 61);
    /* Same planned count in every layout; labels always fit. */
    const int layouts[] = {KBM_LAYOUT_US, KBM_LAYOUT_ABNT2,
        KBM_LAYOUT_AZERTY, KBM_LAYOUT_QWERTZ, KBM_LAYOUT_JIS,
        KBM_LAYOUT_ISO};
    for (size_t li = 0; li < sizeof(layouts) / sizeof(layouts[0]); ++li) {
        KbmV38Summary ls = kbm_v38_summary(layouts[li], g, &in);
        CHECK(ls.planned == 35 && ls.labels_fit == ls.labels_total);
        CHECK(ls.coverage_planned == 61);
    }
    /* Every catalogued action exists in the profile with a real key:
     * no invented prompt, no missing action. */
    for (size_t i = 0; i < n; ++i) {
        KbmV38Resolution r;
        CHECK(kbm_v38_resolve(KBM_LAYOUT_US, g, &defs[i], &in, &r) == 0);
        CHECK(r.res.resolved_key[0] && r.plan.plan.display_label[0]);
        CHECK(r.plan.plan.label_fits && !r.draw_allowed);
        if (!strcmp(defs[i].ambiguity, "button")) {
            CHECK(!r.plan_allowed && !r.res.show_allowed);
            CHECK(!strcmp(r.reason, "ambiguous_button"));
            CHECK(!r.res.would_show_key[0]); /* keep, never guess */
        } else {
            CHECK(r.plan_allowed && r.res.show_allowed);
            CHECK(!strcmp(r.reason, "ok"));
            CHECK(!strcmp(r.res.would_show_key, r.res.resolved_key));
        }
        CHECK(!strcmp(r.plan.plan.gesture, defs[i].gesture));
    }

    /* Combo/hold semantics a renderer needs. */
    KbmV38Resolution r;
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "l3r3_focus", &in,
                             &r) == 0);
    CHECK(r.plan_allowed && !strcmp(r.plan.plan.gesture, "combo"));
    CHECK(!strcmp(r.plan.plan.display_label, "Caps"));
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "hold_l1r1_inventory",
                             &in, &r) == 0);
    CHECK(!strcmp(r.plan.plan.gesture, "hold_combo"));
    CHECK(!strcmp(r.plan.plan.display_label, "I"));
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g,
                             "hold_dpad_right_partner", &in, &r) == 0);
    CHECK(r.def->hold_ms == 350);
    CHECK(!strcmp(r.def->ambiguity, "gesture")); /* hold vs tap */
    CHECK(r.plan_allowed && !strcmp(r.plan.plan.display_label, "G"));
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "l3_horn_vehicle",
                             &in, &r) == 0);
    CHECK(!strcmp(r.plan.plan.display_label, "E"));
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "l3_map_return", &in,
                             &r) == 0);
    CHECK(!strcmp(r.plan.plan.display_label, "Home"));

    /* Ambiguous stays refused even with a proven renderer; planned
     * would draw only then (renderer_ready is 0 in the real build). */
    KbmV35Input ready = {1, 0, 1, KBM_LAYER_FOOT, 1};
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "square_melee", &ready,
                             &r) == 0);
    CHECK(!r.plan_allowed && !r.draw_allowed);
    CHECK(!strcmp(r.res.resolved_key, "V")); /* truth still reported */
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "l3r3_focus", &ready,
                             &r) == 0);
    CHECK(r.plan_allowed && r.draw_allowed);

    /* Toggle OFF / kill switch win over ambiguity and planning. */
    KbmV35Input off = {0, 0, -1, KBM_LAYER_FOOT, 0};
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "square_melee", &off,
                             &r) == 0);
    CHECK(!strcmp(r.reason, "toggle_off"));
    KbmV38Summary so = kbm_v38_summary(KBM_LAYOUT_US, g, &off);
    CHECK(so.planned == 0 && so.ambiguous_refused == 0);
    KbmV35Input kill = {1, 1, -1, KBM_LAYER_FOOT, 0};
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "l3r3_focus", &kill,
                             &r) == 0);
    CHECK(!strcmp(r.reason, "kill_switch") && !r.plan_allowed);

    /* Layout legend reaches extended prompts: ABNT2 radio-off
     * position SLASH is printed ';' (still ambiguous-refused). */
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_ABNT2, g,
                             "hold_dpad_left_radio_off_vehicle", &in,
                             &r) == 0);
    CHECK(!strcmp(r.plan.plan.display_label, ";") && r.plan.relabeled);
    CHECK(!r.plan_allowed);
    /* Remap partner to the SEMICOLON position: ABNT2 cap shows Ç
     * and the hold plan follows the binding, not factory G. */
    for (int i = 0; i < g->n; ++i)
        if (!strcmp(g->a[i].id, "partner") &&
            g->a[i].layer == KBM_LAYER_FOOT)
            g->a[i].key[0] = (uint8_t)kbm_key_from_name("SEMICOLON");
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_ABNT2, g,
                             "hold_dpad_right_partner", &in, &r) == 0);
    CHECK(r.plan_allowed && !strcmp(r.plan.plan.display_label, "Ç"));
    CHECK(!strcmp(r.res.source, "binding"));

    /* Bad args fail closed. */
    CHECK(kbm_v38_resolve_id(KBM_LAYOUT_US, g, "nope", &in, &r) == -1);
    CHECK(!strcmp(r.reason, "action_missing"));
    CHECK(kbm_v38_resolve(KBM_LAYOUT_US, g, NULL, &in, &r) == -1);
    CHECK(kbm_v38_resolve(KBM_LAYOUT_US, g, &defs[0], &in, NULL) == -1);

    printf("test_v38: %d checks PASS (planned=%zu coverage=%zu/%zu)\n",
           checks, s.planned, s.coverage_planned, s.coverage_total);
    return 0;
}

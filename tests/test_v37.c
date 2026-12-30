/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v37.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static int lab(int layout, const char *key, const char *want) {
    char label[32];
    return kbm_v37_layout_label(layout, key, label, sizeof label) !=
               KBM_V36_KIND_NONE &&
           !strcmp(label, want);
}

int main(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    KbmProfile *g = kbm_config_profile(&c, "gta6");
    CHECK(g);
    CHECK(c.keyboard_layout == KBM_LAYOUT_US); /* default = v36 */
    CHECK(!strcmp(kbm_layout_code(KBM_LAYOUT_ABNT2), "abnt2"));
    CHECK(kbm_layout_from_code("azerty") == KBM_LAYOUT_AZERTY);
    CHECK(kbm_layout_from_code("nope") == KBM_LAYOUT_US);
    CHECK(kbm_layout_from_code(NULL) == KBM_LAYOUT_US);

    /* Printed legends per layout (positional binding unchanged). */
    CHECK(lab(KBM_LAYOUT_ABNT2, "SEMICOLON", "Ç"));
    CHECK(lab(KBM_LAYOUT_ABNT2, "QUOTE", "~"));
    CHECK(lab(KBM_LAYOUT_ABNT2, "SLASH", ";"));
    CHECK(lab(KBM_LAYOUT_ABNT2, "RALT", "AltGr"));
    CHECK(lab(KBM_LAYOUT_ABNT2, "E", "E")); /* cluster untouched */
    CHECK(lab(KBM_LAYOUT_AZERTY, "Q", "A"));
    CHECK(lab(KBM_LAYOUT_AZERTY, "W", "Z"));
    CHECK(lab(KBM_LAYOUT_AZERTY, "A", "Q"));
    CHECK(lab(KBM_LAYOUT_AZERTY, "SEMICOLON", "M"));
    CHECK(lab(KBM_LAYOUT_AZERTY, "2", "é"));
    CHECK(lab(KBM_LAYOUT_QWERTZ, "Y", "Z"));
    CHECK(lab(KBM_LAYOUT_QWERTZ, "Z", "Y"));
    CHECK(lab(KBM_LAYOUT_QWERTZ, "SEMICOLON", "Ö"));
    CHECK(lab(KBM_LAYOUT_JIS, "LBRACKET", "@"));
    CHECK(lab(KBM_LAYOUT_JIS, "QUOTE", ":"));
    CHECK(lab(KBM_LAYOUT_ISO, "BACKSLASH", "#"));
    CHECK(lab(KBM_LAYOUT_US, "SEMICOLON", ";"));
    CHECK(lab(KBM_LAYOUT_ABNT2, "CTRL+SEMICOLON", "Ctrl+Ç"));
    CHECK(lab(KBM_LAYOUT_AZERTY, "MOUSE4", "Mouse 4")); /* mouse same */
    CHECK(kbm_v37_is_relabeled(KBM_LAYOUT_ABNT2, "SEMICOLON"));
    CHECK(!kbm_v37_is_relabeled(KBM_LAYOUT_ABNT2, "E"));
    CHECK(!kbm_v37_is_relabeled(KBM_LAYOUT_US, "SEMICOLON"));
    CHECK(!kbm_v37_is_relabeled(KBM_LAYOUT_ABNT2, "NOPE"));

    /* Exhaustive: every named code has a fitting legend in every
     * layout; no layout makes a keycap unreadable. */
    const int layouts[] = {KBM_LAYOUT_US, KBM_LAYOUT_ABNT2,
        KBM_LAYOUT_AZERTY, KBM_LAYOUT_QWERTZ, KBM_LAYOUT_JIS,
        KBM_LAYOUT_ISO};
    for (size_t li = 0; li < sizeof(layouts) / sizeof(layouts[0]); ++li)
        for (int code = 1; code <= 0xFB; ++code) {
            const char *name = kbm_key_name((uint8_t)code);
            if (!name) continue;
            char label[32];
            CHECK(kbm_v37_layout_label(layouts[li], name, label,
                                       sizeof label) !=
                  KBM_V36_KIND_NONE && label[0]);
            CHECK(kbm_v36_font_permille(kbm_v36_width_units(label)) >=
                  450);
        }

    /* Plan: gates inherited, legend follows layout. */
    KbmV35Input in = {1, 0, 1, KBM_LAYER_FOOT, 0};
    KbmV35Resolution r;
    KbmV37Plan plan;
    CHECK(kbm_v35_resolve_id(g, "triangle_vehicle", &in, &r) == 0);
    CHECK(kbm_v37_plan(KBM_LAYOUT_ABNT2, &r, &plan) == 0);
    CHECK(plan.plan.plan_allowed && !plan.plan.draw_allowed);
    CHECK(!strcmp(plan.plan.display_label, "F") && !plan.relabeled);
    /* No E x F signal: triangle still refuses in every layout. */
    KbmV35Input nosig = {1, 0, -1, KBM_LAYER_FOOT, 0};
    CHECK(kbm_v35_resolve_id(g, "triangle_vehicle", &nosig, &r) == 0);
    CHECK(kbm_v37_plan(KBM_LAYOUT_ABNT2, &r, &plan) == 0);
    CHECK(!plan.plan.plan_allowed &&
          !strcmp(plan.plan.reason, "no_exf_signal"));
    /* Toggle OFF wins. */
    KbmV35Input off = {0, 0, 1, KBM_LAYER_FOOT, 0};
    CHECK(kbm_v35_resolve_id(g, "cross_jump", &off, &r) == 0);
    CHECK(kbm_v37_plan(KBM_LAYOUT_AZERTY, &r, &plan) == 0);
    CHECK(!plan.plan.plan_allowed);

    /* Summary: US relabels nothing; ABNT2 relabels only differing
     * legends and keeps the same planned count as v36. */
    KbmV37Summary us = kbm_v37_summary(KBM_LAYOUT_US, g, &in);
    KbmV37Summary ab = kbm_v37_summary(KBM_LAYOUT_ABNT2, g, &in);
    KbmV36Summary s36 = kbm_v36_summary(g, &in);
    CHECK(us.total == 30 && us.relabeled == 0);
    CHECK(us.planned == s36.planned && ab.planned == s36.planned);
    CHECK(ab.labels_fit == ab.labels_total);
    /* Remap interact to SEMICOLON position: ABNT2 legend must show. */
    for (int i = 0; i < g->n; ++i)
        if (!strcmp(g->a[i].id, "interact") &&
            g->a[i].layer == KBM_LAYER_FOOT)
            g->a[i].key[0] = (uint8_t)kbm_key_from_name("SEMICOLON");
    KbmV37Summary abc = kbm_v37_summary(KBM_LAYOUT_ABNT2, g, &in);
    CHECK(abc.relabeled > 0 && abc.labels_fit == abc.labels_total);
    printf("test_v37: %d checks PASS (abnt2 remap relabeled=%zu)\n",
           checks, abc.relabeled);
    return 0;
}

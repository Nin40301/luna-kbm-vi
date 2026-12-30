/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v36.h"
#include "../src/kbm_v34.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static int plan_of(KbmProfile *g, const char *id, KbmV35Input in,
                   KbmV36Plan *plan, KbmV35Resolution *r) {
    if (kbm_v35_resolve_id(g, id, &in, r) != 0) return -1;
    return kbm_v36_plan(r, plan);
}

int main(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    KbmProfile *g = kbm_config_profile(&c, "gta6");
    CHECK(g && g->n >= 170);
    KbmV35Input in = {1, 0, 1, KBM_LAYER_FOOT, 0};
    KbmV35Resolution r;
    KbmV36Plan plan;
    char label[32];

    /* Exhaustive: every named bindable code has a human keycap that
     * fits at a readable font. No internal enum name leaks. */
    int named = 0;
    for (int code = 1; code <= 0xFB; ++code) {
        const char *name = kbm_key_name((uint8_t)code);
        if (!name) continue;
        ++named;
        KbmV36Kind kind = kbm_v36_keycap_label(name, label, sizeof label);
        CHECK(kind != KBM_V36_KIND_NONE && label[0]);
        CHECK(strcmp(label, name) != 0 || strlen(name) <= 3);
        int w = kbm_v36_width_units(label);
        CHECK(w >= 1000 && kbm_v36_font_permille(w) >= 600);
        /* Chord form of the same key also fits. */
        char chord[40];
        snprintf(chord, sizeof chord, "SHIFT+%s", name);
        CHECK(kbm_v36_keycap_label(chord, label, sizeof label) ==
              KBM_V36_KIND_CHORD);
        /* Chord either fits readably or refuses cleanly (<450). */
        CHECK(kbm_v36_font_permille(kbm_v36_width_units(label)) > 0);
    }
    CHECK(named >= 120);

    /* Human labels, kinds and gestures. */
    CHECK(kbm_v36_keycap_label("SPACE", label, sizeof label) ==
          KBM_V36_KIND_KEYBOARD && !strcmp(label, "Espaço"));
    CHECK(kbm_v36_keycap_label("MOUSE4", label, sizeof label) ==
          KBM_V36_KIND_MOUSE && !strcmp(label, "Mouse 4"));
    CHECK(kbm_v36_keycap_label("WHEEL_UP", label, sizeof label) ==
          KBM_V36_KIND_WHEEL && !strcmp(label, "Roda cima"));
    CHECK(kbm_v36_keycap_label("CTRL+SEMICOLON", label, sizeof label) ==
          KBM_V36_KIND_CHORD && !strcmp(label, "Ctrl+;"));
    CHECK(kbm_v36_keycap_label("NOPE", label, sizeof label) ==
          KBM_V36_KIND_NONE && !label[0]);
    CHECK(kbm_v36_keycap_label("", label, sizeof label) ==
          KBM_V36_KIND_NONE);
    CHECK(!strcmp(kbm_v36_gesture("l1_holster"), "hold"));
    CHECK(!strcmp(kbm_v36_gesture("touchpad_map"), "hold"));
    CHECK(!strcmp(kbm_v36_gesture("triangle_vehicle"), "tap"));
    /* Sizing is deterministic and refuses unreadable shrink. */
    CHECK(kbm_v36_width_units("E") == 1200);
    CHECK(kbm_v36_width_units("Espaço") > kbm_v36_width_units("E"));
    CHECK(kbm_v36_font_permille(1000) == 1000);
    CHECK(kbm_v36_font_permille(9999) < 450); /* unreadable: plan refuses */

    /* Factory plans: all 30 planned, hold ring on wheel/map. */
    CHECK(plan_of(g, "triangle_vehicle", in, &plan, &r) == 0);
    CHECK(plan.plan_allowed && !plan.draw_allowed);
    CHECK(!strcmp(plan.display_label, "F"));
    CHECK(!strcmp(plan.kind, "keyboard") && !strcmp(plan.gesture, "tap"));
    CHECK(plan_of(g, "cross_jump", in, &plan, &r) == 0);
    CHECK(!strcmp(plan.display_label, "Espaço") && plan.label_fits);
    CHECK(plan_of(g, "l1_holster", in, &plan, &r) == 0);
    CHECK(!strcmp(plan.gesture, "hold") && plan.plan_allowed);
    CHECK(plan_of(g, "touchpad_map", in, &plan, &r) == 0);
    CHECK(!strcmp(plan.gesture, "hold"));
    KbmV36Summary s = kbm_v36_summary(g, &in);
    CHECK(s.total == 30 && s.planned == 30);
    CHECK(s.labels_total == 30 && s.labels_fit == 30);
    CHECK(s.hold == 8 && s.max_width_units >= 1000);

    /* Gate inheritance: no E x F signal / toggle OFF refuse the plan
     * with the v35 reason, label still reported truthfully. */
    in.prompt_signal_ok = -1;
    CHECK(plan_of(g, "triangle_vehicle", in, &plan, &r) == 0);
    CHECK(!plan.plan_allowed && !strcmp(plan.reason, "no_exf_signal"));
    CHECK(!strcmp(plan.display_label, "F"));
    in.prompt_signal_ok = 1;
    in.toggle_on = 0;
    CHECK(plan_of(g, "cross_jump", in, &plan, &r) == 0);
    CHECK(!plan.plan_allowed && !strcmp(plan.reason, "toggle_off"));
    in.toggle_on = 1;

    /* Mouse preset: alternate mouse caps are planned as mouse kind. */
    KbmV34Result vr;
    CHECK(kbm_v34_apply_preset(g, "mouse", -1, &vr) == 0);
    CHECK(plan_of(g, "triangle_interact", in, &plan, &r) == 0);
    CHECK(plan.plan_allowed);
    CHECK(!strcmp(plan.alt_label, "Mouse 4") ||
          !strcmp(plan.display_label, "Mouse 4"));
    s = kbm_v36_summary(g, &in);
    CHECK(s.planned == 30 && s.labels_fit == 30);
    CHECK(kbm_v34_apply_preset(g, "pc", -1, &vr) == 0);

    /* Left preset plans follow the remap, not factory. */
    CHECK(kbm_v34_apply_preset(g, "left", -1, &vr) == 0);
    CHECK(plan_of(g, "triangle_vehicle", in, &plan, &r) == 0);
    CHECK(!strcmp(plan.display_label, "P") && plan.plan_allowed);
    CHECK(kbm_v34_apply_preset(g, "pc", -1, &vr) == 0);

    printf("PASS: v36 keycap plan (%d checks, %d named codes, "
           "30 prompts, hold/mouse/wheel/chord, gate inherited)\n",
           checks, named);
    return 0;
}

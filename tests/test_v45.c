/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v45 tests: layout mnemonics by printed letter.
 * Movement/cluster stays positional in both modes; mnemonic actions
 * follow the printed letter only in opt-in letter mode; a colliding
 * move is refused, never a silent steal; stored bindings untouched. */
#include "../src/kbm_v45.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static uint8_t code(const char *name) {
    int c = kbm_key_from_name(name);
    return c > 0 ? (uint8_t)c : 0;
}
static KbmAction *act(KbmProfile *p, const char *id) {
    for (int i = 0; i < p->n; ++i)
        if (!strcmp(p->a[i].id, id)) return &p->a[i];
    return NULL;
}

int main(void) {
    /* letter -> position that prints it, per layout */
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_US, 'M') == code("M"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_ABNT2, 'M') == code("M"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_ISO, 'Y') == code("Y"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_JIS, 'Z') == code("Z"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 'M') == code("SEMICOLON"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 'A') == code("Q"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 'Q') == code("A"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 'W') == code("Z"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 'Z') == code("W"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 'E') == code("E"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_QWERTZ, 'Y') == code("Z"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_QWERTZ, 'Z') == code("Y"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_QWERTZ, 'M') == code("M"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 'm') == code("SEMICOLON"));
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, '1') == 0);
    CHECK(kbm_v45_letter_position(KBM_LAYOUT_AZERTY, 0) == 0);
    /* every letter resolves in every layout, injectively */
    const int layouts[] = {KBM_LAYOUT_US, KBM_LAYOUT_ABNT2,
        KBM_LAYOUT_AZERTY, KBM_LAYOUT_QWERTZ, KBM_LAYOUT_JIS,
        KBM_LAYOUT_ISO};
    for (size_t li = 0; li < sizeof(layouts) / sizeof(layouts[0]); ++li) {
        uint8_t seen[256] = {0};
        for (char L = 'A'; L <= 'Z'; ++L) {
            uint8_t pos = kbm_v45_letter_position(layouts[li], L);
            CHECK(pos != 0 && !seen[pos]);
            seen[pos] = 1;
        }
    }

    /* printed movement cluster */
    char cluster[8];
    CHECK(!strcmp(kbm_v45_movement_cluster(KBM_LAYOUT_US, cluster,
                                           sizeof cluster), "WASD"));
    CHECK(!strcmp(kbm_v45_movement_cluster(KBM_LAYOUT_ABNT2, cluster,
                                           sizeof cluster), "WASD"));
    CHECK(!strcmp(kbm_v45_movement_cluster(KBM_LAYOUT_AZERTY, cluster,
                                           sizeof cluster), "ZQSD"));
    CHECK(!strcmp(kbm_v45_movement_cluster(KBM_LAYOUT_QWERTZ, cluster,
                                           sizeof cluster), "WASD"));

    /* mnemonic classification: letter meanings in, cluster out */
    CHECK(kbm_v45_is_mnemonic_action("map"));
    CHECK(kbm_v45_is_mnemonic_action("objective"));
    CHECK(kbm_v45_is_mnemonic_action("suboptions"));
    CHECK(kbm_v45_is_mnemonic_action("mod_menu"));
    CHECK(!kbm_v45_is_mnemonic_action("cover"));
    CHECK(!kbm_v45_is_mnemonic_action("move_up"));
    CHECK(!kbm_v45_is_mnemonic_action("veh_accel"));
    CHECK(!kbm_v45_is_mnemonic_action(NULL));
    CHECK(!kbm_v45_is_mnemonic_action("nope"));

    static KbmConfig c;
    kbm_config_defaults(&c);
    CHECK(c.layout_mnemonics == KBM_MNEMONICS_POSITIONAL); /* v44 default */
    CHECK(!strcmp(kbm_mnemonics_code(0), "positional"));
    CHECK(!strcmp(kbm_mnemonics_code(1), "letter"));
    CHECK(kbm_mnemonics_from_code("letter") == 1);
    CHECK(kbm_mnemonics_from_code("positional") == 0);
    CHECK(kbm_mnemonics_from_code("nope") == 0);
    CHECK(kbm_mnemonics_from_code(NULL) == 0);
    KbmProfile *g = kbm_config_profile(&c, "gta6");
    CHECK(g && act(g, "map") && act(g, "map")->key[0] == code("M"));

    /* positional mode: nothing moves, any layout (= v44 mapping) */
    for (size_t li = 0; li < sizeof(layouts) / sizeof(layouts[0]); ++li) {
        KbmV45Summary s = kbm_v45_summary(layouts[li],
                                          KBM_MNEMONICS_POSITIONAL, g);
        CHECK(s.changed == 0 && s.refused_conflict == 0);
        CHECK(s.mnemonic_bindings > 20 && s.cluster_bindings > 10);
        CHECK(kbm_v45_effective_key(layouts[li],
              KBM_MNEMONICS_POSITIONAL, g, "map", 0) == code("M"));
    }

    /* AZERTY letter mode: map family follows printed M; movement,
     * cover Q and objective Z stay positional (cluster). */
    KbmV45Summary az = kbm_v45_summary(KBM_LAYOUT_AZERTY,
                                       KBM_MNEMONICS_LETTER, g);
    CHECK(az.changed == 4); /* map, map_close, Ctrl+M, Shift+M */
    /* objective Z: printed Z is the movement-forward position on
     * AZERTY, so the move is refused and it stays positional. */
    CHECK(az.refused_conflict == 1);
    CHECK(!strcmp(az.movement_cluster, "ZQSD"));
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "map", 0) == code("SEMICOLON"));
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "map_close", 0) == code("SEMICOLON"));
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "mod_menu", 0) == code("SEMICOLON"));
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "objective", 0) == code("Z")); /* cluster, not printed Z=W */
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "cover", 0) == code("Q"));
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "move_up", 0) == code("W")); /* printed Z, positional */
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "reload", 0) == code("R")); /* identity letter */
    /* dry run never mutates the stored profile */
    CHECK(act(g, "map")->key[0] == code("M"));

    /* QWERTZ letter mode: objective Z and suboptions Y swap to the
     * printed letter; map M is identity there. */
    KbmV45Summary qz = kbm_v45_summary(KBM_LAYOUT_QWERTZ,
                                       KBM_MNEMONICS_LETTER, g);
    CHECK(qz.changed == 2 && qz.refused_conflict == 0);
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_QWERTZ, KBM_MNEMONICS_LETTER,
          g, "objective", 0) == code("Y"));
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_QWERTZ, KBM_MNEMONICS_LETTER,
          g, "suboptions", 0) == code("Z"));
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_QWERTZ, KBM_MNEMONICS_LETTER,
          g, "map", 0) == code("M"));

    /* ABNT2/ISO/JIS/US letter mode: letters are identity, no moves
     * (Miguel's ABNT2 default path is unchanged even if enabled). */
    const int identity[] = {KBM_LAYOUT_US, KBM_LAYOUT_ABNT2,
                            KBM_LAYOUT_ISO, KBM_LAYOUT_JIS};
    for (size_t li = 0; li < sizeof(identity) / sizeof(identity[0]); ++li) {
        KbmV45Summary s = kbm_v45_summary(identity[li],
                                          KBM_MNEMONICS_LETTER, g);
        CHECK(s.changed == 0 && s.refused_conflict == 0);
    }

    /* apply on a copy + real engine mapping: SEMICOLON position now
     * opens the map (TOUCHPAD), M position no longer does, W still
     * moves forward. Stored profile still says M. */
    static KbmProfile copy;
    copy = *g;
    KbmV45Summary ap = kbm_v45_apply_profile(KBM_LAYOUT_AZERTY,
                                             KBM_MNEMONICS_LETTER, &copy);
    CHECK(ap.changed == az.changed);
    CHECK(act(&copy, "map")->key[0] == code("SEMICOLON"));
    CHECK(act(g, "map")->key[0] == code("M"));
    static KbmMapping m;
    kbm_profile_to_mapping(&copy, &m);
    CHECK(m.out[code("SEMICOLON")] & KBM_BTN_TOUCH);
    CHECK(!(m.out[code("M")] & KBM_BTN_TOUCH));
    CHECK(m.out[code("W")] & (uint32_t)(KBM_OUT_LS_UP >> 32) ||
          (m.out[code("W")] & KBM_OUT_LS_UP));
    CHECK(m.chord_ctrl[code("SEMICOLON")] != 0); /* Ctrl+printed-M */
    CHECK(m.chord_ctrl[code("M")] == 0);

    /* conflict refusal: user already bound SEMICOLON (both layer)
     * to something else -> map keeps M, counted, never stolen. */
    static KbmProfile conf;
    conf = *g;
    KbmAction *shoulder = act(&conf, "shoulder");
    CHECK(shoulder);
    shoulder->key[0] = code("SEMICOLON");
    shoulder->layer = KBM_LAYER_BOTH;
    KbmV45Summary cf = kbm_v45_summary(KBM_LAYOUT_AZERTY,
                                       KBM_MNEMONICS_LETTER, &conf);
    CHECK(cf.refused_conflict >= 1);
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          &conf, "map", 0) == code("M"));

    /* unknown action/slot and NULL profile are safe */
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "nope", 0) == 0);
    CHECK(kbm_v45_effective_key(KBM_LAYOUT_AZERTY, KBM_MNEMONICS_LETTER,
          g, "map", 5) == 0);
    KbmV45Summary nulls = kbm_v45_summary(KBM_LAYOUT_AZERTY,
                                          KBM_MNEMONICS_LETTER, NULL);
    CHECK(nulls.changed == 0 && nulls.mnemonic_bindings == 0);

    /* config persistence roundtrip: INI + JSON carry the mode */
    c.keyboard_layout = KBM_LAYOUT_AZERTY;
    c.layout_mnemonics = KBM_MNEMONICS_LETTER;
    static char ini[131072];
    int n = kbm_config_write(&c, ini, sizeof ini);
    CHECK(n > 0 && strstr(ini, "keyboard_layout=azerty"));
    CHECK(strstr(ini, "layout_mnemonics=letter"));
    static KbmConfig c2;
    kbm_config_defaults(&c2);
    CHECK(c2.layout_mnemonics == 0);
    kbm_config_parse(&c2, ini);
    CHECK(c2.keyboard_layout == KBM_LAYOUT_AZERTY);
    CHECK(c2.layout_mnemonics == KBM_MNEMONICS_LETTER);
    static char json[262144];
    CHECK(kbm_config_json(&c, "gta6", json, sizeof json) > 0);
    CHECK(strstr(json, "\"layout_mnemonics\":\"letter\""));
    CHECK(strstr(json, "\"keyboard_layout\":\"azerty\""));

    printf("PASS test_v45 (%d checks) azerty_changed=%zu qwertz_changed=%zu "
           "mnemonic=%zu cluster=%zu\n", checks, az.changed, qz.changed,
           az.mnemonic_bindings, az.cluster_bindings);
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v34.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static KbmAction *act(KbmProfile *p, const char *id) {
    return kbm_profile_action(p, id);
}
static int key_is(KbmProfile *p, const char *id, int slot, const char *name) {
    KbmAction *a = act(p, id);
    int code = kbm_key_from_name(name);
    return a && code >= 0 && a->key[slot] == (uint8_t)code;
}
static int layer_count(KbmProfile *p, int layer) {
    int n = 0;
    for (int i = 0; i < p->n; ++i) if (p->a[i].layer == layer) ++n;
    return n;
}

int main(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    KbmProfile *g = kbm_config_profile(&c, "gta6");
    CHECK(g && g->n >= 170);
    /* Every context the editor must expose exists in the GTA profile. */
    CHECK(layer_count(g, KBM_LAYER_SWIM) >= 10);
    CHECK(layer_count(g, KBM_LAYER_PARACHUTE) >= 10);
    CHECK(layer_count(g, KBM_LAYER_BOAT) >= 10);
    CHECK(layer_count(g, KBM_LAYER_MAP) >= 10);
    KbmV34Result r;
    CHECK(kbm_v34_conflicts(g, &r) == 0);

    /* Compact preset: arrows/numpad no longer required, no conflicts. */
    CHECK(kbm_v34_snapshot(g, "preset") == 1);
    CHECK(kbm_v34_apply_preset(g, "compact", -1, &r) == 0);
    CHECK(r.changed_slots > 0 && r.conflicts == 0);
    CHECK(key_is(g, "phone", 0, "N"));
    CHECK(key_is(g, "dpad_right", 0, "L"));
    CHECK(key_is(g, "map_index", 0, "L"));
    CHECK(key_is(g, "air_pitch_down", 0, "SEMICOLON"));
    CHECK(!strcmp(g->binding_preset, "compact"));
    /* Rollback restores factory phone; second rollback redoes compact. */
    CHECK(kbm_v34_rollback(g) == 0);
    CHECK(key_is(g, "phone", 0, "UP"));
    CHECK(kbm_v34_rollback(g) == 0);
    CHECK(key_is(g, "phone", 0, "N"));

    /* Context-only PC preset restores map without touching foot phone. */
    CHECK(kbm_v34_snapshot(g, "preset") > 0);
    CHECK(kbm_v34_apply_preset(g, "pc", KBM_LAYER_MAP, &r) == 0);
    CHECK(key_is(g, "map_index", 0, "RIGHT"));
    CHECK(key_is(g, "phone", 0, "N"));

    /* Mouse preset: alternates without stealing factory mouse actions. */
    CHECK(kbm_v34_snapshot(g, "preset") > 0);
    CHECK(kbm_v34_apply_preset(g, "mouse", -1, &r) == 0);
    CHECK(key_is(g, "interact", 1, "MOUSE4"));
    CHECK(key_is(g, "vehicle", 1, "MOUSE5"));
    CHECK(key_is(g, "reload", 1, "MOUSE3"));
    CHECK(kbm_v34_conflicts(g, &r) == 0);

    /* Left-hand preset: IJKL movement and right-side actions. */
    CHECK(kbm_v34_snapshot(g, "preset") > 0);
    int left_rc = kbm_v34_apply_preset(g, "left", -1, &r);
    if (left_rc) fprintf(stderr, "left rc=%d conflicts=%d %s %s\n", left_rc, r.conflicts, r.conflict_action, r.conflict_key);
    CHECK(left_rc == 0);
    CHECK(key_is(g, "move_up", 0, "I"));
    CHECK(key_is(g, "move_left", 0, "J"));
    CHECK(key_is(g, "interact", 0, "O"));
    CHECK(key_is(g, "vehicle", 0, "P"));
    CHECK(key_is(g, "veh_accel", 0, "I"));
    CHECK(key_is(g, "map_nav_right", 0, "L"));
    CHECK(kbm_v34_conflicts(g, &r) == 0);

    /* Invalid preset is atomic. */
    uint8_t before = act(g, "interact")->key[0];
    CHECK(kbm_v34_apply_preset(g, "nope", -1, &r) != 0);
    CHECK(act(g, "interact")->key[0] == before);

    /* Persistence: preset + backup survive config write/parse. */
    static char ini[262144];
    int n = kbm_config_write(&c, ini, sizeof(ini));
    CHECK(n > 0);
    CHECK(strstr(ini, "binding_preset=left") != NULL);
    CHECK(strstr(ini, "backup_key.interact=") != NULL);
    static KbmConfig c2;
    kbm_config_defaults(&c2);
    CHECK(kbm_config_parse(&c2, ini) > 0);
    KbmProfile *g2 = kbm_config_profile(&c2, "gta6");
    CHECK(g2 && !strcmp(g2->binding_preset, "left"));
    CHECK(g2->binding_backup_valid && g2->binding_backup_seq > 0);
    CHECK(key_is(g2, "interact", 0, "O"));
    /* P0 regression: left movement survives restart (INI has v16 flag);
     * repair must not reset IJKL back to WASD. Tab hardcode kept. */
    CHECK(strstr(ini, "luna_v16_migrated=1") != NULL);
    CHECK(key_is(g2, "move_up", 0, "I"));
    CHECK(key_is(g2, "move_left", 0, "J"));
    CHECK(key_is(g2, "holster", 0, "TAB"));
    CHECK(kbm_v34_rollback(g2) == 0);
    CHECK(key_is(g2, "interact", 1, "MOUSE4")); /* pre-left mouse preset */

    /* Context names round-trip for API/UI. */
    CHECK(kbm_v34_context_from_name("swim") == KBM_LAYER_SWIM);
    CHECK(kbm_v34_context_from_name("map") == KBM_LAYER_MAP);
    CHECK(kbm_v34_context_from_name("bogus") == -2);
    CHECK(!strcmp(kbm_v34_context_name(KBM_LAYER_PARACHUTE), "parachute"));

    printf("PASS: v34 binding editor (%d checks, presets compact/mouse/left, "
           "context pc, rollback, INI persistence)\n", checks);
    return 0;
}

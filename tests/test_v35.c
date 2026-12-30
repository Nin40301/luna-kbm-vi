/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v35.h"
#include "../src/kbm_v34.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static KbmV35Input on_signal(void) {
    KbmV35Input in = {1, 0, 1, KBM_LAYER_FOOT, 0};
    return in;
}
static int resolve(KbmProfile *g, const char *id, KbmV35Input in,
                   KbmV35Resolution *r) {
    return kbm_v35_resolve_id(g, id, &in, r);
}

int main(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    KbmProfile *g = kbm_config_profile(&c, "gta6");
    CHECK(g && g->n >= 170);
    size_t n = 0;
    CHECK(kbm_v35_prompts(&n) && n == 30);
    KbmV35Resolution r;
    KbmV35Input in = on_signal();

    /* Factory: keycap follows factory binding, source=factory. */
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "E") && !strcmp(r.factory_key, "E"));
    CHECK(!strcmp(r.source, "factory") && !r.changed);
    CHECK(r.show_allowed && !strcmp(r.would_show_key, "E"));
    CHECK(!r.draw_allowed); /* renderer not proven: never fake swap */
    CHECK(resolve(g, "triangle_vehicle", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "F") && r.show_allowed);
    CHECK(resolve(g, "cross_jump", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "SPACE") && r.show_allowed);
    CHECK(resolve(g, "dpad_up_phone", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "UP"));
    /* Every catalog prompt resolves on the factory GTA profile. */
    KbmV35Summary s = kbm_v35_summary(g, &in);
    CHECK(s.total == 30 && s.resolved == 30 && s.changed == 0);
    CHECK(s.show_allowed == 30 && s.refused == 0);

    /* No E x F signal: triangle refuses (keeps prompt) but still
     * reports the real key; non-triangle prompts are unaffected. */
    in.prompt_signal_ok = -1;
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !r.would_show_key[0]);
    CHECK(!strcmp(r.reason, "no_exf_signal"));
    CHECK(!strcmp(r.resolved_key, "E"));
    CHECK(resolve(g, "cross_jump", in, &r) == 0 && r.show_allowed);
    in.prompt_signal_ok = 0;
    CHECK(resolve(g, "triangle_vehicle", in, &r) == 0 && !r.show_allowed);
    in = on_signal();

    /* Toggle OFF and kill switch win over a proven signal. */
    in.toggle_on = 0;
    CHECK(resolve(g, "cross_jump", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "toggle_off"));
    CHECK(!strcmp(r.resolved_key, "SPACE")); /* truth still reported */
    in.toggle_on = 1; in.kill_active = 1;
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "kill_switch"));
    in = on_signal();

    /* Left preset: keycaps follow IJKL-cluster bindings, not factory. */
    KbmV34Result vr;
    CHECK(kbm_v34_apply_preset(g, "left", -1, &vr) == 0);
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "O") && !strcmp(r.factory_key, "E"));
    CHECK(!strcmp(r.source, "binding") && r.changed);
    CHECK(!strcmp(r.preset, "left") && r.show_allowed);
    CHECK(!strcmp(r.would_show_key, "O"));
    CHECK(resolve(g, "triangle_vehicle", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "P") && !strcmp(r.would_show_key, "P"));
    CHECK(resolve(g, "square_reload", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "U"));
    CHECK(resolve(g, "dpad_right_map_index", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "SEMICOLON"));
    s = kbm_v35_summary(g, &in);
    CHECK(s.changed > 0 && s.resolved == 30);

    /* Shadow would_show uses the real (left-preset) keys. */
    char key[24]; const char *reason = NULL;
    CHECK(kbm_v35_shadow_key(g, 1, &in, key, sizeof key, &reason) == 1);
    CHECK(!strcmp(key, "O") && !strcmp(reason, "ok"));
    CHECK(kbm_v35_shadow_key(g, 2, &in, key, sizeof key, &reason) == 1);
    CHECK(!strcmp(key, "P"));
    CHECK(kbm_v35_shadow_key(g, 0, &in, key, sizeof key, &reason) == 0);
    CHECK(!key[0]);
    in.prompt_signal_ok = -1;
    CHECK(kbm_v35_shadow_key(g, 1, &in, key, sizeof key, &reason) == 0);
    CHECK(!key[0] && !strcmp(reason, "no_exf_signal"));
    in = on_signal();

    /* Back to factory, then mouse preset: alternate is reported, the
     * primary keycap stays the real primary binding. */
    CHECK(kbm_v34_apply_preset(g, "pc", -1, &vr) == 0);
    CHECK(kbm_v34_apply_preset(g, "mouse", -1, &vr) == 0);
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "E") && !strcmp(r.alt_key, "MOUSE4"));
    CHECK(r.changed && !strcmp(r.source, "binding"));
    CHECK(resolve(g, "triangle_vehicle", in, &r) == 0);
    CHECK(!strcmp(r.alt_key, "MOUSE5"));

    /* Compact preset: phone/dpad/map keycaps move off the arrows. */
    CHECK(kbm_v34_apply_preset(g, "pc", -1, &vr) == 0);
    CHECK(kbm_v34_apply_preset(g, "compact", -1, &vr) == 0);
    CHECK(resolve(g, "dpad_up_phone", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "N") && !strcmp(r.factory_key, "UP"));
    CHECK(resolve(g, "dpad_right", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "L"));
    CHECK(resolve(g, "dpad_right_map_index", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "L"));

    /* Manual remap to a mouse button only: primary empty, alt wins. */
    CHECK(kbm_v34_apply_preset(g, "pc", -1, &vr) == 0);
    KbmAction *a = kbm_profile_action(g, "interact");
    CHECK(a != NULL);
    a->key[0] = 0;
    a->key[1] = (uint8_t)kbm_key_from_name("MOUSE4");
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "MOUSE4") && r.show_allowed);
    /* Unbound refuses; reserved refuses; unknown code refuses. */
    a->key[1] = 0;
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "unbound"));
    a->key[0] = (uint8_t)kbm_key_from_name("F11");
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "reserved_key"));
    a->key[0] = 0x02; /* no name in the key table */
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "unknown_key"));
    /* Chord modifier is part of the keycap. */
    a->key[0] = (uint8_t)kbm_key_from_name("E");
    a->mod = KBM_MOD_CTRL;
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!strcmp(r.resolved_key, "CTRL+E") && r.show_allowed);
    a->mod = KBM_MOD_NONE;

    /* Hard conflict in the same layer refuses and names the other
     * action; intentional cross-layer shadowing does not. */
    KbmAction *reload = kbm_profile_action(g, "reload");
    CHECK(reload != NULL);
    reload->key[0] = a->key[0]; /* reload also on E, foot layer */
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "binding_conflict"));
    CHECK(!strcmp(r.conflict_action, "reload"));
    CHECK(kbm_v34_apply_preset(g, "pc", -1, &vr) == 0);
    /* F = vehicle (both) and F = parachute cut-away: no conflict. */
    CHECK(resolve(g, "triangle_vehicle", in, &r) == 0 && r.show_allowed);
    CHECK(resolve(g, "triangle_para_cut", in, &r) == 0 && r.show_allowed);
    CHECK(!strcmp(r.resolved_key, "F"));

    /* Context reporting: current layer vs prompt context. */
    in.current_layer = KBM_LAYER_VEHICLE;
    CHECK(resolve(g, "triangle_interact", in, &r) == 0);
    CHECK(r.in_current_context == 0);
    CHECK(resolve(g, "l1_holster_vehicle", in, &r) == 0);
    CHECK(r.in_current_context == 1);
    in.current_layer = KBM_LAYER_MOTO; /* inherits vehicle table */
    CHECK(resolve(g, "l1_holster_vehicle", in, &r) == 0);
    CHECK(r.in_current_context == 1);
    in.current_layer = -1;
    CHECK(resolve(g, "cross_jump", in, &r) == 0);
    CHECK(r.in_current_context == -1);
    in = on_signal();

    /* Missing/ambiguous action and bad args refuse, never guess. */
    static KbmProfile empty;
    memset(&empty, 0, sizeof empty);
    CHECK(resolve(&empty, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "action_missing"));
    CHECK(resolve(g, "no_such_prompt", in, &r) == -1);
    CHECK(!r.show_allowed);
    CHECK(kbm_v35_resolve(NULL, kbm_v35_prompt_by_id("cross_jump"),
                          &in, &r) == -1);
    CHECK(!r.show_allowed);
    /* Duplicate action id is ambiguous. */
    static KbmProfile dup;
    dup = *g;
    CHECK(dup.n < KBM_MAX_ACTIONS);
    dup.a[dup.n] = *kbm_profile_action(g, "interact");
    dup.def.key[dup.n][0] = dup.a[dup.n].key[0];
    dup.def.key[dup.n][1] = dup.a[dup.n].key[1];
    ++dup.n;
    CHECK(resolve(&dup, "triangle_interact", in, &r) == 0);
    CHECK(!r.show_allowed && !strcmp(r.reason, "ambiguous_action"));

    /* Stage bridge maps legacy stages onto catalog prompts. */
    CHECK(!strcmp(kbm_v35_stage_prompt_id(1), "triangle_vehicle"));
    CHECK(!strcmp(kbm_v35_stage_prompt_id(2), "triangle_interact"));
    CHECK(kbm_v35_stage_prompt_id(0) == NULL);
    CHECK(kbm_v35_stage_prompt_id(99) == NULL);

    /* Renderer proven (future) is the only way draw_allowed turns on. */
    in.renderer_ready = 1;
    CHECK(resolve(g, "cross_jump", in, &r) == 0);
    CHECK(r.show_allowed && r.draw_allowed);

    printf("PASS: v35 binding-aware prompt resolver (%d checks, "
           "30 prompts, presets/remap/conflict/signal/toggle/shadow)\n",
           checks);
    return 0;
}

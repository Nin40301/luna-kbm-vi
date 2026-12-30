/* LUNA v32: real swim/parachute/boat/map layers + chords + tap-vs-hold.
 * Layers are runtime tables driven by the gta6 profile, not inventory:
 * every check below presses real keys through kbm_keyboard/kbm_mouse
 * and reads the DualSense frame. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../src/kbm_engine.h"
#include "../src/kbm_config.h"
#include "../src/kbm_keys.h"

#define MS(x) ((uint64_t)(x) * 1000000ull)
static int checks;
#define CHECK(x) do { checks++; assert(x); } while (0)

static KbmConfig C;
static KbmEngine E;
static KbmFrame F;
static uint64_t T;

static void load_gta6(void) {
    kbm_init(&E);
    kbm_profile_to_mapping(kbm_config_profile(&C, "gta6"), &E.map);
    T = MS(1000);
}
static void kb(uint8_t mods, uint8_t k1) {
    uint8_t r[8] = {mods, 0, k1, 0, 0, 0, 0, 0};
    assert(kbm_keyboard(&E, 0, r, 8));
}
static void mouse(uint8_t buttons, int8_t wheel) {
    uint8_t m[4] = {buttons, 0, 0, (uint8_t)wheel};
    assert(kbm_mouse(&E, 0, m, 4, T));
}
static void frame(int advance_ms) {
    T += MS(advance_ms);
    kbm_frame(&E, T, &F);
}
/* press one key (mods = HID modifier byte), frame, release, settle */
static void tap(uint8_t mods, uint8_t k1) {
    kb(mods, k1); frame(10);
}
static void release(void) { kb(0, 0); mouse(0, 0); frame(10); }

int main(void) {
    kbm_config_defaults(&C);
    KbmProfile *g = kbm_config_profile(&C, "gta6");
    CHECK(g && g->n > 160);
    /* profile declares the new layers + chords as data */
    const KbmAction *a;
    a = kbm_profile_action(g, "swim_dive");
    CHECK(a && a->layer == KBM_LAYER_SWIM && a->key[0] == 0x14);
    a = kbm_profile_action(g, "para_deploy");
    CHECK(a && a->layer == KBM_LAYER_PARACHUTE && a->key[0] == 0x2c);
    a = kbm_profile_action(g, "boat_accel");
    CHECK(a && a->layer == KBM_LAYER_BOAT && a->key[0] == KBM_KEY_W);
    a = kbm_profile_action(g, "map_index");
    CHECK(a && a->layer == KBM_LAYER_MAP && a->key[0] == KBM_KEY_RIGHT);
    a = kbm_profile_action(g, "weapon_next_chord");
    CHECK(a && a->mod == KBM_MOD_CTRL && a->key[0] == KBM_KEY_TAB);
    a = kbm_profile_action(g, "weapon_prev_chord");
    CHECK(a && a->mod == KBM_MOD_SHIFT && a->key[0] == KBM_KEY_TAB);
    CHECK(kbm_profile_has_layers(g) ==
          (int)(KBM_LAYER_BIT(KBM_LAYER_VEHICLE) | KBM_LAYER_BIT(KBM_LAYER_BIKE) |
                KBM_LAYER_BIT(KBM_LAYER_AIR) | KBM_LAYER_BIT(KBM_LAYER_MOTO) |
                KBM_LAYER_BIT(KBM_LAYER_PASSENGER) | KBM_LAYER_BIT(KBM_LAYER_SWIM) |
                KBM_LAYER_BIT(KBM_LAYER_PARACHUTE) | KBM_LAYER_BIT(KBM_LAYER_BOAT) |
                KBM_LAYER_BIT(KBM_LAYER_MAP)));
    /* layer names round-trip (API/UI/manual cycle share one table) */
    CHECK(!strcmp(kbm_layer_name(KBM_LAYER_SWIM), "swim"));
    CHECK(!strcmp(kbm_layer_name(KBM_LAYER_PARACHUTE), "parachute"));
    CHECK(!strcmp(kbm_layer_name(KBM_LAYER_BOAT), "boat"));
    CHECK(!strcmp(kbm_layer_name(KBM_LAYER_MAP), "map"));
    CHECK(kbm_layer_from_name("natacao") == KBM_LAYER_SWIM);
    CHECK(kbm_layer_from_name("paraquedas") == KBM_LAYER_PARACHUTE);
    CHECK(kbm_layer_from_name("barco") == KBM_LAYER_BOAT);
    CHECK(kbm_layer_from_name("mapa") == KBM_LAYER_MAP);
    CHECK(kbm_layer_from_name("10") == KBM_LAYER_MAP);
    CHECK(kbm_layer_from_name("bogus") == -1);

    load_gta6();
    /* ---- END full manual cycle visits every layer, then foot ---- */
    static const int cycle[] = {KBM_LAYER_VEHICLE, KBM_LAYER_MOTO,
        KBM_LAYER_PASSENGER, KBM_LAYER_BIKE, KBM_LAYER_AIR, KBM_LAYER_BOAT,
        KBM_LAYER_SWIM, KBM_LAYER_PARACHUTE, KBM_LAYER_MAP, KBM_LAYER_FOOT};
    for (size_t i = 0; i < sizeof cycle / sizeof cycle[0]; i++) {
        tap(0, 0x4d); /* END */
        CHECK(E.layer == cycle[i]);
        release();
    }
    CHECK(!E.manual_layer_active);
    /* B on foot never switches (E/F/B invariants) */
    tap(0, 0x05); CHECK(E.layer == KBM_LAYER_FOOT); release();

    /* ---- B in a vehicle: drivable cycle incl. boat, never swim ---- */
    load_gta6();
    E.auto_layer = 1; E.in_vehicle = 1;
    kbm_set_layer(&E, KBM_LAYER_AIR);
    tap(0, 0x05); CHECK(E.layer == KBM_LAYER_BOAT); release();
    tap(0, 0x05); CHECK(E.layer == KBM_LAYER_FOOT); release();
    tap(0, 0x05); CHECK(E.layer == KBM_LAYER_VEHICLE); release();

    /* ---- swim: WASD is stick, never a trigger; Space/Q/RMB real ---- */
    load_gta6(); kbm_set_layer(&E, KBM_LAYER_SWIM);
    tap(0, KBM_KEY_W); CHECK(F.ly == 1 && !(F.buttons & (KBM_BTN_R2 | KBM_BTN_L2))); release();
    tap(0, KBM_KEY_S); CHECK(F.ly == 255 && !(F.buttons & KBM_BTN_L2)); release();
    tap(0, KBM_KEY_A); CHECK(F.lx == 1 && F.buttons == 0); release();
    tap(0, 0x2c); CHECK(F.buttons == KBM_BTN_CROSS); release();      /* surface */
    tap(0, 0x14); CHECK(F.buttons == KBM_BTN_R1); release();         /* Q dive */
    mouse(2, 0); frame(10); CHECK(F.buttons == KBM_BTN_L2); release(); /* RMB strafe */
    mouse(1, 0); frame(10); CHECK(F.buttons == 0); release();        /* LMB never fires */
    tap(0x02, 0); CHECK(F.buttons & KBM_BTN_L3); release();          /* Shift sprint */
    tap(0, 0x08); CHECK(F.buttons == KBM_BTN_TRIANGLE); release();   /* E interact */
    tap(0, 0x09); CHECK(F.buttons == KBM_BTN_TRIANGLE); release();   /* F boat/vehicle */
    tap(0, 0x15); CHECK(F.buttons == 0); release();                  /* R no reload in water */

    /* ---- parachute ---- */
    load_gta6(); kbm_set_layer(&E, KBM_LAYER_PARACHUTE);
    tap(0, KBM_KEY_A); CHECK(F.lx == 1 && F.buttons == 0); release();
    tap(0, KBM_KEY_W); CHECK(F.ly == 1 && !(F.buttons & KBM_BTN_R2)); release();
    tap(0, 0x2c); CHECK(F.buttons == KBM_BTN_CROSS); release();      /* deploy */
    tap(0, 0x09); CHECK(F.buttons == KBM_BTN_TRIANGLE); release();   /* F cut away */
    mouse(1, 0); frame(10); CHECK(F.buttons == KBM_BTN_R1); release();
    mouse(2, 0); frame(10); CHECK(F.buttons == 0); release();        /* RMB inert */

    /* ---- boat: vehicle base + Space blocker + pedal ramp ---- */
    load_gta6(); kbm_set_layer(&E, KBM_LAYER_BOAT);
    tap(0, KBM_KEY_W);
    CHECK(F.buttons == KBM_BTN_R2 && F.r2 >= 75 && F.r2 < 255);      /* ramp bite */
    frame(200); CHECK(F.r2 == 255); release();
    tap(0, KBM_KEY_S); CHECK(F.buttons == KBM_BTN_L2); release();
    tap(0, 0x2c); CHECK(F.buttons == 0); release();                  /* Space != handbrake */
    tap(0, 0x08); CHECK(F.buttons == KBM_BTN_L3); release();         /* E horn */
    tap(0, 0x0b); CHECK(F.buttons == KBM_BTN_CIRCLE); release();     /* H lights */
    tap(0, 0x36); CHECK(F.buttons == KBM_BTN_LEFT); release();       /* , radio inherited */
    tap(0, 0x18); CHECK(F.buttons == KBM_BTN_LEFT); release(); frame(700); /* U trunk inherited (650ms hold) */
    mouse(1, 0); frame(10); CHECK(F.buttons == KBM_BTN_R1); release();

    /* ---- map layer: D-pad nav, index, zoom, no triggers/macros ---- */
    load_gta6(); kbm_set_layer(&E, KBM_LAYER_MAP);
    tap(0, KBM_KEY_W); CHECK(F.buttons == KBM_BTN_UP && F.ly == 128); release();
    tap(0, KBM_KEY_D); CHECK(F.buttons == KBM_BTN_RIGHT && F.lx == 128); release();
    tap(0, KBM_KEY_RIGHT); CHECK(F.buttons == KBM_BTN_RIGHT); release(); /* index */
    tap(0, KBM_KEY_A); CHECK(F.buttons == KBM_BTN_LEFT); release();
    tap(0, KBM_KEY_S); CHECK(F.buttons == KBM_BTN_DOWN && !(F.buttons & KBM_BTN_L2)); release();
    tap(0, 0x28); CHECK(F.buttons == KBM_BTN_CROSS); release();      /* Enter waypoint */
    tap(0, 0x29); CHECK(F.buttons == KBM_BTN_CIRCLE); release();     /* Esc back, not Options */
    tap(0, 0x10); CHECK(F.buttons == KBM_BTN_TOUCH); release();      /* M close */
    tap(0, 0x4a); CHECK(F.buttons == KBM_BTN_L3); release();         /* Home player */
    tap(0, 0x09); CHECK(F.buttons == 0); release();                  /* F inert in map */
    mouse(0, 1); frame(10); CHECK(F.buttons == KBM_BTN_UP);          /* scroll zoom in */
    frame(300); CHECK(F.buttons == 0); release();
    mouse(0, -1); frame(10); CHECK(F.buttons == KBM_BTN_DOWN);       /* scroll zoom out */
    frame(300); release();
    tap(0, 0x1e); frame(100); CHECK(!(F.buttons & KBM_BTN_L1));      /* 1: no weapon macro */
    release();
    mouse(1, 0); frame(10); CHECK(F.buttons == 0); release();

    /* ---- chords: Ctrl/Shift+key replaces plain key + modifier ---- */
    load_gta6(); /* foot */
    tap(0, KBM_KEY_TAB); CHECK(F.buttons == KBM_BTN_L1); release();  /* plain Tab wheel */
    kb(0x01, 0); frame(10); CHECK(F.buttons == KBM_BTN_CIRCLE);      /* Ctrl crouch */
    kb(0x01, KBM_KEY_TAB); frame(10);
    CHECK(F.buttons == KBM_BTN_L1);                                  /* Ctrl+Tab macro starts */
    frame(60); CHECK(F.buttons == (KBM_BTN_L1 | KBM_BTN_RIGHT));     /* weapon next */
    release(); frame(300); CHECK(F.buttons == 0);
    kb(0x02, KBM_KEY_TAB); frame(10); CHECK(F.buttons == KBM_BTN_L1);
    frame(60); CHECK(F.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));      /* Shift+Tab prev */
    release(); frame(300);
    tap(0x01, KBM_KEY_RIGHT);
    CHECK(F.buttons == (KBM_BTN_L3 | KBM_BTN_RIGHT));                /* Ctrl+Right radio, no crouch */
    release();
    tap(0x02, 0x10);
    CHECK(F.buttons == (KBM_BTN_R3 | KBM_BTN_LEFT));                 /* Shift+M freecam, no run L3 */
    release();
    tap(0, 0x10); CHECK(F.buttons == KBM_BTN_TOUCH); release();      /* plain M map */

    /* ---- tap-vs-hold: G, Alt, T(boat) ---- */
    load_gta6();
    kb(0, 0x0a); frame(10); CHECK(F.buttons == 0);                   /* G down: nothing yet */
    frame(90); kb(0, 0); frame(10);
    CHECK(F.buttons == KBM_BTN_RIGHT);                               /* G tap pulse */
    frame(150); CHECK(F.buttons == 0);
    kb(0, 0x0a); frame(10); frame(400); CHECK(F.buttons == KBM_BTN_RIGHT);      /* G hold */
    kb(0, 0); frame(10); CHECK(F.buttons == 0);
    kb(0x04, 0); frame(10); CHECK(F.buttons == 0);                   /* Alt down */
    frame(90); kb(0, 0); frame(10);
    CHECK(F.buttons == KBM_BTN_CIRCLE);                              /* Alt tap dodge */
    frame(150); CHECK(F.buttons == 0);
    kb(0x04, 0); frame(10); frame(400);
    CHECK(F.buttons == (KBM_BTN_RIGHT | KBM_BTN_R1));                /* Alt hold character */
    kb(0, 0); frame(10); CHECK(F.buttons == 0);
    kbm_set_layer(&E, KBM_LAYER_BOAT);
    kb(0, 0x17); frame(90); CHECK(F.buttons == 0);                   /* T down: nothing */
    kb(0, 0); frame(10); CHECK(F.buttons == KBM_BTN_UP);             /* T tap */
    frame(150); CHECK(F.buttons == 0);
    kb(0, 0x17); frame(10); frame(400); CHECK(F.buttons == KBM_BTN_UP);         /* T hold talk */
    kb(0, 0); frame(10); CHECK(F.buttons == 0);

    /* ---- custom JSON: new layers + chord parse/export round-trip ---- */
    {
        static KbmConfig c2; kbm_config_defaults(&c2);
        const char *js = "{\"id\":\"mine32\",\"name\":\"Mine\",\"actions\":["
            "{\"id\":\"dive\",\"label\":\"Dive\",\"ps5\":\"R1\",\"pc\":[\"Q\"],\"layer\":\"swim\"},"
            "{\"id\":\"next\",\"label\":\"Next\",\"ps5\":\"WEAPON_NEXT\",\"pc\":[\"CTRL+TAB\"],\"layer\":\"both\"},"
            "{\"id\":\"idx\",\"label\":\"Idx\",\"ps5\":\"DPAD_RIGHT\",\"pc\":[\"RIGHT\"],\"layer\":\"mapa\"}]}";
        char err[128];
        int idx = kbm_custom_load(&c2, js, strlen(js), err, sizeof(err));
        CHECK(idx >= 0);
        KbmProfile *mp = kbm_config_profile(&c2, "mine32");
        CHECK(mp && kbm_profile_action(mp, "dive")->layer == KBM_LAYER_SWIM);
        CHECK(kbm_profile_action(mp, "next")->mod == KBM_MOD_CTRL);
        CHECK(kbm_profile_action(mp, "idx")->layer == KBM_LAYER_MAP);
        static char exp[65536];
        CHECK(kbm_profile_export(&c2, mp, exp, sizeof(exp)) > 0);
        CHECK(strstr(exp, "CTRL+TAB") && strstr(exp, "\"swim\"") && strstr(exp, "\"map\""));
        static KbmConfig c3; kbm_config_defaults(&c3);
        CHECK(kbm_custom_load(&c3, exp, strlen(exp), err, sizeof(err)) >= 0);
    }
    /* old custom gta6 profile merges the v32 actions on load */
    {
        static KbmConfig c4; kbm_config_defaults(&c4);
        const char *old = "{\"id\":\"gta6\",\"name\":\"GTA\",\"actions\":["
            "{\"id\":\"interact\",\"label\":\"Interact\",\"ps5\":\"TRIANGLE\",\"pc\":[\"E\"],\"layer\":\"foot\"}]}";
        char err[128];
        CHECK(kbm_custom_load(&c4, old, strlen(old), err, sizeof(err)) >= 0);
        KbmProfile *gp = kbm_config_profile(&c4, "gta6");
        const KbmAction *sw = kbm_profile_action(gp, "swim_forward");
        CHECK(sw && sw->layer == KBM_LAYER_SWIM && sw->key[0] == KBM_KEY_W);
        const KbmAction *ch = kbm_profile_action(gp, "weapon_next_chord");
        CHECK(ch && ch->mod == KBM_MOD_CTRL && ch->key[0] == KBM_KEY_TAB);
        const KbmAction *bt = kbm_profile_action(gp, "boat_accel");
        CHECK(bt && bt->layer == KBM_LAYER_BOAT && bt->key[0] == KBM_KEY_W);
    }

    printf("PASS test_v32 (%d checks, gta6 actions=%d)\n", checks, g->n);
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v92 — toggle-cruise preference + engine latch
 * tests. W is plain throttle (R2) and S plain brake (L2) in
 * car/moto/boat; the brake and handbrake always cancel the
 * latch, and no other layer can ever latch the throttle.
 */
#include "../src/kbm_v92.h"
#include "../src/kbm_config.h"
#include "../src/kbm_engine.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define MS 1000000ull
static uint64_t T;
static KbmFrame frame(KbmEngine *e) {
    KbmFrame f;
    T += 4 * MS;
    kbm_frame(e, T, &f);
    return f;
}
/* modifiers: 0x01 = LCTRL, 0x02 = LSHIFT; keys: up to 3 codes */
static void kb(KbmEngine *e, uint8_t mods, uint8_t k1, uint8_t k2) {
    uint8_t r[8] = {mods, 0, k1, k2, 0, 0, 0, 0};
    kbm_keyboard(e, 2, r, 8);
}
static void setup(KbmEngine *e, int toggle) {
    kbm_init(e);
    e->map.has_layers = 1;
    e->map.layers = KBM_LAYER_BIT(KBM_LAYER_VEHICLE) |
                    KBM_LAYER_BIT(KBM_LAYER_MOTO) |
                    KBM_LAYER_BIT(KBM_LAYER_BOAT) |
                    KBM_LAYER_BIT(KBM_LAYER_BIKE) |
                    KBM_LAYER_BIT(KBM_LAYER_AIR) |
                    KBM_LAYER_BIT(KBM_LAYER_PASSENGER) |
                    KBM_LAYER_BIT(KBM_LAYER_MAP);
    /* foot: W is forward, never throttle */
    e->map.out[KBM_KEY_W] = KBM_OUT_LS_UP;
    e->map.out[KBM_KEY_S] = KBM_OUT_LS_DOWN;
    /* car/moto: W throttle, S brake, Space handbrake */
    e->map.out_veh[KBM_KEY_W] = KBM_BTN_R2;
    e->map.out_veh[KBM_KEY_S] = KBM_BTN_L2;
    e->map.out_veh[KBM_KEY_SPACE] = KBM_BTN_CROSS;
    e->map.out_veh[0x1D /* Z */] = KBM_BTN_R2; /* other throttle */
    e->map.out_moto[KBM_KEY_W] = KBM_BTN_R2;
    e->map.out_moto[KBM_KEY_S] = KBM_BTN_L2;
    e->map.out_moto[KBM_KEY_SPACE] = KBM_BTN_CROSS;
    /* boat: throttle/brake, Space is NOT handbrake */
    e->map.out_boat[KBM_KEY_W] = KBM_BTN_R2;
    e->map.out_boat[KBM_KEY_S] = KBM_BTN_L2;
    e->map.out_boat[KBM_KEY_SPACE] = 0;
    /* bike pedals, air throttle, passenger inert: no latch */
    e->map.out_bike[KBM_KEY_W] = KBM_BTN_CROSS;
    e->map.out_bike[KBM_KEY_S] = KBM_BTN_L2;
    e->map.out_air[KBM_KEY_W] = KBM_BTN_R2;
    e->map.out_air[KBM_KEY_S] = KBM_BTN_L2;
    e->map.out_passenger[KBM_KEY_W] = 0;
    e->map.out_passenger[KBM_KEY_S] = 0;
    e->map.cruise_toggle = toggle;
    kbm_set_layer(e, KBM_LAYER_VEHICLE);
}

int main(void) {
    KbmV92State s;
    KbmV92Diag d;

    /* not_collected shape */
    kbm_v92_diag(NULL, 0, 1, 1, 9, 9, 9, &d);
    CHECK(d.collected == 0 && d.latch_active == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    kbm_v92_diag(&s, 0, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* default boot: off, hold W to accelerate */
    kbm_v92_init(&s, 0);
    kbm_v92_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.collected == 1 && d.saved == 0 && d.live == 0);
    CHECK(d.restored == 1 && d.restored_on == 0);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.next_action_pt[0] != 0);

    /* saved on at boot: restored_on; latch verdict wins live */
    kbm_v92_init(&s, 1);
    kbm_v92_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.saved == 1 && d.live == 1 && d.restored_on == 1);
    CHECK(strcmp(d.verdict, "on_restored") == 0);
    kbm_v92_diag(&s, 1, 1, 0, 1, 0, 2, &d);
    CHECK(d.latch_active == 1 && d.physical_down == 0);
    CHECK(d.latch_presses == 1 && d.latch_cancels == 2);
    CHECK(strcmp(d.verdict, "cruise_latched") == 0);
    /* latch reported while preference off is never active */
    kbm_v92_init(&s, 0);
    kbm_v92_diag(&s, 1, 1, 1, 0, 0, 0, &d);
    CHECK(d.latch_active == 0 && d.physical_down == 1);

    /* any nonzero saved value normalizes to 1 */
    kbm_v92_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);
    kbm_v92_init(&s, -3);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on: save owed until recorded, never faked */
    kbm_v92_init(&s, 0);
    CHECK(kbm_v92_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.save_pending == 1 && s.toggles == 1);
    CHECK(s.restored == 0);
    kbm_v92_diag(&s, 1, 1, 0, 1, 0, 0, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    CHECK(kbm_v92_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1);
    kbm_v92_record_save(&s, 0);
    CHECK(s.saved == 0 && s.save_pending == 1 && s.saves_failed == 1);
    kbm_v92_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v92_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);
    CHECK(kbm_v92_set_live(&s, 0) == 1);
    kbm_v92_record_save(&s, 1);
    kbm_v92_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "off_saved") == 0);

    /* toggling back to the saved value clears the debt */
    kbm_v92_init(&s, 1);
    CHECK(kbm_v92_set_live(&s, 0) == 1 && s.save_pending == 1);
    CHECK(kbm_v92_set_live(&s, 1) == 1 && s.save_pending == 0);

    /* NULL safety */
    kbm_v92_init(NULL, 1);
    CHECK(kbm_v92_set_live(NULL, 1) == 0);
    kbm_v92_record_save(NULL, 1);
    kbm_v92_diag(&s, 1, 0, 0, 0, 0, 0, NULL);
    CHECK(kbm_cruise_is_down(NULL) == 0);
    kbm_cruise_toggle_reset(NULL, 1);

    /* config round-trip: cruise_toggle persists, default off,
     * old config without the key stays off (v91 identity) */
    {
        KbmConfig c;
        kbm_config_defaults(&c);
        CHECK(c.cruise_toggle == 0);
        c.cruise_toggle = 1;
        c.weapon_wheel_toggle = 1;
        static char buf[131072];
        int n = kbm_config_write(&c, buf, sizeof(buf));
        CHECK(n > 0);
        CHECK(strstr(buf, "cruise_toggle=1") != NULL);
        CHECK(strstr(buf, "weapon_wheel_toggle=1") != NULL);
        KbmConfig c2;
        kbm_config_defaults(&c2);
        kbm_config_parse(&c2, buf);
        CHECK(c2.cruise_toggle == 1 && c2.weapon_wheel_toggle == 1);
        KbmConfig c3;
        kbm_config_defaults(&c3);
        kbm_config_parse(&c3, "[global]\nweapon_wheel_toggle=1\n");
        CHECK(c3.cruise_toggle == 0 && c3.weapon_wheel_toggle == 1);
    }

    /* engine: off = hold W (v91 identity) */
    {
        KbmEngine e; setup(&e, 0);
        kb(&e, 0, KBM_KEY_W, 0);
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_R2) && f.r2 == 255);
        CHECK(kbm_cruise_is_down(&e) == 1);
        kb(&e, 0, 0, 0);
        f = frame(&e);
        CHECK(!(f.buttons & KBM_BTN_R2) && f.r2 == 0);
        CHECK(kbm_cruise_is_down(&e) == 0);
        CHECK(e.cruise_latched == 0 && e.cruise_latch_presses == 0);
    }

    /* engine: on = tap latches throttle, tap releases (held) */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_W, 0);                  /* tap on */
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        kb(&e, 0, 0, 0);                          /* released: stays */
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_R2) && f.r2 == 255);
        CHECK(kbm_cruise_is_down(&e) == 1);
        CHECK(e.cruise_latched == 1 && e.cruise_latch_presses == 1);
        kb(&e, 0, KBM_KEY_W, 0);                  /* tap off, held */
        f = frame(&e);
        CHECK(!(f.buttons & KBM_BTN_R2) && f.r2 == 0);
        CHECK(kbm_cruise_is_down(&e) == 0);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_R2));
        CHECK(e.cruise_latched == 0 && e.cruise_latch_presses == 2);
    }

    /* pedal ramp follows the latch: no instant jump on
     * release, rises to full, releasing tap zeroes at once */
    {
        KbmEngine e; setup(&e, 1);
        e.map.pedal_accel_ms = 160;
        kb(&e, 0, KBM_KEY_W, 0);
        KbmFrame f = frame(&e);
        CHECK(f.r2 >= 75 && f.r2 < 255);
        kb(&e, 0, 0, 0);                          /* finger lifts */
        f = frame(&e);
        CHECK(f.r2 >= 75 && f.r2 < 255);          /* still ramping */
        int prev = f.r2;
        for (int i = 0; i < 60; ++i) f = frame(&e);
        CHECK(f.r2 == 255 && prev < 255);
        kb(&e, 0, KBM_KEY_W, 0);                  /* tap off */
        f = frame(&e);
        CHECK(f.r2 == 0 && !(f.buttons & KBM_BTN_R2));
        kb(&e, 0, 0, 0);
    }

    /* brake always wins; handbrake cancels; boat Space does not */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0); /* latched */
        CHECK(e.cruise_latched == 1);
        kb(&e, 0, KBM_KEY_S, 0);                  /* brake press */
        CHECK(e.cruise_latched == 0 && e.cruise_latch_cancels == 1);
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L2) && !(f.buttons & KBM_BTN_R2));
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0); /* latched again */
        CHECK(e.cruise_latched == 1);
        kb(&e, 0, KBM_KEY_SPACE, 0);              /* handbrake */
        CHECK(e.cruise_latched == 0 && e.cruise_latch_cancels == 2);
        f = frame(&e);
        CHECK((f.buttons & KBM_BTN_CROSS) && !(f.buttons & KBM_BTN_R2));
        kb(&e, 0, 0, 0);
        /* no latch ON while the brake is held */
        kb(&e, 0, KBM_KEY_S, 0);
        kb(&e, 0, KBM_KEY_S, KBM_KEY_W);
        CHECK(e.cruise_latched == 0);
        kb(&e, 0, 0, 0);
        /* boat: Space is not handbrake, latch survives it;
         * brake still cancels */
        kbm_set_layer(&e, KBM_LAYER_BOAT);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.cruise_latched == 1);
        kb(&e, 0, KBM_KEY_SPACE, 0);
        CHECK(e.cruise_latched == 1);
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        kb(&e, 0, KBM_KEY_S, 0);
        CHECK(e.cruise_latched == 0);
        kb(&e, 0, 0, 0);
        /* moto latches like the car */
        kbm_set_layer(&e, KBM_LAYER_MOTO);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.cruise_latched == 1);
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        kbm_release_all(&e);
        CHECK(e.cruise_latched == 0);
    }

    /* R2 from another input preserved on the releasing tap */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0); /* latched */
        kb(&e, 0, KBM_KEY_W, 0x1D /* Z */);       /* off + Z */
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        CHECK(e.cruise_latched == 0);
        kb(&e, 0, 0x1D /* Z */, 0);
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_R2));
    }

    /* Ctrl+W chord: no flip forming it; latched cruise is
     * silent while the chord runs and returns after */
    {
        KbmEngine e; setup(&e, 1);
        e.map.chord_ctrl[KBM_KEY_W] = KBM_BTN_TRIANGLE;
        e.map.chord_ctrl_layers[KBM_KEY_W] =
            KBM_LAYER_BIT(KBM_LAYER_VEHICLE) | KBM_LAYER_BIT(KBM_LAYER_BOTH);
        kb(&e, 0x01, 0, 0);                       /* Ctrl first */
        kb(&e, 0x01, KBM_KEY_W, 0);               /* chord, no flip */
        CHECK(e.cruise_latched == 0 && e.cruise_latch_presses == 0);
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0); /* latched */
        CHECK(e.cruise_latched == 1);
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        kb(&e, 0x01, KBM_KEY_W, 0);               /* chord, no flip */
        CHECK(e.cruise_latched == 1);
        CHECK(!(frame(&e).buttons & KBM_BTN_R2));
        kb(&e, 0, 0, 0);                          /* chord over */
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        kbm_release_all(&e);
    }

    /* contexts clear / never latch: menu, pointer, mouse-dpad,
     * foot, bike, air, passenger, layer change */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.cruise_latched == 1);
        e.menu_mode = 1;
        frame(&e);
        CHECK(e.cruise_latched == 0 && e.cruise_latch_resets >= 1);
        e.menu_mode = 0;
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.cruise_latched == 1);
        e.pointer_mode = 1;
        frame(&e);
        CHECK(e.cruise_latched == 0);
        e.pointer_mode = 0;
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.cruise_latched == 1);
        e.map.mouse_dpad = 1;
        frame(&e);
        CHECK(e.cruise_latched == 0);
        e.map.mouse_dpad = 0;
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.cruise_latched == 1);
        kbm_set_layer(&e, KBM_LAYER_FOOT);        /* exit clears */
        frame(&e);
        CHECK(e.cruise_latched == 0);
        kb(&e, 0, KBM_KEY_W, 0);                  /* foot never latches */
        CHECK(e.cruise_latched == 0);
        kb(&e, 0, 0, 0);
        const int never[] = {KBM_LAYER_BIKE, KBM_LAYER_AIR,
                             KBM_LAYER_PASSENGER, KBM_LAYER_MAP};
        for (unsigned i = 0; i < sizeof(never) / sizeof(never[0]); ++i) {
            kbm_set_layer(&e, never[i]);
            kb(&e, 0, KBM_KEY_W, 0);
            CHECK(e.cruise_latched == 0);
            kb(&e, 0, 0, 0);
            frame(&e);
            CHECK(e.cruise_latched == 0);
        }
    }

    /* W bound to R2+more, or S not plain brake: refused */
    {
        KbmEngine e; setup(&e, 1);
        e.map.out_veh[KBM_KEY_W] = KBM_BTN_R2 | KBM_BTN_R1;
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(e.cruise_latched == 0 && e.cruise_latch_presses == 0);
        kb(&e, 0, 0, 0);
        setup(&e, 1);
        e.map.out_veh[KBM_KEY_S] = KBM_OUT_LS_DOWN; /* no brake exit */
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(e.cruise_latched == 0 && e.cruise_latch_presses == 0);
        kb(&e, 0, 0, 0);
    }

    /* preference change mid-hold: reset suppresses held W */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_W, 0);                  /* held, latched */
        CHECK(e.cruise_latched == 1);
        e.map.cruise_toggle = 0;
        kbm_cruise_toggle_reset(&e, 1);
        CHECK(e.cruise_latched == 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_R2));
        kb(&e, 0, 0, 0);                          /* release clears */
        kb(&e, 0, KBM_KEY_W, 0);                  /* hold works again */
        CHECK(frame(&e).buttons & KBM_BTN_R2);
        kb(&e, 0, 0, 0);
    }

    printf("test_v92: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

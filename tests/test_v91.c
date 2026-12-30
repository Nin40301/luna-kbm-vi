/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v91 — toggle-weapon-wheel preference + engine
 * latch tests. Tab is plain L1 where the wheel lives (foot,
 * vehicle, ...); menu/map/pointer/mouse-dpad own Tab and
 * must never latch. Ctrl+Tab / Shift+Tab chords are never
 * a wheel toggle.
 */
#include "../src/kbm_v91.h"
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
/* modifiers: 0x01 = LCTRL, 0x02 = LSHIFT */
static void kb(KbmEngine *e, uint8_t mods, uint8_t k1, uint8_t k2) {
    uint8_t r[8] = {mods, 0, k1, k2, 0, 0, 0, 0};
    kbm_keyboard(e, 2, r, 8);
}
static void setup(KbmEngine *e, int toggle) {
    kbm_init(e);
    e->map.out[KBM_KEY_TAB] = KBM_BTN_L1;         /* weapon wheel */
    e->map.out[0x1D /* Z */] = KBM_BTN_L1;           /* other L1 */
    e->map.out[KBM_KEY_W] = KBM_OUT_LS_UP;
    e->map.chord_ctrl[KBM_KEY_TAB] = KBM_BTN_R1;  /* Ctrl+Tab weapon */
    e->map.chord_ctrl_layers[KBM_KEY_TAB] =
        (uint16_t)(KBM_LAYER_BIT(KBM_LAYER_FOOT) |
                   KBM_LAYER_BIT(KBM_LAYER_BOTH));
    e->map.chord_shift[KBM_KEY_TAB] = KBM_BTN_R1; /* Shift+Tab weapon */
    e->map.chord_shift_layers[KBM_KEY_TAB] =
        (uint16_t)(KBM_LAYER_BIT(KBM_LAYER_FOOT) |
                   KBM_LAYER_BIT(KBM_LAYER_BOTH));
    e->map.weapon_wheel_toggle = toggle;
}

int main(void) {
    KbmV91State s;
    KbmV91Diag d;

    /* not_collected shape */
    kbm_v91_diag(NULL, 0, 1, 1, 9, 9, 9, &d);
    CHECK(d.collected == 0 && d.latch_active == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    kbm_v91_diag(&s, 0, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* default boot: off, hold Tab to open the wheel */
    kbm_v91_init(&s, 0);
    kbm_v91_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.collected == 1 && d.saved == 0 && d.live == 0);
    CHECK(d.restored == 1 && d.restored_on == 0);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.next_action_pt[0] != 0);

    /* saved on at boot: restored_on; latch verdict wins live */
    kbm_v91_init(&s, 1);
    kbm_v91_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.saved == 1 && d.live == 1 && d.restored_on == 1);
    CHECK(strcmp(d.verdict, "on_restored") == 0);
    kbm_v91_diag(&s, 1, 1, 0, 1, 0, 2, &d);
    CHECK(d.latch_active == 1 && d.physical_down == 0);
    CHECK(d.latch_presses == 1 && d.latch_cancels == 2);
    CHECK(strcmp(d.verdict, "wheel_latched") == 0);
    /* latch reported while preference off is never active */
    kbm_v91_init(&s, 0);
    kbm_v91_diag(&s, 1, 1, 1, 0, 0, 0, &d);
    CHECK(d.latch_active == 0 && d.physical_down == 1);

    /* any nonzero saved value normalizes to 1 */
    kbm_v91_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);
    kbm_v91_init(&s, -3);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on: save owed until recorded, never faked */
    kbm_v91_init(&s, 0);
    CHECK(kbm_v91_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.save_pending == 1 && s.toggles == 1);
    CHECK(s.restored == 0);
    kbm_v91_diag(&s, 1, 1, 0, 1, 0, 0, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    CHECK(kbm_v91_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1);
    kbm_v91_record_save(&s, 0);
    CHECK(s.saved == 0 && s.save_pending == 1 && s.saves_failed == 1);
    kbm_v91_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v91_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);
    CHECK(kbm_v91_set_live(&s, 0) == 1);
    kbm_v91_record_save(&s, 1);
    kbm_v91_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "off_saved") == 0);

    /* toggling back to the saved value clears the debt */
    kbm_v91_init(&s, 1);
    CHECK(kbm_v91_set_live(&s, 0) == 1 && s.save_pending == 1);
    CHECK(kbm_v91_set_live(&s, 1) == 1 && s.save_pending == 0);

    /* NULL safety */
    kbm_v91_init(NULL, 1);
    CHECK(kbm_v91_set_live(NULL, 1) == 0);
    kbm_v91_record_save(NULL, 1);
    kbm_v91_diag(&s, 1, 0, 0, 0, 0, 0, NULL);
    CHECK(kbm_weapon_wheel_is_down(NULL) == 0);
    kbm_weapon_wheel_toggle_reset(NULL, 1);

    /* config round-trip: weapon_wheel_toggle persists, default
     * off, old config without the key stays off (v90 identity) */
    {
        KbmConfig c;
        kbm_config_defaults(&c);
        CHECK(c.weapon_wheel_toggle == 0);
        c.weapon_wheel_toggle = 1;
        c.crouch_toggle = 1;
        static char buf[131072];
        int n = kbm_config_write(&c, buf, sizeof(buf));
        CHECK(n > 0);
        CHECK(strstr(buf, "weapon_wheel_toggle=1") != NULL);
        CHECK(strstr(buf, "crouch_toggle=1") != NULL);
        KbmConfig c2;
        kbm_config_defaults(&c2);
        kbm_config_parse(&c2, buf);
        CHECK(c2.weapon_wheel_toggle == 1 && c2.crouch_toggle == 1);
        KbmConfig c3;
        kbm_config_defaults(&c3);
        kbm_config_parse(&c3, "[global]\ncrouch_toggle=1\naim_toggle=1\n");
        CHECK(c3.weapon_wheel_toggle == 0 && c3.crouch_toggle == 1);
    }

    /* engine: off = hold Tab (v90 identity) */
    {
        KbmEngine e; setup(&e, 0);
        kb(&e, 0, KBM_KEY_TAB, 0);
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        CHECK(kbm_weapon_wheel_is_down(&e) == 1);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_L1));
        CHECK(kbm_weapon_wheel_is_down(&e) == 0);
        CHECK(e.wheel_latched == 0 && e.wheel_latch_presses == 0);
    }

    /* engine: on = tap latches open, tap closes (even held) */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_TAB, 0);                /* tap open */
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        kb(&e, 0, 0, 0);                          /* released: stays */
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        CHECK(kbm_weapon_wheel_is_down(&e) == 1);
        CHECK(e.wheel_latched == 1 && e.wheel_latch_presses == 1);
        kb(&e, 0, KBM_KEY_TAB, 0);                /* tap close, held */
        CHECK(!(frame(&e).buttons & KBM_BTN_L1));
        CHECK(kbm_weapon_wheel_is_down(&e) == 0);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_L1));
        CHECK(e.wheel_latched == 0 && e.wheel_latch_presses == 2);
        /* wheel combines with movement */
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, KBM_KEY_W, 0);
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L1) && f.ly < 128);
        kb(&e, 0, 0, 0);
    }

    /* L1 from another input preserved on the closing tap */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);   /* latched */
        kb(&e, 0, KBM_KEY_TAB, 0x1D /* Z */);            /* close + Z */
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        CHECK(e.wheel_latched == 0);
        kb(&e, 0, 0x1D /* Z */, 0);
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_L1));
    }

    /* Ctrl+Tab / Shift+Tab chords: no flip forming them,
     * revert if the modifier forms the chord after Tab */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0x01, 0, 0);                       /* Ctrl first */
        kb(&e, 0x01, KBM_KEY_TAB, 0);             /* chord, no flip */
        CHECK(e.wheel_latched == 0 && e.wheel_latch_presses == 0);
        kb(&e, 0, 0, 0);
        kb(&e, 0x02, KBM_KEY_TAB, 0);             /* Shift+Tab chord */
        CHECK(e.wheel_latched == 0 && e.wheel_latch_presses == 0);
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_TAB, 0);                /* plain tap: latch */
        CHECK(e.wheel_latched == 1 && e.wheel_latch_presses == 1);
        kb(&e, 0x01, KBM_KEY_TAB, 0);             /* chord after: revert */
        CHECK(e.wheel_latched == 0);
        CHECK(e.wheel_latch_presses == 0 && e.wheel_latch_cancels == 1);
        kb(&e, 0, 0, 0);
        /* latched, then chord with fresh Ctrl: latch survives
         * the chord but is silent while it runs */
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);   /* latched */
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        kb(&e, 0x01, KBM_KEY_TAB, 0);             /* chord, no flip */
        CHECK(e.wheel_latched == 1);
        CHECK(!(frame(&e).buttons & KBM_BTN_L1));
        kb(&e, 0, 0, 0);                          /* chord over: back */
        CHECK(frame(&e).buttons & KBM_BTN_L1);
    }

    /* contexts clear the latch: menu, pointer, mouse-dpad,
     * layer change, release-all; vehicle Tab still latches */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);
        CHECK(e.wheel_latched == 1);
        e.menu_mode = 1;
        frame(&e);
        CHECK(e.wheel_latched == 0 && e.wheel_latch_resets >= 1);
        e.menu_mode = 0;
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);
        CHECK(e.wheel_latched == 1);
        e.pointer_mode = 1;
        frame(&e);
        CHECK(e.wheel_latched == 0);
        e.pointer_mode = 0;
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);
        CHECK(e.wheel_latched == 1);
        e.map.mouse_dpad = 1;
        frame(&e);
        CHECK(e.wheel_latched == 0);
        e.map.mouse_dpad = 0;
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);
        CHECK(e.wheel_latched == 1);
        e.map.has_layers = 1;
        e.map.layers = KBM_LAYER_BIT(KBM_LAYER_VEHICLE) |
                       KBM_LAYER_BIT(KBM_LAYER_MAP);
        e.map.out_veh[KBM_KEY_TAB] = KBM_BTN_L1;
        e.map.out_map[KBM_KEY_TAB] = KBM_BTN_L1;
        kbm_set_layer(&e, KBM_LAYER_VEHICLE);     /* change clears */
        frame(&e);
        CHECK(e.wheel_latched == 0);
        /* vehicle wheel latches too (veh_holster is plain L1) */
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);
        CHECK(e.wheel_latched == 1);
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        /* map layer owns Tab: never latches, latch cleared */
        kbm_set_layer(&e, KBM_LAYER_MAP);
        frame(&e);
        CHECK(e.wheel_latched == 0);
        kb(&e, 0, KBM_KEY_TAB, 0);
        CHECK(e.wheel_latched == 0);
        kb(&e, 0, 0, 0);
        kbm_set_layer(&e, KBM_LAYER_FOOT);
        kb(&e, 0, KBM_KEY_TAB, 0); kb(&e, 0, 0, 0);
        CHECK(e.wheel_latched == 1);
        kbm_release_all(&e);
        CHECK(e.wheel_latched == 0);
    }

    /* Tab bound to L1+more is refused */
    {
        KbmEngine e; setup(&e, 1);
        e.map.out[KBM_KEY_TAB] = KBM_BTN_L1 | KBM_BTN_R1;
        kb(&e, 0, KBM_KEY_TAB, 0);
        CHECK(e.wheel_latched == 0 && e.wheel_latch_presses == 0);
        kb(&e, 0, 0, 0);
    }

    /* preference change mid-hold: reset suppresses held Tab */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_TAB, 0);                /* held, latched */
        CHECK(e.wheel_latched == 1);
        e.map.weapon_wheel_toggle = 0;
        kbm_weapon_wheel_toggle_reset(&e, 1);
        CHECK(e.wheel_latched == 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_L1));
        kb(&e, 0, 0, 0);                          /* release clears */
        kb(&e, 0, KBM_KEY_TAB, 0);                /* hold works again */
        CHECK(frame(&e).buttons & KBM_BTN_L1);
        kb(&e, 0, 0, 0);
    }

    printf("test_v91: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

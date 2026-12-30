/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v90 — toggle-crouch preference + engine latch tests.
 * Ctrl is plain crouch (Circle) on foot; in other layers Ctrl
 * keeps its own jobs and must never latch. Ctrl+key chords
 * (Ctrl+Tab weapon) are never a crouch toggle.
 */
#include "../src/kbm_v90.h"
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
/* modifiers: 0x01 = LCTRL, 0x10 = RCTRL, 0x02 = LSHIFT */
static void kb(KbmEngine *e, uint8_t mods, uint8_t k1, uint8_t k2) {
    uint8_t r[8] = {mods, 0, k1, k2, 0, 0, 0, 0};
    kbm_keyboard(e, 2, r, 8);
}
static void setup(KbmEngine *e, int toggle) {
    kbm_init(e);
    e->map.out[KBM_KEY_LCTRL] = KBM_BTN_CIRCLE;   /* crouch */
    e->map.out[KBM_KEY_W] = KBM_OUT_LS_UP;
    e->map.out[KBM_KEY_S] = KBM_OUT_LS_DOWN;
    e->map.out[KBM_KEY_C] = KBM_BTN_CIRCLE;       /* other Circle */
    e->map.chord_ctrl[KBM_KEY_TAB] = KBM_BTN_L1;  /* Ctrl+Tab weapon */
    e->map.chord_ctrl_layers[KBM_KEY_TAB] =
        (uint16_t)(KBM_LAYER_BIT(KBM_LAYER_FOOT) |
                   KBM_LAYER_BIT(KBM_LAYER_BOTH));
    e->map.crouch_toggle = toggle;
}

int main(void) {
    KbmV90State s;
    KbmV90Diag d;

    /* not_collected shape */
    kbm_v90_diag(NULL, 0, 1, 1, 9, 9, 9, &d);
    CHECK(d.collected == 0 && d.latch_active == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    kbm_v90_diag(&s, 0, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* default boot: off, hold Ctrl to crouch */
    kbm_v90_init(&s, 0);
    kbm_v90_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.collected == 1 && d.saved == 0 && d.live == 0);
    CHECK(d.restored == 1 && d.restored_on == 0);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.next_action_pt[0] != 0);

    /* saved on at boot: restored_on; latch verdict wins live */
    kbm_v90_init(&s, 1);
    kbm_v90_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.saved == 1 && d.live == 1 && d.restored_on == 1);
    CHECK(strcmp(d.verdict, "on_restored") == 0);
    kbm_v90_diag(&s, 1, 1, 0, 1, 0, 2, &d);
    CHECK(d.latch_active == 1 && d.physical_down == 0);
    CHECK(d.latch_presses == 1 && d.latch_cancels == 2);
    CHECK(strcmp(d.verdict, "crouch_latched") == 0);
    /* latch reported while preference off is never active */
    kbm_v90_init(&s, 0);
    kbm_v90_diag(&s, 1, 1, 1, 0, 0, 0, &d);
    CHECK(d.latch_active == 0 && d.physical_down == 1);

    /* any nonzero saved value normalizes to 1 */
    kbm_v90_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);
    kbm_v90_init(&s, -3);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on: save owed until recorded, never faked */
    kbm_v90_init(&s, 0);
    CHECK(kbm_v90_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.save_pending == 1 && s.toggles == 1);
    CHECK(s.restored == 0);
    kbm_v90_diag(&s, 1, 1, 0, 1, 0, 0, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    CHECK(kbm_v90_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1);
    kbm_v90_record_save(&s, 0);
    CHECK(s.saved == 0 && s.save_pending == 1 && s.saves_failed == 1);
    kbm_v90_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v90_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);
    CHECK(kbm_v90_set_live(&s, 0) == 1);
    kbm_v90_record_save(&s, 1);
    kbm_v90_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "off_saved") == 0);

    /* toggling back to the saved value clears the debt */
    kbm_v90_init(&s, 1);
    CHECK(kbm_v90_set_live(&s, 0) == 1 && s.save_pending == 1);
    CHECK(kbm_v90_set_live(&s, 1) == 1 && s.save_pending == 0);

    /* NULL safety */
    kbm_v90_init(NULL, 1);
    CHECK(kbm_v90_set_live(NULL, 1) == 0);
    kbm_v90_record_save(NULL, 1);
    kbm_v90_diag(&s, 1, 0, 0, 0, 0, 0, NULL);
    CHECK(kbm_crouch_is_down(NULL) == 0);
    kbm_crouch_toggle_reset(NULL, 1);

    /* config round-trip: crouch_toggle persists, default off,
     * old config without the key stays off (v89 identity) */
    {
        KbmConfig c;
        kbm_config_defaults(&c);
        CHECK(c.crouch_toggle == 0);
        c.crouch_toggle = 1;
        c.walk_toggle = 1;
        static char buf[131072];
        int n = kbm_config_write(&c, buf, sizeof(buf));
        CHECK(n > 0);
        CHECK(strstr(buf, "crouch_toggle=1") != NULL);
        CHECK(strstr(buf, "walk_toggle=1") != NULL);
        KbmConfig c2;
        kbm_config_defaults(&c2);
        kbm_config_parse(&c2, buf);
        CHECK(c2.crouch_toggle == 1 && c2.walk_toggle == 1);
        KbmConfig c3;
        kbm_config_defaults(&c3);
        kbm_config_parse(&c3, "[global]\nwalk_toggle=1\naim_toggle=1\n");
        CHECK(c3.crouch_toggle == 0 && c3.walk_toggle == 1);
    }

    /* engine: off = hold Ctrl (v89 identity) */
    {
        KbmEngine e; setup(&e, 0);
        kb(&e, 0x01, 0, 0);
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        CHECK(kbm_crouch_is_down(&e) == 1);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
        CHECK(kbm_crouch_is_down(&e) == 0);
        CHECK(e.crouch_latched == 0 && e.crouch_latch_presses == 0);
    }

    /* engine: on = tap latches, tap releases (even held) */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0x01, 0, 0);                       /* tap on */
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        kb(&e, 0, 0, 0);                          /* released: stays */
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        CHECK(kbm_crouch_is_down(&e) == 1);
        CHECK(e.crouch_latched == 1 && e.crouch_latch_presses == 1);
        kb(&e, 0x01, 0, 0);                       /* tap off, still held */
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
        CHECK(kbm_crouch_is_down(&e) == 0);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
        CHECK(e.crouch_latched == 0 && e.crouch_latch_presses == 2);
        /* crouch combines with movement */
        kb(&e, 0x01, 0, 0); kb(&e, 0, KBM_KEY_W, 0);
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_CIRCLE) && f.ly < 128);
        kb(&e, 0, 0, 0);
    }

    /* Circle from another input preserved on releasing tap */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0x01, 0, 0); kb(&e, 0, 0, 0);      /* latched */
        kb(&e, 0x01, KBM_KEY_C, 0);               /* releasing tap + C */
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        CHECK(e.crouch_latched == 0);
        kb(&e, 0, KBM_KEY_C, 0);
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        kb(&e, 0, 0, 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
    }

    /* Ctrl+Tab chord: no flip forming it, revert if formed after */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0, KBM_KEY_TAB, 0);                /* chord key first */
        kb(&e, 0x01, KBM_KEY_TAB, 0);             /* Ctrl forms chord */
        CHECK(e.crouch_latched == 0 && e.crouch_latch_presses == 0);
        kb(&e, 0, 0, 0);
        kb(&e, 0x01, 0, 0);                       /* plain tap: latch */
        CHECK(e.crouch_latched == 1 && e.crouch_latch_presses == 1);
        kb(&e, 0x01, KBM_KEY_TAB, 0);             /* chord after: revert */
        CHECK(e.crouch_latched == 0);
        CHECK(e.crouch_latch_presses == 0 && e.crouch_latch_cancels == 1);
        /* live chord silences crouch like a held Ctrl */
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
        kb(&e, 0, 0, 0);
        /* latched, then chord with fresh Ctrl press: latch
         * survives the chord but is silent while it runs */
        kb(&e, 0x01, 0, 0); kb(&e, 0, 0, 0);      /* latched */
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        kb(&e, 0, KBM_KEY_TAB, 0);
        kb(&e, 0x01, KBM_KEY_TAB, 0);             /* chord, no flip */
        CHECK(e.crouch_latched == 1);
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
        kb(&e, 0, 0, 0);                          /* chord over: back */
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
    }

    /* contexts clear the latch: menu, pointer, layer, release */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0x01, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.crouch_latched == 1);
        e.menu_mode = 1;
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
        CHECK(e.crouch_latched == 0 && e.crouch_latch_resets >= 1);
        e.menu_mode = 0;
        kb(&e, 0x01, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.crouch_latched == 1);
        e.pointer_mode = 1;
        frame(&e);
        CHECK(e.crouch_latched == 0);
        e.pointer_mode = 0;
        kb(&e, 0x01, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.crouch_latched == 1);
        e.map.has_layers = 1;
        e.map.layers = KBM_LAYER_BIT(KBM_LAYER_VEHICLE);
        e.map.out_veh[KBM_KEY_LCTRL] = KBM_BTN_CIRCLE;
        kbm_set_layer(&e, KBM_LAYER_VEHICLE);
        frame(&e);
        CHECK(e.crouch_latched == 0);
        /* vehicle Ctrl never latches */
        kb(&e, 0x01, 0, 0);
        CHECK(e.crouch_latched == 0);
        kb(&e, 0, 0, 0);
        kbm_set_layer(&e, KBM_LAYER_FOOT);
        kb(&e, 0x01, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.crouch_latched == 1);
        kbm_release_all(&e);
        CHECK(e.crouch_latched == 0);
    }

    /* Ctrl bound to Circle+more is refused; RCTRL works alone */
    {
        KbmEngine e; setup(&e, 1);
        e.map.out[KBM_KEY_LCTRL] = KBM_BTN_CIRCLE | KBM_BTN_SQUARE;
        kb(&e, 0x01, 0, 0);
        CHECK(e.crouch_latched == 0 && e.crouch_latch_presses == 0);
        kb(&e, 0, 0, 0);
        e.map.out[KBM_KEY_LCTRL] = 0;
        e.map.out[0xE4] = KBM_BTN_CIRCLE;
        kb(&e, 0x10, 0, 0);                       /* RCTRL tap */
        CHECK(e.crouch_latched == 1);
        kb(&e, 0, 0, 0);
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        kb(&e, 0x10, 0, 0);
        CHECK(e.crouch_latched == 0);
        kb(&e, 0, 0, 0);
    }

    /* preference change mid-hold: reset suppresses held Ctrl */
    {
        KbmEngine e; setup(&e, 1);
        kb(&e, 0x01, 0, 0);                       /* held, latched */
        CHECK(e.crouch_latched == 1);
        e.map.crouch_toggle = 0;
        kbm_crouch_toggle_reset(&e, 1);
        CHECK(e.crouch_latched == 0);
        CHECK(!(frame(&e).buttons & KBM_BTN_CIRCLE));
        kb(&e, 0, 0, 0);                          /* release clears */
        kb(&e, 0x01, 0, 0);                       /* hold works again */
        CHECK(frame(&e).buttons & KBM_BTN_CIRCLE);
        kb(&e, 0, 0, 0);
    }

    printf("test_v90: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

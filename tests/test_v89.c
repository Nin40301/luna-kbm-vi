/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v89 — toggle-walk preference + engine latch tests.
 * W is plain forward (LS_UP) on foot; in a vehicle W is the
 * accelerator and must never latch (no auto-accelerate).
 */
#include "../src/kbm_v89.h"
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
static KbmFrame frame_at(KbmEngine *e, uint64_t ms) {
    KbmFrame f;
    T = ms * MS;
    kbm_frame(e, T, &f);
    return f;
}
/* modifiers: 0x01 = LCTRL, 0x02 = LSHIFT; keys: up to 2 codes */
static void kb(KbmEngine *e, uint8_t mods, uint8_t k1, uint8_t k2) {
    uint8_t r[8] = {mods, 0, k1, k2, 0, 0, 0, 0};
    kbm_keyboard(e, 2, r, 8);
}
static void setup(KbmEngine *e, int toggle) {
    kbm_init(e);
    e->map.out[KBM_KEY_W] = KBM_OUT_LS_UP;
    e->map.out[KBM_KEY_S] = KBM_OUT_LS_DOWN;
    e->map.out[KBM_KEY_A] = KBM_OUT_LS_LEFT;
    e->map.out[KBM_KEY_D] = KBM_OUT_LS_RIGHT;
    e->map.out[KBM_KEY_UP] = KBM_OUT_LS_UP;    /* arrow: other forward */
    e->map.out[KBM_KEY_LSHIFT] = KBM_BTN_L3 | KBM_OUT_RUN_PULSE;
    e->map.shift_mode = 1;
    e->map.walk_toggle = toggle;
}

int main(void) {
    KbmV89State s;
    KbmV89Diag d;

    /* not_collected shape */
    kbm_v89_diag(NULL, 0, 1, 1, 9, 9, 9, &d);
    CHECK(d.collected == 0 && d.latch_active == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    kbm_v89_diag(&s, 0, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* default boot: off, hold W to walk */
    kbm_v89_init(&s, 0);
    kbm_v89_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.collected == 1 && d.saved == 0 && d.live == 0);
    CHECK(d.restored == 1 && d.restored_on == 0);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.next_action_pt[0] != 0);

    /* saved on at boot: restored_on; latch verdict wins live */
    kbm_v89_init(&s, 1);
    kbm_v89_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(d.saved == 1 && d.live == 1 && d.restored_on == 1);
    CHECK(strcmp(d.verdict, "on_restored") == 0);
    kbm_v89_diag(&s, 1, 1, 0, 1, 0, 2, &d);
    CHECK(d.latch_active == 1 && d.physical_down == 0);
    CHECK(d.latch_presses == 1 && d.latch_cancels == 2);
    CHECK(strcmp(d.verdict, "walk_latched") == 0);
    /* latch reported while preference off is never active */
    kbm_v89_init(&s, 0);
    kbm_v89_diag(&s, 1, 1, 1, 0, 0, 0, &d);
    CHECK(d.latch_active == 0 && d.physical_down == 1);

    /* any nonzero saved value normalizes to 1 */
    kbm_v89_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);
    kbm_v89_init(&s, -3);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on: save owed until recorded, never faked */
    kbm_v89_init(&s, 0);
    CHECK(kbm_v89_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.save_pending == 1 && s.toggles == 1);
    CHECK(s.restored == 0);
    kbm_v89_diag(&s, 1, 1, 0, 1, 0, 0, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    CHECK(kbm_v89_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1);
    kbm_v89_record_save(&s, 0);
    CHECK(s.saved == 0 && s.save_pending == 1 && s.saves_failed == 1);
    kbm_v89_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v89_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);
    CHECK(kbm_v89_set_live(&s, 0) == 1);
    kbm_v89_record_save(&s, 1);
    kbm_v89_diag(&s, 1, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "off_saved") == 0);

    /* toggling back to the saved value clears the debt */
    kbm_v89_init(&s, 1);
    CHECK(kbm_v89_set_live(&s, 0) == 1 && s.save_pending == 1);
    CHECK(kbm_v89_set_live(&s, 1) == 1 && s.save_pending == 0);

    /* NULL safety */
    kbm_v89_init(NULL, 1);
    CHECK(kbm_v89_set_live(NULL, 1) == 0);
    kbm_v89_record_save(NULL, 1);
    kbm_v89_diag(&s, 1, 0, 0, 0, 0, 0, NULL);
    CHECK(kbm_walk_is_down(NULL) == 0);
    kbm_walk_toggle_reset(NULL, 1);

    /* config round-trip: walk_toggle persists, default off,
     * old config without the key stays off (v88 identity) */
    {
        KbmConfig c;
        kbm_config_defaults(&c);
        CHECK(c.walk_toggle == 0);
        c.walk_toggle = 1;
        c.sprint_toggle = 1;
        static char buf[131072];
        int n = kbm_config_write(&c, buf, sizeof(buf));
        CHECK(n > 0);
        CHECK(strstr(buf, "walk_toggle=1") != NULL);
        CHECK(strstr(buf, "sprint_toggle=1") != NULL);
        KbmConfig c2;
        kbm_config_defaults(&c2);
        kbm_config_parse(&c2, buf);
        CHECK(c2.walk_toggle == 1 && c2.sprint_toggle == 1);
        KbmConfig c3;
        kbm_config_defaults(&c3);
        kbm_config_parse(&c3, "[global]\nsprint_toggle=1\naim_toggle=1\n");
        CHECK(c3.walk_toggle == 0 && c3.sprint_toggle == 1);
    }

    /* engine OFF: exact v88 hold behaviour */
    {
        KbmEngine e; setup(&e, 0); T = 1000 * MS;
        kb(&e, 0, KBM_KEY_W, 0);
        KbmFrame f = frame(&e);
        CHECK(f.ly == 1 && e.walk_latched == 0);
        CHECK(kbm_walk_is_down(&e) == 1);
        kb(&e, 0, 0, 0);
        f = frame(&e);
        CHECK(f.ly == 128);
        CHECK(kbm_walk_is_down(&e) == 0 && e.walk_latch_presses == 0);
        /* S back, A/D strafe untouched */
        kb(&e, 0, KBM_KEY_S, 0);
        CHECK(frame(&e).ly == 255);
        kb(&e, 0, KBM_KEY_A, 0);
        f = frame(&e);
        CHECK(f.lx == 1 && f.ly == 128);
        kb(&e, 0, 0, 0);
    }

    /* engine ON: tap latches forward, tap releases */
    {
        KbmEngine e; setup(&e, 1); T = 2000 * MS;
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(e.walk_latched == 1 && e.walk_latch_presses == 1);
        CHECK(frame(&e).ly == 1);
        kb(&e, 0, 0, 0); /* release W: forward stays */
        KbmFrame f = frame(&e);
        CHECK(f.ly == 1 && kbm_walk_is_down(&e) == 1);
        CHECK(kbm_is_down(&e, KBM_KEY_W) == 0);
        /* A/D strafe combines: diagonals still diagonal */
        kb(&e, 0, KBM_KEY_A, 0);
        f = frame(&e);
        CHECK(f.ly < 128 && f.lx < 128);
        kb(&e, 0, KBM_KEY_D, 0);
        f = frame(&e);
        CHECK(f.ly < 128 && f.lx > 128);
        kb(&e, 0, 0, 0);
        CHECK(frame(&e).ly == 1);
        /* second tap releases at once, even while still held */
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(e.walk_latched == 0 && e.walk_latch_presses == 2);
        f = frame(&e);
        CHECK(f.ly == 128 && kbm_walk_is_down(&e) == 0);
        kb(&e, 0, 0, 0);
        CHECK(frame(&e).ly == 128);
    }

    /* S cancels the latch and moves back; no latch-on over S */
    {
        KbmEngine e; setup(&e, 1); T = 3000 * MS;
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.walk_latched == 1);
        kb(&e, 0, KBM_KEY_S, 0);
        CHECK(e.walk_latched == 0 && e.walk_latch_cancels == 1);
        CHECK(frame(&e).ly == 255); /* back wins */
        /* W over held S does not latch on */
        kb(&e, 0, KBM_KEY_S, KBM_KEY_W);
        CHECK(e.walk_latched == 0 && e.walk_latch_presses == 1);
        kb(&e, 0, KBM_KEY_W, 0); /* S released, W still held: no flip */
        CHECK(e.walk_latched == 0);
        CHECK(frame(&e).ly == 128); /* releasing-tap suppression */
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_W, 0); /* fresh tap latches */
        CHECK(e.walk_latched == 1);
        kb(&e, 0, 0, 0);
    }

    /* other forward input survives the releasing tap */
    {
        KbmEngine e; setup(&e, 1); T = 4000 * MS;
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);   /* latched */
        kb(&e, 0, KBM_KEY_UP, 0);                    /* arrow up */
        kb(&e, 0, KBM_KEY_UP, KBM_KEY_W);            /* unlatch, held */
        CHECK(e.walk_latched == 0);
        CHECK(frame(&e).ly == 1);                    /* arrow still fwd */
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(frame(&e).ly == 128);                  /* W held, off */
        kb(&e, 0, 0, 0);
    }

    /* walk latch + sprint latch together: auto-forward is
     * movement, so toggle sprint pulses and re-pulses */
    {
        KbmEngine e; setup(&e, 1); e.map.sprint_toggle = 1;
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);    /* walk latched */
        CHECK(e.walk_latched == 1);
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);         /* sprint latched */
        CHECK(e.sprint_latched == 1);
        KbmFrame f = frame_at(&e, 5000);
        CHECK(f.ly == 1 && (f.buttons & KBM_BTN_L3) != 0);
        f = frame_at(&e, 5300);                      /* pulse done */
        CHECK(f.ly == 1 && (f.buttons & KBM_BTN_L3) == 0);
        CHECK(e.walk_latched == 1 && e.sprint_latched == 1);
        kb(&e, 0, 0, 0);
    }

    /* Ctrl/Shift+W chord press is not a walk toggle */
    {
        KbmEngine e; setup(&e, 1); T = 6000 * MS;
        e.map.chord_shift[KBM_KEY_W] = KBM_BTN_R1;
        e.map.chord_shift_layers[KBM_KEY_W] =
            (uint16_t)(KBM_LAYER_BIT(KBM_LAYER_FOOT) |
                       KBM_LAYER_BIT(KBM_LAYER_BOTH));
        e.map.chord_ctrl[KBM_KEY_W] = KBM_BTN_L1;
        e.map.chord_ctrl_layers[KBM_KEY_W] =
            (uint16_t)(KBM_LAYER_BIT(KBM_LAYER_FOOT) |
                       KBM_LAYER_BIT(KBM_LAYER_BOTH));
        kb(&e, 0x02, KBM_KEY_W, 0); /* Shift+W chord */
        CHECK(e.walk_latched == 0 && e.walk_latch_presses == 0);
        kb(&e, 0, 0, 0);
        kb(&e, 0x01, KBM_KEY_W, 0); /* Ctrl+W chord */
        CHECK(e.walk_latched == 0 && e.walk_latch_presses == 0);
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_W, 0);    /* plain W still latches */
        CHECK(e.walk_latched == 1);
        kb(&e, 0, 0, 0);
    }

    /* safety clears: menu, pointer, mouse-dpad, every
     * non-foot layer (vehicle W never auto-accelerates),
     * suppress, release-all, disconnect */
    {
        KbmEngine e; setup(&e, 1); T = 7000 * MS;
        e.map.has_layers = 1;
        e.map.layers = KBM_LAYER_BIT(KBM_LAYER_VEHICLE) |
                       KBM_LAYER_BIT(KBM_LAYER_PASSENGER) |
                       KBM_LAYER_BIT(KBM_LAYER_SWIM) |
                       KBM_LAYER_BIT(KBM_LAYER_BIKE) |
                       KBM_LAYER_BIT(KBM_LAYER_MOTO) |
                       KBM_LAYER_BIT(KBM_LAYER_AIR) |
                       KBM_LAYER_BIT(KBM_LAYER_BOAT) |
                       KBM_LAYER_BIT(KBM_LAYER_MAP);
        e.map.out_veh[KBM_KEY_W] = KBM_BTN_R2;       /* accelerate */
        e.map.out_passenger[KBM_KEY_W] = KBM_OUT_LS_UP;
        e.map.out_swim[KBM_KEY_W] = KBM_OUT_LS_UP;
        e.map.out_bike[KBM_KEY_W] = KBM_BTN_R2;
        e.map.out_moto[KBM_KEY_W] = KBM_BTN_R2;
        e.map.out_air[KBM_KEY_W] = KBM_OUT_LS_DOWN;  /* pitch */
        e.map.out_boat[KBM_KEY_W] = KBM_BTN_R2;
        e.map.out_map[KBM_KEY_W] = KBM_BTN_UP;

        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.walk_latched == 1);
        e.menu_mode = 1;
        frame(&e);
        CHECK(e.walk_latched == 0 && e.walk_latch_resets >= 1);
        e.menu_mode = 0;
        CHECK(frame(&e).ly == 128); /* no resurrect */
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.walk_latched == 1);
        e.pointer_mode = 1;
        frame(&e);
        CHECK(e.walk_latched == 0);
        e.pointer_mode = 0;
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.walk_latched == 1);
        e.map.mouse_dpad = 1;
        frame(&e);
        CHECK(e.walk_latched == 0);
        e.map.mouse_dpad = 0;
        static const int layers[] = {KBM_LAYER_VEHICLE, KBM_LAYER_PASSENGER,
            KBM_LAYER_SWIM, KBM_LAYER_BIKE, KBM_LAYER_MOTO, KBM_LAYER_AIR,
            KBM_LAYER_BOAT, KBM_LAYER_MAP};
        for (size_t i = 0; i < sizeof(layers) / sizeof(layers[0]); ++i) {
            kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0); /* latch on foot */
            CHECK(e.walk_latched == 1);
            kbm_set_layer(&e, layers[i]);
            CHECK(e.walk_latched == 0);               /* cleared crossing */
            uint64_t presses = e.walk_latch_presses;
            kb(&e, 0, KBM_KEY_W, 0);                  /* W in that layer */
            CHECK(e.walk_latched == 0);
            CHECK(e.walk_latch_presses == presses);
            kb(&e, 0, 0, 0);
            kbm_set_layer(&e, KBM_LAYER_FOOT);
            CHECK(frame(&e).ly == 128);
        }
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.walk_latched == 1);
        kbm_suppress_all(&e);
        CHECK(e.walk_latched == 0);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.walk_latched == 1);
        kbm_release_all(&e);
        CHECK(e.walk_latched == 0);
        kb(&e, 0, KBM_KEY_W, 0); kb(&e, 0, 0, 0);
        CHECK(e.walk_latched == 1);
        kbm_disconnect(&e, 2);
        CHECK(e.walk_latched == 0);
    }

    /* preference change mid-hold: held W is suppressed */
    {
        KbmEngine e; setup(&e, 0); T = 8000 * MS;
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(frame(&e).ly == 1);
        e.map.walk_toggle = 1;
        kbm_walk_toggle_reset(&e, 1);
        CHECK(frame(&e).ly == 128);
        CHECK(kbm_walk_is_down(&e) == 0);
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_W, 0); /* fresh press latches */
        CHECK(e.walk_latched == 1);
        CHECK(frame(&e).ly == 1);
        /* turning it off while latched+held also clears at once */
        e.map.walk_toggle = 0;
        kbm_walk_toggle_reset(&e, 1);
        CHECK(e.walk_latched == 0);
        CHECK(frame(&e).ly == 128);
        kb(&e, 0, 0, 0);
    }

    /* W that is not (only) forward never latches */
    {
        KbmEngine e; setup(&e, 1); T = 9000 * MS;
        e.map.out[KBM_KEY_W] = KBM_BTN_R2;               /* other job */
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(e.walk_latched == 0 && e.walk_latch_presses == 0);
        CHECK((frame(&e).buttons & KBM_BTN_R2) != 0);    /* hold identity */
        kb(&e, 0, 0, 0);
        e.map.out[KBM_KEY_W] = KBM_OUT_LS_UP | KBM_BTN_R1; /* fwd + other */
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK(e.walk_latched == 0 && e.walk_latch_presses == 0);
        kb(&e, 0, 0, 0);
        CHECK(frame(&e).ly == 128);
    }

    printf("test_v89: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

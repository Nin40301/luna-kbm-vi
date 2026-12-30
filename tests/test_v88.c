/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v88 — toggle-sprint preference + engine latch tests.
 * Shift runs two ways in this engine and both are covered:
 * plain held L3 (generic profiles) and L3+RUN_PULSE (GTA VI foot,
 * momentary L3 click shaped by shift_mode).
 */
#include "../src/kbm_v88.h"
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
/* modifiers: 0x02 = LSHIFT, 0x20 = RSHIFT; keys: up to 2 codes */
static void kb(KbmEngine *e, uint8_t mods, uint8_t k1, uint8_t k2) {
    uint8_t r[8] = {mods, 0, k1, k2, 0, 0, 0, 0};
    kbm_keyboard(e, 2, r, 8);
}
static void setup(KbmEngine *e, int toggle, int pulse) {
    kbm_init(e);
    uint64_t run = pulse ? (KBM_BTN_L3 | KBM_OUT_RUN_PULSE) : KBM_BTN_L3;
    e->map.out[KBM_KEY_LSHIFT] = run;   /* foot run */
    e->map.out[0xE5] = run;             /* RSHIFT too */
    e->map.out[KBM_KEY_W] = KBM_OUT_LS_UP;
    e->map.out[0x04] = KBM_OUT_LS_LEFT; /* A */
    e->map.out[0x17] = KBM_BTN_L3;      /* T: other L3 */
    e->map.shift_mode = 1;              /* one 120 ms L3 click */
    e->map.sprint_toggle = toggle;
}

int main(void) {
    KbmV88State s;
    KbmV88Diag d;

    /* not_collected shape */
    kbm_v88_diag(NULL, 0, 1, 1, 9, 9, &d);
    CHECK(d.collected == 0 && d.latch_active == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    kbm_v88_diag(&s, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* default boot: off, hold Shift to run */
    kbm_v88_init(&s, 0);
    kbm_v88_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(d.collected == 1 && d.saved == 0 && d.live == 0);
    CHECK(d.restored == 1 && d.restored_on == 0);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.next_action_pt[0] != 0);

    /* saved on at boot: restored_on; latch verdict wins live */
    kbm_v88_init(&s, 1);
    kbm_v88_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(d.saved == 1 && d.live == 1 && d.restored_on == 1);
    CHECK(strcmp(d.verdict, "on_restored") == 0);
    kbm_v88_diag(&s, 1, 1, 0, 1, 0, &d);
    CHECK(d.latch_active == 1 && d.physical_down == 0);
    CHECK(d.latch_presses == 1);
    CHECK(strcmp(d.verdict, "sprint_latched") == 0);
    /* latch reported while preference off is never active */
    kbm_v88_init(&s, 0);
    kbm_v88_diag(&s, 1, 1, 1, 0, 0, &d);
    CHECK(d.latch_active == 0 && d.physical_down == 1);

    /* any nonzero saved value normalizes to 1 */
    kbm_v88_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);
    kbm_v88_init(&s, -3);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on: save owed until recorded, never faked */
    kbm_v88_init(&s, 0);
    CHECK(kbm_v88_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.save_pending == 1 && s.toggles == 1);
    CHECK(s.restored == 0);
    kbm_v88_diag(&s, 1, 1, 0, 1, 0, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    CHECK(kbm_v88_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1);
    kbm_v88_record_save(&s, 0);
    CHECK(s.saved == 0 && s.save_pending == 1 && s.saves_failed == 1);
    kbm_v88_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v88_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);
    CHECK(kbm_v88_set_live(&s, 0) == 1);
    kbm_v88_record_save(&s, 1);
    kbm_v88_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "off_saved") == 0);

    /* toggling back to the saved value clears the debt */
    kbm_v88_init(&s, 1);
    CHECK(kbm_v88_set_live(&s, 0) == 1 && s.save_pending == 1);
    CHECK(kbm_v88_set_live(&s, 1) == 1 && s.save_pending == 0);

    /* NULL safety */
    kbm_v88_init(NULL, 1);
    CHECK(kbm_v88_set_live(NULL, 1) == 0);
    kbm_v88_record_save(NULL, 1);
    kbm_v88_diag(&s, 1, 0, 0, 0, 0, NULL);
    CHECK(kbm_sprint_is_down(NULL) == 0);
    kbm_sprint_toggle_reset(NULL, 1);

    /* config round-trip: sprint_toggle persists, default off,
     * old config without the key stays off (v87 identity) */
    {
        KbmConfig c;
        kbm_config_defaults(&c);
        CHECK(c.sprint_toggle == 0);
        c.sprint_toggle = 1;
        c.aim_toggle = 1;
        static char buf[131072];
        int n = kbm_config_write(&c, buf, sizeof(buf));
        CHECK(n > 0);
        CHECK(strstr(buf, "sprint_toggle=1") != NULL);
        CHECK(strstr(buf, "aim_toggle=1") != NULL);
        KbmConfig c2;
        kbm_config_defaults(&c2);
        kbm_config_parse(&c2, buf);
        CHECK(c2.sprint_toggle == 1 && c2.aim_toggle == 1);
        KbmConfig c3;
        kbm_config_defaults(&c3);
        kbm_config_parse(&c3, "[global]\naim_toggle=1\ntv_readable=1\n");
        CHECK(c3.sprint_toggle == 0 && c3.aim_toggle == 1);
    }

    /* engine OFF, plain L3: exact v87 hold behaviour */
    {
        KbmEngine e; setup(&e, 0, 0); T = 1000 * MS;
        kb(&e, 0x02, KBM_KEY_W, 0);
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L3) != 0 && f.ly == 1);
        CHECK(kbm_sprint_is_down(&e) == 1 && e.sprint_latched == 0);
        kb(&e, 0, KBM_KEY_W, 0);
        f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L3) == 0 && f.ly == 1);
        CHECK(kbm_sprint_is_down(&e) == 0 && e.sprint_latch_presses == 0);
        kb(&e, 0, 0, 0);
    }

    /* engine OFF, RUN_PULSE: exact v87 pulse timing */
    {
        KbmEngine e; setup(&e, 0, 1);
        kb(&e, 0x02, KBM_KEY_W, 0);
        CHECK((frame_at(&e, 2000).buttons & KBM_BTN_L3) != 0);
        CHECK((frame_at(&e, 2100).buttons & KBM_BTN_L3) != 0);
        { KbmFrame f = frame_at(&e, 2200); /* held, L3 cut... */
          CHECK((f.buttons & KBM_BTN_L3) == 0 && f.ly == 1); } /* ...WASD alive */
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK((frame_at(&e, 2300).buttons & KBM_BTN_L3) == 0);
        kb(&e, 0x02, KBM_KEY_W, 0); /* fresh press pulses again */
        CHECK((frame_at(&e, 2400).buttons & KBM_BTN_L3) != 0);
        CHECK(e.sprint_latched == 0 && e.sprint_latch_presses == 0);
        kb(&e, 0, 0, 0);
    }

    /* engine ON, plain L3: tap latches, tap releases */
    {
        KbmEngine e; setup(&e, 1, 0); T = 3000 * MS;
        kb(&e, 0x02, KBM_KEY_W, 0);
        CHECK(e.sprint_latched == 1 && e.sprint_latch_presses == 1);
        CHECK((frame(&e).buttons & KBM_BTN_L3) != 0);
        kb(&e, 0, KBM_KEY_W, 0); /* release Shift: running stays */
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L3) != 0 && f.ly == 1);
        CHECK(kbm_sprint_is_down(&e) == 1);
        CHECK(kbm_is_down(&e, KBM_KEY_LSHIFT) == 0);
        /* WASD untouched while latched: diagonal still diagonal */
        kb(&e, 0, KBM_KEY_W, 0x04);
        f = frame(&e);
        CHECK(f.ly < 128 && f.lx < 128 && (f.buttons & KBM_BTN_L3) != 0);
        kb(&e, 0, KBM_KEY_W, 0);
        /* second tap releases at once, even while still held */
        kb(&e, 0x02, KBM_KEY_W, 0);
        CHECK(e.sprint_latched == 0 && e.sprint_latch_presses == 2);
        f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L3) == 0 && f.ly == 1);
        CHECK(kbm_sprint_is_down(&e) == 0);
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L3) == 0);
        /* RSHIFT flips the same latch */
        kb(&e, 0x20, KBM_KEY_W, 0);
        CHECK(e.sprint_latched == 1);
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L3) != 0);
        kb(&e, 0, 0, 0);
    }

    /* other L3 input survives the releasing tap */
    {
        KbmEngine e; setup(&e, 1, 0); T = 4000 * MS;
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);      /* latched */
        kb(&e, 0, 0x17, 0);                       /* T = L3 */
        kb(&e, 0x02, 0x17, 0);                    /* unlatch, held */
        CHECK(e.sprint_latched == 0);
        CHECK((frame(&e).buttons & KBM_BTN_L3) != 0); /* T still L3 */
        kb(&e, 0x02, 0, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L3) == 0); /* Shift held, off */
        kb(&e, 0, 0, 0);
    }

    /* engine ON, RUN_PULSE (GTA VI foot): logical held Shift.
     * Pulse timing follows shift_mode; movement restarting
     * re-pulses because the game cancels sprint on stick stop. */
    {
        KbmEngine e; setup(&e, 1, 1);
        kb(&e, 0x02, KBM_KEY_W, 0);
        CHECK(e.sprint_latched == 1);
        CHECK((frame_at(&e, 5000).buttons & KBM_BTN_L3) != 0);
        kb(&e, 0, KBM_KEY_W, 0); /* release Shift mid-crossing */
        CHECK((frame_at(&e, 5100).buttons & KBM_BTN_L3) != 0);
        KbmFrame f = frame_at(&e, 5300);
        CHECK((f.buttons & KBM_BTN_L3) == 0 && f.ly == 1); /* pulse done */
        CHECK(e.sprint_latched == 1 && kbm_sprint_is_down(&e) == 1);
        kb(&e, 0, 0, 0);         /* stop moving */
        frame_at(&e, 5400);
        kb(&e, 0, KBM_KEY_W, 0); /* move again: fresh L3 click */
        CHECK((frame_at(&e, 5500).buttons & KBM_BTN_L3) != 0);
        CHECK((frame_at(&e, 5800).buttons & KBM_BTN_L3) == 0);
        /* second tap releases: no pulse on later movement */
        kb(&e, 0x02, KBM_KEY_W, 0);
        CHECK(e.sprint_latched == 0 && e.sprint_latch_presses == 2);
        CHECK((frame_at(&e, 5900).buttons & KBM_BTN_L3) == 0);
        kb(&e, 0, 0, 0);
        frame_at(&e, 6000);
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK((frame_at(&e, 6100).buttons & KBM_BTN_L3) == 0);
        kb(&e, 0, 0, 0);
    }

    /* latched while stationary, then move: re-pulse on movement */
    {
        KbmEngine e; setup(&e, 1, 1);
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK((frame_at(&e, 7000).buttons & KBM_BTN_L3) != 0);
        CHECK((frame_at(&e, 7300).buttons & KBM_BTN_L3) == 0);
        kb(&e, 0, KBM_KEY_W, 0);
        KbmFrame f = frame_at(&e, 7400);
        CHECK((f.buttons & KBM_BTN_L3) != 0 && f.ly == 1);
        kb(&e, 0, 0, 0);
    }

    /* shift_mode 0 (hold) and 2 (double click) follow the latch */
    {
        KbmEngine e; setup(&e, 1, 1); e.map.shift_mode = 0;
        kb(&e, 0x02, KBM_KEY_W, 0); kb(&e, 0, KBM_KEY_W, 0);
        CHECK((frame_at(&e, 8000).buttons & KBM_BTN_L3) != 0);
        CHECK((frame_at(&e, 9000).buttons & KBM_BTN_L3) != 0); /* held */
        kb(&e, 0x02, KBM_KEY_W, 0); /* unlatch while held */
        CHECK((frame_at(&e, 9100).buttons & KBM_BTN_L3) == 0);
        kb(&e, 0, 0, 0);
    }
    {
        KbmEngine e; setup(&e, 1, 1); e.map.shift_mode = 2;
        kb(&e, 0x02, KBM_KEY_W, 0); kb(&e, 0, KBM_KEY_W, 0);
        CHECK((frame_at(&e, 10000).buttons & KBM_BTN_L3) != 0);
        CHECK((frame_at(&e, 10160).buttons & KBM_BTN_L3) == 0); /* gap */
        CHECK((frame_at(&e, 10260).buttons & KBM_BTN_L3) != 0); /* 2nd */
        CHECK((frame_at(&e, 10400).buttons & KBM_BTN_L3) == 0);
        CHECK(e.sprint_latched == 1);
        kb(&e, 0, 0, 0);
    }

    /* Shift+key chord is not a sprint toggle (either direction) */
    {
        KbmEngine e; setup(&e, 1, 0); T = 11000 * MS;
        e.map.chord_shift[0x2B] = KBM_OUT_WEAPON_PREV; /* Shift+Tab */
        e.map.chord_shift_layers[0x2B] =
            (uint16_t)(KBM_LAYER_BIT(KBM_LAYER_FOOT) |
                       KBM_LAYER_BIT(KBM_LAYER_BOTH));
        kb(&e, 0x02, 0x2B, 0); /* chord in one report */
        CHECK(e.sprint_latched == 0 && e.sprint_latch_presses == 0);
        kb(&e, 0, 0, 0);
        /* Tab held first, then Shift: still the chord */
        kb(&e, 0, 0x2B, 0);
        kb(&e, 0x02, 0x2B, 0);
        CHECK(e.sprint_latched == 0 && e.sprint_latch_presses == 0);
        kb(&e, 0, 0, 0);
        /* latched, then Shift+Tab: latch survives the chord,
         * silenced during it, back after */
        kb(&e, 0x02, KBM_KEY_W, 0); kb(&e, 0, KBM_KEY_W, 0);
        CHECK(e.sprint_latched == 1);
        kb(&e, 0x02, KBM_KEY_W, 0x2B);
        CHECK(e.sprint_latched == 1);
        CHECK((frame(&e).buttons & KBM_BTN_L3) == 0); /* chord owns Shift */
        kb(&e, 0, KBM_KEY_W, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L3) != 0); /* latch resumes */
        kb(&e, 0, 0, 0);
    }

    /* safety clears: menu, pointer, mouse-dpad, layer,
     * suppress, release-all, disconnect */
    {
        KbmEngine e; setup(&e, 1, 0); T = 12000 * MS;
        e.map.has_layers = 1;
        e.map.layers = KBM_LAYER_BIT(KBM_LAYER_VEHICLE) |
                       KBM_LAYER_BIT(KBM_LAYER_PASSENGER) |
                       KBM_LAYER_BIT(KBM_LAYER_SWIM) |
                       KBM_LAYER_BIT(KBM_LAYER_BIKE) |
                       KBM_LAYER_BIT(KBM_LAYER_MOTO) |
                       KBM_LAYER_BIT(KBM_LAYER_AIR);
        e.map.out_veh[KBM_KEY_LSHIFT] = 0;              /* car: inert */
        e.map.out_passenger[KBM_KEY_LSHIFT] = 0;        /* passenger */
        e.map.out_swim[KBM_KEY_LSHIFT] = KBM_BTN_L3 | KBM_OUT_RUN_PULSE;
        e.map.out_bike[KBM_KEY_LSHIFT] = KBM_BTN_CROSS; /* pedal hard */
        e.map.out_moto[KBM_KEY_LSHIFT] = KBM_OUT_LS_UP; /* lean fwd */
        e.map.out_air[KBM_KEY_LSHIFT] = KBM_BTN_L3;     /* gear */

        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 1);
        e.menu_mode = 1;
        CHECK((frame(&e).buttons & KBM_BTN_L3) == 0);
        CHECK(e.sprint_latched == 0 && e.sprint_latch_resets >= 1);
        e.menu_mode = 0;
        CHECK((frame(&e).buttons & KBM_BTN_L3) == 0); /* no resurrect */
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 1);
        e.pointer_mode = 1;
        frame(&e);
        CHECK(e.sprint_latched == 0);
        e.pointer_mode = 0;
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 1);
        e.map.mouse_dpad = 1;
        frame(&e);
        CHECK(e.sprint_latched == 0);
        e.map.mouse_dpad = 0;
        /* every non-foot layer: Shift keeps its job, never latches */
        static const int layers[] = {KBM_LAYER_VEHICLE, KBM_LAYER_PASSENGER,
            KBM_LAYER_SWIM, KBM_LAYER_BIKE, KBM_LAYER_MOTO, KBM_LAYER_AIR};
        for (size_t i = 0; i < sizeof(layers) / sizeof(layers[0]); ++i) {
            kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0); /* latch on foot */
            CHECK(e.sprint_latched == 1);
            kbm_set_layer(&e, layers[i]);
            CHECK(e.sprint_latched == 0);        /* cleared crossing */
            uint64_t presses = e.sprint_latch_presses;
            kb(&e, 0x02, 0, 0);                  /* Shift in that layer */
            CHECK(e.sprint_latched == 0);
            CHECK(e.sprint_latch_presses == presses);
            kb(&e, 0, 0, 0);
            kbm_set_layer(&e, KBM_LAYER_FOOT);
            CHECK((frame(&e).buttons & KBM_BTN_L3) == 0);
        }
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 1);
        kbm_suppress_all(&e);
        CHECK(e.sprint_latched == 0);
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 1);
        kbm_release_all(&e);
        CHECK(e.sprint_latched == 0);
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 1);
        kbm_disconnect(&e, 2);
        CHECK(e.sprint_latched == 0);
    }

    /* preference change mid-hold: held Shift is suppressed */
    {
        KbmEngine e; setup(&e, 0, 0); T = 13000 * MS;
        kb(&e, 0x02, KBM_KEY_W, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L3) != 0);
        e.map.sprint_toggle = 1;
        kbm_sprint_toggle_reset(&e, 1);
        CHECK((frame(&e).buttons & KBM_BTN_L3) == 0);
        CHECK(kbm_sprint_is_down(&e) == 0);
        kb(&e, 0, KBM_KEY_W, 0);
        kb(&e, 0x02, KBM_KEY_W, 0); /* fresh press latches */
        CHECK(e.sprint_latched == 1);
        CHECK((frame(&e).buttons & KBM_BTN_L3) != 0);
        /* turning it off while latched+held also clears at once */
        e.map.sprint_toggle = 0;
        kbm_sprint_toggle_reset(&e, 1);
        CHECK(e.sprint_latched == 0);
        CHECK((frame(&e).buttons & KBM_BTN_L3) == 0);
        kb(&e, 0, 0, 0);
    }

    /* Shift that is not (only) sprint never latches */
    {
        KbmEngine e; setup(&e, 1, 0); T = 14000 * MS;
        e.map.out[KBM_KEY_LSHIFT] = KBM_BTN_R1;      /* other job */
        e.map.out[0xE5] = KBM_BTN_L3 | KBM_BTN_R1;   /* L3 + other */
        kb(&e, 0x02, 0, 0);
        CHECK(e.sprint_latched == 0 && e.sprint_latch_presses == 0);
        CHECK((frame(&e).buttons & KBM_BTN_R1) != 0); /* hold identity */
        kb(&e, 0, 0, 0);
        kb(&e, 0x20, 0, 0);
        CHECK(e.sprint_latched == 0 && e.sprint_latch_presses == 0);
        kb(&e, 0, 0, 0);
        /* only RSHIFT is sprint: LSHIFT never latches, RSHIFT does */
        e.map.out[KBM_KEY_LSHIFT] = 0;
        e.map.out[0xE5] = KBM_BTN_L3;
        kb(&e, 0x02, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 0);
        kb(&e, 0x20, 0, 0); kb(&e, 0, 0, 0);
        CHECK(e.sprint_latched == 1);
        CHECK((frame(&e).buttons & KBM_BTN_L3) != 0);
        kb(&e, 0, 0, 0);
    }

    printf("test_v88: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

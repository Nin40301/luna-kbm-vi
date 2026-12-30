/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v87 — toggle-aim preference + engine latch tests.
 */
#include "../src/kbm_v87.h"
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
static void rmb(KbmEngine *e, int down) {
    T += MS;
    kbm_mouse_i32(e, 1, down ? 2 : 0, 0, 0, 0, T);
}
static void setup(KbmEngine *e, int toggle) {
    kbm_init(e);
    e->map.out[KBM_KEY_MOUSE2] = KBM_BTN_L2;      /* foot aim */
    e->map.out[KBM_KEY_MOUSE1] = KBM_BTN_R2;      /* fire */
    e->map.out[0x17] = KBM_BTN_L2;                /* T: other L2 */
    e->map.out[KBM_KEY_WHEEL_UP] = KBM_OUT_WEAPON_NEXT;
    e->map.ads_scroll_zoom = 1;
    e->map.aim_toggle = toggle;
}

int main(void) {
    KbmV87State s;
    KbmV87Diag d;

    /* not_collected shape */
    kbm_v87_diag(NULL, 0, 1, 1, 9, 9, &d);
    CHECK(d.collected == 0 && d.latch_active == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    kbm_v87_diag(&s, 0, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* default boot: off, hold-to-aim */
    kbm_v87_init(&s, 0);
    kbm_v87_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(d.collected == 1 && d.saved == 0 && d.live == 0);
    CHECK(d.restored == 1 && d.restored_on == 0);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.next_action_pt[0] != 0);

    /* saved on at boot: restored_on; latch verdict wins live */
    kbm_v87_init(&s, 1);
    kbm_v87_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(d.saved == 1 && d.live == 1 && d.restored_on == 1);
    CHECK(strcmp(d.verdict, "on_restored") == 0);
    kbm_v87_diag(&s, 1, 1, 0, 1, 0, &d);
    CHECK(d.latch_active == 1 && d.physical_down == 0);
    CHECK(d.latch_presses == 1);
    CHECK(strcmp(d.verdict, "aim_latched") == 0);
    /* latch reported while preference off is never active */
    kbm_v87_init(&s, 0);
    kbm_v87_diag(&s, 1, 1, 1, 0, 0, &d);
    CHECK(d.latch_active == 0 && d.physical_down == 1);

    /* any nonzero saved value normalizes to 1 */
    kbm_v87_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);
    kbm_v87_init(&s, -3);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on: save owed until recorded */
    kbm_v87_init(&s, 0);
    CHECK(kbm_v87_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.save_pending == 1 && s.toggles == 1);
    CHECK(s.restored == 0);
    kbm_v87_diag(&s, 1, 1, 0, 1, 0, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    CHECK(kbm_v87_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1);
    kbm_v87_record_save(&s, 0);
    CHECK(s.saved == 0 && s.save_pending == 1 && s.saves_failed == 1);
    kbm_v87_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v87_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);
    CHECK(kbm_v87_set_live(&s, 0) == 1);
    kbm_v87_record_save(&s, 1);
    kbm_v87_diag(&s, 1, 0, 0, 0, 0, &d);
    CHECK(strcmp(d.verdict, "off_saved") == 0);

    /* toggling back to the saved value clears the debt */
    kbm_v87_init(&s, 1);
    CHECK(kbm_v87_set_live(&s, 0) == 1 && s.save_pending == 1);
    CHECK(kbm_v87_set_live(&s, 1) == 1 && s.save_pending == 0);

    /* NULL safety */
    kbm_v87_init(NULL, 1);
    CHECK(kbm_v87_set_live(NULL, 1) == 0);
    kbm_v87_record_save(NULL, 1);
    kbm_v87_diag(&s, 1, 0, 0, 0, 0, NULL);
    CHECK(kbm_aim_is_down(NULL) == 0);
    kbm_aim_toggle_reset(NULL, 1);

    /* config round-trip: aim_toggle persists, default off */
    {
        KbmConfig c;
        kbm_config_defaults(&c);
        CHECK(c.aim_toggle == 0);
        c.aim_toggle = 1;
        static char buf[131072];
        int n = kbm_config_write(&c, buf, sizeof(buf));
        CHECK(n > 0);
        CHECK(strstr(buf, "aim_toggle=1") != NULL);
        KbmConfig c2;
        kbm_config_defaults(&c2);
        kbm_config_parse(&c2, buf);
        CHECK(c2.aim_toggle == 1);
        KbmConfig c3;
        kbm_config_defaults(&c3);
        kbm_config_parse(&c3, "[global]\ntv_readable=1\n");
        CHECK(c3.aim_toggle == 0 && c3.tv_readable == 1);
    }

    /* engine, preference OFF: exact v86 hold behaviour */
    {
        KbmEngine e; setup(&e, 0); T = 1000 * MS;
        rmb(&e, 1);
        CHECK((frame(&e).buttons & KBM_BTN_L2) != 0);
        CHECK(kbm_aim_is_down(&e) == 1 && e.aim_latched == 0);
        rmb(&e, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0);
        CHECK(kbm_aim_is_down(&e) == 0 && e.aim_latch_presses == 0);
    }

    /* engine, preference ON: tap latches, tap releases */
    {
        KbmEngine e; setup(&e, 1); T = 2000 * MS;
        rmb(&e, 1);
        CHECK(e.aim_latched == 1 && e.aim_latch_presses == 1);
        CHECK((frame(&e).buttons & KBM_BTN_L2) != 0);
        rmb(&e, 0); /* release: aim stays */
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L2) != 0 && f.l2 == 255);
        CHECK(kbm_aim_is_down(&e) == 1);
        CHECK(kbm_is_down(&e, KBM_KEY_MOUSE2) == 0);
        /* fire while latched, physical RMB up */
        T += MS; kbm_mouse_i32(&e, 1, 1, 0, 0, 0, T);
        f = frame(&e);
        CHECK((f.buttons & (KBM_BTN_L2 | KBM_BTN_R2)) ==
              (KBM_BTN_L2 | KBM_BTN_R2));
        T += MS; kbm_mouse_i32(&e, 1, 0, 0, 0, 0, T);
        /* second tap releases at once, even while still held */
        rmb(&e, 1);
        CHECK(e.aim_latched == 0 && e.aim_latch_presses == 2);
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0);
        CHECK(kbm_aim_is_down(&e) == 0);
        rmb(&e, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0);
    }

    /* other L2 input survives the releasing tap */
    {
        KbmEngine e; setup(&e, 1); T = 3000 * MS;
        uint8_t keys[6] = {0x17, 0, 0, 0, 0, 0}; /* T = L2 */
        rmb(&e, 1); rmb(&e, 0);                  /* latched */
        kbm_keyboard(&e, 2, (uint8_t[]){0,0,0x17,0,0,0,0,0}, 8);
        (void)keys;
        rmb(&e, 1);                              /* unlatch, held */
        CHECK(e.aim_latched == 0);
        CHECK((frame(&e).buttons & KBM_BTN_L2) != 0); /* T still L2 */
        kbm_keyboard(&e, 2, (uint8_t[]){0,0,0,0,0,0,0,0}, 8);
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0); /* RMB held, off */
        rmb(&e, 0);
    }

    /* scroll zoom follows the latch, not the released button */
    {
        KbmEngine e; setup(&e, 1); T = 4000 * MS;
        rmb(&e, 1); rmb(&e, 0);                  /* latched */
        T += MS; kbm_mouse_i32(&e, 1, 0, 0, 0, 1, T); /* wheel up */
        KbmFrame f = frame(&e);
        CHECK((f.buttons & KBM_BTN_UP) != 0);    /* zoom, not weapon */
        CHECK((f.buttons & KBM_BTN_L1) == 0);
        rmb(&e, 1); rmb(&e, 0);                  /* unlatched */
        T += 500 * MS;
        T += MS; kbm_mouse_i32(&e, 1, 0, 0, 0, 1, T);
        f = frame(&e);
        CHECK((f.buttons & KBM_BTN_L1) != 0);    /* weapon wheel macro */
    }

    /* safety clears: menu, pointer, layer, suppress, release */
    {
        KbmEngine e; setup(&e, 1); T = 5000 * MS;
        e.map.has_layers = 1;
        e.map.layers = KBM_LAYER_BIT(KBM_LAYER_VEHICLE);
        e.map.out_veh[KBM_KEY_MOUSE2] = KBM_BTN_L1; /* veh aim */
        rmb(&e, 1); rmb(&e, 0);
        CHECK(e.aim_latched == 1);
        e.menu_mode = 1;
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0);
        CHECK(e.aim_latched == 0 && e.aim_latch_resets >= 1);
        e.menu_mode = 0;
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0); /* no resurrect */
        rmb(&e, 1); rmb(&e, 0);
        CHECK(e.aim_latched == 1);
        e.pointer_mode = 1;
        frame(&e);
        CHECK(e.aim_latched == 0);
        e.pointer_mode = 0;
        rmb(&e, 1); rmb(&e, 0);
        CHECK(e.aim_latched == 1);
        kbm_set_layer(&e, KBM_LAYER_VEHICLE);
        CHECK(e.aim_latched == 0);
        rmb(&e, 1); /* vehicle RMB is L1, never latches */
        CHECK(e.aim_latched == 0);
        CHECK((frame(&e).buttons & KBM_BTN_L1) != 0);
        rmb(&e, 0);
        kbm_set_layer(&e, KBM_LAYER_FOOT);
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0);
        rmb(&e, 1); rmb(&e, 0);
        CHECK(e.aim_latched == 1);
        kbm_suppress_all(&e);
        CHECK(e.aim_latched == 0);
        rmb(&e, 1); rmb(&e, 0);
        CHECK(e.aim_latched == 1);
        kbm_release_all(&e);
        CHECK(e.aim_latched == 0);
        rmb(&e, 1); rmb(&e, 0);
        CHECK(e.aim_latched == 1);
        kbm_disconnect(&e, 1);
        CHECK(e.aim_latched == 0);
    }

    /* preference change mid-hold: held RMB is suppressed */
    {
        KbmEngine e; setup(&e, 0); T = 6000 * MS;
        rmb(&e, 1);
        CHECK((frame(&e).buttons & KBM_BTN_L2) != 0);
        e.map.aim_toggle = 1;
        kbm_aim_toggle_reset(&e, 1);
        CHECK((frame(&e).buttons & KBM_BTN_L2) == 0);
        CHECK(kbm_aim_is_down(&e) == 0);
        rmb(&e, 0); rmb(&e, 1); /* fresh press latches */
        CHECK(e.aim_latched == 1);
        CHECK((frame(&e).buttons & KBM_BTN_L2) != 0);
        rmb(&e, 0);
    }

    /* RMB not mapped to L2 never latches */
    {
        KbmEngine e; setup(&e, 1); T = 7000 * MS;
        e.map.out[KBM_KEY_MOUSE2] = KBM_BTN_L1;
        rmb(&e, 1);
        CHECK(e.aim_latched == 0 && e.aim_latch_presses == 0);
        CHECK((frame(&e).buttons & KBM_BTN_L1) != 0);
        rmb(&e, 0);
        CHECK((frame(&e).buttons & KBM_BTN_L1) == 0);
    }

    printf("test_v87: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

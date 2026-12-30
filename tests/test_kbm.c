/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/kbm_engine.h"
#include "../src/kbm_config.h"
#include "../src/kbm_keys.h"
#include "../src/hid_boot.h"
#include "../src/kbm_pad.h"
#include "../src/kbm_gta6.h"
#include "../src/kbm_wheel.h"
#include "../src/kbm_migrate.h"
#include "../src/kbm_hidfix.h"
#include "../src/kbm_dsoff.h"
#include "../src/kbm_netin.h"
#include <sys/stat.h>
#include <unistd.h>
int gta6_test_learned(uint32_t vt);

#define MS(x) ((uint64_t)(x) * 1000000ull)

static void load_profile(KbmEngine *e, KbmConfig *c, const char *id) {
    kbm_profile_to_mapping(kbm_config_profile(c, id), &e->map);
}
static void kb(KbmEngine *e, uint8_t mods, uint8_t k1, uint8_t k2) {
    uint8_t r[8] = {mods, 0, k1, k2, 0, 0, 0, 0};
    assert(kbm_keyboard(e, 0, r, 8));
}

static void test_keys(void) {
    assert(kbm_key_from_name("w") == 0x1a && kbm_key_from_name("LSHIFT") == 0xe1);
    assert(kbm_key_from_name("mouse2") == KBM_KEY_MOUSE2 && kbm_key_from_name("") == 0);
    assert(kbm_key_from_name("BOGUS") == -1);
    assert(!strcmp(kbm_key_name(0x2c), "SPACE"));
    assert(kbm_key_reserved(KBM_KEY_F12) && kbm_key_reserved(KBM_KEY_F8) && kbm_key_reserved(KBM_KEY_F9) && kbm_key_reserved(KBM_KEY_F11) && kbm_key_reserved(KBM_KEY_F10));
}

static void test_re2r_defaults(void) {
    KbmConfig c; kbm_config_defaults(&c);
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "re2r");
    KbmFrame f;
    kbm_frame(&e, MS(0), &f);
    assert(f.buttons == 0 && f.lx == 128 && f.ly == 128 && f.rx == 128 && f.ry == 128);
    kb(&e, 0, 0x1a, 0x07);                         /* W + D */
    kbm_frame(&e, MS(1), &f);
    assert(f.lx == 218 && f.ly == 38);             /* normalised diagonal */
    kb(&e, 0x02, 0x15, 0);                          /* LSHIFT + R */
    kbm_frame(&e, MS(2), &f);
    assert((f.buttons & (KBM_BTN_L3 | KBM_BTN_SQUARE)) == (KBM_BTN_L3 | KBM_BTN_SQUARE));
    assert(f.lx == 128 && f.ly == 128);            /* W/D released */
    kb(&e, 0, 0x14, 0);                             /* Q = quick turn combo */
    kbm_frame(&e, MS(3), &f);
    assert((f.buttons & KBM_BTN_CIRCLE) && f.ly == 255);
    kb(&e, 0, 0, 0);
    uint8_t m[4] = {0x03, 0, 0, 0};                 /* LMB+RMB */
    assert(kbm_mouse(&e, 0, m, 4, MS(4)));
    kbm_frame(&e, MS(4), &f);
    assert((f.buttons & (KBM_BTN_R2 | KBM_BTN_L2)) == (KBM_BTN_R2 | KBM_BTN_L2) && f.l2 == 255 && f.r2 == 255);
    kbm_disconnect(&e, 0);
    kbm_frame(&e, MS(5), &f);
    assert(f.buttons == 0 && f.l2 == 0);
    kb(&e, 0x08, 0, 0);                             /* left Windows key */
    kbm_frame(&e, MS(6), &f);
    assert(f.buttons == KBM_BTN_PS);
    kb(&e, 0x80, 0, 0);                             /* right Windows key */
    kbm_frame(&e, MS(7), &f);
    assert(f.buttons == KBM_BTN_PS);
}

static void test_requiem_wheel(void) {
    KbmConfig c; kbm_config_defaults(&c);
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "requiem");
    KbmFrame f;
    uint8_t up[4] = {0, 0, 0, 1};
    kbm_mouse(&e, 0, up, 4, MS(100));
    kbm_frame(&e, MS(110), &f); assert(f.buttons & KBM_BTN_LEFT);   /* WHEEL_UP -> dpad left */
    kbm_frame(&e, MS(200), &f); assert(!(f.buttons & KBM_BTN_LEFT)); /* pulse ended (80 ms) */
    kb(&e, 0, 0x1b, 0);                                              /* X = quick turn */
    kbm_frame(&e, MS(201), &f); assert((f.buttons & KBM_BTN_CIRCLE) && f.ly == 255);
}

/* Same physical mouse motion must give the same stick at 60/120/250 Hz. */
static double mean_rx_at(int hz, int smooth, int *minv, int *maxv) {
    KbmEngine e; kbm_init(&e);
    e.map.sens = 8; e.map.smooth_ms = smooth; e.map.deadzone = 0;
    uint64_t t_mouse = 0, frame_ns = 1000000000ull / (uint64_t)hz;
    double sum = 0; int n = 0; *minv = 999; *maxv = -999;
    uint64_t next_frame = 0;
    for (uint64_t t = 0; t < MS(2000); t += 100000) {            /* 0.1 ms steps */
        if (t >= t_mouse) { uint8_t r[4] = {0, 3, 0, 0}; kbm_mouse(&e, 0, r, 4, t); t_mouse += MS(8); } /* 125 Hz */
        if (t >= next_frame) {
            KbmFrame f; kbm_frame(&e, t, &f);
            if (t > MS(200)) { int v = f.rx - 128; sum += v; ++n; if (v < *minv) *minv = v; if (v > *maxv) *maxv = v; }
            next_frame += frame_ns;
        }
    }
    return sum / n;
}
static void test_rate_independent_mouse(void) {
    int mn, mx;
    double a = mean_rx_at(60, 16, &mn, &mx);
    double b = mean_rx_at(120, 16, &mn, &mx);
    double c = mean_rx_at(250, 16, &mn, &mx);
    printf("mouse 3 counts/8ms -> mean rx: 60Hz=%.1f 120Hz=%.1f 250Hz=%.1f (250Hz range %d..%d)\n", a, b, c, mn, mx);
    assert(a > 6 && a < 11);            /* v21: sens 8, sat 3000 cps, convex curve */
    assert(abs((int)(a - c)) <= 4 && abs((int)(b - c)) <= 4);
    assert(mx - mn <= 6);               /* no flicker between frames */
    /* stops promptly: after motion ends, stick returns to centre within window */
    KbmEngine e; kbm_init(&e); e.map.smooth_ms = 16;
    uint8_t r[4] = {0, 10, 0, 0}; kbm_mouse(&e, 0, r, 4, MS(10));
    KbmFrame f; kbm_frame(&e, MS(12), &f); assert(f.rx > 128);
    kbm_frame(&e, MS(43), &f); assert(f.rx == 128); /* floored 32 ms window expired */
    /* v15 precision: diagonal saturation is radial (axes stay square), and
     * fractional carry does not discard sub-unit stick movement. */
    KbmEngine d; kbm_init(&d); d.map.sens = 50; d.map.smooth_ms = 16; d.map.deadzone = 0; d.map.curve = 0;
    uint8_t diag[4] = {0, 127, 64, 0}; kbm_mouse(&d, 0, diag, 4, MS(10));
    kbm_frame(&d, MS(12), &f);
    int dx = f.rx - 128, dy = f.ry - 128;
    assert(dx > 100 && dy > 45 && dy < 75); /* ratio preserved, not per-axis clamp */
    KbmEngine q; kbm_init(&q); q.map.sens = 4; q.map.smooth_ms = 60; q.map.deadzone = 0; q.map.curve = 0;
    uint8_t tiny[4] = {0, 1, 0, 0}; kbm_mouse(&q, 0, tiny, 4, MS(10));
    int moved = 0;
    for (int i = 0; i < 8; ++i) { kbm_frame(&q, MS(12 + i), &f); if (f.rx != 128) moved = 1; }
    assert(moved); /* carry accumulates instead of truncating to zero forever */
    /* GTA defaults split analog/raw and lift small analog movement. */
    KbmConfig gc; kbm_config_defaults(&gc);
    KbmProfile *g = kbm_config_profile(&gc, "gta6");
    assert(g->sens == 16 && g->raw_sens == 8 && g->mouse_dpi == 800);
    assert(g->smooth_ms == 8 && g->deadzone == 0 && g->curve == 0); /* v22 linear fallback */
    assert(g->anti_jitter == 0 && g->y_stabilize == 0 && g->ads_pct == 100 && g->yratio == 100);
    assert(g->raw_cm360_x10 == 250 && g->shift_mode == 1 && g->analog_sat_cps == 3000);
    assert(g->pedal_accel_ms == 160 && g->pedal_brake_ms == 110);
    kbm_config_parse(&gc, "[profile.gta6]\nsens=8\n");
    assert(g->sens == 16 && g->raw_sens == 8 && gc.sens_migration_applied);
    KbmConfig gc2; kbm_config_defaults(&gc2);
    kbm_config_parse(&gc2, "[global]\nluna_v15_migrated=1\n[profile.gta6]\nsens=8\nraw_sens=9\n");
    assert(kbm_config_profile(&gc2, "gta6")->sens == 16); /* gate1 baseline */
    assert(kbm_config_profile(&gc2, "gta6")->raw_sens == 9);

    /* Anti-jitter in the engine: +/-1 oscillation is damped and counted,
     * sustained micro movement is released in full, flicks pass raw. */
    KbmEngine j; kbm_init(&j); j.map.anti_jitter = 1; j.map.y_stabilize = 35;
    uint8_t up[4] = {0, 0, 1, 0}, down[4] = {0, 0, (uint8_t)-1, 0};
    kbm_mouse(&j, 0, up, 4, MS(10)); assert(j.jitter_last_y_milli == 350);
    kbm_mouse(&j, 0, down, 4, MS(18));
    assert(j.jitter_last_y_milli == -250 && j.jitter_oscillations == 1);
    KbmEngine j2; kbm_init(&j2); j2.map.anti_jitter = 1;
    kbm_mouse(&j2, 0, up, 4, MS(10));
    kbm_mouse(&j2, 0, up, 4, MS(18)); assert(j2.jitter_last_y_milli == 1650);
    uint8_t flick[4] = {0, 20, (uint8_t)-15, 0};
    kbm_mouse(&j2, 0, flick, 4, MS(26));
    assert(j2.jitter_last_x_milli == 20000 && j2.jitter_last_y_milli == -15000);

    /* v17 continuous vector through the engine: shallow/steep diagonals
     * keep proportion in the analog stick (radial shape + vector carry),
     * ADS included; pointer diagonal and D-pad diagonal do not snap. */
    {
        static const int vec[][2] = {{10,1},{1,10},{2,1},{1,2},{-10,1},{1,-10}};
        for (unsigned i = 0; i < sizeof(vec)/sizeof(vec[0]); ++i) {
            KbmEngine v; kbm_init(&v);
            v.map.sens = 16; v.map.smooth_ms = 12; v.map.deadzone = 14; v.map.curve = 40;
            v.map.anti_jitter = 1; v.map.y_stabilize = 35; v.map.ads_pct = 100;
            uint8_t m[4] = {0, (uint8_t)(int8_t)vec[i][0], (uint8_t)(int8_t)vec[i][1], 0};
            kbm_mouse(&v, 0, m, 4, MS(10));
            assert(v.jitter_last_x_milli == vec[i][0] * 1000);
            assert(v.jitter_last_y_milli == vec[i][1] * 1000);
            KbmFrame vf; kbm_frame(&v, MS(12), &vf);
            int ox = vf.rx - 128, oy = vf.ry - 128;
            assert((ox > 0) == (vec[i][0] > 0) && (oy > 0) == (vec[i][1] > 0));
            assert(ox != 0 && oy != 0); /* smaller axis never erased */
            int ax = ox < 0 ? -ox : ox, ay = oy < 0 ? -oy : oy;
            if (vec[i][0] == 10 || vec[i][0] == -10) assert(ax > ay * 3);
            if (vec[i][1] == 10 || vec[i][1] == -10) assert(ay > ax * 3);
        }
        /* ADS diagonal keeps both axes. */
        KbmConfig ac; kbm_config_defaults(&ac);
        KbmEngine v; kbm_init(&v); load_profile(&v, &ac, "gta6");
        v.map.sens = 16; v.map.smooth_ms = 12; v.map.deadzone = 14; v.map.curve = 40;
        v.map.anti_jitter = 1; v.map.y_stabilize = 35; v.map.ads_pct = 65;
        uint8_t aim_diag[4] = {0x02, 10, 1, 0};
        kbm_mouse(&v, 0, aim_diag, 4, MS(10));
        KbmFrame vf; kbm_frame(&v, MS(12), &vf);
        assert((vf.buttons & KBM_BTN_L2) && vf.rx > 128 && vf.ry > 128);
        /* Pointer (settings cursor) shallow diagonal: both axes move. */
        KbmEngine p; kbm_init(&p); p.pointer_mode = 1; p.map.pointer_sens = 10;
        uint8_t pm[4] = {0, 10, 1, 0};
        kbm_mouse(&p, 0, pm, 4, MS(10)); kbm_frame(&p, MS(12), &vf);
        assert(vf.lx > 128 && vf.ly > 128);
        /* Mouse->D-pad diagonal emits both directions together. */
        KbmConfig mc; kbm_config_defaults(&mc);
        KbmEngine d; kbm_init(&d); load_profile(&d, &mc, "ps_menu");
        for (int i = 0; i < 13; ++i) {
            uint8_t dm[4] = {0, 10, 10, 0};
            kbm_mouse(&d, 0, dm, 4, MS(1000 + i));
        }
        kbm_frame(&d, MS(1013), &vf);
        assert((vf.buttons & KBM_BTN_RIGHT) && (vf.buttons & KBM_BTN_DOWN));
        /* Bresenham slow 45-degree diagonal at 125 Hz: reports alternate
         * (1,0)/(0,1).  Tapered velocity must keep BOTH stick axes alive
         * every frame (old boxcar alternated cardinal<->diagonal). */
        KbmEngine b; kbm_init(&b);
        b.map.sens = 16; b.map.smooth_ms = 12; b.map.deadzone = 14; b.map.curve = 40;
        b.map.anti_jitter = 0; b.map.y_stabilize = 0;
        for (int i = 0; i < 40; ++i) {
            uint8_t bm[4] = {0, (uint8_t)(i % 2 == 0), (uint8_t)(i % 2 == 1), 0};
            kbm_mouse(&b, 0, bm, 4, MS(1000 + i * 8));
            if (i >= 8) {
                kbm_frame(&b, MS(1000 + i * 8 + 4), &vf);
                int ox = vf.rx - 128, oy = vf.ry - 128;
                assert(ox > 0 && oy > 0);                 /* never cardinal */
                assert(ox < oy * 3 && oy < ox * 3);       /* near 45 degrees */
            }
        }
    }
}

static void test_ads_and_pointer(void) {
    KbmConfig c; kbm_config_defaults(&c);
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "requiem");
    assert(e.map.ads_pct == 150);
    uint8_t mv[4] = {0, 2, 0, 0};
    KbmFrame f;
    kbm_mouse(&e, 0, mv, 4, MS(10)); kbm_frame(&e, MS(12), &f);
    int hip = f.rx - 128;
    uint8_t aim[4] = {0x02, 2, 0, 0};                    /* RMB held + same motion */
    kbm_mouse(&e, 0, aim, 4, MS(40)); kbm_frame(&e, MS(42), &f);
    int ads = f.rx - 128;
    assert(f.buttons & KBM_BTN_L2);
    printf("ADS: hip=%d aim=%d (ads_pct=150)\n", hip, ads);
    assert(ads > hip && ads >= hip * 14 / 10);
    /* pointer mode: mouse -> left stick, clicks -> cross/circle, wheel -> RS scroll, RS camera off */
    e.pointer_mode = 1;
    uint8_t click[4] = {0x01, 5, 0, 0};
    kbm_mouse(&e, 0, click, 4, MS(80)); kbm_frame(&e, MS(82), &f);
    assert(f.lx > 128 && f.rx == 128 && f.ry == 128);
    assert((f.buttons & KBM_BTN_CROSS) && !(f.buttons & (KBM_BTN_R2 | KBM_BTN_L2)));
    uint8_t wheel[4] = {0, 0, 0, (uint8_t)-1};
    kbm_mouse(&e, 0, wheel, 4, MS(100)); kbm_frame(&e, MS(105), &f);
    assert(f.ry > 128 && !(f.buttons & KBM_BTN_RIGHT));   /* scrolls, no weapon switch */
    kb(&e, 0, 0x09, 0);                                    /* keyboard still maps (F = cross) */
    kbm_frame(&e, MS(106), &f); assert(f.buttons & KBM_BTN_CROSS);
    e.pointer_mode = 0;
}

static void test_capture(void) {
    KbmConfig c; kbm_config_defaults(&c);
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "re2r");
    kb(&e, 0, 0x15, 0);                 /* R already held: not a new press */
    kbm_capture_arm(&e);
    kb(&e, 0, 0x15, 0x0b);              /* H newly pressed */
    assert(e.captured == 0x0b && !e.capture_armed);
    KbmFrame f; kbm_frame(&e, MS(1), &f);
    assert(f.buttons & KBM_BTN_SQUARE);  /* R still maps */
    assert(!kbm_is_down(&e, 0x0b));      /* captured key suppressed until release */
    kb(&e, 0, 0, 0); kb(&e, 0, 0x0b, 0);
    assert(kbm_is_down(&e, 0x0b));
    kbm_capture_arm(&e);
    uint8_t m[4] = {0x08, 0, 0, 0};      /* MOUSE4 */
    kbm_mouse(&e, 0, m, 4, MS(2));
    assert(e.captured == KBM_KEY_MOUSE4);
}

static void test_config_roundtrip(void) {
    static KbmConfig a, b;
    static char buf[49152], buf2[49152];
    kbm_config_defaults(&a);
    KbmProfile *p = kbm_config_profile(&a, "requiem");
    p->sens = 13; p->invert_y = 1; p->smooth_ms = 25;
    kbm_profile_action(p, "reload")->key[0] = (uint8_t)kbm_key_from_name("T");
    assert(kbm_config_set_title(&a, "PPSA01234", "native") == 0);
    assert(kbm_config_set_title(&a, "CUSA00001", "requiem") == 0);
    assert(kbm_config_set_title(&a, "bad", "native") == -1);
    assert(kbm_config_set_title(&a, "PPSA09999", "nope") == -1);
    a.inject_hz = 120;
    a.idle_exit_min = 45;
    a.open_settings_on_launch = 0;
    assert(a.f12_toggle == 0);
    a.f12_toggle = 1;
    a.luna_v27_migrated = 1; /* as after load_config/migration */
    int n = kbm_config_write(&a, buf, sizeof(buf));
    assert(n > 0);
    kbm_config_defaults(&b);
    assert(kbm_config_parse(&b, buf) > 30);
    int n2 = kbm_config_write(&b, buf2, sizeof(buf2));
    assert(n == n2 && !memcmp(buf, buf2, (size_t)n));
    assert(kbm_config_title_is_native(&b, "PPSA01234"));
    assert(!strcmp(kbm_config_profile_for(&b, "CUSA00001")->id, "requiem"));
    assert(!strcmp(kbm_config_profile_for(&b, "PPSA77777")->id, "generic"));   /* unknown game -> default */
    assert(kbm_config_effective_hz(&b) == 120);
    assert(b.idle_exit_min == 45 && b.open_settings_on_launch == 0 && b.f12_toggle == 1);
    b.inject_hz = 0; assert(kbm_config_effective_hz(&b) == 250);
    /* reserved and garbage values are refused, values clamped */
    kbm_config_parse(&b, "[profile.re2r]\nkey.reload=F12,NONE\nsens=999\n[global]\ndefault_profile=zzz\n");
    assert(kbm_profile_action(kbm_config_profile(&b, "re2r"), "reload")->key[0] == 0);
    assert(kbm_config_profile(&b, "re2r")->sens == 50);
    assert(!strcmp(b.default_profile, "generic"));
    /* removal */
    assert(kbm_config_set_title(&b, "PPSA01234", "") == 0 && !kbm_config_title_is_native(&b, "PPSA01234"));
    /* JSON is produced and fits */
    assert(kbm_config_json(&a, "requiem", buf, sizeof(buf)) > 0);
    FILE *fp = fopen("config_test.json", "w"); fputs(buf, fp); fclose(fp);
    char d[64]; assert(!strcmp(kbm_out_describe(KBM_OUT_LS_DOWN | KBM_BTN_CIRCLE, d, sizeof(d)), "LS_DOWN+CIRCLE"));
    assert(kbm_profile_reset(&a, "requiem") == 0 && kbm_config_profile(&a, "requiem")->sens == 8);
}

static void test_launch_hint(void) {
    KbmLaunchHint h;
    assert(kbm_launch_hint_parse("# GTAVI 60 FPS Patch\r\nf12_toggle = 1\nstandby=1\nfrom=GTAVI 60 FPS Patch\nbogus=7\n", &h) == 3);
    assert(h.f12_toggle == 1 && h.standby == 1 && !strcmp(h.from, "GTAVI 60 FPS Patch"));
    assert(kbm_launch_hint_parse("standby=0", &h) == 1 && h.f12_toggle == -1 && h.standby == 0 && !h.from[0]);
    assert(kbm_launch_hint_parse("", &h) == 0 && h.f12_toggle == -1);
    assert(kbm_launch_hint_parse(NULL, &h) == 0);
    /* long / odd values are cut and cleaned, never overflow */
    char big[400]; memset(big, 'x', sizeof(big)); memcpy(big, "from=", 5); big[sizeof(big) - 1] = 0;
    assert(kbm_launch_hint_parse(big, &h) == 1 && strlen(h.from) == sizeof(h.from) - 1);
    assert(kbm_launch_hint_parse("from=a\tb\nf12_toggle=0", &h) == 2 && h.f12_toggle == 0 && !strcmp(h.from, "a?b"));
}

static void test_title_db(void) {
    static KbmConfig c;
    static char buf[49152];
    kbm_config_defaults(&c);
    KbmResolved r;
    /* RE2 (2019) PS5 EU: built-in game profile */
    kbm_config_resolve(&c, "PPSA04289", &r);
    assert(r.info.known && !strcmp(r.p->id, "re2r") && !strcmp(r.source, "game") && !r.native);
    /* Requiem: the Title ID the user's console reported */
    kbm_config_resolve(&c, "PPSA31246", &r);
    assert(!strcmp(r.p->id, "requiem") && strstr(r.info.name, "equiem"));
    /* RE4 2016 PS4 port shares the name with the remake -> override to the template */
    kbm_config_resolve(&c, "CUSA04885", &r);
    assert(r.info.known && !strcmp(r.p->id, "tps") && !strcmp(r.source, "template"));
    kbm_config_resolve(&c, "PPSA07412", &r);
    assert(!strcmp(r.p->id, "re4_remake"));
    /* Fortnite: native KB+M on PS5 -> only a suggestion unless auto_native */
    kbm_config_resolve(&c, "PPSA01923", &r);
    assert(r.info.known && r.native_suggested && !r.native);
    c.auto_native = 1;
    kbm_config_resolve(&c, "PPSA01923", &r);
    assert(r.native && !strcmp(r.source, "auto_native"));
    c.auto_native = 0;
    /* user rule beats everything; "auto" removes it */
    assert(kbm_config_set_title(&c, "PPSA04289", "generic") == 0);
    kbm_config_resolve(&c, "PPSA04289", &r);
    assert(!strcmp(r.p->id, "generic") && !strcmp(r.source, "rule"));
    assert(kbm_config_set_title(&c, "PPSA01923", "native") == 0);
    kbm_config_resolve(&c, "PPSA01923", &r);
    assert(r.native && !r.native_suggested && !strcmp(r.source, "native"));
    assert(kbm_config_set_title(&c, "PPSA04289", "auto") == 0);
    kbm_config_resolve(&c, "PPSA04289", &r);
    assert(!strcmp(r.source, "game"));
    /* unknown / empty */
    kbm_config_resolve(&c, "PPSA00000", &r);
    assert(!r.info.known && !strcmp(r.source, "default") && !strcmp(r.p->id, "generic"));
    kbm_config_resolve(&c, "", &r);
    assert(!strcmp(r.source, "menu") && !strcmp(r.p->id, "ps_menu"));
    /* every built-in: has move + PS actions, no reserved keys, at most 32 actions */
    for (int i = 0; i < c.n_profiles; ++i) {
        const KbmProfile *p = &c.p[i];
        assert(p->n > 0 && p->n <= KBM_MAX_ACTIONS);
        int ps = 0;
        for (int a = 0; a < p->n; ++a) {
            for (int s = 0; s < 2; ++s) assert(!kbm_key_reserved(p->a[a].key[s]));
            if (!strcmp(p->a[a].id, "ps")) ps = 1;
        }
        assert(ps);
        assert(!kbm_profile_modified(p));
        assert(kbm_profile_json(p, buf, sizeof(buf)) > 0);
    }
    /* Elden Ring uses the arrows for the D-pad on PC: they must not also move the stick */
    {
        KbmMapping m; kbm_profile_to_mapping(kbm_config_profile(&c, "elden_ring"), &m);
        assert(m.out[kbm_key_from_name("UP")] == KBM_BTN_UP && m.out[kbm_key_from_name("W")] == KBM_OUT_LS_UP);
        kbm_profile_to_mapping(kbm_config_profile(&c, "re2r"), &m);
        assert(m.out[kbm_key_from_name("UP")] == KBM_OUT_LS_UP);
    }
    /* untouched config stores no profile sections */
    static char ini[4096];
    kbm_config_defaults(&c);
    assert(kbm_config_write(&c, ini, sizeof(ini)) > 0 && !strstr(ini, "[profile."));
    /* a v0.7 config.ini keeps working (same profile/action ids) */
    kbm_config_defaults(&c);
    int ap = kbm_config_parse(&c, "[global]\ndefault_profile=requiem\nnative_switch=1\n[titles]\nPPSA31246=requiem\n"
                                  "[profile.re2r]\nsens=12\nads_pct=100\nkey.run=LSHIFT,NONE\nkey.reload=T,NONE\nkey.ps=LGUI,RGUI\n");
    assert(ap == 8);
    assert(!strcmp(c.default_profile, "requiem"));
    assert(kbm_config_profile(&c, "re2r")->sens == 12 && kbm_profile_modified(kbm_config_profile(&c, "re2r")));
    assert(kbm_profile_action(kbm_config_profile(&c, "re2r"), "reload")->key[0] == kbm_key_from_name("T"));
    kbm_config_resolve(&c, "PPSA31246", &r);
    assert(!strcmp(r.p->id, "requiem") && !strcmp(r.source, "rule"));
    /* language: system id mapping, config override, INI, English labels */
    assert(kbm_lang_from_system(3) == KBM_LANG_ES && kbm_lang_from_system(20) == KBM_LANG_ES);
    assert(kbm_lang_from_system(1) == KBM_LANG_EN && kbm_lang_from_system(18) == KBM_LANG_EN);
    assert(kbm_lang_from_system(-1) == KBM_LANG_AUTO);
    kbm_config_defaults(&c);
    assert(kbm_lang_effective(&c, KBM_LANG_ES) == KBM_LANG_ES && kbm_lang_effective(&c, KBM_LANG_AUTO) == KBM_LANG_EN);
    kbm_config_parse(&c, "[global]\nlang=en\n");
    assert(c.lang == KBM_LANG_EN && kbm_lang_effective(&c, KBM_LANG_ES) == KBM_LANG_EN);
    assert(kbm_config_write(&c, ini, sizeof(ini)) > 0 && strstr(ini, "lang=en\n"));
    kbm_config_parse(&c, "[global]\nlang=auto\n");
    assert(c.lang == KBM_LANG_AUTO);
    assert(!strcmp(kbm_config_profile(&c, "generic")->name_en, "Generic (all buttons)"));
    assert(!strcmp(kbm_profile_action(kbm_config_profile(&c, "re2r"), "reload")->label_en, "Reload"));
    for (int i = 0; i < c.n_profiles; ++i)
        for (int a = 0; a < c.p[i].n; ++a) assert(c.p[i].a[a].label && c.p[i].a[a].label_en && *c.p[i].a[a].label_en);
    printf("title db: %d built-in profiles OK\n", c.n_profiles);
}

/* GTA Trilogy DE: on-foot and vehicle layers, switched by F (enter/exit) or B */
static void test_vehicle_layers(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    KbmResolved r;
    kbm_config_resolve(&c, "PPSA03525", &r);               /* San Andreas DE (EU) */
    assert(!strcmp(r.p->id, "gta_trilogy_de") && !strcmp(r.source, "game"));
    kbm_config_resolve(&c, "PPSA03531", &r);               /* Vice City DE (EU) */
    assert(!strcmp(r.p->id, "gta_trilogy_de"));
    kbm_config_resolve(&c, "CUSA26613", &r);               /* GTA III DE (PS4, EU) */
    assert(!strcmp(r.p->id, "gta_trilogy_de"));
    assert(kbm_profile_has_layers(r.p));
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta_trilogy_de");
    assert(e.map.has_layers && e.layer == KBM_LAYER_FOOT);
    const uint8_t W = 0x1a, F = 0x09, B = 0x05, SPACE = 0x2c, A = 0x04;
    KbmFrame f;
    kb(&e, 0, W, 0); kbm_frame(&e, 1, &f);                 /* on foot: W walks */
    assert(f.ly < 128 && !(f.buttons & KBM_BTN_R2));
    kb(&e, 0x02, 0, 0); kbm_frame(&e, 2, &f);
    assert(f.buttons & KBM_BTN_CROSS);                     /* Shift = sprint (DE PC keys) */
    kb(&e, 0, SPACE, 0); kbm_frame(&e, 2, &f);
    assert(f.buttons & KBM_BTN_SQUARE);                    /* Space = jump */
    kb(&e, 0, F, 0); kbm_frame(&e, 3, &f);                 /* enter vehicle */
    assert((f.buttons & KBM_BTN_TRIANGLE) && e.layer == KBM_LAYER_VEHICLE);
    kb(&e, 0, 0, 0);
    kb(&e, 0, W, A); kbm_frame(&e, 4, &f);                 /* car: W accelerates, A still steers */
    assert((f.buttons & KBM_BTN_R2) && f.r2 == 255 && f.ly == 128 && f.lx < 128); /* no ramp outside GTA VI */
    kb(&e, 0, SPACE, 0); kbm_frame(&e, 5, &f);
    assert(f.buttons == KBM_BTN_R1);                       /* handbrake, not jump */
    kb(&e, 0, 0x16, 0); kbm_frame(&e, 5, &f);
    assert(f.buttons == KBM_BTN_L2 && f.ly == 128);        /* S brakes (no weapon wheel, no stick) */
    kb(&e, 0, 0x2b, 0); kbm_frame(&e, 5, &f);
    assert(f.buttons == KBM_BTN_RIGHT);                    /* Tab = radio in the car */
    kb(&e, 0, 0, 0);
    uint8_t m2[4] = {2, 0, 0, 0}; kbm_mouse(&e, 0, m2, 4, 6); kbm_frame(&e, 6, &f);
    assert(!(f.buttons & KBM_BTN_L2));                     /* right click does nothing in the car */
    uint8_t m0[4] = {0, 0, 0, 0}; kbm_mouse(&e, 0, m0, 4, 7);
    kb(&e, 0, F, 0); kb(&e, 0, 0, 0);                      /* exit vehicle */
    assert(e.layer == KBM_LAYER_FOOT);
    /* B cycles on foot -> car -> bike -> aircraft -> on foot */
    assert(e.map.layers == (KBM_LAYER_BIT(KBM_LAYER_VEHICLE) | KBM_LAYER_BIT(KBM_LAYER_BIKE) | KBM_LAYER_BIT(KBM_LAYER_AIR)));
    kb(&e, 0, B, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_VEHICLE);
    kb(&e, 0, B, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_BIKE);
    kb(&e, 0, W, 0); kbm_frame(&e, 20, &f); assert(f.buttons == KBM_BTN_CROSS && f.ly == 128);   /* pedal */
    kb(&e, 0x02, 0, 0); kbm_frame(&e, 21, &f); assert(f.buttons == KBM_BTN_L1);                 /* bunny hop */
    kb(&e, 0, 0, 0);
    kb(&e, 0, B, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_AIR);
    kb(&e, 0, W, 0x52); kbm_frame(&e, 22, &f);                                                  /* W + arrow up */
    assert((f.buttons & KBM_BTN_R2) && f.ly < 128);                                             /* climb + pitch */
    kb(&e, 0, 0x14, 0); kbm_frame(&e, 23, &f); assert(f.buttons == KBM_BTN_L1);                 /* Q = rudder left */
    kb(&e, 0, 0, 0);
    kb(&e, 0, F, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_FOOT);                         /* F out of any vehicle */
    kb(&e, 0, B, 0); kb(&e, 0, 0, 0); kb(&e, 0, B, 0); kb(&e, 0, 0, 0);
    kb(&e, 0, B, 0); kb(&e, 0, 0, 0); kb(&e, 0, B, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_FOOT);
    kbm_set_layer(&e, KBM_LAYER_AIR); assert(e.layer == KBM_LAYER_AIR);
    kbm_set_layer(&e, KBM_LAYER_BOTH); assert(e.layer == KBM_LAYER_FOOT);
    /* the mode key also works with the browser cursor on (it follows the Triangle press) */
    e.pointer_mode = 1; kb(&e, 0, F, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_FOOT); /* settings: F never toggles layer */
    kb(&e, 0, F, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_FOOT);
    e.pointer_mode = 0;
    /* Classic scheme variant: same keys, classic buttons */
    {
        KbmEngine k; kbm_init(&k); load_profile(&k, &c, "gta_trilogy_classic");
        kb(&k, 0, F, 0); kb(&k, 0, 0, 0); assert(k.layer == KBM_LAYER_VEHICLE);
        kb(&k, 0, W, 0); kbm_frame(&k, 9, &f); assert(f.buttons == KBM_BTN_CROSS);   /* accelerate = Cross */
        kb(&k, 0, 0x16, 0); kbm_frame(&k, 9, &f); assert(f.buttons == KBM_BTN_SQUARE); /* brake = Square */
        kb(&k, 0, 0, 0);
    }
    /* GTA VI: GTA V keys, GTA VI Default-scheme buttons; every regional Title ID picks it */
    {
        const char *tids[] = { "PPSA01547", "PPSA38500", "PPSA29660" };
        for (int t = 0; t < 3; ++t) {
            KbmResolved r6; kbm_config_resolve(&c, tids[t], &r6);
            assert(!strcmp(r6.p->id, "gta6") && !strcmp(r6.source, "game") && !strcmp(r6.info.name, "Grand Theft Auto VI"));
        }
        KbmEngine s; kbm_init(&s); load_profile(&s, &c, "gta6");
        assert(s.map.layers == (KBM_LAYER_BIT(KBM_LAYER_VEHICLE) | KBM_LAYER_BIT(KBM_LAYER_MOTO) |
                                KBM_LAYER_BIT(KBM_LAYER_PASSENGER) | KBM_LAYER_BIT(KBM_LAYER_BIKE) |
                                KBM_LAYER_BIT(KBM_LAYER_AIR) | KBM_LAYER_BIT(KBM_LAYER_SWIM) |
                                KBM_LAYER_BIT(KBM_LAYER_PARACHUTE) | KBM_LAYER_BIT(KBM_LAYER_BOAT) |
                                KBM_LAYER_BIT(KBM_LAYER_MAP))); /* v32 real layers */
        kb(&s, 0, 0x2c, 0); kbm_frame(&s, 1, &f); assert(f.buttons == KBM_BTN_CROSS);                  /* Space: jump */
        kb(&s, 0x02, 0, 0); kbm_frame(&s, 2, &f); assert(f.buttons == KBM_BTN_L3);               /* Shift: run */
        kb(&s, 0, 0, 0);
        kb(&s, 0, F, 0); kbm_frame(&s, 3, &f); assert(f.buttons == KBM_BTN_TRIANGLE && s.layer == KBM_LAYER_FOOT); /* F never switches */
        kb(&s, 0, 0, 0); kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_FOOT);       /* B never switches on foot */
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_VEHICLE);                  /* END manual */
        kb(&s, 0, W, 0); kbm_frame(&s, 3, &f); assert(f.buttons == KBM_BTN_R2 && f.ly == 128);         /* accelerate */
        kb(&s, 0, 0x2c, 0); kbm_frame(&s, 4, &f); assert(f.buttons == KBM_BTN_CROSS);                  /* handbrake */
        kb(&s, 0, 0, 0);
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_MOTO);
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_PASSENGER);
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_BIKE);
        kb(&s, 0, 0x2c, 0); kbm_frame(&s, 5, &f); assert(f.buttons == KBM_BTN_CIRCLE);                 /* bunnyhop */
        kb(&s, 0, 0, 0);
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_AIR);
        kb(&s, 0, A, 0); kbm_frame(&s, 6, &f); assert(f.buttons == KBM_BTN_SQUARE && f.lx == 128);     /* rudder left */
        kb(&s, 0, 0, 0);
        kb(&s, 0, F, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_AIR);                              /* F out = Triangle only */
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_BOAT);   /* v32 */
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_SWIM);
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_PARACHUTE);
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_MAP);
        kb(&s, 0, 0x4d, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_FOOT);
        kb(&s, 0, 0x39, 0); kbm_frame(&s, 7, &f); assert(f.buttons == (KBM_BTN_L3 | KBM_BTN_R3));      /* Caps: focus mode */
        kb(&s, 0, 0x19, 0); kbm_frame(&s, 7, &f); assert(f.buttons == KBM_BTN_SQUARE);                  /* V: threaten/melee */
        kb(&s, 0, 0, 0);
        /* the game drives the layer (kbm_gta6): F still presses Triangle but doesn't switch,
         * B cycles car -> moto -> passenger -> bike -> air -> foot -> car in a vehicle */
        s.auto_layer = 1;
        kb(&s, 0, F, 0); kbm_frame(&s, 8, &f); assert(f.buttons == KBM_BTN_TRIANGLE && s.layer == KBM_LAYER_FOOT);
        kb(&s, 0, 0, 0);
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_FOOT);
        kbm_set_layer(&s, KBM_LAYER_VEHICLE); s.in_vehicle = 1;
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_MOTO);
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_PASSENGER);
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_BIKE);
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_AIR);
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_BOAT);      /* v32 boat in vehicle cycle */
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_FOOT);      /* wheelchair: on-foot keys (issue #2) */
        kb(&s, 0, B, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_VEHICLE);
        kb(&s, 0, F, 0); kb(&s, 0, 0, 0); assert(s.layer == KBM_LAYER_VEHICLE);
        s.auto_layer = 0; s.in_vehicle = 0;
        assert(kbm_key_reserved(KBM_KEY_F7) && kbm_key_reserved(KBM_KEY_F6));
        /* v21: F1/F5 mod combos unbound (no L3/R3 without mods) */
        kb(&s, 0, 0x3a, 0); kbm_frame(&s, 9, &f); assert(f.buttons == 0);                              /* F1 */
        kb(&s, 0, 0, 0);
        kb(&s, 0, 0x3e, 0); kbm_frame(&s, 10, &f); assert(f.buttons == 0);                             /* F5 */
        kb(&s, 0, 0, 0);
        /* vehicle classes learned with B are saved and read back */
        const char *lp = "gta6_vehicles_test.txt";
        remove(lp);
        gta6_learn_layer(0x0a2df1d8, KBM_LAYER_BIKE);
        gta6_learn_layer(0x0a2e0000, KBM_LAYER_AIR);
        gta6_learn_layer(0x0a2e0000, KBM_LAYER_VEHICLE);    /* changed its mind */
        gta6_learn_layer(0x0a2e1000, KBM_LAYER_FOOT);       /* wheelchair: on-foot keys (issue #2) */
        gta6_learn_layer(0x0a2e2000, KBM_LAYER_BOTH);       /* never stored */
        gta6_save_learned_if_dirty(lp);
        gta6_learn_layer(0x0a2df1d8, KBM_LAYER_AIR);        /* not saved: reload drops it */
        gta6_load_learned(lp);
        assert(gta6_test_learned(0x0a2df1d8) == KBM_LAYER_BIKE && gta6_test_learned(0x0a2e0000) == KBM_LAYER_VEHICLE);
        assert(gta6_test_learned(0x0a2e1000) == KBM_LAYER_FOOT && gta6_test_learned(0x0a2e2000) == -1 && gta6_test_learned(0x1234) == -1);
        remove(lp);
        Gta6Info gi; gta6_poll(0, 1, 1); gta6_info(&gi);
        assert(gi.state == GTA6_ST_WAITING && gi.in_vehicle == -1 && !strcmp(gta6_state_name(GTA6_ST_BLOCKED), "blocked"));
    }
    /* GTA V: same idea, PC-style driving */
    {
        KbmEngine v; kbm_init(&v); load_profile(&v, &c, "gta5");
        assert(v.map.has_layers);
        const uint8_t LSHIFT_MOD = 0x02;                   /* left shift in the modifier byte */
        kb(&v, 0, W, 0); kbm_frame(&v, 1, &f); assert(f.ly < 128 && !(f.buttons & KBM_BTN_R2));
        kb(&v, 0, F, 0); kb(&v, 0, 0, 0); assert(v.layer == KBM_LAYER_VEHICLE);
        kb(&v, 0, W, 0); kbm_frame(&v, 2, &f); assert((f.buttons & KBM_BTN_R2) && f.ly == 128);
        kb(&v, 0, SPACE, 0); kbm_frame(&v, 3, &f); assert(f.buttons == KBM_BTN_R1);   /* handbrake */
        kb(&v, LSHIFT_MOD, 0, 0); kbm_frame(&v, 4, &f); assert(f.buttons == 0);        /* no sprint in a car */
        kb(&v, 0, 0, 0);
        uint8_t both[4] = {3, 0, 0, 0}; kbm_mouse(&v, 0, both, 4, 5); kbm_frame(&v, 5, &f);
        assert((f.buttons & KBM_BTN_L1) && (f.buttons & KBM_BTN_R1) && !(f.buttons & (KBM_BTN_L2 | KBM_BTN_R2)));  /* drive-by */
        uint8_t none[4] = {0, 0, 0, 0}; kbm_mouse(&v, 0, none, 4, 6);
        kb(&v, 0, F, 0); kb(&v, 0, 0, 0); assert(v.layer == KBM_LAYER_FOOT);
        kbm_mouse(&v, 0, both, 4, 7); kbm_frame(&v, 7, &f);
        assert((f.buttons & KBM_BTN_R2) && (f.buttons & KBM_BTN_L2));                  /* on foot: aim + fire */
        kbm_mouse(&v, 0, none, 4, 8);
        /* v0.12: B cycles on foot -> car -> bike -> air; F always exits to on foot */
        assert(v.map.layers == (KBM_LAYER_BIT(KBM_LAYER_VEHICLE) | KBM_LAYER_BIT(KBM_LAYER_BIKE) | KBM_LAYER_BIT(KBM_LAYER_AIR)));
        kb(&v, 0, B, 0); kb(&v, 0, 0, 0); kb(&v, 0, B, 0); kb(&v, 0, 0, 0); assert(v.layer == KBM_LAYER_BIKE);
        kb(&v, 0, W, 0); kbm_frame(&v, 9, &f); assert(f.buttons == KBM_BTN_CROSS && f.ly == 128);     /* pedal */
        kb(&v, 0, 0x39, 0); kbm_frame(&v, 10, &f); assert(f.buttons == KBM_BTN_CROSS);                 /* Caps Lock pedals too */
        kb(&v, 0, 0, 0); kb(&v, LSHIFT_MOD, 0, 0); kbm_frame(&v, 11, &f); assert(f.ly < 128 && !f.buttons); /* lean forward */
        kb(&v, 0, B, 0); kb(&v, 0, 0, 0); assert(v.layer == KBM_LAYER_AIR);
        kb(&v, 0, W, 0); kbm_frame(&v, 12, &f); assert(f.buttons == KBM_BTN_R2 && f.ly == 128);        /* throttle */
        kb(&v, 0, A, 0); kbm_frame(&v, 13, &f); assert(f.buttons == KBM_BTN_L1 && f.lx == 128);        /* rudder, not roll */
        kb(&v, 0, 0x5c, 0); kbm_frame(&v, 14, &f); assert(f.lx < 128 && !f.buttons);                   /* numpad 4: roll left */
        kb(&v, 0, 0x0a, 0); kbm_frame(&v, 15, &f); assert(f.buttons == KBM_BTN_L3);                    /* G: landing gear */
        kb(&v, 0, 0, 0);
        kb(&v, 0, F, 0); kb(&v, 0, 0, 0); assert(v.layer == KBM_LAYER_FOOT);
        kb(&v, 0, 0x39, 0); kbm_frame(&v, 16, &f); assert(f.buttons == (KBM_BTN_L3 | KBM_BTN_R3));     /* Caps Lock on foot: special */
        kb(&v, 0, 0, 0);
    }
    /* profiles without vehicle actions never switch */
    KbmEngine g; kbm_init(&g); load_profile(&g, &c, "re2r");
    assert(!g.map.has_layers); kbm_set_layer(&g, KBM_LAYER_VEHICLE); assert(g.layer == KBM_LAYER_FOOT);
}

/* No game running: PS5 menu profile, keys and mouse move the D-pad */
static void test_ps_menu(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    KbmResolved r;
    kbm_config_resolve(&c, "", &r);
    assert(!strcmp(r.p->id, "ps_menu") && !strcmp(r.source, "menu"));
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "ps_menu");
    assert(e.map.mouse_dpad && e.map.pointer_sens == 10);
    KbmFrame f;
    const uint8_t W = 0x1a, UP = 0x52, ENTER = 0x28, F = 0x09, E = 0x08, SPACE = 0x2c, ESC = 0x29;
    kb(&e, 0, W, 0); kbm_frame(&e, 1, &f); assert(f.buttons == KBM_BTN_UP && f.lx == 128 && f.ly == 128);
    kb(&e, 0, UP, 0); kbm_frame(&e, 2, &f); assert(f.buttons == KBM_BTN_UP);
    kb(&e, 0, ENTER, 0); kbm_frame(&e, 3, &f); assert(f.buttons == KBM_BTN_CROSS);
    kb(&e, 0, F, 0); kbm_frame(&e, 4, &f); assert(f.buttons == KBM_BTN_CROSS);
    kb(&e, 0, E, 0); kbm_frame(&e, 5, &f); assert(f.buttons == KBM_BTN_CROSS);
    kb(&e, 0, SPACE, 0); kbm_frame(&e, 6, &f); assert(f.buttons == KBM_BTN_OPTIONS);
    kb(&e, 0, ESC, 0); kbm_frame(&e, 7, &f); assert(f.buttons == KBM_BTN_CIRCLE);
    kb(&e, 0, 0, 0);
    /* mouse: 120 counts right (default speed) = one D-pad step, no camera */
    const uint64_t MS = 1000000ull;
    uint64_t t = 1000 * MS;
    for (int i = 0; i < 13; ++i) { uint8_t m[4] = {0, 10, 0, 0}; kbm_mouse(&e, 0, m, 4, t + i * MS); }
    t += 13 * MS;
    kbm_frame(&e, t, &f); assert(f.buttons == KBM_BTN_RIGHT && f.rx == 128 && f.ry == 128);
    kbm_frame(&e, t + 70 * MS, &f); assert(f.buttons == 0);         /* released after 60 ms */
    kbm_frame(&e, t + 120 * MS, &f); assert(f.buttons == 0);        /* only 10 counts left */
    for (int i = 0; i < 30; ++i) { uint8_t m[4] = {0, 0, (uint8_t)(int8_t)-10, 0}; kbm_mouse(&e, 0, m, 4, t + (130 + i) * MS); }
    kbm_frame(&e, t + 160 * MS, &f); assert(f.buttons == KBM_BTN_UP);   /* vertical swipe: up */
    kbm_frame(&e, t + 900 * MS, &f); assert(f.buttons == 0);        /* idle: leftover dropped */
    uint8_t click[4] = {1, 0, 0, 0}; kbm_mouse(&e, 0, click, 4, t + 901 * MS);
    kbm_frame(&e, t + 902 * MS, &f); assert(f.buttons & KBM_BTN_CROSS);   /* left click selects */
    /* PS key presses are counted (the bridge switches game <-> menu profile on them) */
    {
        KbmEngine g; kbm_init(&g); load_profile(&g, &c, "gta5");
        kb(&g, 0x08, 0, 0); kb(&g, 0, 0, 0);                 /* left Windows (modifier bit 3) */
        assert(g.ps_presses == 1);
        kb(&g, 0x08, 0, 0); kbm_frame(&g, 1, &f); assert(f.buttons & KBM_BTN_PS); kb(&g, 0, 0, 0);
        assert(g.ps_presses == 2);
        g.pointer_mode = 1; kb(&g, 0x08, 0, 0); kb(&g, 0, 0, 0);
        assert(g.ps_presses == 3);                           /* pointer/settings: PS still counts as escape */
    }
    /* a game profile keeps the mouse on the camera */
    kbm_config_resolve(&c, "PPSA04289", &r);
    assert(!strcmp(r.p->id, "re2r"));
}

/* Stick shaping: radial dead-zone jump, small-movement boost, dead-zone finder */
static void test_stick_shaping(void) {
    static KbmConfig c;
    kbm_config_defaults(&c);
    const uint64_t MS = 1000000ull;
    KbmFrame f;
    /* the same slow mouse motion with dz 0 / curve 0, then dz 30 / curve 50 */
    int out[3];
    for (int k = 0; k < 3; ++k) {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "requiem");
        e.map.deadzone = k ? 30 : 0; e.map.curve = k == 2 ? 50 : 0;
        uint64_t t = 1000 * MS;
        for (int i = 0; i < 8; ++i) { uint8_t m[4] = {0, 1, 0, 0}; kbm_mouse(&e, 0, m, 4, t + i * 2 * MS); }
        kbm_frame(&e, t + 16 * MS, &f);
        out[k] = f.rx - 128;
        assert(f.ry == 128);                               /* pure X stays pure X (radial) */
    }
    printf("slow mouse -> rx: linear=%d deadzone30=%d deadzone30+curve50=%d\n", out[0], out[1], out[2]);
    assert(out[0] > 0 && out[1] >= 30 + out[0] * 97 / 127 - 1 && out[2] < out[1] && out[2] > 30); /* v21 convex curve calms centre */
    /* diagonal: radial saturation keeps the direction */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "requiem");
        e.map.deadzone = 20;
        uint64_t t = 1000 * MS;
        for (int i = 0; i < 8; ++i) { uint8_t m[4] = {0, 60, 60, 0}; kbm_mouse(&e, 0, m, 4, t + i * 2 * MS); }
        kbm_frame(&e, t + 16 * MS, &f);
        int x = f.rx - 128, y = f.ry - 128;
        assert(x > 80 && y > 80 && (x - y) < 3 && (y - x) < 3 && x * x + y * y <= 128 * 128);
    }
    /* dead-zone finder: ramp on the right stick, click stops it */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "requiem");
        uint64_t t = 5000 * MS;
        kbm_calib_start(&e, t);
        kbm_frame(&e, t + 600 * MS, &f); assert(f.rx == 128 + 10 && f.ry == 128);
        uint8_t m[4] = {0, 50, 0, 0}; kbm_mouse(&e, 0, m, 4, t + 1200 * MS);   /* mouse motion ignored */
        kbm_frame(&e, t + 1500 * MS, &f); assert(f.rx == 128 + 25);
        uint8_t click[4] = {1, 0, 0, 0}; kbm_mouse(&e, 0, click, 4, t + 1510 * MS);
        assert(!e.calib_active && e.calib_result == 25 - KBM_CALIB_REACTION);
        kbm_frame(&e, t + 1520 * MS, &f); assert(!(f.buttons & KBM_BTN_R2));     /* the click didn't fire */
        uint8_t up[4] = {0, 0, 0, 0}; kbm_mouse(&e, 0, up, 4, t + 1530 * MS);
        kbm_calib_start(&e, t + 2000 * MS);                                      /* Esc cancels */
        kb(&e, 0, 0x29, 0); assert(e.calib_result == -2); kb(&e, 0, 0, 0);
        kbm_calib_start(&e, t + 3000 * MS);                                      /* nothing pressed */
        kbm_frame(&e, t + 3000 * MS + (KBM_CALIB_MAX + 2) * KBM_CALIB_STEP_NS, &f);
        assert(!e.calib_active && e.calib_result == -3);
    }
}

static void test_usb_descriptor_parser(void) {
    const uint8_t composite[] = {
      9,2,59,0,2,1,0,0x80,50,
      9,4,0,0,1,3,1,1,0, 9,0x21,0x11,0x01,0,1,0x22,50,0, 7,5,0x81,0x03,8,0,10,
      9,4,1,0,1,3,1,2,0, 9,0x21,0x11,0x01,0,1,0x22,50,0, 7,5,0x82,0x03,4,0,10
    };
    HidBootLayout l;
    assert(hid_boot_find(composite, sizeof(composite), &l));
    assert(l.keyboard_iface==0 && l.keyboard_ep==0x81 && l.mouse_iface==1 && l.mouse_ep==0x82);
    uint8_t malformed[] = {9,2,9,0,1,1,0,0,50, 0,4};
    assert(!hid_boot_find(malformed,sizeof(malformed),&l));
}


static void same_mapping(const KbmProfile *a, const KbmProfile *b) {
    static KbmMapping ma, mb;
    kbm_profile_to_mapping(a, &ma); kbm_profile_to_mapping(b, &mb);
    assert(!memcmp(ma.out, mb.out, sizeof(ma.out)) && !memcmp(ma.out_veh, mb.out_veh, sizeof(ma.out_veh)));
    assert(!memcmp(ma.out_bike, mb.out_bike, sizeof(ma.out_bike)) && !memcmp(ma.out_air, mb.out_air, sizeof(ma.out_air)));
    assert(ma.layers == mb.layers && ma.mouse_dpad == mb.mouse_dpad && ma.sens == mb.sens && ma.ads_pct == mb.ads_pct);
}

static void test_custom_profiles(void) {
    static KbmConfig c, d;
    static char buf[40 * 1024], ini[65536];
    char err[128];
    kbm_config_defaults(&c);
    /* every built-in survives export -> import unchanged */
    for (int i = 0; i < c.n_profiles; ++i) {
        kbm_config_defaults(&d);
        int n = kbm_profile_export(&c, &c.p[i], buf, sizeof(buf));
        assert(n > 0);
        int idx = kbm_custom_load(&d, buf, (size_t)n, err, sizeof(err));
        if (idx != i) { fprintf(stderr, "%s: %s\n", c.p[i].id, err); assert(0); }
        const KbmProfile *q = &d.p[idx];
        assert(q->custom && q->builtin == i && q->n == c.p[i].n && q->kind == c.p[i].kind && !kbm_profile_modified(q));
        assert(!strcmp(q->name_en, c.p[i].name_en) && !strcmp(q->a[1].label_en, c.p[i].a[1].label_en) && !strcmp(q->tips, c.p[i].tips));
        same_mapping(q, &c.p[i]);
        assert(d.n_profiles == c.n_profiles);
    }
    /* a new profile from scratch: movement + PS added, Title ID picks it */
    kbm_config_defaults(&d);
    const char *mine = "\xEF\xBB\xBF{ \"id\": \"my_game\", \"name\": \"Mi juego \\u00e1\", \"title_ids\": [\"ppsa99999\"],\n"
        " \"sens\": 20, \"unknown\": {\"x\": [1, 2, {\"y\": null}]},\n"
        " \"actions\": [ {\"label\": \"Saltar\", \"ps5\": \"CROSS\", \"pc\": [\"SPACE\"]},\n"
        "              {\"id\": \"aim\", \"label\": \"Apuntar\", \"label_en\": \"Aim\", \"ps5\": \"L2\", \"pc\": [\"MOUSE2\", \"\"]},\n"
        "              {\"id\": \"drive\", \"label\": \"Acelerar\", \"ps5\": \"R2\", \"pc\": [\"W\"], \"layer\": \"vehicle\"},\n"
        "              {\"id\": \"mode\", \"label\": \"Modo\", \"ps5\": \"TRIANGLE+MODE\", \"pc\": \"F\", \"layer\": \"both\"} ] }";
    int idx = kbm_custom_load(&d, mine, strlen(mine), err, sizeof(err));
    if (idx < 0) { fprintf(stderr, "%s\n", err); assert(0); }
    KbmProfile *p = &d.p[idx];
    assert(idx == c.n_profiles && p->builtin == -1 && p->custom && p->n == 4 + 4 + 1 && p->sens == 20);
    assert(!strcmp(p->name, "Mi juego \xc3\xa1") && !strcmp(p->name_en, p->name));
    assert(!strcmp(p->a[0].id, "move_up") && p->a[0].key[0] == KBM_KEY_W && p->a[0].key[1] == KBM_KEY_UP);
    assert(!strcmp(p->a[4].id, "a1") && !strcmp(p->a[5].label_en, "Aim") && !strcmp(p->a[8].id, "ps"));
    assert(p->a[7].out == (KBM_BTN_TRIANGLE | KBM_OUT_MODE_TOGGLE) && p->a[6].layer == KBM_LAYER_VEHICLE);
    assert(kbm_profile_has_layers(p) == (int)KBM_LAYER_BIT(KBM_LAYER_VEHICLE));
    KbmResolved r;
    kbm_config_resolve(&d, "PPSA99999", &r);
    assert(r.p == p && !strcmp(r.source, "custom"));
    assert(kbm_config_set_title(&d, "PPSA99999", "generic") == 0);
    kbm_config_resolve(&d, "PPSA99999", &r);
    assert(!strcmp(r.p->id, "generic") && !strcmp(r.source, "rule") && r.auto_p == p);
    assert(kbm_config_set_title(&d, "PPSA11111", "my_game") == 0);
    /* INI tweaks apply on top of the custom file; export carries the current keys + Title IDs */
    kbm_profile_action(p, "aim")->key[1] = KBM_KEY_MOUSE4;
    assert(kbm_profile_modified(p));
    int il = kbm_config_write(&d, ini, sizeof(ini));
    assert(il > 0 && strstr(ini, "[profile.my_game]") && strstr(ini, "PPSA11111=my_game"));
    int n = kbm_profile_export(&d, p, buf, sizeof(buf));
    assert(n > 0 && strstr(buf, "\"title_ids\": [\"PPSA99999\", \"PPSA11111\"]") && strstr(buf, "\"pc\": [\"MOUSE2\", \"MOUSE4\"]"));
    static char file[40 * 1024];
    kbm_profile_reset(&d, "my_game");
    n = kbm_profile_export(&d, p, file, sizeof(file));          /* what the import saved */
    static KbmConfig e;
    kbm_config_defaults(&e);
    assert(kbm_custom_load(&e, file, (size_t)n, err, sizeof(err)) >= 0);
    kbm_config_parse(&e, ini);
    assert(kbm_config_profile(&e, "my_game")->a[5].key[1] == KBM_KEY_MOUSE4 && !strcmp(kbm_config_title_target(&e, "PPSA11111"), "my_game"));
    /* errors */
    const char *bad[][2] = {
        {"{\"id\":\"x\",\"actions\":[{\"ps5\":\"CROSS\",\"pc\":[\"NOPE\"]}]}", "unknown key"},
        {"{\"id\":\"x\",\"actions\":[{\"ps5\":\"CROSS\",\"pc\":[\"F10\"]}]}", "reserved"},
        {"{\"id\":\"x\",\"actions\":[{\"ps5\":\"CROS\",\"pc\":[\"E\"]}]}", "unknown PS5 button"},
        {"{\"id\":\"x\",\"actions\":[{\"ps5\":\"CROSS\",\"pc\":[\"E\"]},{\"ps5\":\"CIRCLE\",\"pc\":[\"E\"],\"layer\":\"both\"}]}", "same mode"},
        {"{\"id\":\"x\",\"actions\":[{\"ps5\":\"CROSS\",\"pc\":[\"E\"],\"layer\":\"spaceship\"}]}", "layer"},
        {"{\"actions\":[{\"ps5\":\"CROSS\"}]}", "missing"},
        {"{\"id\":\"Bad Id\",\"actions\":[{\"ps5\":\"CROSS\"}]}", "id must"},
        {"{\"id\":\"x\",\"title_ids\":[\"PPSA1\"],\"actions\":[{\"ps5\":\"CROSS\"}]}", "Title ID"},
        {"{\"id\":\"x\",\"actions\":[{\"ps5\":\"CROSS\"}", "expected"},
        {"{\"id\":\"x\",\"actions\":[]}", "no actions"},
        {"not json", "expected an object"},
        {"{\"id\":\"x\",\"actions\":[{\"ps5\":\"CROSS\"}]} trailing", "extra data"},
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        int before = e.n_profiles;
        assert(kbm_custom_load(&e, bad[i][0], strlen(bad[i][0]), err, sizeof(err)) == -1);
        if (!strstr(err, bad[i][1])) { fprintf(stderr, "case %zu: '%s'\n", i, err); assert(0); }
        assert(e.n_profiles == before);
    }
    /* the same key in different modes is fine (W walks on foot, accelerates in the car) */
    const char *ok2 = "{\"id\":\"x2\",\"actions\":[{\"ps5\":\"CROSS\",\"pc\":[\"E\"]},{\"ps5\":\"CIRCLE\",\"pc\":[\"E\"],\"layer\":\"vehicle\"}]}";
    assert(kbm_custom_load(&e, ok2, strlen(ok2), err, sizeof(err)) >= 0);
    /* re-importing many times doesn't run out of text space */
    for (int i = 0; i < 300; ++i) assert(kbm_custom_load(&d, file, (size_t)n, err, sizeof(err)) == idx);
    size_t pool = d.pool_len;
    for (int i = 0; i < 50; ++i) kbm_custom_load(&d, file, (size_t)n, err, sizeof(err));
    assert(d.pool_len == pool);
    /* delete: a replaced built-in comes back, a new profile goes away with its rules */
    int gn = kbm_profile_export(&c, kbm_config_profile(&c, "gta5"), buf, sizeof(buf));
    char *pos = strstr(buf, "\"sens\": ") + 8;                   /* sens -> 30 */
    char *comma = strchr(pos, ',');
    memmove(pos + 2, comma, strlen(comma) + 1);
    pos[0] = '3'; pos[1] = '0';
    gn = (int)strlen(buf);
    int gi = kbm_custom_load(&d, buf, (size_t)gn, err, sizeof(err));
    assert(gi >= 0 && d.p[gi].custom && d.p[gi].sens == 30 && !kbm_profile_modified(&d.p[gi]));
    assert(!strcmp(p->name, "Mi juego \xc3\xa1"));                /* compaction kept other strings */
    assert(kbm_custom_delete(&d, "gta5") == 0 && !d.p[gi].custom && d.p[gi].sens == c.p[gi].sens);
    assert(kbm_custom_delete(&d, "gta5") == -1 && kbm_custom_delete(&d, "generic") == -1);
    snprintf(d.default_profile, sizeof(d.default_profile), "my_game");
    assert(kbm_custom_delete(&d, "my_game") == 0 && !kbm_config_profile(&d, "my_game"));
    assert(d.n_profiles == c.n_profiles && !kbm_config_title_target(&d, "PPSA11111") && !strcmp(d.default_profile, "generic"));
    kbm_config_resolve(&d, "PPSA99999", &r);
    assert(!strcmp(r.source, "rule") && !strcmp(r.p->id, "generic"));
}

/* Corsair-style pair: the keyboard (owner 0) also has a mouse interface, the
 * mouse (owner 1) also has a keyboard interface. Whichever is used drives. */
static void test_two_devices(void) {
    static KbmConfig c; kbm_config_defaults(&c);
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "re2r");
    uint8_t none[8] = {0}, w[8] = {0, 0, 0x1a, 0, 0, 0, 0, 0}, side[8] = {0, 0, 0x2c, 0, 0, 0, 0, 0};
    uint8_t m_idle[4] = {0}, m_move[4] = {0, 5, 0, 0}, m_click[4] = {1, 0, 0, 0}, m_up[4] = {0};
    /* the keyboard device's idle mouse interface reports first: it doesn't keep the real mouse out */
    assert(kbm_mouse(&e, 0, m_idle, 4, 1000) == 1 && e.mouse_owner == 0);
    assert(kbm_mouse(&e, 1, m_move, 4, 2000) == 1 && e.mouse_owner == 1);      /* real mouse takes over */
    assert(kbm_mouse(&e, 0, m_idle, 4, 3000) == 0 && e.mouse_owner == 1);      /* idle chatter ignored */
    /* the mouse device's keyboard interface: idle reports don't steal the keyboard */
    assert(kbm_keyboard(&e, 0, w, 8) == 1 && e.keyboard_owner == 0 && e.down[0x1a]);
    assert(kbm_keyboard(&e, 1, none, 8) == 0 && e.keyboard_owner == 0);
    assert(kbm_keyboard(&e, 1, side, 8) == 0 && e.down[0x1a] && !e.down[0x2c]);  /* W still held: no takeover */
    assert(kbm_keyboard(&e, 0, none, 8) == 1 && !e.down[0x1a]);
    assert(kbm_keyboard(&e, 1, side, 8) == 1 && e.keyboard_owner == 1 && e.down[0x2c]);   /* side button = Space */
    assert(kbm_keyboard(&e, 1, none, 8) == 1 && !e.down[0x2c]);
    assert(kbm_keyboard(&e, 0, w, 8) == 1 && e.keyboard_owner == 0);           /* and back */
    /* a held mouse button keeps the mouse on its device */
    assert(kbm_mouse(&e, 1, m_click, 4, 4000) == 1 && e.down[KBM_KEY_MOUSE1]);
    assert(kbm_mouse(&e, 0, m_move, 4, 5000) == 0 && e.mouse_owner == 1);
    assert(kbm_mouse(&e, 1, m_up, 4, 6000) == 1 && !e.down[KBM_KEY_MOUSE1]);
    assert(kbm_mouse(&e, 0, m_move, 4, 7000) == 1 && e.mouse_owner == 0);
}

static void test_xbox_pad(void) {
    /* Xbox One S style: interface 0 = GIP (FF/47/D0) with OUT 0x02 + IN 0x82 */
    const uint8_t one[] = {9,2,64,0,1,1,0,0xa0,0xfa,
        9,4,0,0,2,0xff,0x47,0xd0,0,
        7,5,0x02,3,64,0,4,
        7,5,0x82,3,64,0,4};
    KbmPadLayout L;
    assert(kbm_pad_find(one, sizeof(one), &L) && L.type == KBM_PAD_GIP && L.iface == 0 && L.ep_in == 0x82 && L.ep_out == 0x02);
    assert(!strcmp(kbm_pad_name(L.type), "Xbox One/Series"));
    /* Xbox 360 wired: XInput interface first, then the headset/security ones (ignored) */
    const uint8_t x360[] = {9,2,153,0,4,1,0,0xa0,0xfa,
        9,4,0,0,2,0xff,0x5d,0x01,0,
        17,0x21,0x00,0x01,0x01,0x25,0x81,0x14,0,0,0,0,0x13,0x01,0x08,0,0,
        7,5,0x81,3,32,0,4,
        7,5,0x01,3,32,0,8,
        9,4,1,0,4,0xff,0x5d,0x03,0,
        7,5,0x82,3,32,0,2};
    assert(kbm_pad_find(x360, sizeof(x360), &L) && L.type == KBM_PAD_X360 && L.iface == 0 && L.ep_in == 0x81 && L.ep_out == 0x01);
    /* a boot keyboard is not a pad, and garbage doesn't crash */
    const uint8_t kb[] = {9,2,34,0,1,1,0,0xa0,0x32, 9,4,0,0,1,3,1,1,0, 7,5,0x81,3,8,0,10};
    assert(!kbm_pad_find(kb, sizeof(kb), &L) && L.type == KBM_PAD_NONE && L.ep_in == -1);
    const uint8_t bad[] = {9,4,0,0,2,0xff,0x47,0xd0,0, 200,5};
    assert(!kbm_pad_find(bad, sizeof(bad), &L));
    /* 360 report: A + LB + Start + dpad up, LT full, left stick right/up, right stick centered */
    uint8_t r[20] = {0x00, 0x14, 0x01 | 0x10, 0x01 | 0x10, 255, 0,
                     0xff, 0x7f,  0xff, 0x7f,  0x10, 0x00,  0xf0, 0xff};
    KbmPadState st; memset(&st, 0, sizeof(st));
    assert(kbm_pad_parse_x360(r, sizeof(r), &st) && st.connected);
    assert(st.buttons == (KBM_BTN_CROSS | KBM_BTN_L1 | KBM_BTN_OPTIONS | KBM_BTN_UP | KBM_BTN_L2));
    assert(st.l2 == 255 && st.r2 == 0 && st.lx == 255 && st.ly == 1 && st.rx == 128 && st.ry == 128);
    r[1] = 0x03; assert(!kbm_pad_parse_x360(r, 3, &st));          /* LED status message: ignored */
    /* merge: buttons combined, a moving pad stick wins, triggers max, idle pad stick keeps the mouse */
    KbmFrame f = { KBM_BTN_SQUARE, 128, 128, 200, 60, 0, 40 };
    KbmPadState p = { 1, KBM_BTN_CROSS, 128, 10, 130, 126, 90, 0 };
    kbm_pad_merge(&f, &p);
    assert(f.buttons == (KBM_BTN_SQUARE | KBM_BTN_CROSS) && f.lx == 128 && f.ly == 10 && f.rx == 200 && f.ry == 60 && f.l2 == 90 && f.r2 == 40);
    p.connected = 0; p.buttons = KBM_BTN_PS; kbm_pad_merge(&f, &p);
    assert(!(f.buttons & KBM_BTN_PS));
}

static void test_logitech_wheel(void) {
    KbmWheelId id;
    assert(kbm_wheel_identify(0x046d, 0xc260, 0, NULL, 0, &id) && id.mode == KBM_WHEEL_PS && !id.g923);
    assert(kbm_wheel_identify(0x046d, 0xc24f, 0, NULL, 0, &id) && id.mode == KBM_WHEEL_NATIVE && !strcmp(kbm_wheel_name(&id), "Logitech G29"));
    assert(kbm_wheel_identify(0x046d, 0xc267, 0, NULL, 0, &id) && id.mode == KBM_WHEEL_G923_PS && id.g923);
    assert(kbm_wheel_identify(0x046d, 0xc294, 0x1352, NULL, 0, &id) && id.mode == KBM_WHEEL_COMPAT && !id.g923);   /* G29 */
    assert(kbm_wheel_identify(0x046d, 0xc294, 0x3801, NULL, 0, &id) && id.mode == KBM_WHEEL_COMPAT && id.g923);    /* G923 */
    assert(!kbm_wheel_identify(0x046d, 0xc294, 0x0100, NULL, 0, &id));         /* a real old Driving Force */
    assert(!kbm_wheel_identify(0x046d, 0xc52b, 0, NULL, 0, &id));              /* Logitech receiver */
    assert(!kbm_wheel_identify(0x054c, 0xc260, 0, NULL, 0, &id));
    /* configuration: one HID interface, IN 0x81 + OUT 0x01 */
    const uint8_t cfg[] = {9,2,41,0,1,1,0,0x80,0x32, 9,4,0,0,2,3,0,0,0, 9,0x21,0x11,0x01,0,1,0x22,0xa0,0,
                           7,5,0x81,3,64,0,1, 7,5,0x01,3,64,0,1};
    KbmPadLayout L;
    assert(kbm_wheel_find_iface(cfg, sizeof(cfg), &L) && L.type == KBM_PAD_WHEEL && L.iface == 0 && L.ep_in == 0x81 && L.ep_out == 0x01);
    const uint8_t vendor[] = {9,2,25,0,1,1,0,0x80,0x32, 9,4,0,0,1,0xff,0,0,0, 7,5,0x81,3,64,0,1};
    assert(!kbm_wheel_find_iface(vendor, sizeof(vendor), &L));

    /* native 12-byte: cross + right paddle + options, hat right, wheel 1/4 right, gas floored, 3rd gear */
    uint8_t nr[12] = {0x10 | 2, 0x01 | 0x20, 4, 0x10, 0x00, 0xa0, 0, 255, 255, 0, 0, 0};
    uint8_t rest[12] = {8, 0, 0, 0, 0x00, 0x80, 255, 255, 255, 0, 0, 0};
    assert(kbm_wheel_guess_inverted(KBM_WHEEL_NATIVE, rest, 12) == 1);
    KbmWheelRaw w;
    assert(kbm_wheel_parse(KBM_WHEEL_NATIVE, nr, 12, 1, &w));
    assert(w.buttons == (KBM_BTN_CROSS | KBM_BTN_RIGHT | KBM_BTN_R1 | KBM_BTN_OPTIONS | KBM_BTN_PS));
    assert(w.steer == 0xa000 && w.gas == 65535 && w.brake == 0 && w.gear == 3);
    assert(!kbm_wheel_parse(KBM_WHEEL_NATIVE, nr, 8, 1, &w));
    /* PS mode 64-byte (GIMX layout): square + L1 paddle + PS, wheel full left, brake half, reverse gear */
    uint8_t pr[64]; memset(pr, 0, sizeof(pr));
    pr[0] = 0x01; pr[5] = 0x08 | 0x10; pr[6] = 0x01; pr[7] = 0x01;
    pr[43] = 0; pr[44] = 0; pr[45] = 0xff; pr[46] = 0xff; pr[47] = 0xff; pr[48] = 0x7f; pr[49] = 0xff; pr[50] = 0xff; pr[51] = 0x80;
    assert(kbm_wheel_guess_inverted(KBM_WHEEL_PS, pr, 64) == 1);
    assert(kbm_wheel_parse(KBM_WHEEL_PS, pr, 64, 1, &w));
    assert(w.buttons == (KBM_BTN_SQUARE | KBM_BTN_L1 | KBM_BTN_PS) && w.steer == 0 && w.gas == 0 && w.brake > 32000 && w.brake < 33000 && w.gear == 7);
    pr[0] = 0x02; assert(!kbm_wheel_parse(KBM_WHEEL_PS, pr, 64, 1, &w));

    /* shaping: car 720 on a 720 hardware range, 25% anti-deadzone */
    KbmWheelCfg c = { 720, 180, 360, 25, 10, 1 };
    KbmWheelRaw r; memset(&r, 0, sizeof(r)); r.steer = 32768;
    KbmPadState s;
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 720, 1, &s);
    assert(s.connected && s.lx == 128 && s.ly == 128 && s.l2 == 0 && s.r2 == 0);
    r.steer = 65535;                         /* full lock right */
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 720, 1, &s); assert(s.lx == 255);
    r.steer = 32768 + 600;                   /* ~6.6 degrees: just past centre, jumps to the anti-deadzone */
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 720, 1, &s); assert(s.lx >= 128 + 32 && s.lx <= 128 + 36);
    r.steer = 32768 - 16384;                 /* 180 degrees left of 720: half way */
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 720, 1, &s); assert(s.lx < 128 - 70 && s.lx > 128 - 85);
    kbm_wheel_shape(&r, &c, KBM_LAYER_BIKE, 720, 1, &s);   assert(s.lx == 1);           /* bike lock 180: full */
    kbm_wheel_shape(&r, &c, KBM_LAYER_BIKE, 180, 1, &s);   assert(s.lx < 128 - 70);     /* wheel set to 180 */
    r.steer = 32768; r.gas = 65535; r.brake = 32768;
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 720, 1, &s); assert(s.r2 == 255 && s.l2 >= 135 && s.l2 <= 142);
    r.gear = 7;                              /* shifter in R: gas pedal reverses (L2) */
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 720, 1, &s); assert(s.l2 == 255 && s.r2 >= 135 && s.r2 <= 142);
    r.buttons = KBM_BTN_CROSS; r.steer = 0;
    kbm_wheel_shape(&r, &c, KBM_LAYER_FOOT, 720, 0, &s);   /* GTA on foot: buttons only */
    assert(s.buttons == KBM_BTN_CROSS && s.lx == 128 && s.l2 == 0 && s.r2 == 0);
    assert(kbm_wheel_degrees(&c, KBM_LAYER_AIR) == 360 && kbm_wheel_degrees(&c, KBM_LAYER_FOOT) == 720);

    /* Thrustmaster: T300 RS in PS4 position / T-GT II PC = PS4-style report, 0x60 commands; other b6xx are recorded */
    assert(kbm_wheel_identify(0x044f, 0xb66d, 0, NULL, 0, &id) && id.mode == KBM_WHEEL_PS && id.ffb == KBM_FFB_TM && id.max_deg == 1080);
    assert(!strcmp(kbm_wheel_name(&id), "Thrustmaster T300/T-GT II"));
    assert(kbm_wheel_identify(0x044f, 0xb681, 0, NULL, 0, &id) && id.mode == KBM_WHEEL_CAPTURE && !strcmp(kbm_wheel_name(&id), "Thrustmaster T-GT II (GT)"));
    assert(kbm_wheel_identify(0x044f, 0xb65d, 0, NULL, 0, &id) && id.mode == KBM_WHEEL_CAPTURE);
    assert(!kbm_wheel_identify(0x044f, 0xb10a, 0, NULL, 0, &id));        /* a Thrustmaster joystick */
    /* Hori Apex: PC position = Xbox 360 reports; known id or a wheel-ish name on an Xbox 360 interface */
    assert(kbm_wheel_identify(0x0f0d, 0x00a4, 0, NULL, 0, &id) && id.mode == KBM_WHEEL_XINPUT && id.ffb == KBM_FFB_NONE && id.max_deg == 270);
    assert(kbm_wheel_identify(0x0f0d, 0x0199, 0, "HORI Racing Wheel APEX", 1, &id) && id.mode == KBM_WHEEL_XINPUT);
    assert(kbm_wheel_identify(0x0f0d, 0x0199, 0, "Racing Wheel Apex", 0, &id) && id.mode == KBM_WHEEL_CAPTURE);
    assert(!kbm_wheel_identify(0x0f0d, 0x0092, 0, "HORI Fighting Commander", 1, &id));
    assert(kbm_wheel_identify(0x046d, 0xc260, 0, NULL, 0, &id) && id.ffb == KBM_FFB_LOGI && id.brand == KBM_WBRAND_LOGI);
    /* Xbox 360 report: wheel half right, gas floored, A + guide */
    uint8_t xr[20] = {0x00, 0x14, 0x00, 0x14, 0x00, 0xff, 0x00, 0x40, 0, 0, 0, 0, 0, 0};
    assert(kbm_wheel_guess_inverted(KBM_WHEEL_XINPUT, xr, 20) == 0);
    assert(kbm_wheel_parse(KBM_WHEEL_XINPUT, xr, 20, 0, &w));
    assert(w.buttons == (KBM_BTN_CROSS | KBM_BTN_PS) && w.gas == 65535 && w.brake == 0 && w.steer == 0xc000);
    /* a 270-degree wheel: the 720 car rotation is capped, full lock = full stick */
    memset(&r, 0, sizeof(r)); r.steer = 65535;
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 270, 1, &s); assert(s.lx == 255);
    r.steer = 32768 + 8192;                  /* 33.75 degrees of 270: a quarter */
    kbm_wheel_shape(&r, &c, KBM_LAYER_VEHICLE, 270, 1, &s); assert(s.lx > 128 + 50 && s.lx < 128 + 62);
    uint8_t tm[KBM_TM_CMD_LEN], tm2[2][KBM_TM_CMD_LEN];
    kbm_wheel_tm_open(tm, 1); assert(tm[0] == 0x60 && tm[1] == 0x01 && tm[2] == 0x05 && tm[3] == 0);
    kbm_wheel_tm_range(tm, 900); assert(tm[1] == 0x08 && tm[2] == 0x11 && (tm[3] | tm[4] << 8) == 900 * 0x3c);
    kbm_wheel_tm_range(tm, 5000); assert((tm[3] | tm[4] << 8) == 1080 * 0x3c);
    kbm_wheel_tm_spring(tm2, 100); assert(tm2[0][2] == 0x04 && tm2[0][3] == 0x01 && tm2[1][2] == 0x03 && tm2[1][3] == 0xff && tm2[1][4] == 0xff);
    kbm_wheel_tm_gain(tm, 100); assert(tm[1] == 0x02 && tm[2] == 0xff);
    /* a real T300 RS (044f:b66d, PS4 position) report, from a tester's log (v0.19, FW 10.60): at rest,
     * wheel 0x7fa7 at byte 43, the three pedals 0xffff (inverted). Then 45 degrees right of a 720 range
     * with gas half way, and 90 degrees left with the brake floored. */
    {
        static const char hex[] =
            "01808080800800000000000000000000000000000000000000000000000000000000000000000000000000a77fffffffffffff00ffff00000000000000000000";
        uint8_t t3[64];
        for (int i = 0; i < 64; ++i) { unsigned v; sscanf(hex + 2 * i, "%2x", &v); t3[i] = (uint8_t)v; }
        assert(kbm_wheel_guess_inverted(KBM_WHEEL_PS, t3, 64) == 1);
        assert(kbm_wheel_parse(KBM_WHEEL_PS, t3, 64, 1, &w));
        assert(w.steer == 0x7fa7 && w.gas == 0 && w.brake == 0 && w.clutch == 0 && w.buttons == 0 && w.gear == 0);
        kbm_wheel_shape(&w, &c, KBM_LAYER_VEHICLE, 720, 1, &s);
        assert(s.lx == 128 && s.l2 == 0 && s.r2 == 0);              /* 0.2 degrees off centre: rests */
        uint16_t st = 32768 + 45 * 65536 / 720;
        t3[43] = st & 0xff; t3[44] = st >> 8; t3[45] = 0xff; t3[46] = 0x7f;   /* gas half way (inverted 0x7fff) */
        assert(kbm_wheel_parse(KBM_WHEEL_PS, t3, 64, 1, &w));
        kbm_wheel_shape(&w, &c, KBM_LAYER_VEHICLE, 720, 1, &s);
        assert(s.lx > 128 + 32 && s.lx < 128 + 60 && s.r2 > 100 && s.r2 < 160 && s.l2 == 0);
        KbmFrame mf; memset(&mf, 0, sizeof(mf)); mf.lx = mf.ly = mf.rx = mf.ry = 128;
        kbm_pad_merge(&mf, &s);                                      /* what the virtual DualSense gets */
        assert(mf.lx == s.lx && mf.r2 == s.r2);
        st = 32768 - 90 * 65536 / 720;
        t3[43] = st & 0xff; t3[44] = st >> 8; t3[45] = t3[46] = 0xff; t3[47] = t3[48] = 0x00;
        assert(kbm_wheel_parse(KBM_WHEEL_PS, t3, 64, 1, &w));
        kbm_wheel_shape(&w, &c, KBM_LAYER_VEHICLE, 720, 1, &s);
        assert(s.lx > 128 - 70 && s.lx < 128 - 40 && s.l2 == 255 && s.r2 == 0);   /* a quarter of the lock + 25% anti-deadzone */
        t3[0] = 0x05;                                                /* another report id: not a wheel state */
        assert(!kbm_wheel_parse(KBM_WHEEL_PS, t3, 64, 1, &w));
        assert(!kbm_wheel_parse(KBM_WHEEL_PS, t3, 40, 1, &w));
    }
    /* the IN endpoint's polling interval and packet size are kept (logged when a wheel connects) */
    assert(kbm_wheel_find_iface(cfg, sizeof(cfg), &L) && L.in_interval == 1 && L.in_maxpkt == 64);

    /* commands (lg4ff) */
    uint8_t cmd[7], two[2][7]; int rid;
    kbm_wheel_cmd_range(cmd, 900); assert(cmd[0] == 0xf8 && cmd[1] == 0x81 && cmd[2] == 0x84 && cmd[3] == 0x03);
    kbm_wheel_cmd_range(cmd, 10);  assert(cmd[2] == 40 && cmd[3] == 0);
    assert(kbm_wheel_cmd_spring(two, 0) == 1 && two[0][0] == 0xf5);
    assert(kbm_wheel_cmd_spring(two, 100) == 2 && two[0][0] == 0xfe && two[0][1] == 0x0d && two[1][0] == 0x14);
    assert(two[0][2] == two[0][3] && two[0][2] == 0x07 && two[0][4] == 0xff);    /* lg4ff at 0xffff: a = (0xc*0xaaaa+6*0x5555)>>1 */
    kbm_wheel_cmd_spring(two, 40); assert(two[0][2] == 0x03 && two[0][4] == 0x4c);
    kbm_wheel_identify(0x046d, 0xc294, 0x1352, NULL, 0, &id);
    assert(kbm_wheel_cmd_native_switch(&id, two, &rid) == 2 && rid == 0 && two[0][1] == 0x0a && two[1][1] == 0x09 && two[1][2] == 0x05);
    kbm_wheel_identify(0x046d, 0xc267, 0, NULL, 0, &id);
    assert(kbm_wheel_cmd_native_switch(&id, two, &rid) == 1 && rid == 0x30 && two[0][2] == 0x07);
    kbm_wheel_identify(0x046d, 0xc260, 0, NULL, 0, &id);
    assert(kbm_wheel_cmd_native_switch(&id, two, &rid) == 0);
}


/* v0.21: PS5 KBM Bridge's /data/ps5-kbm is copied once to /data/ps5-control-hub */
static void put_text(const char *path, const char *text) { FILE *f = fopen(path, "w"); assert(f); fputs(text, f); fclose(f); }
static int get_text(const char *path, char *buf, size_t n) {
    FILE *f = fopen(path, "r"); if (!f) return 0;
    size_t r = fread(buf, 1, n - 1, f); buf[r] = 0; fclose(f); return 1;
}
/* issues #4 / #5: receivers that claim boot protocol but send their own reports */
static void test_hid_fixes(void) {
    KbmMouseFmt f; uint8_t o[4]; int sw;
    /* Razer HyperSpeed 1532:00b9: bytes from the issue */
    kbm_mouse_fmt_init(&f, 0x1532, 0x00b9);
    assert(f.mode == KBM_MFMT_HID16 && f.known);
    const uint8_t a[8] = {0, 0, 0, 0, 0x01, 0, 0, 0}, b[8] = {0, 0, 0, 0, 0xff, 0xff, 0x01, 0},
                  c[8] = {0x01, 0, 0, 0, 0, 0, 0, 0}, d[8] = {0, 0, 0, 0xff, 0, 0, 0, 0};
    assert(kbm_mouse_fix(&f, a, 8, o, &sw) && o[1] == 1 && o[2] == 0 && !sw);
    assert(kbm_mouse_fix(&f, b, 8, o, &sw) && (int8_t)o[1] == -1 && o[2] == 1);
    assert(kbm_mouse_fix(&f, c, 8, o, &sw) && o[0] == 1 && !o[1] && !o[2]);
    assert(kbm_mouse_fix(&f, d, 8, o, &sw) && (int8_t)o[3] == -1);
    /* fast flick: clamped to int8, the rest arrives with the next reports */
    const uint8_t big[8] = {0, 0, 0, 0, 0x2c, 0x01, 0x00, 0xff};   /* X=+300, Y=-256 */
    const uint8_t still[8] = {0};
    int sx = 0, sy = 0;
    assert(kbm_mouse_fix(&f, big, 8, o, &sw)); sx += (int8_t)o[1]; sy += (int8_t)o[2];
    for (int i = 0; i < 3; ++i) { assert(kbm_mouse_fix(&f, still, 8, o, &sw)); sx += (int8_t)o[1]; sy += (int8_t)o[2]; }
    assert(sx == 300 && sy == -256);
    /* ordinary boot mouse: never converted */
    kbm_mouse_fmt_init(&f, 0x046d, 0xc52b);
    const uint8_t m4[4] = {0, 5, 0xfb, 0};
    for (int i = 0; i < 100; ++i) assert(!kbm_mouse_fix(&f, m4, 4, o, &sw));
    assert(f.mode == KBM_MFMT_BOOT);
    /* unknown mouse with the 16-bit layout: switches after a run, back on boot movement */
    kbm_mouse_fmt_init(&f, 0x1234, 0x5678);
    int switched = 0;
    for (int i = 0; i < 40; ++i) {
        uint8_t r[8] = {0, 0, 0, 0, (uint8_t)(i & 1 ? 2 : 0xfe), (uint8_t)(i & 1 ? 0 : 0xff), 1, 0};
        int conv = kbm_mouse_fix(&f, r, 8, o, &sw);
        if (sw == KBM_MFMT_HID16) switched = i + 1;
        if (switched && i >= switched) assert(conv && o[2] == 1);
    }
    assert(switched > 0 && f.mode == KBM_MFMT_HID16);
    const uint8_t boot8[8] = {0, 3, 0, 0, 0, 0, 0, 0};
    assert(!kbm_mouse_fix(&f, boot8, 8, o, &sw) && sw == KBM_MFMT_BOOT);
    /* a still 8-byte boot mouse with constant vendor bytes is not mistaken for 16-bit */
    kbm_mouse_fmt_init(&f, 0x1234, 0x5679);
    const uint8_t junk[8] = {0, 0, 0, 0, 0x11, 0x22, 0x33, 0x44};
    for (int i = 0; i < 100; ++i) assert(!kbm_mouse_fix(&f, junk, 8, o, &sw));
    /* keyboards */
    assert(!kbm_keyboard_ignore(8, 0) && !kbm_keyboard_ignore(8, 1));
    assert(kbm_keyboard_ignore(16, 1));        /* macro-key interface of a mouse receiver */
    assert(!kbm_keyboard_ignore(16, 0));       /* plain keyboard: read the first 8 bytes as before */
    assert(kbm_keyboard_ignore(4, 0));
}

/* v0.22: real DualSense ids from the kernel log, each turned off at most once */
static void test_ds_off(void) {
    KbmDevEvent e; KbmDsTracker t; memset(&t, 0, sizeof(t));
    /* Ghostcontrol's own virtual device line: never a candidate */
    assert(kbm_dev_parse_klog("[MBus] DEVICE_ADDED type:1 subType:22 capabilityBattery:0 DeviceId:0x30000000a", &e));
    assert(e.event == KBM_DEV_ADDED && e.id == 0x30000000aull && e.subtype == 22 && e.battery == 0);
    assert(!kbm_ds_track(&t, &e) && !kbm_ds_pick(&t));
    /* a wheel / keyboard: no battery */
    assert(kbm_dev_parse_klog("DEVICE_ADDED subType:5 capabilityBattery:0 deviceId=0x2000000b1", &e) && !kbm_ds_track(&t, &e));
    /* the real DualSense */
    assert(kbm_dev_parse_klog("mbus: DEVICE_ADDED subType:1 capabilityBattery:1 DeviceId:0x10000002f other", &e));
    assert(kbm_ds_track(&t, &e) && t.n_on == 1 && kbm_ds_pick(&t) == 0x10000002full);
    assert(!kbm_ds_track(&t, &e));                          /* same line twice */
    kbm_ds_mark_done(&t, 0x10000002full);
    assert(!kbm_ds_pick(&t) && kbm_ds_is_done(&t, 0x10000002full));
    /* the user turns it off and on again: left alone */
    assert(kbm_dev_parse_klog("DEVICE_REMOVED DeviceId:0x10000002f", &e) && e.event == KBM_DEV_REMOVED);
    assert(kbm_ds_track(&t, &e) && t.n_on == 0);
    assert(kbm_dev_parse_klog("DEVICE_ADDED subType:1 capabilityBattery:1 DeviceId:0x10000002f", &e) && kbm_ds_track(&t, &e));
    assert(!kbm_ds_pick(&t));
    /* a second controller is still picked */
    assert(kbm_dev_parse_klog("DEVICE_ADDED subType:1 capabilityBattery:1 DeviceId:0x100000030", &e) && kbm_ds_track(&t, &e));
    assert(kbm_ds_pick(&t) == 0x100000030ull);
    /* lines that aren't device events */
    assert(!kbm_dev_parse_klog("DEVICE_ADDED without an id", &e));
    assert(!kbm_dev_parse_klog("something DeviceId:0x10", &e));
    assert(!kbm_dev_parse_klog(NULL, &e));
    /* v0.24 automatic switch */
    assert(kbm_dev_parse_klog("DEVICE_ADDED subType:1 capabilityBattery:1 DeviceId:0x10000002f", &e) && kbm_dev_is_real_added(&e));
    assert(kbm_dev_parse_klog("DEVICE_ADDED subType:22 capabilityBattery:0 DeviceId:0x30000000a", &e) && !kbm_dev_is_real_added(&e));
    assert(kbm_dev_parse_klog("DEVICE_REMOVED DeviceId:0x10000002f", &e) && !kbm_dev_is_real_added(&e));
    kbm_ds_forget_done(&t);
    assert(kbm_ds_pick(&t) == 0x10000002full);                      /* may be turned off again */
    assert(kbm_pad_at_rest(0, 10, 0) && !kbm_pad_deliberate(0, 10, 0));
    assert(!kbm_pad_deliberate(0, 100, 0) && kbm_pad_deliberate(0, 0, 200) && kbm_pad_deliberate(0x4000, 0, 0));
    assert(!kbm_pad_at_rest(0, 0, 90));
    /* v0.25 switch combo: Create + Options held 1 s, once per hold */
    KbmCombo cb; memset(&cb, 0, sizeof(cb));
    const uint32_t both = KBM_BTN_CREATE | KBM_BTN_OPTIONS;
    assert(!kbm_combo_step(&cb, KBM_BTN_OPTIONS, 1000) && !kbm_combo_held(KBM_BTN_OPTIONS));
    assert(!kbm_combo_step(&cb, both, 2000) && kbm_combo_held(both | KBM_BTN_CROSS));
    assert(!kbm_combo_step(&cb, both, 2000 + 900000000ull));
    assert(kbm_combo_step(&cb, both, 2000 + 1000000000ull));
    assert(!kbm_combo_step(&cb, both, 2000 + 3000000000ull));        /* still held: no repeat */
    assert(!kbm_combo_step(&cb, 0, 5000000000ull));
    assert(!kbm_combo_step(&cb, both, 6000000000ull) && kbm_combo_step(&cb, both, 7000000000ull));
    assert(!kbm_combo_step(&cb, KBM_BTN_CREATE, 7100000000ull) && !kbm_combo_step(&cb, both, 7200000000ull));   /* let go of one: starts over */
}

/* issue #8: WebSocket pieces of the keyboard/mouse-from-a-PC server */
static void test_netin(void) {
    uint8_t d[20];
    kbm_sha1((const uint8_t *)"abc", 3, d);
    assert(d[0] == 0xa9 && d[1] == 0x99 && d[19] == 0x9d);        /* a9993e36...9cd0d89d */
    char longmsg[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    kbm_sha1((const uint8_t *)longmsg, strlen(longmsg), d);
    assert(d[0] == 0x84 && d[1] == 0x98 && d[19] == 0xf1);        /* 84983e44...e54670f1 */
    char acc[32];
    kbm_ws_accept("dGhlIHNhbXBsZSBub25jZQ==", acc);                 /* RFC 6455 example */
    assert(!strcmp(acc, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));
    char key[64];
    assert(kbm_ws_find_key("GET / HTTP/1.1\r\nHost: x\r\nsec-websocket-key: abc==\r\n\r\n", key, sizeof(key)) && !strcmp(key, "abc=="));
    assert(!kbm_ws_find_key("GET / HTTP/1.1\r\n\r\n", key, sizeof(key)));
    /* masked binary frame "K" + 8 bytes */
    uint8_t msg[9] = {'K', 0x02, 0, 0x1a, 0, 0, 0, 0, 0}, mask[4] = {1, 2, 3, 4}, fr[64];
    fr[0] = 0x82; fr[1] = 0x80 | 9; memcpy(fr + 2, mask, 4);
    for (int i = 0; i < 9; ++i) fr[6 + i] = msg[i] ^ mask[i & 3];
    KbmWsFrame f;
    assert(kbm_ws_parse(fr, 5, 256, &f) == 0);                     /* incomplete */
    assert(kbm_ws_parse(fr, 15, 256, &f) == 1 && f.opcode == 2 && f.payload_len == 9 && f.header_len == 6);
    uint8_t out[8];
    assert(kbm_net_decode(fr + 6, 9, out) == KBM_NET_KEYS && out[0] == 0x02 && out[2] == 0x1a);
    uint8_t um[3] = {0x82, 0x01, 'P'};
    assert(kbm_ws_parse(um, 3, 256, &f) == -1);                    /* unmasked: rejected */
    const uint8_t m[7] = {'M', 0x01, 0x2c, 0x01, 0xff, 0xff, 0xff};  /* left button, dx 300, dy -1, wheel -1 */
    assert(kbm_net_decode(m, 7, out) == KBM_NET_MOUSE && out[0] == 1 && out[3] == 0xff && out[4] == 0x2c && out[5] == 1 && out[6] == 0xff && out[7] == 0xff);
    KbmMouseFmt mf; memset(&mf, 0, sizeof(mf)); mf.mode = KBM_MFMT_HID16; mf.known = 1;
    uint8_t b4[4]; int sw;
    assert(kbm_mouse_fix(&mf, out, 8, b4, &sw) && b4[1] == 127 && (int8_t)b4[2] == -1 && (int8_t)b4[3] == -1);
    assert(kbm_net_decode((const uint8_t *)"P", 1, out) == KBM_NET_PING);
    assert(kbm_net_decode((const uint8_t *)"K12", 3, out) == -1 && kbm_net_decode((const uint8_t *)"X", 1, out) == -1);
}

static void test_settings_move(void) {
    char root[] = "/tmp/kbm_migrate_XXXXXX";
    assert(mkdtemp(root));
    char od[300], nd[300], p[400], buf[64], msg[512];
    struct stat st;
    snprintf(od, sizeof od, "%s/ps5-kbm", root);
    snprintf(nd, sizeof nd, "%s/ps5-control-hub", root);
    assert(kbm_migrate_settings(od, nd, msg, sizeof msg) == 0 && !msg[0] && stat(nd, &st) != 0);   /* fresh install */
    assert(mkdir(od, 0755) == 0);
    snprintf(p, sizeof p, "%s/config.ini", od); put_text(p, "sens=7\n");
    snprintf(p, sizeof p, "%s/gta6_vehicles.txt", od); put_text(p, "0a38d858 car\n");
    snprintf(p, sizeof p, "%s/launch.ini", od); put_text(p, "standby=1\n");
    snprintf(p, sizeof p, "%s/profiles", od); assert(mkdir(p, 0755) == 0);
    snprintf(p, sizeof p, "%s/profiles/mine.json", od); put_text(p, "{\"id\":\"mine\"}");
    snprintf(p, sizeof p, "%s/profiles/other.json", od); put_text(p, "{}");
    assert(kbm_migrate_settings(od, nd, msg, sizeof msg) == 4);
    assert(strstr(msg, "4 file(s)") && !strstr(msg, "could not"));
    snprintf(p, sizeof p, "%s/config.ini", nd); assert(get_text(p, buf, sizeof buf) && !strcmp(buf, "sens=7\n"));
    snprintf(p, sizeof p, "%s/gta6_vehicles.txt", nd); assert(get_text(p, buf, sizeof buf) && !strcmp(buf, "0a38d858 car\n"));
    snprintf(p, sizeof p, "%s/profiles/mine.json", nd); assert(get_text(p, buf, sizeof buf) && !strcmp(buf, "{\"id\":\"mine\"}"));
    snprintf(p, sizeof p, "%s/launch.ini", nd); assert(stat(p, &st) != 0);        /* the one-shot hint stays behind */
    snprintf(p, sizeof p, "%s/config.ini", od); assert(stat(p, &st) == 0);         /* copied, not moved */
    put_text(p, "sens=1\n");                                                      /* once moved, never again */
    assert(kbm_migrate_settings(od, nd, msg, sizeof msg) == 0);
    snprintf(p, sizeof p, "%s/config.ini", nd); assert(get_text(p, buf, sizeof buf) && !strcmp(buf, "sens=7\n"));
    char cmd[400]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", root); assert(system(cmd) == 0);
}

static void kb3(KbmEngine *e, uint8_t mods, uint8_t a, uint8_t b, uint8_t c) {
    uint8_t r[8] = {mods, 0, a, b, c, 0, 0, 0};
    assert(kbm_keyboard(e, 0, r, 8));
}
/* v16: full GTA VI PC map per layer (Miguel: S on foot is never L2). */
static void test_gta6_v16_inputs(void) {
    static KbmConfig c; kbm_config_defaults(&c);
    assert(kbm_is_gta6_title("PPSA38500") && kbm_is_gta6_title("PPSA01547") &&
           kbm_is_gta6_title("PPSA29660") && !kbm_is_gta6_title("PPSA00000"));
    assert(kbm_is_gta6_hook_title("PPSA38500") && !kbm_is_gta6_hook_title("PPSA01547"));
    KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
    KbmFrame f; uint64_t t = MS(1000);
    /* foot WASD + diagonals: exact stick bytes, no buttons */
    struct { uint8_t a, b; int lx, ly; } mv[] = {
        {0x1a,0,128,1},{0x16,0,128,255},{0x04,0,1,128},{0x07,0,255,128},
        {0x1a,0x04,38,38},{0x1a,0x07,218,38},{0x16,0x04,38,218},{0x16,0x07,218,218}};
    for (size_t i = 0; i < sizeof(mv)/sizeof(mv[0]); ++i) {
        kb(&e, 0, mv[i].a, mv[i].b); kbm_frame(&e, t += MS(10), &f);
        assert(f.lx == mv[i].lx && f.ly == mv[i].ly && f.buttons == 0);
    }
    kb(&e, 0, 0, 0);
    /* foot actions */
    kb(&e, 0x02, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L3);      /* Shift run */
    kb(&e, 0x01, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CIRCLE);  /* Ctrl crouch */
    kb(&e, 0, 0x06, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_R3);      /* C look behind (GTA V) */
    kb(&e, 0x04, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);               /* Alt down: tap/hold pending (v32) */
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CIRCLE);      /* Alt tap = dodge (v32) */
    kbm_frame(&e, t += MS(200), &f); assert(f.buttons == 0);
    kb(&e, 0, 0x2c, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CROSS);   /* Space jump */
    kb(&e, 0, 0x08, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_TRIANGLE);/* E pure Triangle */
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(300), &f); kb(&e, 0, 0x15, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_SQUARE);  /* R reload */
    kb(&e, 0, 0x19, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_SQUARE);  /* V threaten/melee */
    kb(&e, 0, 0x17, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L2);   /* T Talk L2, never map */
    kb(&e, 0, 0x14, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_R1);      /* Q cover */
    kb(&e, 0, 0x10, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_TOUCH);   /* M map */
    kb(&e, 0, 0x29, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_OPTIONS); /* Esc pause */
    kb(&e, 0, 0x1d, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);               /* Z tap/hold pending (v40) */
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_DOWN);    /* Z tap objective (v40) */
    kbm_frame(&e, t += MS(200), &f); assert(f.buttons == 0);
    kb(&e, 0, 0x1b, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_LEFT);    /* X shoulder */
    kb(&e, 0, 0x52, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_UP && f.ly == 128);
    kb(&e, 0, 0x28, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CROSS);   /* Enter */
    kb(&e, 0, 0x26, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);               /* 9 unbound, never Triangle */
    kb(&e, 0, 0, 0);
    /* melee combos keep LS direction; S+V = Square + stick down, never L2 */
    kb(&e, 0, 0x16, 0x19); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_SQUARE && f.ly == 255 && !(f.buttons & KBM_BTN_L2));
    kb3(&e, 0, 0x1a, 0x07, 0x19); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_SQUARE && f.lx == 218 && f.ly == 38);
    kb(&e, 0, 0, 0);
    /* Tab hold: L1 for as long as held (wheel), release closes */
    kb(&e, 0, 0x2b, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kbm_frame(&e, t += MS(500), &f); assert(f.buttons == KBM_BTN_L1);
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    /* mouse: RMB aim L2, LMB fire R2 */
    uint8_t rmb[4] = {2,0,0,0}, lmb[4] = {1,0,0,0}, m0[4] = {0,0,0,0};
    kbm_mouse(&e, 0, rmb, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L2 && f.l2 == 255); /* foot: instant, no ramp */
    kbm_mouse(&e, 0, m0, 4, t);
    kbm_mouse(&e, 0, lmb, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_R2 && f.r2 == 255); /* foot: instant, no ramp */
    kbm_mouse(&e, 0, m0, 4, t);
    /* scroll down = previous weapon macro (GTA V direction) L1 -> L1+Right -> L1 -> off; no zoom dpad */
    uint8_t wd[4] = {0,0,0,(uint8_t)-1}, wu[4] = {0,0,0,1};
    kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kbm_frame(&e, t += MS(60), &f); assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));
    kbm_frame(&e, t += MS(100), &f); assert(f.buttons == KBM_BTN_L1);
    kbm_frame(&e, t += MS(100), &f); assert(f.buttons == 0);
    /* scroll up = next weapon (L1+Right, GTA V) */
    kbm_mouse(&e, 0, wu, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kbm_frame(&e, t += MS(60), &f); assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_RIGHT));
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
    /* queued notches: two quick scroll-downs = two steps, none lost */
    kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(10), &f);
    kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(60), &f);
    assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));
    kbm_frame(&e, t += MS(140), &f); assert(f.buttons == KBM_BTN_L1);   /* second step starts */
    kbm_frame(&e, t += MS(60), &f); assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
    /* number slot 3: L1 + right stick right, then release */
    kb(&e, 0, 0x20, 0); kb(&e, 0, 0, 0);
    kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kbm_frame(&e, t += MS(100), &f); assert((f.buttons & KBM_BTN_L1) && f.rx > 200 && f.ry == 128);
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0 && f.rx == 128);
    /* Y tap scan / hold sub-options (v40), never map */
    kb(&e, 0, 0x1c, 0);
    kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    kbm_frame(&e, t += MS(400), &f); assert(f.buttons == KBM_BTN_DOWN);
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(400), &f); assert(f.buttons == 0);
    /* car layer: W R2, S L2 brake/reverse, A/D steer, Space handbrake */
    kbm_set_layer(&e, KBM_LAYER_VEHICLE);
    kb(&e, 0, 0x1a, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_R2 && f.ly == 128);
    kb(&e, 0, 0x16, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L2 && f.ly == 128);
    kb(&e, 0, 0x04, 0); kbm_frame(&e, t += MS(10), &f); assert(f.lx == 1 && f.buttons == 0);
    kb(&e, 0, 0x2c, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CROSS);
    kb(&e, 0, 0x08, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L3);       /* E horn */
    kb(&e, 0, 0x0b, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CIRCLE);   /* H lights */
    kb(&e, 0, 0x36, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_LEFT);     /* , radio prev */
    kb(&e, 0, 0x37, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_RIGHT);    /* . radio next */
    kb(&e, 0, 0x2f, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_DOWN);     /* [ lower */
    kb(&e, 0, 0x30, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_UP);       /* ] raise */
    kb(&e, 0, 0x2b, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);       /* Tab wheel */
    kb(&e, 0, 0, 0);
    kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(10), &f); kbm_frame(&e, t += MS(60), &f);
    assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));                                           /* scroll in car */
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
    /* T talk hold in car (delayed D-pad up); U trunk hold */
    kb(&e, 0, 0x17, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    kbm_frame(&e, t += MS(360), &f); assert(f.buttons == KBM_BTN_UP); kb(&e, 0, 0, 0);
    kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    kb(&e, 0, 0x18, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_LEFT); kb(&e, 0, 0, 0);
    kbm_frame(&e, t += MS(800), &f); assert(f.buttons == 0);
    kb(&e, 0, 0x38, 0); kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_LEFT);
    kbm_frame(&e, t += MS(800), &f); assert(f.buttons == 0);
    /* bike + air */
    kbm_set_layer(&e, KBM_LAYER_BIKE);
    kb(&e, 0, 0x1a, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_R2);
    kb(&e, 0, 0x16, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L2);
    kb(&e, 0x02, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.ly == 1 && f.buttons == KBM_BTN_CROSS); /* Shift bike sprint+lean */
    kb(&e, 0x01, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.ly == 255 && f.buttons == 0); /* Ctrl lean back */
    kb(&e, 0, 0x39, 0); kbm_frame(&e, t += MS(10), &f); assert((f.buttons & (KBM_BTN_L3|KBM_BTN_R3)) == (KBM_BTN_L3|KBM_BTN_R3)); /* Caps focus bike */
    kb(&e, 0, 0x2b, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kb(&e, 0, 0, 0);
    kbm_set_layer(&e, KBM_LAYER_AIR);
    kb(&e, 0, 0x1a, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_R2);
    kb(&e, 0, 0x16, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L2);
    kb(&e, 0, 0x04, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_SQUARE);   /* A yaw */
    kb(&e, 0, 0x07, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CIRCLE);   /* D yaw */
    kb(&e, 0, 0x0a, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L3);       /* G gear */
    kb(&e, 0, 0x2b, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kb(&e, 0, 0, 0);
    /* back on foot: S is movement again, never L2 (layer return) */
    kbm_set_layer(&e, KBM_LAYER_FOOT);
    kb(&e, 0, 0x16, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.ly == 255 && f.buttons == 0);
    kb(&e, 0, 0, 0);
    /* repair: old config with S stolen by aim + zoom on scroll + C look-back */
    static KbmConfig oc; kbm_config_defaults(&oc);
    kbm_config_parse(&oc, "[global]\nnotify_mode=0\n[profile.gta6]\nkey.aim=S\nkey.move_down=NONE\n"
                          "key.zoom_in=WHEEL_UP\nkey.zoom_out=WHEEL_DOWN\nkey.crouch=NONE\n");
    assert(oc.input_repair_applied && oc.notify_mode == 1);
    KbmEngine oe; kbm_init(&oe); load_profile(&oe, &oc, "gta6");
    kb(&oe, 0, 0x16, 0); kbm_frame(&oe, MS(10), &f);
    assert(f.ly == 255 && !(f.buttons & KBM_BTN_L2));               /* S repaired */
    kb(&oe, 0, 0x06, 0); kbm_frame(&oe, MS(20), &f);
    assert(f.buttons == KBM_BTN_R3);                                /* C look behind */
    kb(&oe, 0, 0, 0);
    kbm_mouse(&oe, 0, wd, 4, MS(30)); kbm_frame(&oe, MS(40), &f); kbm_frame(&oe, MS(100), &f);
    assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));               /* scroll = weapon */
    /* deliberate ESDF remap is preserved by repair */
    static KbmConfig ec; kbm_config_defaults(&ec);
    kbm_config_parse(&ec, "[profile.gta6]\nkey.move_up=E\nkey.move_down=D\nkey.move_left=S\nkey.move_right=F\n");
    KbmEngine ee; kbm_init(&ee); load_profile(&ee, &ec, "gta6");
    kb(&ee, 0, 0x08, 0); kbm_frame(&ee, MS(10), &f); assert(f.ly == 1 && f.buttons == 0);  /* E = forward */
    kb(&ee, 0, 0, 0);
    /* ESDF swap: interact/vehicle moved to freed WASD keys, not deleted */
    KbmProfile *ep = kbm_config_profile(&ec, "gta6");
    assert(kbm_profile_action(ep, "interact")->key[0] || kbm_profile_action(ep, "interact")->key[1]);
    assert(kbm_profile_action(ep, "vehicle")->key[0] || kbm_profile_action(ep, "vehicle")->key[1]);
    /* QA: T Talk on foot = L2; bike RMB sends nothing (no PULSE_L1) */
    kb(&e, 0, 0x17, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_L2);
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    kbm_set_layer(&e, KBM_LAYER_BIKE);
    kbm_mouse(&e, 0, rmb, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    kbm_mouse(&e, 0, m0, 4, t); kbm_set_layer(&e, KBM_LAYER_FOOT);
    e.menu_mode = 1;
    kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_DOWN);            /* map scroll, no weapon macro */
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
    e.menu_mode = 0;
    /* wheel delta 2 = two queued steps */
    uint8_t wd2[4] = {0,0,0,(uint8_t)-2};
    kbm_mouse(&e, 0, wd2, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kbm_frame(&e, t += MS(200), &f); assert(f.buttons == KBM_BTN_L1);   /* second step */
    kbm_frame(&e, t += MS(60), &f); assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
    /* number during scroll macro is queued, not overwritten/lost */
    kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);
    kb(&e, 0, 0x20, 0); kb(&e, 0, 0, 0);
    kbm_frame(&e, t += MS(300), &f); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_L1);   /* slot starts after */
    kbm_frame(&e, t += MS(100), &f); assert((f.buttons & KBM_BTN_L1) && f.rx > 200);
    kbm_frame(&e, t += MS(400), &f); assert(f.buttons == 0);
    /* hold macro follows the key beyond 650 ms */
    kb(&e, 0, 0x1c, 0);
    kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    kbm_frame(&e, t += MS(400), &f); assert(f.buttons == KBM_BTN_DOWN);
    kbm_frame(&e, t += MS(900), &f); assert(f.buttons == KBM_BTN_DOWN); /* Y still held */
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    /* v17 NPC sequence (Miguel video: "CUMPRIMENTAR X" + HEATHER touchpad):
     * walk -> RMB aim/focus -> release -> E interact/pickup (Triangle,
     * no mouse hold, no L2) -> T Talk -> M map -> walk
     * again.  Layer stays foot
     * and S never becomes L2 through the whole sequence. */
    kb(&e, 0, 0x1a, 0); kbm_frame(&e, t += MS(10), &f);
    assert(e.layer == KBM_LAYER_FOOT && f.ly == 1 && f.buttons == 0);          /* W walk */
    kb(&e, 0, 0, 0);
    kbm_mouse(&e, 0, rmb, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(e.layer == KBM_LAYER_FOOT && f.buttons == KBM_BTN_L2);              /* RMB focus */
    kb(&e, 0, 0x16, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.ly == 255 && f.buttons == KBM_BTN_L2);                            /* S back while aiming: LS, not extra L2 layer */
    kb(&e, 0, 0, 0); kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == 0 && f.l2 == 0);                                       /* released: L2 fully off */
    kb(&e, 0, 0x08, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_TRIANGLE);                                  /* E pure Triangle */
    kbm_frame(&e, t += MS(700), &f);
    assert(f.buttons == KBM_BTN_TRIANGLE);                                  /* hold E: still only Triangle */
    kb(&e, 0, 0, 0);
    kb(&e, 0, 0x17, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_L2);           /* T = Talk/greet */
    kb(&e, 0, 0, 0);
    kb(&e, 0, 0x10, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_TOUCH && !(f.buttons & KBM_BTN_L2));           /* M = map only */
    kb(&e, 0, 0, 0);
    kb(&e, 0, 0x16, 0); kbm_frame(&e, t += MS(10), &f);
    assert(e.layer == KBM_LAYER_FOOT && f.ly == 255 && f.buttons == 0);       /* S walk again */
    kb(&e, 0, 0, 0);
    /* v18 run: Shift alone never jumps; W+Shift pulses Cross (mash-run)
     * on top of L3, diagonal too; releasing Shift stops at once. */
    kb(&e, 0x02, 0, 0); kbm_frame(&e, MS(900000), &f);
    assert(f.buttons == KBM_BTN_L3);                                   /* stationary */
    kb(&e, 0, 0, 0); kbm_frame(&e, MS(900010), &f); kb3(&e, 0x02, 0x1a, 0x07, 0);
    int cross_on = 0, cross_off = 0;
    for (int i = 0; i < 4; ++i) {
        kbm_frame(&e, MS(900000) + (uint64_t)i * MS(30), &f);
        assert(f.lx > 128 && f.ly < 128);
        if (f.buttons & KBM_BTN_CROSS) cross_on = 1; else cross_off = 1;
    }
    assert(!cross_on && cross_off);                                     /* Shift never jumps */
    kb(&e, 0, 0x1a, 0x07); kbm_frame(&e, MS(900600), &f);
    assert(f.buttons == 0 && f.lx == 218 && f.ly == 38);              /* released: walk */
    kb(&e, 0, 0, 0);
    /* v18 migration: v17 config (melee=R, focus=V, trunk=T, no flag)
     * becomes R reload, V threaten, Caps focus, T Talk, E triangle;
     * a deliberate remap after v18 (flag set) is preserved. */
    static KbmConfig vc; kbm_config_defaults(&vc);
    kbm_config_parse(&vc, "[global]\nluna_v16_migrated=1\n[profile.gta6]\n"
                          "key.melee=R\nkey.focus=V\nkey.veh_trunk=T\nkey.interact=E\n");
    KbmProfile *vp = kbm_config_profile(&vc, "gta6");
    assert(kbm_profile_action(vp, "melee")->key[0] == 0x19);        /* V threaten */
    assert(kbm_profile_action(vp, "reload")->key[0] == 0x15);       /* R reload */
    assert(kbm_profile_action(vp, "focus")->key[0] == 0x39);        /* Caps focus */
    assert(kbm_profile_action(vp, "talk")->key[0] == 0x17);         /* T Talk foot */
    assert(kbm_profile_action(vp, "veh_trunk")->key[0] == 0x18 &&
           kbm_profile_action(vp, "veh_trunk")->layer == KBM_LAYER_VEHICLE); /* T trunk car */
    assert(kbm_profile_action(vp, "interact")->out == KBM_BTN_TRIANGLE); /* E pure Triangle */
    assert(vc.luna_v18_migrated == 1 && vc.input_repair_applied);
    static KbmConfig wc; kbm_config_defaults(&wc);
    kbm_config_parse(&wc, "[global]\nluna_v16_migrated=1\nluna_v18_migrated=1\n[profile.gta6]\n"
                          "key.melee=G\nkey.talk=N\n");
    KbmProfile *wp2 = kbm_config_profile(&wc, "gta6");
    assert(kbm_profile_action(wp2, "melee")->key[0] == 0x0a);       /* G kept */
    assert(kbm_profile_action(wp2, "talk")->key[0] == 0x11);        /* N kept */
    /* v19 contextual scroll: RMB ADS/sniper + scroll = zoom, never
     * weapon swap; release RMB + scroll = weapon again; Tab held keeps
     * scroll in the weapon wheel; car RMB (wheel) + scroll = weapon. */
    kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(10), &f); t = MS(2000000);
    kbm_mouse(&e, 0, rmb, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_L2);
    kbm_mouse(&e, 0, (uint8_t[]){2,0,0,1}, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == (KBM_BTN_L2 | KBM_BTN_UP));              /* zoom in */
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == KBM_BTN_L2);
    kbm_mouse(&e, 0, (uint8_t[]){2,0,0,(uint8_t)-1}, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == (KBM_BTN_L2 | KBM_BTN_DOWN));            /* zoom out */
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == KBM_BTN_L2);
    kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(10), &f);
    kbm_frame(&e, t += MS(60), &f);
    assert(f.buttons == (KBM_BTN_L1 | KBM_BTN_LEFT));            /* weapon prev */
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
    kb(&e, 0, 0x2b, 0); kbm_mouse(&e, 0, rmb, 4, t);
    kbm_mouse(&e, 0, (uint8_t[]){2,0,0,(uint8_t)-1}, 4, t); kbm_frame(&e, t += MS(10), &f);
    kbm_frame(&e, t += MS(60), &f);
    assert((f.buttons & KBM_BTN_L1) && (f.buttons & KBM_BTN_LEFT)); /* Tab wheel wins */
    kb(&e, 0, 0, 0); kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(400), &f);
    kbm_set_layer(&e, KBM_LAYER_VEHICLE);
    kbm_mouse(&e, 0, rmb, 4, t);
    kbm_mouse(&e, 0, (uint8_t[]){2,0,0,(uint8_t)-1}, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_L1);                              /* car RMB+scroll: weapon, no zoom */
    kbm_frame(&e, t += MS(60), &f);
    assert((f.buttons & KBM_BTN_L1) && (f.buttons & KBM_BTN_LEFT)); /* car scroll weapon */
    kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
    kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(400), &f);
    kb(&e, 0, 0x37, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_RIGHT);                          /* radio next intact */
    kb(&e, 0, 0, 0); kbm_set_layer(&e, KBM_LAYER_FOOT);
    e.menu_mode = 1;
    kbm_mouse(&e, 0, wu, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_UP);                             /* map zoom/menu up */
    kbm_frame(&e, t += MS(300), &f); e.menu_mode = 0;
    /* v20 weapon-in-hand invariant: WASD movement only, RMB aim,
     * LMB fire, R reload, Q cover, Tab wheel, M map.  Stuck car
     * layer + RMB+LMB rescues to foot instead of wheel/cover. */
    kbm_set_layer(&e, KBM_LAYER_VEHICLE);
    kbm_mouse(&e, 0, rmb, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(e.layer == KBM_LAYER_VEHICLE && f.buttons == 0);        /* RMB vehicle: no L1 pulse */
    kbm_mouse(&e, 0, (uint8_t[]){3,0,0,0}, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(e.layer == KBM_LAYER_VEHICLE && f.buttons == KBM_BTN_R1); /* LMB vehicle = R1 drive-by */
    kbm_mouse(&e, 0, m0, 4, t); kbm_set_layer(&e, KBM_LAYER_FOOT); /* game_on_foot_rescue */
    kbm_mouse(&e, 0, (uint8_t[]){3,0,0,0}, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(e.layer == KBM_LAYER_FOOT && f.buttons == (KBM_BTN_L2|KBM_BTN_R2));
    kb(&e, 0, 0x1a, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.ly == 1 && f.buttons == (KBM_BTN_L2|KBM_BTN_R2)); /* W moves, no extra fire */
    kb(&e, 0, 0, 0); kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == 0);
    kb(&e, 0, 0x15, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_SQUARE); /* R reload */
    kb(&e, 0, 0x14, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_R1);     /* Q cover */
    kb(&e, 0, 0x2b, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L1);     /* Tab wheel */
    kb(&e, 0, 0x10, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_TOUCH);  /* M map */
    kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0 && e.layer == KBM_LAYER_FOOT);
    /* item approach: W walks, E = Triangle only, W walks again. */
    kb(&e, 0, 0x1a, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.ly == 1 && f.buttons == 0 && e.layer == KBM_LAYER_FOOT);
    kb(&e, 0, 0x08, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == KBM_BTN_TRIANGLE);
    kb(&e, 0, 0x1a, 0); kbm_frame(&e, t += MS(300), &f);
    kbm_frame(&e, t += MS(10), &f);
    assert(f.ly == 1 && f.buttons == 0);
    kb(&e, 0, 0, 0); kbm_mouse(&e, 0, (uint8_t[]){3,0,0,0}, 4, t); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == (KBM_BTN_L2|KBM_BTN_R2));
    kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    /* Y tap = Waink scan D-pad up+R1 (v40); E while aiming = Triangle+L2 */
    kb(&e, 0, 0x1c, 0); kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == (KBM_BTN_UP | KBM_BTN_R1));
    kbm_frame(&e, t += MS(700), &f); assert(f.buttons == 0);
    kbm_mouse(&e, 0, rmb, 4, t); kb(&e, 0, 0x08, 0); kbm_frame(&e, t += MS(10), &f);
    assert(f.buttons == (KBM_BTN_TRIANGLE | KBM_BTN_L2));
    kb(&e, 0, 0, 0); kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(300), &f);
}

/* v21 Miguel conditions: END manual/F Triangle, WASD invariant, latched
 * output across context flips, Shift modes, E clean, vehicle RMB clean,
 * scroll contexts, T/R/V/Ctrl/G, release-all, config migration. */
static void test_v21_conditions(void) {
    static KbmConfig c; kbm_config_defaults(&c);
    KbmFrame f;
    /* Shift: 2000 ms held in all three modes, never Cross. */
    for (int mode = 0; mode < 3; ++mode) {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        e.map.shift_mode = mode;
        kb(&e, 0x02, 0x1a, 0); /* Shift+W */
        static const int at[] = {0, 60, 119, 121, 160, 199, 201, 319, 321, 1000, 2000};
        for (size_t i = 0; i < sizeof(at)/sizeof(at[0]); ++i) {
            kbm_frame(&e, MS(10000 + at[i]), &f);
            int l3 = (f.buttons & KBM_BTN_L3) != 0;
            int want = mode == 0 ? 1 : mode == 1 ? at[i] < 120
                       : (at[i] < 120 || (at[i] >= 200 && at[i] < 320));
            assert(l3 == want);
            assert(!(f.buttons & KBM_BTN_CROSS));
        }
        kb(&e, 0, 0, 0);
    }
    /* E clean at 50/300/1000 ms: Triangle only, never L1/L2. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        kb(&e, 0, 0x08, 0);
        static const int at[] = {50, 300, 1000};
        for (size_t i = 0; i < 3; ++i) {
            kbm_frame(&e, MS(20000 + at[i]), &f);
            assert(f.buttons == KBM_BTN_TRIANGLE);
        }
        kb(&e, 0, 0, 0);
    }
    /* WASD invariant: foot, unknown detection, menu. No LMB => no R2. */
    {
        static const uint8_t keys[][2] = {{0x1a,0},{0x16,0},{0x04,0},{0x07,0},
            {0x1a,0x04},{0x1a,0x07},{0x16,0x04},{0x16,0x07}};
        for (int ctx = 0; ctx < 3; ++ctx) {
            KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
            if (ctx == 1) { e.auto_layer = 1; e.in_vehicle = -1; }
            if (ctx == 2) e.menu_mode = 1;
            for (size_t i = 0; i < sizeof(keys)/sizeof(keys[0]); ++i) {
                kb(&e, 0, keys[i][0], keys[i][1]);
                kbm_frame(&e, MS(30000 + (int)i * 10), &f);
                assert(!(f.buttons & (KBM_BTN_L1|KBM_BTN_L2|KBM_BTN_R1|KBM_BTN_R2)));
                assert(f.l2 == 0 && f.r2 == 0);
            }
            kb(&e, 0, 0, 0);
        }
    }
    /* Latched output: held W across a wrong flip to vehicle never R2;
     * held S across flip to foot never L2. Re-press gains new function. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(40000), &f);
        assert(f.ly == 1 && f.buttons == 0);
        kbm_set_layer(&e, KBM_LAYER_VEHICLE);
        kbm_frame(&e, MS(40010), &f); assert(f.buttons == 0 && f.ly == 128 && f.r2 == 0);
        kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(40020), &f); assert(f.buttons == 0);
        kb(&e, 0, 0, 0); kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(40030), &f);
        assert(f.buttons == KBM_BTN_R2);
        kb(&e, 0, 0x16, 0); kbm_frame(&e, MS(40040), &f); assert(f.buttons == KBM_BTN_L2);
        kbm_set_layer(&e, KBM_LAYER_FOOT);
        kbm_frame(&e, MS(40050), &f); assert(f.buttons == 0 && f.ly == 128 && f.l2 == 0);
        kb(&e, 0, 0, 0); kb(&e, 0, 0x16, 0); kbm_frame(&e, MS(40060), &f);
        assert(f.ly == 255 && f.buttons == 0);
        kb(&e, 0, 0, 0);
    }
    /* F Triangle only; END manual cycle; END inert with live detection;
     * B inert on foot, cycles only in-vehicle. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        kb(&e, 0, 0x09, 0); kbm_frame(&e, MS(50000), &f);
        assert(f.buttons == KBM_BTN_TRIANGLE && e.layer == KBM_LAYER_FOOT);
        kb(&e, 0, 0, 0); kb(&e, 0, 0x05, 0); kb(&e, 0, 0, 0);
        assert(e.layer == KBM_LAYER_FOOT);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_VEHICLE);
        assert(!strcmp(e.layer_reason, "manual_end"));
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_MOTO);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_PASSENGER);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_BIKE);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_AIR);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_BOAT);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_SWIM);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_PARACHUTE);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_MAP);
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_FOOT);
        e.auto_layer = 1; e.in_vehicle = 0;
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_FOOT);
        kbm_set_layer(&e, KBM_LAYER_VEHICLE); e.in_vehicle = 1;
        kb(&e, 0, 0x05, 0); kb(&e, 0, 0, 0); assert(e.layer == KBM_LAYER_MOTO);
    }
    /* Vehicle/bike/air RMB 1000 ms: no L1, no weapon alternation. LMB=R1. */
    for (int layer = 0; layer < 3; ++layer) {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        kbm_set_layer(&e, layer == 0 ? KBM_LAYER_VEHICLE : layer == 1 ? KBM_LAYER_BIKE : KBM_LAYER_AIR);
        uint8_t rmb[4] = {2,0,0,0}, both[4] = {3,0,0,0}, m0[4] = {0,0,0,0};
        kbm_mouse(&e, 0, rmb, 4, MS(60000));
        for (int at = 0; at <= 1000; at += 100) {
            kbm_frame(&e, MS(60000 + at), &f);
            assert(f.buttons == 0);
        }
        kbm_mouse(&e, 0, both, 4, MS(61100)); kbm_frame(&e, MS(61110), &f);
        assert(f.buttons == KBM_BTN_R1);
        kbm_mouse(&e, 0, m0, 4, MS(61120));
    }
    /* Scroll contexts + T/R/V/Ctrl/Alt/G. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        uint64_t t = MS(70000);
        uint8_t wd[4] = {0,0,0,(uint8_t)-1}, wu[4] = {0,0,0,1};
        uint8_t rmb[4] = {2,0,0,0}, m0[4] = {0,0,0,0};
        kbm_mouse(&e, 0, wd, 4, t); kbm_frame(&e, t += MS(10), &f);
        assert(f.buttons == KBM_BTN_L1 && !(f.buttons & (KBM_BTN_L2|KBM_BTN_R2)));
        kbm_frame(&e, t += MS(60), &f);
        assert(f.buttons == (KBM_BTN_L1|KBM_BTN_LEFT) && !(f.buttons & (KBM_BTN_L2|KBM_BTN_R2)));
        kbm_frame(&e, t += MS(300), &f); assert(f.buttons == 0);
        kbm_mouse(&e, 0, rmb, 4, t);
        kbm_mouse(&e, 0, (uint8_t[]){2,0,0,1}, 4, t); kbm_frame(&e, t += MS(10), &f);
        assert(f.buttons == (KBM_BTN_L2|KBM_BTN_UP));
        kbm_frame(&e, t += MS(300), &f);
        kbm_mouse(&e, 0, (uint8_t[]){2,0,0,(uint8_t)-1}, 4, t); kbm_frame(&e, t += MS(10), &f);
        assert(f.buttons == (KBM_BTN_L2|KBM_BTN_DOWN));
        kbm_mouse(&e, 0, m0, 4, t); kbm_frame(&e, t += MS(300), &f);
        e.menu_mode = 1;
        kbm_mouse(&e, 0, wu, 4, t); kbm_frame(&e, t += MS(10), &f);
        assert(f.buttons == KBM_BTN_UP);
        kbm_frame(&e, t += MS(300), &f); e.menu_mode = 0;
        kb(&e, 0, 0x17, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_L2); /* T */
        kb(&e, 0, 0x15, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_SQUARE); /* R */
        kb(&e, 0, 0x19, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_SQUARE); /* V */
        kb(&e, 0x01, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CIRCLE); /* Ctrl */
        kb(&e, 0x04, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);              /* Alt down (v32 tap/hold) */
        kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_CIRCLE);     /* Alt tap dodge */
        kbm_frame(&e, t += MS(200), &f); assert(f.buttons == 0);
        kb(&e, 0, 0x0a, 0); kbm_frame(&e, t += MS(100), &f); assert(f.buttons == 0);              /* G down */
        kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == KBM_BTN_RIGHT);      /* G tap pulse (v32) */
        kbm_frame(&e, t += MS(200), &f); assert(f.buttons == 0);
        kb(&e, 0, 0x0a, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
        kbm_frame(&e, t += MS(360), &f); assert(f.buttons == KBM_BTN_RIGHT); /* G hold */
        kb(&e, 0, 0, 0); kbm_frame(&e, t += MS(10), &f); assert(f.buttons == 0);
    }
    /* Release-all / suppress-all / disconnect discard held + mouse. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        kb(&e, 0, 0x1a, 0);
        kbm_mouse_i32(&e, 0, 3, 400, 200, 0, MS(80000));
        kbm_frame(&e, MS(80010), &f);
        assert((f.buttons & (KBM_BTN_L2|KBM_BTN_R2)) == (KBM_BTN_L2|KBM_BTN_R2));
        kbm_suppress_all(&e);
        kbm_frame(&e, MS(80020), &f);
        assert(f.buttons == 0 && f.lx == 128 && f.ly == 128 && f.rx == 128 && f.ry == 128);
        kb(&e, 0, 0, 0); kbm_mouse_i32(&e, 0, 0, 0, 0, 0, MS(80030));
        kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(80040), &f); assert(f.ly == 1);
        kbm_disconnect(&e, 0); kbm_frame(&e, MS(80050), &f);
        assert(f.buttons == 0 && f.ly == 128);
    }
    /* int32 mouse: flick 400,200 enters engine untruncated. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        e.map.anti_jitter = 0; e.map.y_stabilize = 0;
        kbm_mouse_i32(&e, 0, 0, 400, 200, 0, MS(90000));
        assert(e.jitter_last_x_milli == 400000 && e.jitter_last_y_milli == 200000);
        kbm_frame(&e, MS(90010), &f);
        assert(f.rx > 200 && f.ry > 160);
    }
    /* Config load v22: GTA aim forced over saved DPI/ADS/Y/filters/cm,
     * sens and remaps preserved, 9/F1-F5 unbound, new fields written. */
    {
        static KbmConfig mc; kbm_config_defaults(&mc);
        kbm_config_parse(&mc, "[global]\nluna_v20_migrated=1\n[profile.gta6]\n"
                              "sens=20\nraw_sens=8\nmouse_dpi=1600\nads_pct=65\nyratio=90\n"
                              "anti_jitter=1\ny_stabilize=35\n"
                              "key.weapon_hand=9\nkey.mod_menu=F1\nkey.vip_freecam=F2\n"
                              "key.vip_radio_next=F3\nkey.vip_radio_prev=F4\nkey.mod_menu_alt=F5\n");
        KbmProfile *g = kbm_config_profile(&mc, "gta6");
        assert(mc.luna_v21_migrated == 1);
        assert(g->sens == 16 && g->mouse_dpi == 1600 && g->ads_pct == 100 && g->yratio == 100); /* gate1: sens16 baseline, DPI informado persiste */
        assert(g->raw_cm360_x10 == 250); /* gate1: so cm/360 forcado, no DPI informado */
        assert(g->shift_mode == 1 && g->analog_sat_cps == 3000);
        assert(g->anti_jitter == 0 && g->y_stabilize == 0);
        assert(!kbm_profile_action(g, "weapon_hand")->key[0]);
        assert(!kbm_profile_action(g, "mod_menu")->key[0]);
        assert(!kbm_profile_action(g, "mod_menu_alt")->key[0]);
        static char ini[65536];
        assert(kbm_config_write(&mc, ini, sizeof(ini)) > 0);
        assert(strstr(ini, "luna_v21_migrated=1") && strstr(ini, "raw_cm360_x10=") &&
               strstr(ini, "shift_mode=1") && strstr(ini, "analog_sat_cps=3000"));
        /* v22: even deliberate aim values do NOT survive a reload;
         * shift_mode and analog_sat_cps (not aim-forced) do. */
        static KbmConfig mc2; kbm_config_defaults(&mc2);
        kbm_config_parse(&mc2, "[global]\nluna_v21_migrated=1\n[profile.gta6]\n"
                               "raw_cm360_x10=285\nshift_mode=2\nanalog_sat_cps=4500\nmouse_dpi=32000\n"
                               "anti_jitter=2\ny_stabilize=10\n");
        KbmProfile *g2 = kbm_config_profile(&mc2, "gta6");
        assert(g2->raw_cm360_x10 == 250 && g2->shift_mode == 2 &&
               g2->analog_sat_cps == 3000 && g2->mouse_dpi == 32000); /* sat baseline, DPI persiste */
        assert(g2->anti_jitter == 0 && g2->y_stabilize == 0);
    }
}

/* Miguel 23:00 adjustments: manual is the only WASD-trigger exception;
 * every manual exit returns on foot latched; scroll macro never L2/R2
 * and menu cancels it for good. */
static void test_v21_manual_scroll(void) {
    static KbmConfig c; kbm_config_defaults(&c);
    KbmFrame f;
    /* Manual vehicle: W=R2, S=L2 normally. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0);
        assert(e.manual_layer_active && e.layer == KBM_LAYER_VEHICLE);
        kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(100000), &f);
        assert(f.buttons == KBM_BTN_R2 && f.r2 == 75); /* v22 ramp bite */
        kb(&e, 0, 0x16, 0); kbm_frame(&e, MS(100010), &f);
        assert(f.buttons == KBM_BTN_L2 && f.l2 == 90 && f.r2 == 0); /* v22 brake bite */
        /* Exit via overlay proxy: foot, held S suppressed until re-press. */
        kbm_exit_manual(&e, "overlay_manual_exit_foot");
        assert(!e.manual_layer_active && e.layer == KBM_LAYER_FOOT);
        kbm_frame(&e, MS(100020), &f); assert(f.buttons == 0 && f.ly == 128);
        kb(&e, 0, 0, 0); kb(&e, 0, 0x16, 0); kbm_frame(&e, MS(100030), &f);
        assert(f.ly == 255 && f.buttons == 0);
        kb(&e, 0, 0, 0);
    }
    /* Each exit event: disconnect, detection-return clear, title/context. */
    for (int ev = 0; ev < 3; ++ev) {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0);
        kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(110000), &f);
        assert(f.buttons == KBM_BTN_R2);
        kbm_mouse_i32(&e, 0, 0, 300, 100, 0, MS(110005));
        if (ev == 0) kbm_disconnect(&e, 0);
        else if (ev == 1) { e.manual_layer_active = 0; kbm_suppress_all(&e);
                            kbm_set_layer_reason(&e, KBM_LAYER_FOOT, "auto_foot"); }
        else kbm_exit_manual(&e, "title_change_foot");
        assert(!e.manual_layer_active && e.layer == KBM_LAYER_FOOT);
        kbm_frame(&e, MS(110010), &f);
        assert(f.buttons == 0 && f.r2 == 0 && f.rx == 128 && f.ry == 128);
        kb(&e, 0, 0, 0); kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(110020), &f);
        assert(f.ly == 1 && f.buttons == 0); /* re-press = walk, never R2 */
        kb(&e, 0, 0, 0);
    }
    /* Scroll macro + queue with W held: L2/R2 always 0; menu cancels. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &c, "gta6");
        uint64_t t = MS(120000);
        kb(&e, 0, 0x1a, 0); /* W held whole time */
        uint8_t wd[4] = {0,0,0,(uint8_t)-1};
        kbm_mouse(&e, 0, wd, 4, t);
        kbm_mouse(&e, 0, wd, 4, t); /* queued second step */
        int saw_l1 = 0, saw_left = 0;
        for (int at = 0; at <= 500; at += 10) {
            kbm_frame(&e, t + MS(at), &f);
            assert(!(f.buttons & (KBM_BTN_L2|KBM_BTN_R2)) && f.l2 == 0 && f.r2 == 0);
            if (f.buttons & KBM_BTN_L1) saw_l1 = 1;
            if (f.buttons & KBM_BTN_LEFT) saw_left = 1;
        }
        assert(saw_l1 && saw_left);
        /* Start again, open menu mid-macro: cancel, never resume. */
        kbm_mouse(&e, 0, wd, 4, t += MS(600));
        kbm_mouse(&e, 0, wd, 4, t);
        kbm_frame(&e, t += MS(10), &f); assert(f.buttons & KBM_BTN_L1);
        e.menu_mode = 1;
        kbm_frame(&e, t += MS(10), &f);
        assert(!(f.buttons & (KBM_BTN_L1|KBM_BTN_LEFT|KBM_BTN_RIGHT)));
        assert(e.macro_kind == 0 && e.macro_queue == 0 && e.pending_kind == 0);
        e.menu_mode = 0;
        for (int at = 0; at <= 500; at += 10) {
            kbm_frame(&e, t + MS(at), &f);
            assert(!(f.buttons & (KBM_BTN_L1|KBM_BTN_LEFT|KBM_BTN_RIGHT|KBM_BTN_L2|KBM_BTN_R2)));
        }
        kb(&e, 0, 0, 0);
        /* Aiming scroll = zoom, no weapon macro. */
        uint8_t rmb[4] = {2,0,0,0}, m0[4] = {0,0,0,0};
        kbm_mouse(&e, 0, rmb, 4, t += MS(600));
        kbm_mouse(&e, 0, (uint8_t[]){2,0,0,1}, 4, t);
        kbm_frame(&e, t += MS(10), &f);
        assert(f.buttons == (KBM_BTN_L2|KBM_BTN_UP) && e.macro_kind == 0);
        kbm_mouse(&e, 0, m0, 4, t);
    }
}


/* v22 part A: forced GTA aim every load, linear analog fallback,
 * moto/passenger layers, RIGHT=dpad, pedal ramp, custom round-trip. */
static void test_v22_part_a(void) {
    KbmFrame f;
    /* Engine defaults = forced set (pedal ramp is profile opt-in). */
    {
        KbmMapping m; kbm_mapping_defaults(&m);
        assert(m.raw_cm360_x10 == 250 && m.mouse_dpi == 800 && m.ads_pct == 100);
        assert(m.anti_jitter == 0 && m.y_stabilize == 0 && m.curve == 0 && m.deadzone == 0);
        assert(m.smooth_ms == 8 && m.yratio == 100 && !m.mouse_bias_x_milli && !m.mouse_noise_milli);
        assert(m.pedal_accel_ms == 0 && m.pedal_brake_ms == 0);
    }
    /* Dirty saved config is overwritten on load; remaps/shift/invert/
     * language/menu/pedal survive; other profiles are untouched. */
    static KbmConfig c; kbm_config_defaults(&c);
    kbm_config_parse(&c,
        "[global]\nlang=pt\nmenu_hotkey=f11\nluna_v22_migrated=1\n"
        "[profile.gta6]\nsens=20\nraw_cm360_x10=71\nmouse_dpi=1600\nads_pct=150\n"
        "anti_jitter=2\ny_stabilize=50\ndeadzone=14\ncurve=40\nsmooth_ms=12\n"
        "yratio=130\nmouse_bias_x_milli=300\nmouse_bias_y_milli=-200\nmouse_noise_milli=500\n"
        "shift_mode=2\ninvert_y=1\npedal_accel_ms=0\npedal_brake_ms=55\n"
        "key.reload=Z\nkey.move_right=D,RIGHT\nkey.partner=G,RIGHT\n"
        "[profile.re2r]\nsens=33\nsmooth_ms=44\ndeadzone=20\ncurve=30\nads_pct=150\n");
    KbmProfile *g = kbm_config_profile(&c, "gta6");
    assert(g->raw_cm360_x10 == 250 && g->mouse_dpi == 1600 && g->ads_pct == 100);
    assert(!g->anti_jitter && !g->y_stabilize && !g->curve && !g->deadzone && g->smooth_ms == 8);
    assert(!g->mouse_bias_x_milli && !g->mouse_bias_y_milli && !g->mouse_noise_milli && g->yratio == 100);
    assert(g->sens == 16 && g->analog_sat_cps == 3000 && g->shift_mode == 2 && g->invert_y == 1);
    assert(g->pedal_accel_ms == 0 && g->pedal_brake_ms == 55);
    assert(kbm_profile_action(g, "reload")->key[0] == 0x1d);       /* Z remap kept */
    assert(kbm_profile_action(g, "move_right")->key[0] == 0x07 &&
           !kbm_profile_action(g, "move_right")->key[1]);          /* RIGHT unbound */
    assert(kbm_profile_action(g, "partner")->key[0] == 0x0a &&
           !kbm_profile_action(g, "partner")->key[1]);             /* G hold exclusive */
    assert(kbm_profile_action(g, "dpad_right")->key[0] == KBM_KEY_RIGHT &&
           kbm_profile_action(g, "dpad_right")->layer == KBM_LAYER_FOOT);
    assert(c.lang == KBM_LANG_PT && c.menu_hotkey == KBM_MENU_HOTKEY_F11);
    KbmProfile *re = kbm_config_profile(&c, "re2r");
    assert(re->sens == 33 && re->smooth_ms == 44 && re->deadzone == 20 && re->curve == 30);
    /* v27: after the one-shot migration the sens set persists across
     * openings; filters are still forced, DPI informed survives. */
    g->raw_cm360_x10 = 285; g->anti_jitter = 2; g->mouse_dpi = 3200;
    kbm_config_parse(&c, "[global]\nluna_v15_migrated=1\nluna_v16_migrated=1\n"
                         "luna_v18_migrated=1\nluna_v20_migrated=1\n"
                         "luna_v21_migrated=1\nluna_v22_migrated=1\nluna_v27_migrated=1\n");
    assert(g->raw_cm360_x10 == 285 && !g->anti_jitter && g->mouse_dpi == 3200);
    assert(g->n <= KBM_MAX_ACTIONS);
    assert(kbm_profile_has_layers(g) == (int)(KBM_LAYER_BIT(KBM_LAYER_VEHICLE) |
        KBM_LAYER_BIT(KBM_LAYER_MOTO) | KBM_LAYER_BIT(KBM_LAYER_PASSENGER) |
        KBM_LAYER_BIT(KBM_LAYER_BIKE) | KBM_LAYER_BIT(KBM_LAYER_AIR) |
        KBM_LAYER_BIT(KBM_LAYER_SWIM) | KBM_LAYER_BIT(KBM_LAYER_PARACHUTE) |
        KBM_LAYER_BIT(KBM_LAYER_BOAT) | KBM_LAYER_BIT(KBM_LAYER_MAP)));

    static KbmConfig dc; kbm_config_defaults(&dc);
    /* RIGHT: D-pad tap on foot, inert in car, roll in air. G hold only. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        kb(&e, 0, KBM_KEY_RIGHT, 0); kbm_frame(&e, MS(1000), &f);
        assert(f.buttons == KBM_BTN_RIGHT && f.lx == 128);
        kb(&e, 0, 0, 0); kbm_set_layer(&e, KBM_LAYER_VEHICLE);
        kb(&e, 0, KBM_KEY_RIGHT, 0); kbm_frame(&e, MS(1010), &f);
        assert(f.buttons == 0 && f.lx == 128);                      /* never steers car */
        kb(&e, 0, 0, 0); kbm_set_layer(&e, KBM_LAYER_AIR);
        kb(&e, 0, KBM_KEY_RIGHT, 0); kbm_frame(&e, MS(1020), &f);
        assert(f.buttons == 0 && f.lx == 255);                      /* air roll kept */
        kb(&e, 0, 0, 0); kbm_set_layer(&e, KBM_LAYER_FOOT);
        kb(&e, 0, 0x0a, 0); kbm_frame(&e, MS(1100), &f); assert(f.buttons == 0);
        kbm_frame(&e, MS(1460), &f); assert(f.buttons == KBM_BTN_RIGHT);
        kb(&e, 0, 0, 0);
        kbm_set_layer(&e, KBM_LAYER_MOTO); assert(e.layer == KBM_LAYER_MOTO);
        kbm_set_layer(&e, KBM_LAYER_PASSENGER); assert(e.layer == KBM_LAYER_PASSENGER);
        kbm_set_layer(&e, KBM_LAYER_SWIM); assert(e.layer == KBM_LAYER_SWIM); kbm_set_layer(&e, 11); assert(e.layer == KBM_LAYER_FOOT);
    }
    /* Moto: vehicle base + lean, pedal ramp 75 -> 255 in 160 ms. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        kbm_set_layer(&e, KBM_LAYER_MOTO);
        kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(2000), &f);
        assert(f.buttons == KBM_BTN_R2 && f.r2 == 75 && f.ly == 128);
        kbm_frame(&e, MS(2080), &f); assert(f.r2 == 165);
        kbm_frame(&e, MS(2160), &f); assert(f.r2 == 255);
        kb(&e, 0, 0x04, 0); kbm_frame(&e, MS(2170), &f); assert(f.lx == 1 && f.buttons == 0);
        kb(&e, 0x02, 0, 0); kbm_frame(&e, MS(2180), &f); assert(f.ly == 1 && f.buttons == 0);   /* Shift lean fwd */
        kb(&e, 0x01, 0, 0); kbm_frame(&e, MS(2190), &f); assert(f.ly == 255 && f.buttons == 0); /* Ctrl lean back */
        kb(&e, 0, 0x08, 0); kbm_frame(&e, MS(2200), &f); assert(f.buttons == KBM_BTN_L3);       /* E horn (vehicle base) */
        kb(&e, 0, 0x2c, 0); kbm_frame(&e, MS(2210), &f); assert(f.buttons == KBM_BTN_CROSS);    /* Space handbrake */
        kb(&e, 0, 0x0b, 0); kbm_frame(&e, MS(2220), &f); assert(f.buttons == KBM_BTN_CIRCLE);   /* H lights */
        kb(&e, 0, 0x14, 0); kbm_frame(&e, MS(2230), &f); assert(f.buttons == KBM_BTN_SQUARE);   /* Q weapon */
        kb(&e, 0, 0, 0);
        uint8_t lmb[4] = {1,0,0,0}, rmb[4] = {2,0,0,0}, m0[4] = {0,0,0,0};
        kbm_mouse(&e, 0, lmb, 4, MS(2240)); kbm_frame(&e, MS(2240), &f);
        assert(f.buttons == KBM_BTN_R1 && f.r2 == 0);
        kbm_mouse(&e, 0, rmb, 4, MS(2250)); kbm_frame(&e, MS(2250), &f); assert(f.buttons == 0);
        kbm_mouse(&e, 0, m0, 4, MS(2260));
    }
    /* Passenger (spec 08): WASD never R2/L2, LMB=R1, RMB inert,
     * R/Q Square, Ctrl duck, Tab L1, G hold, F Triangle. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        kbm_set_layer(&e, KBM_LAYER_PASSENGER);
        static const uint8_t wasd[4] = {0x1a, 0x16, 0x04, 0x07};
        for (int i = 0; i < 4; ++i) {
            kb(&e, 0, wasd[i], 0); kbm_frame(&e, MS(3000 + i * 10), &f);
            assert(f.buttons == 0 && f.l2 == 0 && f.r2 == 0 && f.lx == 128 && f.ly == 128);
        }
        kb(&e, 0, 0x15, 0); kbm_frame(&e, MS(3050), &f); assert(f.buttons == KBM_BTN_SQUARE);
        kb(&e, 0, 0x14, 0); kbm_frame(&e, MS(3060), &f); assert(f.buttons == KBM_BTN_SQUARE);
        kb(&e, 0x01, 0, 0); kbm_frame(&e, MS(3070), &f); assert(f.buttons == KBM_BTN_CIRCLE);
        kb(&e, 0, 0x2b, 0); kbm_frame(&e, MS(3080), &f); assert(f.buttons == KBM_BTN_L1);
        kb(&e, 0, 0x09, 0); kbm_frame(&e, MS(3090), &f);
        assert(f.buttons == KBM_BTN_TRIANGLE && e.layer == KBM_LAYER_PASSENGER);
        kb(&e, 0, 0x0b, 0); kbm_frame(&e, MS(3100), &f); assert(f.buttons == 0);  /* H: no lights */
        kb(&e, 0, 0x2c, 0); kbm_frame(&e, MS(3110), &f); assert(f.buttons == 0);  /* Space inert */
        kb(&e, 0x02, 0, 0); kbm_frame(&e, MS(3120), &f); assert(f.buttons == 0);  /* Shift inert */
        kb(&e, 0, 0, 0);
        uint8_t lmb[4] = {1,0,0,0}, rmb[4] = {2,0,0,0}, m0[4] = {0,0,0,0};
        kbm_mouse(&e, 0, lmb, 4, MS(3130)); kbm_frame(&e, MS(3130), &f);
        assert(f.buttons == KBM_BTN_R1 && f.r2 == 0 && f.l2 == 0);               /* drive-by R1 */
        kbm_mouse(&e, 0, rmb, 4, MS(3140)); kbm_frame(&e, MS(3140), &f);
        assert(f.buttons == 0);                                                   /* RMB: no L1 pulse */
        kbm_mouse(&e, 0, m0, 4, MS(3150));
        kb(&e, 0, 0x0a, 0); kbm_frame(&e, MS(3200), &f); assert(f.buttons == 0);
        kbm_frame(&e, MS(3560), &f); assert(f.buttons == KBM_BTN_RIGHT);
        kb(&e, 0, 0, 0);
    }
    /* Pedal ramp: independent pedals, release/menu/release-all zero,
     * 0 ms instant, bike/air ramp too. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        kbm_set_layer(&e, KBM_LAYER_VEHICLE);
        kb(&e, 0, 0x1a, 0x16); kbm_frame(&e, MS(4000), &f);
        assert(f.r2 == 75 && f.l2 == 90);
        kbm_frame(&e, MS(4110), &f); assert(f.l2 == 255 && f.r2 == 198);
        kb(&e, 0, 0x16, 0); kbm_frame(&e, MS(4120), &f);
        assert(f.r2 == 0 && f.l2 == 255);                            /* release W only */
        e.menu_mode = 1; kbm_frame(&e, MS(4130), &f);
        assert(!(f.buttons & (KBM_BTN_L2 | KBM_BTN_R2)) && f.l2 == 0 && f.r2 == 0);
        e.menu_mode = 0; kbm_frame(&e, MS(4140), &f); assert(f.l2 == 90);
        kbm_release_all(&e); kbm_frame(&e, MS(4150), &f);
        assert(f.buttons == 0 && f.l2 == 0 && f.r2 == 0);
        e.map.pedal_accel_ms = 0; e.map.pedal_brake_ms = 0;
        kbm_set_layer(&e, KBM_LAYER_VEHICLE);
        kb(&e, 0, 0x1a, 0); kbm_frame(&e, MS(4200), &f); assert(f.r2 == 255);
        kb(&e, 0, 0, 0);
        KbmEngine b; kbm_init(&b); load_profile(&b, &dc, "gta6");
        kbm_set_layer(&b, KBM_LAYER_BIKE);
        kb(&b, 0, 0x1a, 0); kbm_frame(&b, MS(4300), &f); assert(f.r2 == 75);
        kb(&b, 0, 0, 0); kbm_set_layer(&b, KBM_LAYER_AIR);
        kb(&b, 0, 0x16, 0); kbm_frame(&b, MS(4400), &f); assert(f.l2 == 90);
        kb(&b, 0, 0, 0);
    }
    /* Analog fallback: diagonal dx10/dy1 keeps both axes, linear. */
    {
        int base = 0;
        for (int i = 0; i < 2; ++i) {
            KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
            uint8_t m[4] = {0, (uint8_t)(10 * (i + 1)), (uint8_t)(i + 1), 0};
            kbm_mouse(&e, 0, m, 4, MS(5000)); kbm_frame(&e, MS(5002), &f);
            assert(f.rx > 128 && f.ry > 128);
            assert((f.rx - 128) > (f.ry - 128) * 5);
            if (!i) base = f.rx - 128;
            else assert(abs((f.rx - 128) - 2 * base) <= 1);         /* linearity */
        }
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        for (int i = 0; i < 20; ++i) {
            uint8_t m[4] = {0, 10, 1, 0};
            kbm_mouse(&e, 0, m, 4, MS(5100 + i * 8));
            kbm_frame(&e, MS(5104 + i * 8), &f);
            if (i >= 2) assert(f.rx > 128 && f.ry > 128);            /* slow diagonal alive */
        }
    }
    /* Custom profiles: moto/passenger/NONE/pedal round-trip; a custom
     * gta6 keeps its file sens set (v27), explicit pedal 0 honoured. */
    {
        static KbmConfig cc; kbm_config_defaults(&cc);
        char err[128]; static char exp[65536];
        const char *js = "{\"id\":\"testv22\",\"name\":\"T\",\"pedal_accel_ms\":160,\"pedal_brake_ms\":110,"
            "\"actions\":[{\"id\":\"moto_accel\",\"label\":\"Acelerar\",\"ps5\":\"R2\",\"pc\":[\"W\",\"\"],\"layer\":\"moto\"},"
            "{\"id\":\"pass_up\",\"label\":\"Avanzar\",\"ps5\":\"NONE\",\"pc\":[\"W\",\"\"],\"layer\":\"passenger\"},"
            "{\"id\":\"pass_fire\",\"label\":\"Disparar\",\"ps5\":\"R1\",\"pc\":[\"MOUSE1\",\"\"],\"layer\":\"passenger\"}]}";
        int idx = kbm_custom_load(&cc, js, strlen(js), err, sizeof(err));
        assert(idx >= 0);
        KbmProfile *tp = &cc.p[idx];
        assert(tp->pedal_accel_ms == 160 && tp->pedal_brake_ms == 110);
        assert(kbm_profile_export(&cc, tp, exp, sizeof(exp)) > 0);
        assert(strstr(exp, "\"moto\"") && strstr(exp, "\"passenger\"") &&
               strstr(exp, "\"NONE\"") && strstr(exp, "\"pedal_accel_ms\": 160"));
        static KbmConfig cc2; kbm_config_defaults(&cc2);
        assert(kbm_custom_load(&cc2, exp, strlen(exp), err, sizeof(err)) >= 0);
        KbmEngine e; kbm_init(&e); load_profile(&e, &cc2, "testv22");
        assert(e.map.out_moto[0x1a] == KBM_BTN_R2 && e.map.out_passenger[0x1a] == 0);
        const char *gj = "{\"id\":\"gta6\",\"name\":\"G\",\"raw_cm360_x10\":71,\"mouse_dpi\":1600,"
            "\"actions\":[{\"id\":\"fire\",\"label\":\"Disparar\",\"ps5\":\"R2\",\"pc\":[\"MOUSE1\",\"\"],\"layer\":\"foot\"}]}";
        assert(kbm_custom_load(&cc, gj, strlen(gj), err, sizeof(err)) >= 0);
        KbmProfile *cg = kbm_config_profile(&cc, "gta6");
        assert(cg->raw_cm360_x10 == 71 && cg->mouse_dpi == 1600 && cg->sens == 16); /* v27: file sens persists */
        assert(cg->pedal_accel_ms == 160 && cg->pedal_brake_ms == 110);
        assert(kbm_profile_action(cg, "dpad_right") &&
               kbm_profile_action(cg, "mode_moto") && kbm_profile_action(cg, "mode_passenger"));
    }
}

/* Gate1+2 blocking fixes + Miguel map index (M -> RIGHT/D). */
static void test_gate12(void) {
    KbmFrame f;
    static KbmConfig dc; kbm_config_defaults(&dc);
    /* B2 boxcar/dt real: constant 1000 counts/s at 125/250/500/1000 Hz,
     * sampled at several phases, must read within +-5% of the sens16/
     * sat3000 deflection (1000/3000*127 = 42.3 stick units). */
    {
        static const int hz[4] = {125, 250, 500, 1000};
        for (int h = 0; h < 4; ++h) {
            int period_us = 1000000 / hz[h];
            int dx = 1000 / hz[h];              /* counts per report */
            for (int phase = 0; phase < 4; ++phase) {
                KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
                assert(e.map.sens == 16 && e.map.analog_sat_cps == 3000);
                uint64_t t0 = MS(200000);
                for (int i = 0; i < 200; ++i)
                    kbm_mouse_i32(&e, 0, 0, dx, 0, 0,
                                  t0 + (uint64_t)i * (uint64_t)period_us * 1000ull);
                uint64_t last = t0 + 199ull * (uint64_t)period_us * 1000ull;
                uint64_t sample = last + (uint64_t)(phase * period_us / 4) * 1000ull;
                kbm_frame(&e, sample, &f);
                int v = (int)f.rx - 128;
                assert(v >= 40 && v <= 45);     /* 42.3 +-5% (+carry) */
                assert(f.ry == 128);
            }
        }
    }
    /* Map index sequence: M opens map (touchpad), menu_mode on, then
     * RIGHT and D each send the real D-pad right button in car layer;
     * gameplay D (menu off) is steering left-stick, never D-pad. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        kbm_set_layer(&e, KBM_LAYER_VEHICLE);
        kb(&e, 0, 0x10, 0);                     /* M */
        kbm_frame(&e, MS(210000), &f);
        assert(f.buttons & KBM_BTN_TOUCH);
        kb(&e, 0, 0, 0);
        e.menu_mode = 1;                        /* map open: camera idle */
        kb(&e, 0, KBM_KEY_RIGHT, 0);
        kbm_frame(&e, MS(210100), &f);
        assert((f.buttons & KBM_BTN_RIGHT) && f.lx == 128);
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_D, 0);
        kbm_frame(&e, MS(210200), &f);
        assert((f.buttons & KBM_BTN_RIGHT) && f.lx == 128 && !(f.buttons & KBM_BTN_R2));
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_A, 0);
        kbm_frame(&e, MS(210300), &f);
        assert((f.buttons & KBM_BTN_LEFT) && f.lx == 128);
        kb(&e, 0, 0, 0);
        e.menu_mode = 0;                        /* back to gameplay */
        kb(&e, 0, KBM_KEY_D, 0);
        kbm_frame(&e, MS(210400), &f);
        assert(!(f.buttons & KBM_BTN_RIGHT) && f.lx > 128);  /* steering */
        kb(&e, 0, 0, 0);
        kb(&e, 0, KBM_KEY_W, 0);
        kbm_frame(&e, MS(210500), &f);
        assert(f.buttons & KBM_BTN_R2);         /* W accel untouched */
        kb(&e, 0, 0, 0);
    }
    /* END full cycle v32: ...->air->boat->swim->parachute->map->foot. */
    {
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        static const int want[10] = {KBM_LAYER_VEHICLE, KBM_LAYER_MOTO,
            KBM_LAYER_PASSENGER, KBM_LAYER_BIKE, KBM_LAYER_AIR, KBM_LAYER_BOAT,
            KBM_LAYER_SWIM, KBM_LAYER_PARACHUTE, KBM_LAYER_MAP, KBM_LAYER_FOOT};
        for (int i = 0; i < 10; ++i) {
            kb(&e, 0, 0x4d, 0); kb(&e, 0, 0, 0);   /* END */
            assert(e.layer == want[i]);
        }
    }
    /* Passenger never persisted by class; moto inherits horn/lights. */
    {
        gta6_learn_layer(0x0a2e3000, KBM_LAYER_PASSENGER);
        assert(gta6_test_learned(0x0a2e3000) == -1);
        gta6_learn_layer(0x0a2e3000, KBM_LAYER_MOTO);
        assert(gta6_test_learned(0x0a2e3000) == KBM_LAYER_MOTO);
        KbmEngine e; kbm_init(&e); load_profile(&e, &dc, "gta6");
        assert(e.map.out_moto[0x08] == KBM_BTN_L3);      /* E horn inherited */
        assert(e.map.out_moto[0x0b] == KBM_BTN_CIRCLE);  /* H lights inherited */
        assert(e.map.out_veh[0x08] == KBM_BTN_L3 && e.map.out_veh[0x0b] == KBM_BTN_CIRCLE);
        assert(e.map.out_passenger[KBM_KEY_MOUSE2] == 0); /* RMB passenger dead-by-design */
        assert(e.map.out_veh[KBM_KEY_MOUSE2] == 0);       /* RMB vehicle idem */
        assert(e.map.out[KBM_KEY_RIGHT] == KBM_BTN_RIGHT);/* RIGHT foot only */
        assert(e.map.out_boat[0x08] == KBM_BTN_L3);       /* v32 boat horn */
        assert(e.map.out_boat[0x2c] == 0);                /* boat Space blocker */
        assert(e.map.out_swim[KBM_KEY_W] == KBM_OUT_LS_UP);
        assert(e.map.out_map[KBM_KEY_D] == KBM_BTN_RIGHT);
        assert(!(e.map.out_veh[KBM_KEY_RIGHT] & KBM_BTN_RIGHT));
    }
}

int main(void) {
    test_keys();
    test_re2r_defaults();
    test_requiem_wheel();
    test_rate_independent_mouse();
    test_ads_and_pointer();
    test_capture();
    test_config_roundtrip();
    test_launch_hint();
    test_title_db();
    test_vehicle_layers();
    test_ps_menu();
    test_stick_shaping();
    test_usb_descriptor_parser();
    test_custom_profiles();
    test_xbox_pad();
    test_two_devices();
    test_logitech_wheel();
    test_settings_move();
    test_hid_fixes();
    test_ds_off();
    test_netin();
    test_gta6_v16_inputs();
    test_v21_conditions();
    test_v21_manual_scroll();
    test_v22_part_a();
    test_gate12();
    puts("PASS: keys, RE2R/Requiem defaults, combos, wheel, rate-independent mouse, capture, config INI/JSON, title DB + auto profile, vehicle layers, PS5 menu profile, stick shaping + dead-zone finder, HID parser, custom profiles import/export, Xbox pads, two keyboard/mouse devices, Logitech wheel, settings folder move, non-boot mouse/keyboard reports, DualSense off tracker, LAN keyboard/mouse protocol");
    return 0;
}

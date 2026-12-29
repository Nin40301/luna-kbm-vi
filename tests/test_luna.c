/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_luna.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    KbmLunaCalibrationInput in = {
        .current_sens = 12, .dpi = 800,
        .measured_cm_x100 = 2000, .measured_deg = 270,
        .desired_cm360_x100 = 2000, .ads_pct = 75, .yratio = 95,
    };
    KbmLunaCalibration cal;
    assert(kbm_luna_calibrate(&in, &cal) == 0);
    assert(cal.valid && !cal.clamped);
    assert(cal.current_cm360_x100 == 2667);
    assert(cal.scale_milli == 1334 || cal.scale_milli == 1333);
    assert(cal.recommended_sens == 16);
    assert(cal.counts_per_360 == 6299 || cal.counts_per_360 == 6300);
    assert(cal.recommended_ads_pct == 75 && cal.recommended_yratio == 95);

    in.current_sens = 50;
    in.measured_deg = 90;
    assert(kbm_luna_calibrate(&in, &cal) == 0);
    assert(cal.clamped && cal.recommended_sens == 50);
    in.measured_deg = 0;
    assert(kbm_luna_calibrate(&in, &cal) != 0 && !cal.valid);

    KbmLunaHealth h;
    kbm_luna_health_init(&h);
    uint64_t t = 1000000000ull;
    for (int i = 0; i < 40; ++i) {
        kbm_luna_health_report(&h, t);
        t += 8000000ull; /* 125 Hz */
    }
    KbmLunaHealthSnapshot snap;
    kbm_luna_health_snapshot(&h, t, &snap);
    assert(snap.polling_hz >= 120 && snap.polling_hz <= 130);
    assert(snap.avg_gap_ms_x10 == 80);
    assert(!strcmp(snap.status, "ok"));
    kbm_luna_health_snapshot(&h, t + 3000000000ull, &snap);
    assert(!strcmp(snap.status, "silent") && snap.age_ms >= 3000);

    kbm_luna_health_init(&h);
    t = 1000000000ull;
    for (int i = 0; i < 8; ++i) {
        kbm_luna_health_report(&h, t);
        t += 100000000ull;
    }
    kbm_luna_health_snapshot(&h, t, &snap);
    assert(snap.gaps_over_50ms >= 3 && !strcmp(snap.status, "gappy"));

    uint64_t start = 1000000000ull;
    assert(kbm_luna_stuck_decision(1, start, start + 14000000000ull,
                                   start + 14000000000ull) == KBM_LUNA_STUCK_NONE);
    assert(kbm_luna_stuck_decision(1, start, start + 16000000000ull,
                                   start + 16000000000ull) == KBM_LUNA_STUCK_WARN);
    assert(kbm_luna_stuck_decision(1, start, start + 1000000000ull,
                                   start + 16000000000ull) == KBM_LUNA_STUCK_RELEASE);
    assert(kbm_luna_stuck_decision(0, start, start, start + 60000000000ull) == KBM_LUNA_STUCK_NONE);

    char redacted[512];
    const char *diag = "ip 192.168.1.79 token=abc123 Authorization: Bearer xyz "
                       "title=PPSA38500 version=01.002.001 secret=hunter2";
    assert(kbm_luna_redact_diagnostic(diag, redacted, sizeof(redacted)) > 0);
    assert(!strstr(redacted, "192.168.1.79"));
    assert(!strstr(redacted, "abc123"));
    assert(!strstr(redacted, "Bearer"));
    assert(!strstr(redacted, "hunter2"));
    assert(strstr(redacted, "PPSA38500"));
    assert(strstr(redacted, "[ip]") && strstr(redacted, "[redacted]"));
    char tiny[4];
    assert(kbm_luna_redact_diagnostic(diag, tiny, sizeof(tiny)) == -1);

    char manifest[512];
    assert(kbm_luna_backup_manifest("v4", "config.ini", "sens=12\n", 8,
                                    manifest, sizeof(manifest)) > 0);
    assert(strstr(manifest, "version=v4"));
    assert(strstr(manifest, "checksum_fnv1a64="));
    assert(kbm_luna_checksum64("a", 1) != kbm_luna_checksum64("b", 1));

    assert(kbm_luna_language_supported("pt-BR"));
    assert(kbm_luna_language_supported("ru"));
    assert(kbm_luna_language_supported("zh-Hans"));
    assert(!kbm_luna_language_supported("xx"));
    assert(!kbm_luna_language_supported("portuguese"));

    KbmLunaAimSettings aim = {12, 75, 95};
    assert(kbm_luna_adjust_aim(&aim, 1, 5, -5) == 0);
    assert(aim.sens == 13 && aim.ads_pct == 80 && aim.yratio == 90);
    aim.sens = 50; aim.ads_pct = 400; aim.yratio = 25;
    assert(kbm_luna_adjust_aim(&aim, 10, 50, -50) == 0);
    assert(aim.sens == 50 && aim.ads_pct == 400 && aim.yratio == 25);

    KbmLunaCompatibility compat;
    kbm_luna_classify_compatibility(14, 23, "PPSA38500", "", &compat);
    assert(!strcmp(compat.firmware_status, "declared_range"));
    assert(!strcmp(compat.title_status, "known_gta6"));
    assert(!strcmp(compat.raw_aim_status, "pending_version"));
    assert(compat.kbm_fallback_allowed && !compat.raw_aim_hook_allowed);
    assert(!compat.framegen_allowed);
    assert(!strcmp(compat.pkg_contract, "kstuff_fpkg_fake_signed"));
    assert(!strcmp(compat.readiness_message, "FPKG patch installed successfully"));
    assert(compat.loader_port == 9021);
    assert(!strcmp(compat.technical_fallback, "folder_elf_technical"));
    kbm_luna_classify_compatibility(14, 23, "PPSA38500", "01.002.001", &compat);
    assert(!strcmp(compat.raw_aim_status, "proven_pair") && compat.raw_aim_hook_allowed);
    kbm_luna_classify_compatibility(14, 23, "PPSA01547", "01.003.001", &compat);
    assert(compat.kbm_fallback_allowed && !compat.raw_aim_hook_allowed);
    kbm_luna_classify_compatibility(0, 0, "bogus", "", &compat);
    assert(!strcmp(compat.firmware_status, "unknown"));
    assert(!strcmp(compat.title_status, "invalid") && !compat.kbm_fallback_allowed);

    assert(!strcmp(kbm_luna_autotest_category("hub", "HUB_NOT_READY"), "install"));
    assert(!strcmp(kbm_luna_autotest_category("loader", "ELFLDR_NOT_RESPONDING"), "kstuff"));
    assert(!strcmp(kbm_luna_autotest_category("kstuff", "FPKG_NOT_READY"), "kstuff"));
    assert(!strcmp(kbm_luna_autotest_category("mouse", "MOUSE_SILENT_ENDPOINT"), "device"));
    assert(!strcmp(kbm_luna_autotest_category("virtual", "VIRTUAL_PAD_NOT_ACTIVE"), "virtual"));
    assert(!strcmp(kbm_luna_autotest_category("manual_fallback", "LAUNCH_NOT_CONFIRMED"), "launch"));
    assert(!strcmp(kbm_luna_autotest_category("blocked", "TITLE_ID_INVALID"), "gta_version"));
    assert(!strcmp(kbm_luna_autotest_category("launched", "OK"), "ok"));

    
    KbmLunaTripleTap tap; kbm_luna_triple_tap_init(&tap);
    assert(!kbm_luna_triple_tap_edge(&tap, 1000000000ull));
    assert(!kbm_luna_triple_tap_edge(&tap, 1200000000ull));
    assert(kbm_luna_triple_tap_edge(&tap, 1400000000ull));
    assert(!kbm_luna_triple_tap_edge(&tap, 1500000000ull)); /* reset after trigger */
    kbm_luna_triple_tap_init(&tap);
    assert(!kbm_luna_triple_tap_edge(&tap, 1000000000ull));
    assert(!kbm_luna_triple_tap_edge(&tap, 1600000000ull)); /* slow gap resets */
    assert(!kbm_luna_triple_tap_edge(&tap, 1800000000ull));
    assert(kbm_luna_triple_tap_edge(&tap, 2000000000ull));

    KbmLunaOverlayInput ov = {0};
    ov.title_is_game = 1; ov.focus_known = 1; ov.focus_is_game = 0;
    assert(kbm_luna_overlay_decision(&ov) == KBM_LUNA_OVERLAY_ON);
    ov.overlay_on = 1; ov.focus_is_game = 1;
    assert(kbm_luna_overlay_decision(&ov) == KBM_LUNA_OVERLAY_OFF); /* focus return */
    ov.focus_known = 0; ov.focus_is_game = 0; ov.ps_edge = 1;
    assert(kbm_luna_overlay_decision(&ov) == KBM_LUNA_OVERLAY_OFF); /* PS return, stale focus */
    ov.ps_edge = 0; ov.confirm_edge = 1; ov.gameplay_alive = 1;
    assert(kbm_luna_overlay_decision(&ov) == KBM_LUNA_OVERLAY_OFF); /* card Enter return */
    ov.confirm_edge = 0; ov.overlay_since_ns = 1000000000ull; ov.now_ns = 1600000000ull;
    assert(kbm_luna_overlay_decision(&ov) == KBM_LUNA_OVERLAY_OFF); /* live camera */
    ov.gameplay_alive = 0; ov.now_ns = 9000000000ull;
    assert(kbm_luna_overlay_decision(&ov) == KBM_LUNA_OVERLAY_KEEP); /* real menu stays */
    /* v21: focus sample fa==0/invalid arrives as focus_known=0. It must
     * never turn overlay ON by itself, and PS return still escapes. */
    KbmLunaOverlayInput ov2 = {0};
    ov2.title_is_game = 1; ov2.focus_known = 0; ov2.focus_is_game = 0;
    assert(kbm_luna_overlay_decision(&ov2) == KBM_LUNA_OVERLAY_KEEP);
    ov2.overlay_on = 1; ov2.ps_edge = 1;
    assert(kbm_luna_overlay_decision(&ov2) == KBM_LUNA_OVERLAY_OFF);
    KbmLunaSettingsToggle tg = {0, 0};
    assert(kbm_luna_settings_toggle(&tg, 1000000000ull) == KBM_LUNA_SETTINGS_OPEN);
    assert(kbm_luna_settings_toggle(&tg, 1100000000ull) == KBM_LUNA_SETTINGS_NONE);
    assert(kbm_luna_settings_toggle(&tg, 2000000000ull) == KBM_LUNA_SETTINGS_CLOSE);
    assert(kbm_luna_settings_toggle(&tg, 3000000000ull) == KBM_LUNA_SETTINGS_OPEN);
    KbmLunaSensPreset pr;
    assert(kbm_luna_sens_preset("normal", &pr) == 0 && pr.sens == 16 && pr.raw_sens == 8);
    assert(kbm_luna_sens_preset("rapida", &pr) == 0 && pr.sens == 24 && pr.raw_sens == 12);
    assert(kbm_luna_sens_preset("bogus", &pr) != 0);
    assert(kbm_luna_raw_cm360_x100(800, 8) > 650 && kbm_luna_raw_cm360_x100(800, 8) < 760);
    int ms, mr;
    assert(kbm_luna_migrate_gta_sens(8, 8, 0, 0, &ms, &mr) && ms == 16 && mr == 8);
    assert(!kbm_luna_migrate_gta_sens(12, 8, 0, 0, &ms, &mr) && ms == 12);
    assert(!kbm_luna_migrate_gta_sens(8, 9, 1, 0, &ms, &mr) && mr == 9);
    assert(!strcmp(kbm_luna_aim_mode(1, 1, 6, 0, 0, 0, 0, 1), "raw_1_1"));
    assert(!strcmp(kbm_luna_aim_mode(1, 0, 2, 0, 0, 0, 0, 1), "analog_unsupported_version"));
    assert(!strcmp(kbm_luna_aim_mode(1, 0, 5, 1, 0, 0, 0, 1), "analog_ps_menu_overlay"));

    /* Anti-jitter: oscillation is attenuated, sustained fine movement and
     * flicks are not smoothed away. */
    KbmLunaJitter jit = {0}; int jx, jy; uint64_t jt = 1000000000ull;
    kbm_luna_jitter_configure(&jit, 1, 35, 0, 0, 0);
    kbm_luna_jitter_feed(&jit, 0, 1, jt, &jx, &jy); assert(jy == 350);
    kbm_luna_jitter_feed(&jit, 0, -1, jt += 8000000ull, &jx, &jy);
    assert(jy == -250 && jit.oscillations == 1);
    kbm_luna_jitter_reset(&jit);
    kbm_luna_jitter_feed(&jit, 0, 1, jt += 100000000ull, &jx, &jy);
    kbm_luna_jitter_feed(&jit, 0, 1, jt += 8000000ull, &jx, &jy);
    assert(jy == 1650); /* 350 + 1650 = full 2 counts, no fine-motion loss */
    kbm_luna_jitter_feed(&jit, 20, -15, jt += 8000000ull, &jx, &jy);
    assert(jx == 20000 && jy == -15000); /* flick passes immediately */
    kbm_luna_jitter_reset(&jit);
    kbm_luna_jitter_feed(&jit, 12, 1, jt += 100000000ull, &jx, &jy);
    assert(jx == 12000 && jy == 1000); /* v17: flick diagonal keeps exact angle */
    /* v17 continuous vector: every angle keeps its proportion.  A fresh
     * filter per vector; anti-jitter light + Y-stabilize 35% (GTA defaults)
     * must not snap diagonals to a cardinal axis. */
    {
        static const int vec[][4] = {
            {1,0,350,0},{0,1,0,350},{1,1,1000,1000},{2,1,2000,1000},
            {1,2,1000,2000},{10,1,10000,1000},{1,10,1000,10000},
            {-1,-1,-1000,-1000},{-2,-1,-2000,-1000},{-10,1,-10000,1000},
            {1,-10,1000,-10000},{20,-15,20000,-15000},{-7,3,-7000,3000},
        };
        for (unsigned i = 0; i < sizeof(vec)/sizeof(vec[0]); ++i) {
            KbmLunaJitter v = {0}; int vx, vy;
            kbm_luna_jitter_configure(&v, 1, 35, 0, 0, 0);
            kbm_luna_jitter_feed(&v, vec[i][0], vec[i][1], jt += 100000000ull, &vx, &vy);
            assert(vx == vec[i][2] && vy == vec[i][3]);
        }
        /* Sustained shallow diagonal: deferred Y is released in full. */
        KbmLunaJitter v = {0}; int vx, vy, total_y = 0;
        kbm_luna_jitter_configure(&v, 1, 35, 0, 0, 0);
        kbm_luna_jitter_feed(&v, 3, 1, jt += 100000000ull, &vx, &vy);
        assert(vx == 3000 && vy == 650); total_y += vy;
        kbm_luna_jitter_feed(&v, 3, 1, jt += 8000000ull, &vx, &vy);
        assert(vx == 3000 && vy == 1350); total_y += vy;
        assert(total_y == 2000); /* full Y over the two reports, no loss */
        /* Micro-diagonal sustained: angle preserved, nothing held back. */
        kbm_luna_jitter_reset(&v);
        kbm_luna_jitter_feed(&v, 1, 1, jt += 100000000ull, &vx, &vy);
        assert(vx == 1000 && vy == 1000);
        kbm_luna_jitter_feed(&v, 1, 1, jt += 8000000ull, &vx, &vy);
        assert(vx == 1000 && vy == 1000);
        /* Vector reversal is attenuated as a vector, not per axis. */
        kbm_luna_jitter_reset(&v);
        kbm_luna_jitter_feed(&v, 0, 1, jt += 100000000ull, &vx, &vy);
        kbm_luna_jitter_feed(&v, 1, -1, jt += 8000000ull, &vx, &vy);
        assert(vx == 1000 && vy == -350); /* diagonal flick + deferred fraction, not oscillation */
    }
    kbm_luna_jitter_configure(&jit, 0, 0, 0, 0, 0);
    kbm_luna_jitter_feed(&jit, 1, -1, jt += 8000000ull, &jx, &jy);
    assert(jx == 1000 && jy == -1000); /* off = raw */
    KbmLunaMouseCalib mc;
    kbm_luna_mouse_calib_start(&mc, jt);
    for (int i = 0; i < 100; ++i) kbm_luna_mouse_calib_feed(&mc, 0, i % 10 == 0 ? 1 : 0, jt + (uint64_t)i * 10000000ull);
    assert(!kbm_luna_mouse_calib_poll(&mc, jt + 2000000000ull));
    assert(kbm_luna_mouse_calib_poll(&mc, jt + 3000000000ull) && mc.valid);
    assert(mc.bias_y_milli == 100 && mc.noise_milli == 50);
    kbm_luna_mouse_calib_start(&mc, jt);
    kbm_luna_mouse_calib_feed(&mc, 8, 0, jt + 10000000ull);
    assert(kbm_luna_mouse_calib_poll(&mc, jt + 3000000000ull) && !mc.valid && !strcmp(mc.code, "moved"));


    /* Gate1 B1: every aim_reason distinct + PT label; tracker sustained. */
    {
        KbmLunaAimInput in; memset(&in, 0, sizeof(in));
        in.is_gta6 = 1; in.hooks_allowed = 1; in.gta_state = 6;
        in.raw_active = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "ativa"));
        in.raw_active = 0;
        in.paused = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "paused")); in.paused = 0;
        in.overlay = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "overlay")); in.overlay = 0;
        in.pointer_mode = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "pointer")); in.pointer_mode = 0;
        in.stick_mode = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "stick")); in.stick_mode = 0;
        in.calib_active = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "calib")); in.calib_active = 0;
        in.mouse_dpad = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "dpad")); in.mouse_dpad = 0;
        in.weapon_wheel = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "wheel")); in.weapon_wheel = 0;
        in.gta_state = 2; assert(!strcmp(kbm_luna_aim_reason(&in), "unsupported"));
        in.gta_state = 3; assert(!strcmp(kbm_luna_aim_reason(&in), "blocked"));
        in.gta_state = 5; in.menu_jogo = 1;
        assert(!strcmp(kbm_luna_aim_reason(&in), "menu_jogo")); in.menu_jogo = 0;
        in.hook_stale = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "hook_stale")); in.hook_stale = 0;
        in.camera_idle = 1; assert(!strcmp(kbm_luna_aim_reason(&in), "camera_idle"));
        assert(strstr(kbm_luna_aim_reason_label_pt("ativa"), "ATIVA"));
        assert(strstr(kbm_luna_aim_reason_label_pt("hook_stale"), "INATIVA"));
        assert(strstr(kbm_luna_aim_reason_label_pt("menu_jogo"), "menu"));
        KbmLunaAimTracker tr; memset(&tr, 0, sizeof(tr));
        uint64_t t = 1000000000ull;
        assert(!kbm_luna_aim_tracker_feed(&tr, "ativa", t));
        assert(!kbm_luna_aim_tracker_feed(&tr, "ativa", t + 900000000ull));
        assert(kbm_luna_aim_tracker_feed(&tr, "ativa", t + 1100000000ull));
        /* flap to menu and back inside 1 s: no toast */
        assert(!kbm_luna_aim_tracker_feed(&tr, "menu_jogo", t + 2000000000ull));
        assert(!kbm_luna_aim_tracker_feed(&tr, "ativa", t + 2500000000ull));
        /* sustained menu after anti-spam window: one toast */
        assert(!kbm_luna_aim_tracker_feed(&tr, "menu_jogo", t + 7000000000ull));
        assert(kbm_luna_aim_tracker_feed(&tr, "menu_jogo", t + 8200000000ull));
        assert(!kbm_luna_aim_tracker_feed(&tr, "menu_jogo", t + 9000000000ull));
    }
    /* Gate2 F10/F11 single table. */
    assert(kbm_luna_menu_hotkey_allows(0, 0) && kbm_luna_menu_hotkey_allows(0, 1) &&
           kbm_luna_menu_hotkey_allows(0, 2) && !kbm_luna_menu_hotkey_allows(0, 3));
    assert(!kbm_luna_menu_hotkey_allows(1, 0) && kbm_luna_menu_hotkey_allows(1, 1));
    assert(!kbm_luna_menu_hotkey_allows(2, 1) && kbm_luna_menu_hotkey_allows(2, 2));
    assert(!kbm_luna_menu_hotkey_allows(3, 0) && kbm_luna_menu_hotkey_allows(3, 3));
    assert(kbm_luna_menu_hotkey_allows(4, 0) && kbm_luna_menu_hotkey_allows(4, 3));
    puts("PASS: LUNA calibration, health/polling, stuck watchdog, diagnostic redaction, backup manifest, i18n/aim/compat/autotest/triple-touchpad");
    return 0;
}

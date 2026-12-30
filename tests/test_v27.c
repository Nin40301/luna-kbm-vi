/* SPDX-License-Identifier: GPL-3.0-or-later
 * v27 P1 host tests: measured zoom scale (one source), lock zero,
 * declared fallback, no stacking, conservation, and persisted
 * hip/ADS/scope/vehicle/Y sensitivities with one-shot migration. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/kbm_v27.h"
#include "../src/kbm_config.h"

static KbmV27Input base(void) {
    KbmV27Input in;
    memset(&in, 0, sizeof(in));
    in.zoom_valid = 1;
    in.zoom_x_milli = 1000;
    in.zoom_y_milli = 1000;
    in.sample_age_ms = 0;
    in.hook_age_ms = 0;
    in.ads_pct = 100;
    in.scope_pct = 100;
    in.vehicle_pct = 100;
    return in;
}

static void test_zoom_scales(void) {
    KbmV27Input in = base();
    KbmV27Decision d = kbm_v27_decide(&in);
    assert(d.source == KBM_V27_SRC_GAME_ZOOM && d.context == KBM_V27_CTX_HIP);
    assert(d.scale_x_milli == 1000 && d.scale_y_milli == 1000);

    in.ads_active = 1; in.zoom_x_milli = in.zoom_y_milli = 500;
    d = kbm_v27_decide(&in);
    assert(d.context == KBM_V27_CTX_ADS && d.scale_x_milli == 500);

    in.zoom_x_milli = in.zoom_y_milli = 250;
    d = kbm_v27_decide(&in);
    assert(d.context == KBM_V27_CTX_SCOPE && d.scale_x_milli == 250);

    /* per-axis zoom is honoured (pitch scale differs from yaw) */
    in.zoom_x_milli = 500; in.zoom_y_milli = 400;
    d = kbm_v27_decide(&in);
    assert(d.scale_x_milli == 500 && d.scale_y_milli == 400);
    printf("zoom 1/0.5/0.25 + per-axis: ok\n");
}

static void test_no_stacking(void) {
    KbmV27Input in = base();
    in.ads_active = 1;
    in.zoom_x_milli = in.zoom_y_milli = 500;
    /* default preference: exactly the game zoom, not zoom^2 */
    KbmV27Decision d = kbm_v27_decide(&in);
    assert(d.scale_x_milli == 500 && d.user_pct == 100);
    /* preference applied exactly once on top of the one zoom source */
    in.ads_pct = 50;
    d = kbm_v27_decide(&in);
    assert(d.scale_x_milli == 250 && d.user_pct == 50);
    in.ads_pct = 200;
    d = kbm_v27_decide(&in);
    assert(d.scale_x_milli == 1000);
    /* scope preference is separate from ADS preference */
    in.zoom_x_milli = in.zoom_y_milli = 250;
    in.ads_pct = 200; in.scope_pct = 80;
    d = kbm_v27_decide(&in);
    assert(d.context == KBM_V27_CTX_SCOPE && d.user_pct == 80);
    assert(d.scale_x_milli == 200);
    /* vehicle wins over ADS and uses its own preference */
    in.in_vehicle = 1; in.vehicle_pct = 120;
    in.zoom_x_milli = in.zoom_y_milli = 1000;
    d = kbm_v27_decide(&in);
    assert(d.context == KBM_V27_CTX_VEHICLE && d.user_pct == 120);
    assert(d.scale_x_milli == 1200);
    printf("no stacking / separate preferences: ok\n");
}

static void test_lock_zero(void) {
    KbmV27Lock l; kbm_v27_lock_init(&l);
    assert(kbm_v27_lock_feed(&l, 1, 0, 0, 0, 0) == 1);
    assert(kbm_v27_lock_feed(&l, 1, 0, 0, 0, 0) == 2);
    KbmV27Input in = base();
    in.zoom_x_milli = in.zoom_y_milli = 0;
    in.zero_streak = 2;
    KbmV27Decision d = kbm_v27_decide(&in);
    assert(d.source == KBM_V27_SRC_FALLBACK);
    assert(d.reason == KBM_V27_REASON_ZERO_UNCONFIRMED);
    assert(d.scale_x_milli == 1000); /* unconfirmed zero never locks */
    assert(kbm_v27_lock_feed(&l, 1, 0, 0, 0, 0) == 3);
    in.zero_streak = 3;
    d = kbm_v27_decide(&in);
    assert(d.source == KBM_V27_SRC_LOCK_ZERO);
    assert(d.scale_x_milli == 0 && d.scale_y_milli == 0);
    int64_t ox, oy;
    kbm_v27_apply(&d, 5000, -3000, &ox, &oy);
    assert(ox == 0 && oy == 0);
    /* stale zero is not a lock; streak resets */
    assert(kbm_v27_lock_feed(&l, 1, 0, 0, 0, 999) == 0);
    in.zero_streak = 3; in.hook_age_ms = 999;
    d = kbm_v27_decide(&in);
    assert(d.source == KBM_V27_SRC_FALLBACK && d.scale_x_milli == 1000);
    /* partial zero: fallback, never lock, never half-scale */
    in = base(); in.zoom_x_milli = 0; in.zero_streak = 99;
    d = kbm_v27_decide(&in);
    assert(d.source == KBM_V27_SRC_FALLBACK);
    assert(d.reason == KBM_V27_REASON_PARTIAL_ZERO);
    printf("lock zero (confirmed/stale/partial): ok\n");
}

static void test_fallbacks(void) {
    KbmV27Input in = base();
    in.ads_active = 1; in.ads_pct = 65;
    struct { void (*mut)(KbmV27Input *); KbmV27Reason reason; } cases[8];
    (void)cases;
    /* no sample */
    in.zoom_valid = 0;
    KbmV27Decision d = kbm_v27_decide(&in);
    assert(d.source == KBM_V27_SRC_FALLBACK && d.reason == KBM_V27_REASON_NO_SAMPLE);
    assert(d.scale_x_milli == 650); /* v26 behaviour: ads_pct only */
    /* stale sample / stale hook */
    in = base(); in.ads_active = 1; in.sample_age_ms = 251;
    d = kbm_v27_decide(&in);
    assert(d.reason == KBM_V27_REASON_STALE_SAMPLE && d.scale_x_milli == 1000);
    in = base(); in.hook_age_ms = 251;
    d = kbm_v27_decide(&in);
    assert(d.reason == KBM_V27_REASON_STALE_HOOK);
    in = base(); in.sample_age_ms = -1;
    d = kbm_v27_decide(&in);
    assert(d.reason == KBM_V27_REASON_STALE_SAMPLE);
    /* freshness boundary is inclusive */
    in = base(); in.sample_age_ms = 250; in.hook_age_ms = 250;
    d = kbm_v27_decide(&in);
    assert(d.source == KBM_V27_SRC_GAME_ZOOM);
    /* out of range: the not-a-normalized-zoom safety gate */
    const int bad[] = {5, 9, 2001, 35000, -500, 99999};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        in = base(); in.zoom_x_milli = in.zoom_y_milli = bad[i];
        d = kbm_v27_decide(&in);
        assert(d.source == KBM_V27_SRC_FALLBACK);
        assert(d.reason == KBM_V27_REASON_OUT_OF_RANGE);
        assert(d.scale_x_milli == 1000);
    }
    /* range boundaries usable */
    in = base(); in.zoom_x_milli = in.zoom_y_milli = 10;
    assert(kbm_v27_decide(&in).source == KBM_V27_SRC_GAME_ZOOM);
    in.zoom_x_milli = in.zoom_y_milli = 2000;
    assert(kbm_v27_decide(&in).scale_x_milli == 2000);
    /* axis mismatch */
    in = base(); in.zoom_x_milli = 1000; in.zoom_y_milli = 100;
    d = kbm_v27_decide(&in);
    assert(d.reason == KBM_V27_REASON_AXIS_MISMATCH);
    in.zoom_y_milli = 250; /* exactly 4x is allowed */
    assert(kbm_v27_decide(&in).source == KBM_V27_SRC_GAME_ZOOM);
    /* fallback scope detection does not invent scope without zoom */
    in = base(); in.ads_active = 1; in.zoom_valid = 0;
    in.ads_pct = 70; in.scope_pct = 30;
    d = kbm_v27_decide(&in);
    assert(d.context == KBM_V27_CTX_ADS && d.scale_x_milli == 700);
    printf("declared fallbacks: ok\n");
}

static void test_conservation(void) {
    /* Sum of applied deltas over a mixed sequence equals the exact
     * sum of per-flush scaled deltas; diagonal ratio preserved. */
    const int zooms[] = {1000, 500, 250, 500, 1000, 350, 1000};
    int64_t total_micro = 0, expect_micro = 0;
    for (size_t i = 0; i < sizeof(zooms) / sizeof(zooms[0]); ++i) {
        KbmV27Input in = base();
        in.ads_active = zooms[i] < 1000;
        in.zoom_x_milli = in.zoom_y_milli = zooms[i];
        KbmV27Decision d = kbm_v27_decide(&in);
        int64_t ox, oy;
        kbm_v27_apply(&d, 3000, 4000, &ox, &oy); /* 3-4-5 diagonal */
        assert(ox * 4 == oy * 3);                /* angle preserved */
        total_micro += ox;
        expect_micro += 3000LL * zooms[i];
    }
    assert(total_micro == expect_micro);
    /* micro-counts: 1 milli-count at zoom 0.25 is not truncated away */
    KbmV27Input in = base();
    in.ads_active = 1; in.zoom_x_milli = in.zoom_y_milli = 250;
    KbmV27Decision d = kbm_v27_decide(&in);
    int64_t ox, oy;
    kbm_v27_apply(&d, 1, 1, &ox, &oy);
    assert(ox == 250 && oy == 250);
    printf("conservation: ok\n");
}

static void test_stats_log(void) {
    KbmV27Stats s; kbm_v27_stats_init(&s);
    KbmV27Input in = base();
    in.ads_active = 1; in.zoom_x_milli = in.zoom_y_milli = 500;
    KbmV27Decision d = kbm_v27_decide(&in);
    kbm_v27_stats_flush(&s, &in, &d, 1000, 0);
    in.zoom_valid = 0;
    d = kbm_v27_decide(&in);
    kbm_v27_stats_flush(&s, &in, &d, 1000, 0);
    in = base(); in.zoom_x_milli = in.zoom_y_milli = 0; in.zero_streak = 5;
    d = kbm_v27_decide(&in);
    kbm_v27_stats_flush(&s, &in, &d, 2000, -1000);
    KbmV27Stats w; kbm_v27_stats_window_take(&s, &w);
    assert(kbm_v27_stats_window_active(&w));
    assert(w.flushes_zoom == 1 && w.flushes_fallback == 1 && w.flushes_lock == 1);
    assert(w.lock_dropped_abs_milli == 3000);
    assert(w.fallback_by_reason[KBM_V27_REASON_NO_SAMPLE] == 1);
    char line[640];
    kbm_v27_format_log(line, sizeof(line), &w);
    assert(strstr(line, "CAMERA-ZOOM") && strstr(line, "source=lock_zero"));
    assert(strstr(line, "no_sample:1"));
    printf("stats/log: %s\n", line);
}

static KbmConfig *new_cfg(void) {
    KbmConfig *c = malloc(sizeof(KbmConfig));
    assert(c);
    kbm_config_defaults(c);
    return c;
}

static void test_persistence(void) {
    /* fresh defaults: baseline sens set, factory = baseline */
    KbmConfig *c = new_cfg();
    KbmProfile *g = kbm_config_profile(c, "gta6");
    assert(g && g->raw_cm360_x10 == 250 && g->ads_pct == 100 &&
           g->scope_pct == 100 && g->vehicle_pct == 100 && g->yratio == 100);
    assert(!kbm_profile_modified(g));

    /* pre-v27 INI (no luna_v27_migrated): one-shot reset to baseline,
     * saved dirty sens values were never user choices */
    kbm_config_parse(c,
        "[global]\nluna_v22_migrated=1\n"
        "[profile.gta6]\nraw_cm360_x10=71\nmouse_dpi=1600\nads_pct=150\nyratio=80\n");
    g = kbm_config_profile(c, "gta6");
    assert(c->luna_v27_migrated == 1);
    assert(g->raw_cm360_x10 == 250 && g->ads_pct == 100 && g->yratio == 100);
    assert(g->scope_pct == 100 && g->vehicle_pct == 100);
    assert(g->mouse_dpi == 1600); /* informed DPI preserved */
    free(c);

    /* post-migration INI: the whole sens set persists as saved */
    c = new_cfg();
    kbm_config_parse(c,
        "[global]\nluna_v27_migrated=1\n"
        "[profile.gta6]\nraw_cm360_x10=320\nmouse_dpi=800\nads_pct=85\n"
        "scope_pct=60\nvehicle_pct=130\nyratio=90\nanti_jitter=2\n");
    g = kbm_config_profile(c, "gta6");
    assert(g->raw_cm360_x10 == 320 && g->ads_pct == 85 &&
           g->scope_pct == 60 && g->vehicle_pct == 130 && g->yratio == 90);
    assert(g->anti_jitter == 0); /* filters still forced */
    assert(kbm_profile_modified(g));

    /* roundtrip: write -> parse into fresh config -> same values */
    static char ini[262144];
    int n = kbm_config_write(c, ini, sizeof(ini));
    assert(n > 0);
    assert(strstr(ini, "luna_v27_migrated=1"));
    assert(strstr(ini, "scope_pct=60") && strstr(ini, "vehicle_pct=130"));
    KbmConfig *c2 = new_cfg();
    kbm_config_parse(c2, ini);
    KbmProfile *g2 = kbm_config_profile(c2, "gta6");
    assert(g2->raw_cm360_x10 == 320 && g2->ads_pct == 85 &&
           g2->scope_pct == 60 && g2->vehicle_pct == 130 && g2->yratio == 90);
    /* mapping carries the preferences to the engine */
    KbmMapping m; kbm_profile_to_mapping(g2, &m);
    assert(m.ads_pct == 85 && m.scope_pct == 60 && m.vehicle_pct == 130);
    /* profile JSON exposes them for the UI */
    static char js[262144];
    assert(kbm_profile_json(g2, js, sizeof(js)) > 0);
    assert(strstr(js, "\"scope_pct\":60") && strstr(js, "\"vehicle_pct\":130"));
    /* export -> custom load roundtrip keeps them */
    assert(kbm_profile_export(c2, g2, js, sizeof(js)) > 0);
    assert(strstr(js, "\"scope_pct\": 60"));
    KbmConfig *c3 = new_cfg();
    char err[128];
    assert(kbm_custom_load(c3, js, strlen(js), err, sizeof(err)) >= 0);
    KbmProfile *g3 = kbm_config_profile(c3, "gta6");
    assert(g3 && g3->scope_pct == 60 && g3->vehicle_pct == 130 &&
           g3->ads_pct == 85 && g3->raw_cm360_x10 == 320);
    free(c); free(c2); free(c3);
    printf("persistence/migration: ok\n");
}

int main(void) {
    test_zoom_scales();
    test_no_stacking();
    test_lock_zero();
    test_fallbacks();
    test_conservation();
    test_stats_log();
    test_persistence();
    printf("PASS test_v27\n");
    return 0;
}

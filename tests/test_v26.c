/* LUNA v26 P0 host tests: raw-camera hysteresis, one-owner atomic
 * dx/dy accumulator conservation, transitions, delivery stats and
 * the engine ring staying clean while raw owns the mouse. */
#include "../src/kbm_v26.h"
#include "../src/kbm_engine.h"
#include "../src/kbm_keys.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static KbmV26Step step(KbmV26Hyst *h, uint64_t now, KbmV26Reason ex,
                       int hook_age, int mouse_age) {
    KbmV26Input in = { now, ex, hook_age, mouse_age };
    return kbm_v26_hyst_step(h, &in);
}

static void test_hysteresis(void) {
    KbmV26Hyst h;
    kbm_v26_hyst_init(&h);
    /* No hook sample yet: fallback, named reason, no fall counted. */
    KbmV26Step st = step(&h, 0, KBM_V26_REASON_NONE, -1, -1);
    assert(st.state == KBM_V26_FALLBACK && !st.fell);
    assert(st.reason == KBM_V26_REASON_HOOK_UNKNOWN);
    /* Stale-ish hook does not acquire (anti-flap entry). */
    st = step(&h, 10, KBM_V26_REASON_NONE, KBM_V26_FRESH_MS + 1, 0);
    assert(st.state == KBM_V26_FALLBACK && !st.acquired);
    /* Fresh hook acquires, boundary inclusive. */
    st = step(&h, 20, KBM_V26_REASON_NONE, KBM_V26_FRESH_MS, 0);
    assert(st.state == KBM_V26_RAW && st.acquired && kbm_v26_owner_raw(st.state));
    /* Silence <=250 ms: hold guaranteed, mouse idle or not. The stick
     * never gets the mouse inside this window. */
    st = step(&h, 120, KBM_V26_REASON_NONE, 150, 1000);
    assert(st.state == KBM_V26_HOLD && kbm_v26_owner_raw(st.state));
    st = step(&h, 270, KBM_V26_REASON_NONE, KBM_V26_HOLD_GUARANTEED_MS, 1000);
    assert(st.state == KBM_V26_HOLD && !st.fell);
    /* Frame returns inside the window: straight back to raw. */
    st = step(&h, 280, KBM_V26_REASON_NONE, 16, 0);
    assert(st.state == KBM_V26_RAW && !st.acquired);
    /* Silence past 250 with the mouse still moving: hold to 500. */
    st = step(&h, 600, KBM_V26_REASON_NONE, 400, 0);
    assert(st.state == KBM_V26_HOLD);
    st = step(&h, 700, KBM_V26_REASON_NONE, KBM_V26_HOLD_MAX_MS, 0);
    assert(st.state == KBM_V26_HOLD && !st.fell);
    /* Past 500 while moving: menu declared, fall with reason. */
    st = step(&h, 720, KBM_V26_REASON_NONE, KBM_V26_HOLD_MAX_MS + 1, 0);
    assert(st.state == KBM_V26_FALLBACK && st.fell);
    assert(st.reason == KBM_V26_REASON_HOOK_SILENT_MENU);
    assert(h.falls == 1 && h.acquires == 1 && h.holds >= 1);
    /* Reacquire, then silence with an idle mouse falls as idle. */
    st = step(&h, 800, KBM_V26_REASON_NONE, 10, 500);
    assert(st.state == KBM_V26_RAW && st.acquired);
    st = step(&h, 1100, KBM_V26_REASON_NONE, 300, 400);
    assert(st.state == KBM_V26_FALLBACK && st.fell);
    assert(st.reason == KBM_V26_REASON_HOOK_SILENT_IDLE);
    /* Explicit signals fall immediately, even with a fresh hook. */
    const KbmV26Reason ex[] = { KBM_V26_REASON_OVERLAY, KBM_V26_REASON_WEAPON_WHEEL,
                                KBM_V26_REASON_POINTER, KBM_V26_REASON_STICK_MODE,
                                KBM_V26_REASON_PAUSED, KBM_V26_REASON_NOT_GTA,
                                KBM_V26_REASON_HOOKS_OFF, KBM_V26_REASON_CALIB,
                                KBM_V26_REASON_MOUSE_DPAD };
    uint64_t now = 2000;
    for (size_t i = 0; i < sizeof(ex) / sizeof(ex[0]); ++i) {
        st = step(&h, now += 10, KBM_V26_REASON_NONE, 10, 0);
        assert(st.state == KBM_V26_RAW);
        st = step(&h, now += 10, ex[i], 10, 0);
        assert(st.state == KBM_V26_FALLBACK && st.fell && st.reason == ex[i]);
        assert(!strcmp(kbm_v26_reason_name(ex[i]),
                       kbm_v26_reason_name(h.last_reason)));
    }
    /* Hook vanishing under raw (detach) falls as unknown, not hold. */
    st = step(&h, now += 10, KBM_V26_REASON_NONE, 10, 0);
    assert(st.state == KBM_V26_RAW);
    st = step(&h, now += 10, KBM_V26_REASON_NONE, -1, 0);
    assert(st.state == KBM_V26_FALLBACK && st.fell);
    assert(st.reason == KBM_V26_REASON_HOOK_UNKNOWN);
    puts("PASS v26 hysteresis (hold<=250 guaranteed, menu>500, explicit falls)");
}

static uint32_t rng_state = 0x12345678u;
static int32_t rnd(int32_t span) {
    rng_state = rng_state * 1664525u + 1013904223u;
    return (int32_t)((rng_state >> 16) % (uint32_t)(2 * span + 1)) - span;
}

static void test_conservation_rates(void) {
    const int rates[] = { 125, 250, 500, 1000 };
    for (size_t r = 0; r < sizeof(rates) / sizeof(rates[0]); ++r) {
        KbmV26Accum a;
        kbm_v26_accum_init(&a);
        int64_t fed_dx = 0, fed_dy = 0, got_dx = 0, got_dy = 0;
        /* 2 s of reports (diagonal, reversals, flicks), drained at a
         * 60 Hz frame phase offset from the report phase. */
        int reports = rates[r] * 2;
        uint64_t next_frame = 7;
        for (int i = 0; i < reports; ++i) {
            uint64_t t = (uint64_t)i * 1000ull / (uint64_t)rates[r];
            int32_t dx = (i % 97 == 0) ? rnd(400) : rnd(12);   /* flicks */
            int32_t dy = (i % 89 == 0) ? rnd(400) : rnd(12);
            kbm_v26_accum_add(&a, t, (int64_t)dx * 1000, (int64_t)dy * 1000);
            fed_dx += (int64_t)dx * 1000;
            fed_dy += (int64_t)dy * 1000;
            if (t >= next_frame) {
                int64_t ox, oy, ddx, ddy;
                kbm_v26_accum_drain(&a, t, KBM_V26_STALE_MS, &ox, &oy, &ddx, &ddy);
                assert(ddx == 0 && ddy == 0);      /* nothing stale at 60 Hz */
                got_dx += ox; got_dy += oy;
                next_frame += 16;
            }
            assert(kbm_v26_accum_conserved(&a));
        }
        int64_t ox, oy;
        kbm_v26_accum_drain(&a, 2000, KBM_V26_STALE_MS, &ox, &oy, NULL, NULL);
        got_dx += ox; got_dy += oy;
        assert(got_dx == fed_dx && got_dy == fed_dy);   /* exact, no loss */
        int64_t px, py; unsigned n;
        kbm_v26_accum_pending(&a, &px, &py, &n);
        assert(px == 0 && py == 0 && n == 0);
        assert(kbm_v26_accum_conserved(&a));
    }
    puts("PASS v26 accumulator conservation at 125/250/500/1000 Hz");
}

static void test_stale_and_transition(void) {
    KbmV26Accum a;
    kbm_v26_accum_init(&a);
    int64_t ox, oy, ddx, ddy;
    /* Exactly 250 ms old: delivered. 251 ms: dropped stale, counted. */
    kbm_v26_accum_add(&a, 1000, 5000, -3000);
    kbm_v26_accum_drain(&a, 1250, KBM_V26_STALE_MS, &ox, &oy, &ddx, &ddy);
    assert(ox == 5000 && oy == -3000 && ddx == 0 && ddy == 0);
    kbm_v26_accum_add(&a, 1000, 5000, -3000);
    kbm_v26_accum_drain(&a, 1251, KBM_V26_STALE_MS, &ox, &oy, &ddx, &ddy);
    assert(ox == 0 && oy == 0 && ddx == 5000 && ddy == -3000);
    /* Mixed ages: only the stale part drops, fresh part delivered. */
    kbm_v26_accum_add(&a, 2000, 10000, 0);     /* menu-era movement */
    kbm_v26_accum_add(&a, 2400, 2000, 1000);   /* fresh movement */
    kbm_v26_accum_drain(&a, 2600, KBM_V26_STALE_MS, &ox, &oy, &ddx, &ddy);
    assert(ox == 2000 && oy == 1000 && ddx == 10000 && ddy == 0);
    /* Transition drop: everything pending, counted, ring empty. */
    kbm_v26_accum_add(&a, 3000, 7000, 7000);
    kbm_v26_accum_add(&a, 3010, -2000, 1000);
    kbm_v26_accum_drop_all(&a, &ox, &oy);
    assert(ox == 5000 && oy == 8000);
    kbm_v26_accum_drain(&a, 3020, KBM_V26_STALE_MS, &ox, &oy, NULL, NULL);
    assert(ox == 0 && oy == 0);
    assert(kbm_v26_accum_conserved(&a));
    /* Overflow drops the oldest, counted, never silent. */
    for (int i = 0; i < KBM_V26_ACCUM_ENTRIES + 5; ++i)
        kbm_v26_accum_add(&a, 4000 + (uint64_t)i, 1000, 1000);
    assert(a.dropped_overflow_dx == 5000 && a.dropped_overflow_dy == 5000);
    assert(kbm_v26_accum_conserved(&a));
    kbm_v26_accum_drop_all(&a, NULL, NULL);
    assert(kbm_v26_accum_conserved(&a));
    puts("PASS v26 stale>250 dropped, transition drop, overflow counted");
}

typedef struct { KbmV26Accum *a; int id; } Prod;
static void *producer(void *arg) {
    Prod *pr = (Prod *)arg;
    for (int i = 0; i < 25000; ++i) {
        int64_t v = (int64_t)(pr->id + 1) * 1000;
        kbm_v26_accum_add(pr->a, 10000, v, v);   /* dx==dy pair marker */
    }
    return NULL;
}
static void test_atomic_pair_threads(void) {
    KbmV26Accum a;
    kbm_v26_accum_init(&a);
    pthread_t th[4];
    Prod pr[4];
    for (int i = 0; i < 4; ++i) {
        pr[i].a = &a; pr[i].id = i;
        assert(pthread_create(&th[i], NULL, producer, &pr[i]) == 0);
    }
    int64_t got_dx = 0, got_dy = 0;
    for (int i = 0; i < 200; ++i) {   /* concurrent drains */
        int64_t ox, oy;
        kbm_v26_accum_drain(&a, 10000, KBM_V26_STALE_MS, &ox, &oy, NULL, NULL);
        assert(ox == oy);             /* pair never torn */
        got_dx += ox; got_dy += oy;
    }
    for (int i = 0; i < 4; ++i) pthread_join(th[i], NULL);
    int64_t ox, oy;
    kbm_v26_accum_drain(&a, 10000, KBM_V26_STALE_MS, &ox, &oy, NULL, NULL);
    got_dx += ox; got_dy += oy;
    /* fed = 25000*(1+2+3+4)*1000; overflow drops are in the ledger. */
    assert(a.fed_dx == 250000000ll && a.fed_dy == 250000000ll);
    assert(got_dx + a.dropped_overflow_dx == a.fed_dx);
    assert(got_dy + a.dropped_overflow_dy == a.fed_dy);
    assert(kbm_v26_accum_conserved(&a));
    puts("PASS v26 atomic dx/dy pair under concurrent producers/drains");
}

static void test_stats_and_log(void) {
    KbmV26Stats s;
    kbm_v26_stats_init(&s);
    kbm_v26_stats_report(&s, 1, 2);          /* raw, 2 clip hits */
    kbm_v26_stats_report(&s, 0, 0);          /* fallback */
    kbm_v26_stats_flush(&s, 3000, -1000, 500, 0);
    kbm_v26_stats_dropped_transition(&s, -2000, 2000);
    KbmV26Hyst h; kbm_v26_hyst_init(&h);
    KbmV26Step st = step(&h, 0, KBM_V26_REASON_NONE, 10, 0);
    kbm_v26_stats_transition(&s, &st);
    st = step(&h, 10, KBM_V26_REASON_WEAPON_WHEEL, 10, 0);
    kbm_v26_stats_transition(&s, &st);
    /* Holes: moving batch, zero batch while moving, moving batch. */
    kbm_v26_stats_game_frames(&s, 2, 4000, 1);
    kbm_v26_stats_game_frames(&s, 1, 0, 1);
    assert(s.holes == 0);                    /* candidate only */
    kbm_v26_stats_game_frames(&s, 1, 3000, 1);
    assert(s.holes == 1 && s.frames == 4);
    /* Idle zero batches are not holes. */
    kbm_v26_stats_game_frames(&s, 3, 0, 0);
    kbm_v26_stats_game_frames(&s, 1, 1000, 1);
    assert(s.holes == 1);
    KbmV26Stats win;
    kbm_v26_stats_window_take(&s, &win);
    assert(kbm_v26_stats_window_active(&win));
    assert(!kbm_v26_stats_window_active(&s));
    char buf[640];
    int n = kbm_v26_format_log(buf, sizeof(buf), KBM_V26_FALLBACK, &win,
                               123, -456, 8000, 9000);
    assert(n > 0 && (size_t)n < sizeof(buf));
    assert(strstr(buf, "CAMERA-RAW 5s state=fallback"));
    assert(strstr(buf, "holes=1"));
    assert(strstr(buf, "clip127=2"));
    assert(strstr(buf, "dropped_stale_milli=500"));
    assert(strstr(buf, "dropped_transition_milli=4000"));
    assert(strstr(buf, "max_delta_milli=4000"));
    assert(strstr(buf, "falls=weapon_wheel:1"));
    assert(strstr(buf, "pending_milli=123,-456"));
    assert(strstr(buf, "gap_us p50=8000 p95=9000"));
    puts(buf);
    puts("PASS v26 delivery stats + CAMERA-RAW log format");
}

static void test_engine_ring_clean(void) {
    KbmEngine e;
    kbm_init(&e);
    /* Suppressed motion: buttons/wheel count, ring stays empty. */
    assert(kbm_mouse_i32_ex(&e, 0, 0x01, 50, 30, 1, 1000000ull, 1) == 1);
    assert(e.ring_n == 0);
    assert(kbm_is_down(&e, KBM_KEY_MOUSE1));
    assert(e.wheel_steps_up == 1 || e.wheel_up_until > 0);
    KbmFrame f;
    kbm_frame(&e, 2000000ull, &f);
    assert(f.rx == 128 && f.ry == 128);      /* no stick from raw motion */
    /* Fallback motion feeds the ring; clear empties it (no replay). */
    assert(kbm_mouse_i32_ex(&e, 0, 0, 50, 0, 0, 3000000ull, 0) == 1);
    assert(e.ring_n == 1);
    kbm_clear_mouse_ring(&e);
    assert(e.ring_n == 0 && e.stick_carry_x_milli == 0);
    kbm_frame(&e, 4000000ull, &f);
    assert(f.rx == 128 && f.ry == 128);
    puts("PASS v26 engine ring clean under raw, cleared on transition");
}

/* Bridge-shaped simulation: owner decides per report; flush only in
 * RAW; fall drops pending and clears the ring. */
static void test_transition_simulation(void) {
    KbmV26Hyst h; KbmV26Accum a; KbmEngine e;
    kbm_v26_hyst_init(&h); kbm_v26_accum_init(&a); kbm_init(&e);
    int64_t delivered = 0;
    /* Acquire raw at t=0, pan 10 counts/report every 8 ms. */
    KbmV26Step st = step(&h, 0, KBM_V26_REASON_NONE, 10, 0);
    assert(st.acquired);
    for (uint64_t t = 0; t < 100; t += 8) {
        assert(kbm_v26_owner_raw(h.state));
        kbm_mouse_i32_ex(&e, 0, 0, 10, 0, 0, t * 1000000ull, 1);
        kbm_v26_accum_add(&a, t, 10000, 0);
        assert(e.ring_n == 0);
    }
    int64_t ox, oy;
    kbm_v26_accum_drain(&a, 100, KBM_V26_STALE_MS, &ox, &oy, NULL, NULL);
    delivered += ox;
    assert(delivered == 13 * 10000);
    /* 200 ms frame hitch, mouse still moving: HOLD, stick gets
     * nothing, counts buffer and land whole when frames return. */
    for (uint64_t t = 100; t < 300; t += 8) {
        st = step(&h, t, KBM_V26_REASON_NONE, (int)(t - 100) + 16, 0);
        assert(kbm_v26_owner_raw(h.state));  /* never delivered to stick */
        kbm_mouse_i32_ex(&e, 0, 0, 10, 0, 0, t * 1000000ull, 1);
        kbm_v26_accum_add(&a, t, 10000, 0);
        assert(e.ring_n == 0);
    }
    st = step(&h, 300, KBM_V26_REASON_NONE, 10, 0);
    assert(st.state == KBM_V26_RAW);
    kbm_v26_accum_drain(&a, 300, KBM_V26_STALE_MS, &ox, &oy, NULL, NULL);
    delivered += ox;
    assert(ox == 25 * 10000);                /* hitch motion conserved */
    /* Menu: silence past 500 while moving falls; pending dropped,
     * later reports go to the ring only (exactly one owner). */
    for (uint64_t t = 300; t < 900; t += 8) {
        st = step(&h, t, KBM_V26_REASON_NONE, (int)(t - 300) + 16, 0);
        int raw = kbm_v26_owner_raw(h.state);
        if (st.fell) {
            assert(st.reason == KBM_V26_REASON_HOOK_SILENT_MENU);
            int64_t dx, dy;
            kbm_v26_accum_drop_all(&a, &dx, &dy);
            kbm_clear_mouse_ring(&e);
        }
        kbm_mouse_i32_ex(&e, 0, 0, 10, 0, 0, t * 1000000ull, raw);
        if (raw) kbm_v26_accum_add(&a, t, 10000, 0);
    }
    assert(h.state == KBM_V26_FALLBACK);
    assert(e.ring_n > 0);                    /* fallback reports in ring */
    int64_t px, py;
    kbm_v26_accum_pending(&a, &px, &py, NULL);
    assert(px == 0 && py == 0);              /* nothing left to replay */
    assert(kbm_v26_accum_conserved(&a));
    puts("PASS v26 transition simulation (hitch conserved, menu fall clean)");
}

int main(void) {
    test_hysteresis();
    test_conservation_rates();
    test_stale_and_transition();
    test_atomic_pair_threads();
    test_stats_and_log();
    test_engine_ring_clean();
    test_transition_simulation();
    puts("PASS: v26 camera raw P0 (hysteresis, accumulator, stats, ring)");
    return 0;
}

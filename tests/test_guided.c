/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../src/kbm_test.h"

#define KBM_KIND_MOUSE 2
#define SEC 1000000000ull

static void key(KbmTestState *s, uint8_t code, uint64_t now) {
    uint8_t report[8] = {0, 0, code, 0, 0, 0, 0, 0};
    kbm_test_keyboard_report(s, report, sizeof(report), now);
}

static void no_key(KbmTestState *s, uint64_t now) {
    uint8_t report[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    kbm_test_keyboard_report(s, report, sizeof(report), now);
}

static void ready_state(KbmTestState *s, uint64_t t) {
    kbm_test_init(s);
    s->hub_ok = 1;
    s->receiver = 1;
    s->launch_auto_enabled = 1;
    s->physical_known = 1;
    s->physical_seen = 1;
    s->physical_on_count = 1;
    s->devices[0].active = 1;
    snprintf(s->devices[0].path, sizeof(s->devices[0].path), "/dev/ugen0.2");
    s->devices[0].vid = 0x1234; s->devices[0].pid = 0x0001;
    s->devices[0].keyboard_iface = 0; s->devices[0].keyboard_ep = 0x81;
    s->devices[0].mouse_iface = -1; s->devices[0].mouse_ep = -1;
    s->devices[1].active = 1;
    snprintf(s->devices[1].path, sizeof(s->devices[1].path), "/dev/ugen0.3");
    s->devices[1].vid = 0x1234; s->devices[1].pid = 0x0002;
    s->devices[1].keyboard_iface = -1; s->devices[1].keyboard_ep = -1;
    s->devices[1].mouse_iface = 0; s->devices[1].mouse_ep = 0x81;

    key(s, 0x1a, t); key(s, 0x04, t + 1); key(s, 0x16, t + 2);
    key(s, 0x07, t + 3); key(s, 0x29, t + 4);
    uint8_t move[4] = {0, 10, 10, 1}, lmb[4] = {1, 0, 0, 0}, rmb[4] = {2, 0, 0, 0};
    kbm_test_mouse_report(s, move, sizeof(move), t + 5);
    kbm_test_mouse_report(s, lmb, sizeof(lmb), t + 6);
    kbm_test_mouse_report(s, rmb, sizeof(rmb), t + 7);
    s->virtual_ok = 1;
    key(s, 0x28, t + 8);       /* Enter held from the keyboard test */
    no_key(s, t + 9);          /* release arms the confirmation edge */
    kbm_test_evaluate(s);
    assert(s->keyboard_ok && s->mouse_ok && s->prephysical_ok);
    assert(!strcmp(s->stage, "physical_off"));
    assert(s->enter_armed && !s->enter_confirm_pending);
}

static void confirm_ready(KbmTestState *s, uint64_t t) {
    s->physical_on_count = 0;
    key(s, 0x28, t);
    assert(kbm_test_take_enter_confirm(s));
    assert(!kbm_test_take_enter_confirm(s)); /* duplo Enter não duplica */
    assert(kbm_test_confirm_physical_off(s, t) == 1);
    assert(kbm_test_confirm_physical_off(s, t) == 0); /* idempotente */
    no_key(s, t + 1);
    kbm_test_evaluate(s);
    assert(s->launch_ok);
    assert(!strcmp(s->stage, "ready"));
}

int main(void) {
    uint64_t t = 1000000000ull;
    KbmTestState s;
    ready_state(&s, t);

    /* F8 regression: normal mode, no activation, silent mouse. */
    assert(kbm_test_f8_decision(0, 0, 0, 0) == KBM_F8_RETAKE);
    assert(kbm_test_f8_decision(0, 0, 1, 0) == KBM_F8_ACTIVATE);
    assert(kbm_test_f8_decision(0, 1, 0, 0) == KBM_F8_RETAKE);
    assert(kbm_test_f8_decision(1, 0, 0, 0) == KBM_F8_RETAKE);
    assert(kbm_test_f8_decision(0, 0, 0, 1) == KBM_F8_NOOP);

    /* Known physical DualSense still on: Enter/confirm/launch all blocked. */
    key(&s, 0x28, t + 100);
    assert(!s.enter_confirm_pending);
    assert(kbm_test_confirm_physical_off(&s, t + 100) == -1);
    uint32_t gen = 0; int param = 0;
    assert(kbm_test_launch_begin(&s, t + 100, 0, &gen, &param) == KBM_LAUNCH_ACTION_BLOCKED);
    assert(!strcmp(s.launch_block_code, "PHYSICAL_DUALSENSE_STILL_ON"));
    no_key(&s, t + 101);
    confirm_ready(&s, t + 200);
    assert(!s.framegen_enabled && !s.framegen_supported);

    /* Success: exactly one reservation, rc>0 only confirms after title. */
    assert(kbm_test_launch_begin(&s, t + 300, 0, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(param == KBM_LAUNCH_PARAM_NULL && s.launch_attempts == 1);
    assert(kbm_test_launch_begin(&s, t + 301, 1, &gen, &param) == KBM_LAUNCH_ACTION_ALREADY);
    assert(s.launch_attempts == 1);
    assert(kbm_test_select_title(&s, "PPSA01547", t + 302) == -1); /* não troca no meio */
    assert(kbm_test_launch_result(&s, gen, 0x4016, 1, t + 303) == 0);
    assert(!strcmp(s.launch_state, "confirming"));
    assert(kbm_test_launch_observe(&s, "", 0, t + 304, &gen, &param) == KBM_LAUNCH_ACTION_NONE);
    assert(kbm_test_launch_observe(&s, "PPSA38500", 0x4016, t + 305, &gen, &param) == KBM_LAUNCH_ACTION_CONFIRMED);
    assert(!strcmp(s.stage, "launched") && s.launch_confirmed_ns == t + 305);
    assert(kbm_test_launch_begin(&s, t + 306, 1, &gen, &param) == KBM_LAUNCH_ACTION_ALREADY);

    /* rc==0 is not declared success/failure: confirm by title, timeout falls back. */
    ready_state(&s, t + 1000); confirm_ready(&s, t + 1200);
    assert(kbm_test_launch_begin(&s, t + 1300, 0, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(kbm_test_launch_result(&s, gen, 0, 1, t + 1301) == 0);
    assert(kbm_test_launch_observe(&s, "", 0, t + 1301 + 44 * SEC, &gen, &param) == KBM_LAUNCH_ACTION_NONE);
    assert(kbm_test_launch_observe(&s, "", 0, t + 1301 + 46 * SEC, &gen, &param) == KBM_LAUNCH_ACTION_FALLBACK);
    assert(!strcmp(s.stage, "manual_fallback"));
    assert(kbm_test_launch_begin(&s, t + 1302 + 46 * SEC, 0, &gen, &param) == KBM_LAUNCH_ACTION_FALLBACK);
    /* Explicit retry starts a new generation; no-retry rc then falls back. */
    uint32_t old_gen = gen;
    assert(kbm_test_launch_begin(&s, t + 1303 + 46 * SEC, 1, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(gen != old_gen && s.launch_attempts == 1);
    assert(kbm_test_launch_result(&s, gen, (int32_t)0x816b000fu, 1, t + 1304 + 46 * SEC) == 0);
    assert(kbm_test_launch_observe(&s, "", 0, t + 1304 + 53 * SEC, &gen, &param) == KBM_LAUNCH_ACTION_FALLBACK);

    /* Generic negative rc: short confirmation, then one CTX32 alternative. */
    ready_state(&s, t + 2000); confirm_ready(&s, t + 2200);
    assert(kbm_test_launch_begin(&s, t + 2300, 0, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(kbm_test_launch_result(&s, gen, -123, 1, t + 2301) == 0);
    assert(kbm_test_launch_observe(&s, "", 0, t + 2301 + 5 * SEC, &gen, &param) == KBM_LAUNCH_ACTION_NONE);
    assert(kbm_test_launch_observe(&s, "", 0, t + 2301 + 6 * SEC, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(param == KBM_LAUNCH_PARAM_CTX32 && s.launch_attempts == 2);
    assert(kbm_test_launch_result(&s, gen, 0x4020, 1, t + 2302 + 6 * SEC) == 0);
    assert(kbm_test_launch_observe(&s, "PPSA38500", 0x4020, t + 2303 + 6 * SEC, &gen, &param) == KBM_LAUNCH_ACTION_CONFIRMED);

    /* Launch-slot busy: bounded same-form retry after 3 s. */
    ready_state(&s, t + 3000); confirm_ready(&s, t + 3200);
    assert(kbm_test_launch_begin(&s, t + 3300, 0, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(kbm_test_launch_result(&s, gen, (int32_t)0x80940033u, 1, t + 3301) == 0);
    assert(kbm_test_launch_observe(&s, "", 0, t + 3301 + 3 * SEC, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(param == KBM_LAUNCH_PARAM_NULL && s.launch_attempts == 2);

    /* Missing weak symbol: immediate manual fallback, virtual gates stay. */
    ready_state(&s, t + 4000); confirm_ready(&s, t + 4200);
    assert(kbm_test_launch_begin(&s, t + 4300, 0, &gen, &param) == KBM_LAUNCH_ACTION_CALL);
    assert(kbm_test_launch_result(&s, gen, 0, 0, t + 4301) == 0);
    assert(!strcmp(s.launch_state, "manual_fallback") && s.prephysical_ok && s.launch_ok);

    /* Gates incomplete / invalid title / other title / already running. */
    kbm_test_init(&s); s.hub_ok = 1; s.receiver = 1; s.launch_auto_enabled = 1;
    assert(kbm_test_launch_begin(&s, t + 5000, 0, &gen, &param) == KBM_LAUNCH_ACTION_BLOCKED);
    ready_state(&s, t + 6000); confirm_ready(&s, t + 6200);
    assert(kbm_test_select_title(&s, "bogus", t + 6300) == -1);
    snprintf(s.selected_title, sizeof(s.selected_title), "PPSA3850A");
    assert(kbm_test_launch_begin(&s, t + 6301, 0, &gen, &param) == KBM_LAUNCH_ACTION_BLOCKED);
    assert(!strcmp(s.launch_block_code, "TITLE_ID_INVALID"));
    ready_state(&s, t + 7000); confirm_ready(&s, t + 7200);
    snprintf(s.current_title, sizeof(s.current_title), "PPSA04289");
    assert(kbm_test_launch_begin(&s, t + 7300, 0, &gen, &param) == KBM_LAUNCH_ACTION_BLOCKED);
    assert(!strcmp(s.launch_block_code, "OTHER_TITLE_RUNNING"));
    snprintf(s.current_title, sizeof(s.current_title), "PPSA38500");
    assert(kbm_test_launch_begin(&s, t + 7301, 0, &gen, &param) == KBM_LAUNCH_ACTION_CONFIRMED);
    assert(!strcmp(s.launch_state, "already_running") && s.launch_attempts == 0);

    /* Stale input blocks; fresh keyboard+mouse unblocks for the watcher. */
    ready_state(&s, t + 8000); confirm_ready(&s, t + 8200);
    assert(kbm_test_launch_begin(&s, t + 8200 + 16 * 60 * SEC, 0, &gen, &param) == KBM_LAUNCH_ACTION_BLOCKED);
    assert(!strcmp(s.launch_block_code, "INPUT_STATE_STALE"));
    uint64_t fresh = t + 8200 + 16 * 60 * SEC + 1;
    key(&s, 0x1a, fresh); no_key(&s, fresh + 1);
    uint8_t move[4] = {0, 1, 1, 0};
    kbm_test_mouse_report(&s, move, sizeof(move), fresh + 2);
    /* v13: the 16-min-old physical-off declaration also expired, so fresh
     * input alone is not enough: re-confirm with Enter first. */
    assert(!s.physical_off_confirmed);
    key(&s, 0x28, fresh + 3); no_key(&s, fresh + 4);
    assert(kbm_test_confirm_physical_off(&s, fresh + 5) == 1);
    assert(kbm_test_launch_begin(&s, fresh + 6, 0, &gen, &param) == KBM_LAUNCH_ACTION_CALL);

    /* Reset invalidates an in-flight generation; stale result is ignored. */
    uint32_t stale_gen = gen;
    kbm_test_reset(&s);
    assert(kbm_test_launch_result(&s, stale_gen, 0x4016, 1, fresh + 4) == -1);
    assert(!strcmp(s.launch_state, "not_requested"));

    /* Recovery budget remains bounded. */
    ready_state(&s, t + 9000);
    assert(kbm_test_recovery_request(&s, t + 9000));
    assert(!kbm_test_recovery_request(&s, t + 9000 + SEC));
    assert(kbm_test_recovery_request(&s, t + 9000 + 2 * SEC));
    assert(!kbm_test_recovery_request(&s, t + 9000 + 6 * SEC));
    assert(kbm_test_recovery_request(&s, t + 9000 + 7 * SEC));
    assert(!kbm_test_recovery_request(&s, t + 9000 + 20 * SEC));
    assert(s.recovery_attempts == 3);

    assert(kbm_test_title_valid("PPSA38500"));
    assert(kbm_test_title_valid("PPSA01547"));
    assert(kbm_test_title_valid("PPSA29660"));
    assert(!kbm_test_title_valid("PPSA3850"));
    assert(!kbm_test_title_valid("CUSA38500"));
    assert(!kbm_test_title_valid("PPSA3850A"));

    KbmTestState rejected;
    kbm_test_init(&rejected);
    rejected.hub_ok = 1; rejected.receiver = 1;
    rejected.devices[0].active = 1;
    rejected.devices[0].keyboard_iface = -1; rejected.devices[0].keyboard_ep = -1;
    rejected.devices[0].mouse_iface = 0; rejected.devices[0].mouse_ep = 0x81;
    key(&rejected, 0x1a, t); key(&rejected, 0x04, t); key(&rejected, 0x16, t);
    key(&rejected, 0x07, t); key(&rejected, 0x28, t); key(&rejected, 0x29, t);
    kbm_test_rejected(&rejected, KBM_KIND_MOUSE, t + 1);
    assert(!strcmp(rejected.error_code, "MOUSE_REPORTS_REJECTED"));

    assert(kbm_test_token_equal("abc123", "abc123"));
    assert(!kbm_test_token_equal("abc123", "abc124"));
    assert(!kbm_test_token_equal("abc123", "abc1234"));
    assert(!kbm_test_token_equal("", ""));
    assert(!kbm_test_token_equal("abc123", NULL));


    /* v13 pre-check: another title running blocks BEFORE physical_off. */
    ready_state(&s, t + 9000);
    snprintf(s.current_title, sizeof(s.current_title), "PPSA00001");
    s.now_ns = t + 9100;
    kbm_test_evaluate(&s);
    assert(!strcmp(s.stage, "blocked"));
    assert(!strcmp(s.error_code, "OTHER_TITLE_RUNNING"));
    s.physical_on_count = 0;
    assert(kbm_test_confirm_physical_off(&s, t + 9200) == -1);
    assert(!s.physical_off_confirmed);
    s.current_title[0] = 0;
    s.now_ns = t + 9300;
    kbm_test_evaluate(&s);
    assert(!strcmp(s.stage, "physical_off"));

    /* v13 freshness: stale kb/mouse blocks before physical_off + confirm. */
    ready_state(&s, t + 10000);
    s.physical_on_count = 0;
    s.now_ns = t + 10000 + 16 * 60 * SEC;
    kbm_test_evaluate(&s);
    assert(!strcmp(s.stage, "blocked"));
    assert(!strcmp(s.error_code, "INPUT_STATE_STALE"));
    assert(kbm_test_confirm_physical_off(&s, s.now_ns) == -1);

    /* v13 expiry: physical-off declaration older than 10 min expires. */
    ready_state(&s, t + 20000);
    confirm_ready(&s, t + 20200);
    assert(s.physical_off_confirmed);
    s.now_ns = t + 20200 + 601 * SEC;
    /* keep input fresh so only expiry is under test */
    s.kb_last_ns = s.now_ns; s.mouse_last_ns = s.now_ns;
    kbm_test_evaluate(&s);
    assert(!s.physical_off_confirmed);
    assert(!strcmp(s.stage, "physical_off"));

    /* v17 continuous mouse vector: diagonal proportion preserved in the
     * 120 ms window, then decays to centre when the mouse stops. */
    {
        KbmTestState vs; kbm_test_init(&vs);
        uint64_t vt = 5000 * SEC;
        const uint8_t diag[4] = {0, 10, (uint8_t)(int8_t)-3, 0};
        kbm_test_mouse_report(&vs, diag, 4, vt);
        kbm_test_mouse_report(&vs, diag, 4, vt + 8000000ull);
        assert(vs.mouse_vec_x_milli == 20000 && vs.mouse_vec_y_milli == -6000);
        assert(vs.mouse_vec_seq == 2);
        const uint8_t btn[4] = {1, 0, 0, 0};
        kbm_test_mouse_report(&vs, btn, 4, vt + 16000000ull);
        assert(vs.mouse_vec_x_milli == 20000 && vs.mouse_vec_seq == 2);
        vs.now_ns = vt + 200000000ull; kbm_test_evaluate(&vs);
        assert(vs.mouse_vec_x_milli == 0 && vs.mouse_vec_y_milli == 0);
        /* Opposite reports cancel as vectors. */
        const uint8_t back[4] = {0, (uint8_t)(int8_t)-10, 3, 0};
        kbm_test_mouse_report(&vs, diag, 4, vt + 300000000ull);
        kbm_test_mouse_report(&vs, back, 4, vt + 308000000ull);
        assert(vs.mouse_vec_x_milli == 0 && vs.mouse_vec_y_milli == 0);
        kbm_test_reset(&vs);
        assert(vs.mouse_vec_x_milli == 0 && vs.mouse_vec_seq == 0);
    }

    puts("PASS: guided gates, Enter edge, automatic launch success/error/timeout/busy/fallback, stale/physical/title guards, F8 recovery, token");
    return 0;
}

/* Isolated reviewer repros. Compile against the read-only src/kbm_test.c.
 * These assert the *current* (vulnerable/stale) behaviour so a fix flips them.
 * cc -std=c11 -Wall -Wextra -fsanitize=address,undefined -o /tmp/t \
 *    test_repro_seguranca.c ../../../src/kbm_test.c && /tmp/t
 * (path adjusted by run_repros.sh) */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../../src/kbm_test.h"

static void key(KbmTestState *s, uint8_t code, uint64_t now) {
    uint8_t r[8] = {0,0,code,0,0,0,0,0};
    kbm_test_keyboard_report(s, r, sizeof(r), now);
}

int main(void) {
    /* R1: recovery budget is reset by ANY active mouse report, even one that
     * does not prove the mouse is healthy (single button byte). 3 attempts
     * consumed, then one report -> budget full again. */
    KbmTestState s; kbm_test_init(&s);
    uint64_t t = 1000000000ull;
    assert(kbm_test_recovery_request(&s, t));
    assert(kbm_test_recovery_request(&s, t + 2000000000ull));
    assert(kbm_test_recovery_request(&s, t + 7000000000ull));
    assert(!kbm_test_recovery_request(&s, t + 8000000000ull)); /* limit */
    uint8_t click[4] = {1,0,0,0};
    kbm_test_mouse_report(&s, click, sizeof(click), t + 8100000000ull);
    assert(s.recovery_attempts == 0);                 /* budget reset */
    assert(kbm_test_recovery_request(&s, t + 8200000000ull)); /* retake again */
    puts("R1 recovery-budget-reset-by-single-mouse-report: REPRODUCED");

    /* R2: reset (token action) also clears the recovery budget/window. */
    assert(kbm_test_recovery_request(&s, t + 10200000000ull));
    kbm_test_reset(&s);
    assert(s.recovery_attempts == 0 && s.recovery_window_start_ns == 0);
    puts("R2 recovery-budget-reset-by-test-reset: REPRODUCED");

    /* R3: keyboard/mouse gates are historical, never expire on disconnect.
     * Validate everything, then simulate unplug (no API to invalidate):
     * gates stay green indefinitely; only receiver/virtual are live. */
    KbmTestState g; kbm_test_init(&g);
    g.hub_ok = 1; g.receiver = 1; g.virtual_ok = 1;
    const uint8_t keys[] = {0x1a,0x04,0x16,0x07,0x28,0x29}; /* W A S D Enter Esc */
    for (int i = 0; i < 6; ++i) key(&g, keys[i], t + (uint64_t)i);
    uint8_t mv[4] = {0,10,10,0}, lmb[4] = {1,0,0,0}, rmb[4] = {2,0,0,0};
    kbm_test_mouse_report(&g, mv, 4, t + 10);
    kbm_test_mouse_report(&g, lmb, 4, t + 11);
    kbm_test_mouse_report(&g, rmb, 4, t + 12);
    assert(g.keyboard_ok && g.mouse_ok && g.prephysical_ok);
    key(&g, 0x28, t + 20); /* Enter held, never released */
    /* one hour later, devices gone: evaluate() has no freshness input */
    g.now_ns = t + 3600ull * 1000000000ull;
    kbm_test_evaluate(&g);
    assert(g.keyboard_ok && g.mouse_ok && g.prephysical_ok);
    /* ENTER still 'down' from the validation press (no key-up ever sent):
     * the web UI auto-confirm keys off keys_down, so a stale/held Enter
     * can confirm physical-off without a fresh press. */
    assert(kbm_test_key_down(&g, 0x28));
    puts("R3 stale-gates + stale-ENTER-down: REPRODUCED");

    /* R4: token compare itself is fine (length + content, no early exit
     * on mismatch position by construction); fail-open is in kbm_api.c
     * (api->test_token == NULL skips the check), not here. */
    assert(kbm_test_token_equal("abc", "abc"));
    assert(!kbm_test_token_equal("abc", "abd"));
    assert(!kbm_test_token_equal("", ""));
    assert(!kbm_test_token_equal(NULL, "x"));
    puts("R4 token-equal primitive: OK");
    puts("PASS repro_seguranca (current behaviour documented)");
    return 0;
}

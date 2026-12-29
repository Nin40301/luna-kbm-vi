/* SPDX-License-Identifier: GPL-3.0-or-later
 * In-memory guided-test state for the GTA VI keyboard/mouse app.
 * Nothing in this module writes keystrokes to disk or to a log.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include "kbm_luna.h"

#define KBM_TEST_MAX_DEVICES 4
#define KBM_TEST_RECOVERY_MAX 3

typedef struct {
    int active;
    char path[32];
    uint16_t vid;
    uint16_t pid;
    int keyboard_iface;
    int keyboard_ep;
    int mouse_iface;
    int mouse_ep;
    int candidate_count;
    int useful_count;
    int ignored_count;
    int inventory_flags;
    int best_keyboard_score;
    int best_mouse_score;
} KbmTestDevice;

typedef struct {
    char stage[24];
    char error_code[48];
    char message[224];
    char selected_title[12];
    char current_title[12];
    char launch_state[24];
    char launch_message[224];

    int hub_ok;
    int receiver;
    int virtual_ok;
    int physical_seen;
    int physical_off_confirmed;
    int launch_auto_enabled; /* build flag; default safe build keeps manual fallback */
    int framegen_enabled;    /* always 0: no framegen module is integrated */
    int framegen_supported;  /* always 0 until a title/version profile is proven */

    uint8_t keys_down[32];
    uint8_t keys_validated[32];
    uint8_t modifiers;

    uint32_t kb_accepted;
    uint32_t kb_rejected;
    uint32_t mouse_accepted;
    uint32_t mouse_rejected;
    uint64_t now_ns;
    uint64_t kb_last_ns;
    uint64_t mouse_last_ns;

    int mouse_buttons;
    int mouse_last_dx;
    int mouse_last_dy;
    int mouse_last_wheel;
    uint32_t mouse_total_abs_dx;
    uint32_t mouse_total_abs_dy;
    int mouse_move_x;
    int mouse_move_y;
    int mouse_lmb;
    int mouse_rmb;
    int mouse_wheel_validated;

    KbmLunaHealth kb_health;
    KbmLunaHealth mouse_health;
    uint64_t keys_down_since_ns;
    uint64_t mouse_buttons_since_ns;
    int stuck_warning;
    int stuck_releases;

    int recovery_attempts;
    int recovery_max;
    int recovery_cooldown_s;
    char recovery_state[24];
    uint64_t recovery_last_ns;
    uint64_t recovery_window_start_ns;

    KbmTestDevice devices[KBM_TEST_MAX_DEVICES];

    int keyboard_ok;
    int mouse_ok;
    int prephysical_ok;
    int launch_ok;
} KbmTestState;

typedef enum {
    KBM_F8_NOOP = 0,
    KBM_F8_ACTIVATE = 1,
    KBM_F8_RETAKE = 2,
    KBM_F8_COOLDOWN = 3
} KbmF8Action;

void kbm_test_init(KbmTestState *s);
void kbm_test_reset(KbmTestState *s);
void kbm_test_keyboard_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns);
void kbm_test_mouse_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns);
void kbm_test_rejected(KbmTestState *s, int kind, uint64_t now_ns);
int kbm_test_key_down(const KbmTestState *s, uint8_t code);
int kbm_test_key_validated(const KbmTestState *s, uint8_t code);
int kbm_test_title_valid(const char *title_id);
void kbm_test_evaluate(KbmTestState *s);

/* Recovery is deliberately bounded: at most KBM_TEST_RECOVERY_MAX retakes in
 * a five-minute window, with 2 s / 5 s / 10 s spacing. Returns 1 and records
 * the attempt when allowed; returns 0 and sets cooldown seconds otherwise. */
int kbm_test_recovery_request(KbmTestState *s, uint64_t now_ns);
void kbm_test_recovery_success(KbmTestState *s);

/* Pure decision used by the bridge and host tests. The important regression
 * case is normal mode + no activation yet + no mouse activity: F8 must retake,
 * never silently do nothing. */
KbmF8Action kbm_test_f8_decision(int diag_only, int activation_requested,
                                 int mouse_activity, int retake_pending);

/* Length-checked token comparison without early exit on the first mismatch. */
int kbm_test_token_equal(const char *expected, const char *given);

/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_test.h"

/* Same values as kbm_usbfs.h, without pulling PS5 USB headers into host tests. */
#define KBM_KIND_KEYBOARD 1
#define KBM_KIND_MOUSE    2

#include <stdio.h>
#include <string.h>

#define KBM_TEST_ENTER 0x28
#define KBM_TEST_ESC   0x29
#define KBM_TEST_W     0x1a
#define KBM_TEST_A     0x04
#define KBM_TEST_S     0x16
#define KBM_TEST_D     0x07

static void set_bit(uint8_t bits[32], uint8_t code, int on) {
    if (on) bits[code >> 3] |= (uint8_t)(1u << (code & 7));
    else bits[code >> 3] &= (uint8_t)~(1u << (code & 7));
}

static int get_bit(const uint8_t bits[32], uint8_t code) {
    return (bits[code >> 3] >> (code & 7)) & 1u;
}

void kbm_test_init(KbmTestState *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    snprintf(s->selected_title, sizeof(s->selected_title), "PPSA38500");
    snprintf(s->launch_state, sizeof(s->launch_state), "not_requested");
    snprintf(s->recovery_state, sizeof(s->recovery_state), "idle");
    s->recovery_max = KBM_TEST_RECOVERY_MAX;
    kbm_test_evaluate(s);
}

void kbm_test_reset(KbmTestState *s) {
    if (!s) return;
    char title[12];
    snprintf(title, sizeof(title), "%s", s->selected_title[0] ? s->selected_title : "PPSA38500");
    KbmTestDevice devices[KBM_TEST_MAX_DEVICES];
    memcpy(devices, s->devices, sizeof(devices));
    int hub = s->hub_ok, receiver = s->receiver, virt = s->virtual_ok, physical_seen = s->physical_seen;
    int stuck_releases = s->stuck_releases;
    char current[12];
    snprintf(current, sizeof(current), "%s", s->current_title);
    kbm_test_init(s);
    snprintf(s->selected_title, sizeof(s->selected_title), "%s", title);
    snprintf(s->current_title, sizeof(s->current_title), "%s", current);
    memcpy(s->devices, devices, sizeof(devices));
    s->hub_ok = hub;
    s->receiver = receiver;
    s->virtual_ok = virt;
    s->physical_seen = physical_seen;
    s->stuck_releases = stuck_releases;
    kbm_test_evaluate(s);
}

void kbm_test_keyboard_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns) {
    if (!s || !buf || len < 8) return;
    s->kb_accepted++;
    s->kb_last_ns = now_ns;
    kbm_luna_health_report(&s->kb_health, now_ns);
    s->modifiers = buf[0];
    memset(s->keys_down, 0, sizeof(s->keys_down));
    for (int i = 0; i < 8; ++i) {
        if (buf[0] & (1u << i)) {
            uint8_t code = (uint8_t)(0xe0 + i);
            set_bit(s->keys_down, code, 1);
            set_bit(s->keys_validated, code, 1);
        }
    }
    for (uint32_t i = 2; i < len && i < 8; ++i) {
        if (!buf[i] || buf[i] == 0x01) continue; /* 0x01 = rollover/error phantom */
        set_bit(s->keys_down, buf[i], 1);
        set_bit(s->keys_validated, buf[i], 1);
    }
    {
        int any_down = 0;
        for (int i = 0; i < 32; ++i) any_down |= s->keys_down[i] != 0;
        if (any_down && !s->keys_down_since_ns) s->keys_down_since_ns = now_ns;
        if (!any_down) s->keys_down_since_ns = 0;
    }
    kbm_test_evaluate(s);
}

void kbm_test_mouse_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns) {
    if (!s || !buf || len < 3) return;
    s->mouse_accepted++;
    s->mouse_last_ns = now_ns;
    kbm_luna_health_report(&s->mouse_health, now_ns);
    s->mouse_buttons = buf[0] & 0x1f;
    s->mouse_last_dx = (int8_t)buf[1];
    s->mouse_last_dy = (int8_t)buf[2];
    s->mouse_last_wheel = len > 3 ? (int8_t)buf[3] : 0;
    s->mouse_total_abs_dx += (uint32_t)(s->mouse_last_dx < 0 ? -s->mouse_last_dx : s->mouse_last_dx);
    s->mouse_total_abs_dy += (uint32_t)(s->mouse_last_dy < 0 ? -s->mouse_last_dy : s->mouse_last_dy);
    if (s->mouse_total_abs_dx >= 8) s->mouse_move_x = 1;
    if (s->mouse_total_abs_dy >= 8) s->mouse_move_y = 1;
    if (buf[0] & 0x01) s->mouse_lmb = 1;
    if (buf[0] & 0x02) s->mouse_rmb = 1;
    if (s->mouse_last_wheel) s->mouse_wheel_validated = 1;
    if (s->mouse_buttons && !s->mouse_buttons_since_ns) s->mouse_buttons_since_ns = now_ns;
    if (!s->mouse_buttons) s->mouse_buttons_since_ns = 0;
    if (buf[0] || buf[1] || buf[2]) kbm_test_recovery_success(s);
    kbm_test_evaluate(s);
}

void kbm_test_rejected(KbmTestState *s, int kind, uint64_t now_ns) {
    if (!s) return;
    if (kind == KBM_KIND_KEYBOARD) {
        s->kb_rejected++;
        if (!s->kb_last_ns) s->kb_last_ns = now_ns;
    } else if (kind == KBM_KIND_MOUSE) {
        s->mouse_rejected++;
        if (!s->mouse_last_ns) s->mouse_last_ns = now_ns;
    }
    kbm_test_evaluate(s);
}

int kbm_test_key_down(const KbmTestState *s, uint8_t code) {
    return s ? get_bit(s->keys_down, code) : 0;
}

int kbm_test_key_validated(const KbmTestState *s, uint8_t code) {
    return s ? get_bit(s->keys_validated, code) : 0;
}

int kbm_test_title_valid(const char *title_id) {
    if (!title_id || strlen(title_id) != 9) return 0;
    if (memcmp(title_id, "PPSA", 4) != 0) return 0;
    for (int i = 4; i < 9; ++i) if (title_id[i] < '0' || title_id[i] > '9') return 0;
    return 1;
}

static int has_mouse_interface(const KbmTestState *s) {
    for (int i = 0; i < KBM_TEST_MAX_DEVICES; ++i)
        if (s->devices[i].active && s->devices[i].mouse_ep >= 0) return 1;
    return 0;
}

static int has_keyboard_interface(const KbmTestState *s) {
    for (int i = 0; i < KBM_TEST_MAX_DEVICES; ++i)
        if (s->devices[i].active && s->devices[i].keyboard_ep >= 0) return 1;
    return 0;
}

void kbm_test_evaluate(KbmTestState *s) {
    if (!s) return;
    s->keyboard_ok = kbm_test_key_validated(s, KBM_TEST_W) &&
                     kbm_test_key_validated(s, KBM_TEST_A) &&
                     kbm_test_key_validated(s, KBM_TEST_S) &&
                     kbm_test_key_validated(s, KBM_TEST_D) &&
                     kbm_test_key_validated(s, KBM_TEST_ENTER) &&
                     kbm_test_key_validated(s, KBM_TEST_ESC);
    s->mouse_ok = s->mouse_move_x && s->mouse_move_y && s->mouse_lmb && s->mouse_rmb;
    s->prephysical_ok = s->hub_ok && s->receiver && s->keyboard_ok && s->mouse_ok && s->virtual_ok;
    s->launch_ok = s->prephysical_ok && s->physical_off_confirmed && kbm_test_title_valid(s->selected_title);
    s->framegen_enabled = 0;
    s->framegen_supported = 0;
    {
        uint64_t now = s->now_ns;
        KbmLunaStuckAction kb = kbm_luna_stuck_decision(
            s->keys_down_since_ns != 0, s->keys_down_since_ns, s->kb_last_ns, now);
        KbmLunaStuckAction ms = kbm_luna_stuck_decision(
            s->mouse_buttons_since_ns != 0, s->mouse_buttons_since_ns, s->mouse_last_ns, now);
        s->stuck_warning = kb != KBM_LUNA_STUCK_NONE || ms != KBM_LUNA_STUCK_NONE;
    }
    if (!s->recovery_max) s->recovery_max = KBM_TEST_RECOVERY_MAX;

    if (!s->hub_ok) {
        snprintf(s->stage, sizeof(s->stage), "hub");
        snprintf(s->error_code, sizeof(s->error_code), "HUB_NOT_READY");
        snprintf(s->message, sizeof(s->message), "Iniciando o Control Hub. Deixe o DualSense físico ligado.");
    } else if (!s->receiver) {
        snprintf(s->stage, sizeof(s->stage), "connect");
        snprintf(s->error_code, sizeof(s->error_code), "USB_RECEIVER_NOT_CAPTURED");
        snprintf(s->message, sizeof(s->message),
                 "Procurando teclado e mouse USB. Deixe o DualSense físico ligado por enquanto.");
    } else if (!s->keyboard_ok) {
        snprintf(s->stage, sizeof(s->stage), "keyboard");
        if (!has_keyboard_interface(s) && s->kb_accepted == 0) {
            snprintf(s->error_code, sizeof(s->error_code), "NO_KEYBOARD_INTERFACE");
            snprintf(s->message, sizeof(s->message),
                     "Nenhuma interface USB de teclado foi capturada. Confira o cabo USB do teclado.");
        } else if (s->kb_rejected > 0 && s->kb_accepted == 0) {
            snprintf(s->error_code, sizeof(s->error_code), "KEYBOARD_REPORTS_REJECTED");
            snprintf(s->message, sizeof(s->message),
                     "O teclado USB manda reports, mas eles estão sendo rejeitados. Aperte F8 para recuperar.");
        } else {
            snprintf(s->error_code, sizeof(s->error_code), "KEYBOARD_TEST_PENDING");
            snprintf(s->message, sizeof(s->message), "Aperte as teclas pedidas: W, A, S, D, Enter e Esc.");
        }
    } else if (!s->mouse_ok) {
        snprintf(s->stage, sizeof(s->stage), "mouse");
        if (!has_mouse_interface(s) && s->mouse_accepted == 0 && s->mouse_rejected == 0) {
            snprintf(s->error_code, sizeof(s->error_code), "NO_MOUSE_INTERFACE");
            snprintf(s->message, sizeof(s->message),
                     "Teclado OK. Nenhuma interface USB de mouse foi capturada; confira o cabo USB do mouse.");
        } else if (s->mouse_rejected > 0 && s->mouse_accepted == 0) {
            snprintf(s->error_code, sizeof(s->error_code), "MOUSE_REPORTS_REJECTED");
            snprintf(s->message, sizeof(s->message),
                     "Teclado OK. O mouse USB manda reports, mas eles estão sendo rejeitados. Aperte F8 para recuperar.");
        } else if (s->mouse_accepted == 0) {
            snprintf(s->error_code, sizeof(s->error_code), "MOUSE_SILENT_ENDPOINT");
            snprintf(s->message, sizeof(s->message),
                     "Teclado OK. A interface USB do mouse foi encontrada, mas não mandou nenhum report. Mexa/clique o mouse ou aperte F8.");
        } else if (!s->mouse_move_x || !s->mouse_move_y) {
            snprintf(s->error_code, sizeof(s->error_code), "MOUSE_MOVEMENT_PENDING");
            snprintf(s->message, sizeof(s->message), "Mexa o mouse para os lados e para cima/baixo.");
        } else {
            snprintf(s->error_code, sizeof(s->error_code), "MOUSE_CLICKS_PENDING");
            snprintf(s->message, sizeof(s->message), "Clique com o botão esquerdo e depois com o direito.");
        }
    } else if (!s->virtual_ok) {
        snprintf(s->stage, sizeof(s->stage), "virtual");
        snprintf(s->error_code, sizeof(s->error_code), "VIRTUAL_PAD_NOT_ACTIVE");
        snprintf(s->message, sizeof(s->message),
                 "Teclado e mouse OK. Ativando e provando o DualSense virtual; não desligue o físico ainda.");
    } else if (!s->physical_off_confirmed) {
        snprintf(s->stage, sizeof(s->stage), "physical_off");
        snprintf(s->error_code, sizeof(s->error_code), "PHYSICAL_DUALSENSE_CONFIRMATION_PENDING");
        snprintf(s->message, sizeof(s->message),
                 "Tudo provado. Agora desligue o DualSense físico e aperte Enter no teclado para confirmar.");
    } else if (!strcmp(s->launch_state, "launched")) {
        snprintf(s->stage, sizeof(s->stage), "launched");
        snprintf(s->error_code, sizeof(s->error_code), "OK");
        snprintf(s->message, sizeof(s->message), "GTA solicitado. Se ele não abrir, use o fallback manual mostrado na tela.");
    } else {
        snprintf(s->stage, sizeof(s->stage), "ready");
        snprintf(s->error_code, sizeof(s->error_code), "OK");
        snprintf(s->message, sizeof(s->message), "Pronto para abrir o GTA. Frame generation desligado nesta versão.");
    }
}

int kbm_test_recovery_request(KbmTestState *s, uint64_t now_ns) {
    if (!s) return 0;
    const uint64_t window_ns = 300ull * 1000000000ull;
    static const int spacing_s[KBM_TEST_RECOVERY_MAX] = {0, 2, 5};
    if (!s->recovery_window_start_ns || now_ns - s->recovery_window_start_ns >= window_ns) {
        s->recovery_window_start_ns = now_ns;
        s->recovery_attempts = 0;
        s->recovery_last_ns = 0;
    }
    if (s->recovery_attempts >= KBM_TEST_RECOVERY_MAX) {
        uint64_t until = s->recovery_window_start_ns + window_ns;
        s->recovery_cooldown_s = until > now_ns ? (int)((until - now_ns + 999999999ull) / 1000000000ull) : 0;
        snprintf(s->recovery_state, sizeof(s->recovery_state), "limit");
        return 0;
    }
    int wait_s = spacing_s[s->recovery_attempts];
    if (s->recovery_last_ns && wait_s > 0) {
        uint64_t until = s->recovery_last_ns + (uint64_t)wait_s * 1000000000ull;
        if (now_ns < until) {
            s->recovery_cooldown_s = (int)((until - now_ns + 999999999ull) / 1000000000ull);
            snprintf(s->recovery_state, sizeof(s->recovery_state), "cooldown");
            return 0;
        }
    }
    s->recovery_attempts++;
    s->recovery_last_ns = now_ns;
    s->recovery_cooldown_s = 0;
    snprintf(s->recovery_state, sizeof(s->recovery_state), "retaking");
    return 1;
}

void kbm_test_recovery_success(KbmTestState *s) {
    if (!s) return;
    s->recovery_attempts = 0;
    s->recovery_last_ns = 0;
    s->recovery_window_start_ns = 0;
    s->recovery_cooldown_s = 0;
    snprintf(s->recovery_state, sizeof(s->recovery_state), "idle");
}

KbmF8Action kbm_test_f8_decision(int diag_only, int activation_requested,
                                 int mouse_activity, int retake_pending) {
    if (retake_pending) return KBM_F8_NOOP;
    if (!diag_only && !activation_requested && mouse_activity) return KBM_F8_ACTIVATE;
    return KBM_F8_RETAKE;
}

int kbm_test_token_equal(const char *expected, const char *given) {
    if (!expected || !*expected || !given) return 0;
    size_t el = strlen(expected), gl = strlen(given);
    unsigned diff = (unsigned)(el ^ gl);
    size_t n = el > gl ? el : gl;
    for (size_t i = 0; i < n; ++i) {
        unsigned char a = i < el ? (unsigned char)expected[i] : 0;
        unsigned char b = i < gl ? (unsigned char)given[i] : 0;
        diff |= (unsigned)(a ^ b);
    }
    return diff == 0;
}

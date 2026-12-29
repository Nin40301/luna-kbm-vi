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

#define KBM_NS_PER_SEC 1000000000ull
#define KBM_INPUT_FRESH_NS (15ull * 60ull * KBM_NS_PER_SEC)
#define KBM_LAUNCH_CONFIRM_NS (45ull * KBM_NS_PER_SEC)
#define KBM_LAUNCH_SHORT_CONFIRM_NS (6ull * KBM_NS_PER_SEC)
#define KBM_LAUNCH_BUSY_RETRY_NS (3ull * KBM_NS_PER_SEC)
#define KBM_LAUNCH_ALT_RETRY_NS (6ull * KBM_NS_PER_SEC)

/* Launch-slot busy reported by a PS5 forwarder launcher; retry is bounded and
 * only happens after re-checking that the selected title did not come up. */
#define KBM_LAUNCH_RC_SLOT_BUSY ((int32_t)0x80940033u)

static void set_bit(uint8_t bits[32], uint8_t code, int on) {
    if (on) bits[code >> 3] |= (uint8_t)(1u << (code & 7));
    else bits[code >> 3] &= (uint8_t)~(1u << (code & 7));
}

static int get_bit(const uint8_t bits[32], uint8_t code) {
    return (bits[code >> 3] >> (code & 7)) & 1u;
}

static int state_is(const KbmTestState *s, const char *state) {
    return s && !strcmp(s->launch_state, state);
}

int kbm_test_launch_in_progress(const KbmTestState *s) {
    return state_is(s, "launching") || state_is(s, "confirming");
}

static int launch_done(const KbmTestState *s) {
    return state_is(s, "launched") || state_is(s, "already_running");
}

static void clear_launch_attempt(KbmTestState *s) {
    s->launch_attempts = 0;
    s->launch_param_mode = KBM_LAUNCH_PARAM_NONE;
    s->launch_next_param_mode = KBM_LAUNCH_PARAM_NONE;
    s->launch_rc = 0;
    s->launch_rc_valid = 0;
    s->launch_app_id = 0;
    s->launch_requested_ns = 0;
    s->launch_deadline_ns = 0;
    s->launch_next_attempt_ns = 0;
    s->launch_confirmed_ns = 0;
    s->launch_block_code[0] = 0;
    s->launch_message[0] = 0;
}

void kbm_test_init(KbmTestState *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    snprintf(s->selected_title, sizeof(s->selected_title), "PPSA38500");
    snprintf(s->launch_state, sizeof(s->launch_state), "not_requested");
    snprintf(s->recovery_state, sizeof(s->recovery_state), "idle");
    s->recovery_max = KBM_TEST_RECOVERY_MAX;
    s->launch_generation = 1;
    kbm_test_evaluate(s);
}

void kbm_test_reset(KbmTestState *s) {
    if (!s) return;
    char title[12], current[12];
    snprintf(title, sizeof(title), "%s", s->selected_title[0] ? s->selected_title : "PPSA38500");
    snprintf(current, sizeof(current), "%s", s->current_title);
    KbmTestDevice devices[KBM_TEST_MAX_DEVICES];
    memcpy(devices, s->devices, sizeof(devices));
    int hub = s->hub_ok, receiver = s->receiver, virt = s->virtual_ok, paused = s->paused;
    int physical_seen = s->physical_seen, physical_known = s->physical_known;
    int physical_on = s->physical_on_count, auto_enabled = s->launch_auto_enabled;
    int stuck_releases = s->stuck_releases;
    uint32_t generation = s->launch_generation + 1;
    if (!generation) generation = 1;
    kbm_test_init(s);
    snprintf(s->selected_title, sizeof(s->selected_title), "%s", title);
    snprintf(s->current_title, sizeof(s->current_title), "%s", current);
    memcpy(s->devices, devices, sizeof(devices));
    s->hub_ok = hub;
    s->receiver = receiver;
    s->virtual_ok = virt;
    s->paused = paused;
    s->physical_seen = physical_seen;
    s->physical_known = physical_known;
    s->physical_on_count = physical_on;
    s->launch_auto_enabled = auto_enabled;
    s->launch_generation = generation;
    s->stuck_releases = stuck_releases;
    kbm_test_evaluate(s);
}

void kbm_test_keyboard_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns) {
    if (!s || !buf || len < 8) return;
    int enter_was_down = get_bit(s->keys_down, KBM_TEST_ENTER);
    int enter_was_armed = s->enter_armed;
    s->now_ns = now_ns;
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
    /* Enter only confirms on a fresh rising edge after it was released in the
     * physical_off stage.  Holding Enter from the keyboard test can never
     * confirm by itself. */
    if (!enter_was_down && get_bit(s->keys_down, KBM_TEST_ENTER) && enter_was_armed &&
        !strcmp(s->stage, "physical_off") &&
        !(s->physical_known && s->physical_on_count > 0)) {
        s->enter_confirm_pending = 1;
        s->enter_armed = 0;
    }
}

static int32_t vec_sat_add(int32_t a, int32_t b) {
    int64_t v = (int64_t)a + b;
    return v > 1000000 ? 1000000 : v < -1000000 ? -1000000 : (int32_t)v;
}
static void mouse_vec_recompute(KbmTestState *s) {
    int64_t x = 0, y = 0;
    uint64_t cur = s->now_ns / 10000000ull; /* 10 ms epoch */
    for (int i = 0; i < KBM_TEST_MOUSE_VEC_BUCKETS; ++i) {
        uint64_t ep = s->mouse_vec_bucket_epoch[i];
        if (!ep && !s->mouse_vec_bucket_x[i] && !s->mouse_vec_bucket_y[i]) continue;
        /* Keep the current bucket plus the previous 11 (120 ms window).
         * A timestamp moving backwards (host tests) keeps buckets rather
         * than computing a negative age. */
        if (ep <= cur && cur - ep >= KBM_TEST_MOUSE_VEC_BUCKETS) {
            s->mouse_vec_bucket_x[i] = s->mouse_vec_bucket_y[i] = 0;
            s->mouse_vec_bucket_epoch[i] = 0;
            continue;
        }
        x += s->mouse_vec_bucket_x[i];
        y += s->mouse_vec_bucket_y[i];
    }
    s->mouse_vec_x_milli = (int32_t)(x * 1000);
    s->mouse_vec_y_milli = (int32_t)(y * 1000);
}

void kbm_test_mouse_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns) {
    if (!s || !buf || len < 3) return;
    s->now_ns = now_ns;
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
    if (s->mouse_last_dx || s->mouse_last_dy) {
        uint64_t ep = now_ns / 10000000ull;
        unsigned slot = (unsigned)(ep % KBM_TEST_MOUSE_VEC_BUCKETS);
        if (s->mouse_vec_bucket_epoch[slot] != ep) {
            s->mouse_vec_bucket_epoch[slot] = ep;
            s->mouse_vec_bucket_x[slot] = s->mouse_vec_bucket_y[slot] = 0;
        }
        s->mouse_vec_bucket_x[slot] = vec_sat_add(s->mouse_vec_bucket_x[slot], s->mouse_last_dx);
        s->mouse_vec_bucket_y[slot] = vec_sat_add(s->mouse_vec_bucket_y[slot], s->mouse_last_dy);
        ++s->mouse_vec_seq;
    }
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
    s->now_ns = now_ns;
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

static int any_device_listed(const KbmTestState *s) {
    for (int i = 0; i < KBM_TEST_MAX_DEVICES; ++i)
        if (s->devices[i].active) return 1;
    return 0;
}

static int fresh_at(uint64_t now_ns, uint64_t last_ns) {
    if (!now_ns) return 1;          /* host states without a clock yet */
    if (!last_ns || last_ns > now_ns) return 0;
    return now_ns - last_ns <= KBM_INPUT_FRESH_NS;
}

static const char *launch_block_reason(const KbmTestState *s,
                                       char *code, size_t code_n,
                                       char *message, size_t message_n) {
    const char *c = NULL;
    const char *m = NULL;
    if (!s->prephysical_ok) {
        c = "LAUNCH_GATES_INCOMPLETE";
        m = "Ainda não: prove teclado, mouse e DualSense virtual antes de abrir o GTA.";
    } else if (!kbm_test_title_valid(s->selected_title)) {
        c = "TITLE_ID_INVALID";
        m = "Title ID inválido. Escolha PPSA38500, PPSA01547, PPSA29660 ou um PPSA com 5 números.";
    } else if (s->current_title[0] && strcmp(s->current_title, s->selected_title)) {
        c = "OTHER_TITLE_RUNNING";
        m = "Outro jogo/app está aberto. Feche ele antes; a LUNA não fecha outro jogo sozinha.";
    } else if (!s->input_fresh_ok) {
        c = "INPUT_STATE_STALE";
        m = "Teclado ou mouse ficou sem sinal por muito tempo. Mexa o mouse, aperte uma tecla e tente de novo.";
    } else if (s->physical_known && s->physical_on_count > 0) {
        c = "PHYSICAL_DUALSENSE_STILL_ON";
        m = "O DualSense físico ainda está ligado. Desligue ele (segure o botão PS por ~10 s até a luz apagar) e aperte Enter no teclado.";
    } else if (!s->physical_off_confirmed) {
        c = "PHYSICAL_DUALSENSE_CONFIRMATION_PENDING";
        m = "Desligue o DualSense físico (segure o botão PS por ~10 s até a luz apagar) e aperte Enter no teclado para abrir o GTA automaticamente.";
    } else if (!s->launch_auto_enabled) {
        c = "LAUNCH_AUTO_DISABLED";
        m = "Esta build está em modo manual. Abra o GTA pelo menu com teclado/mouse; o virtual continua ativo.";
    }
    if (c) {
        if (code && code_n) snprintf(code, code_n, "%s", c);
        if (message && message_n) snprintf(message, message_n, "%s", m);
        return c;
    }
    if (code && code_n) code[0] = 0;
    if (message && message_n) message[0] = 0;
    return NULL;
}

void kbm_test_evaluate(KbmTestState *s) {
    if (!s) return;
    mouse_vec_recompute(s);
    if (!s->launch_state[0]) snprintf(s->launch_state, sizeof(s->launch_state), "not_requested");
    if (!s->launch_generation) s->launch_generation = 1;
    s->keyboard_ok = kbm_test_key_validated(s, KBM_TEST_W) &&
                     kbm_test_key_validated(s, KBM_TEST_A) &&
                     kbm_test_key_validated(s, KBM_TEST_S) &&
                     kbm_test_key_validated(s, KBM_TEST_D) &&
                     kbm_test_key_validated(s, KBM_TEST_ENTER) &&
                     kbm_test_key_validated(s, KBM_TEST_ESC);
    s->mouse_ok = s->mouse_move_x && s->mouse_move_y && s->mouse_lmb && s->mouse_rmb;
    s->prephysical_ok = s->hub_ok && s->receiver && s->keyboard_ok && s->mouse_ok && s->virtual_ok;
    s->keyboard_fresh = fresh_at(s->now_ns, s->kb_last_ns);
    s->mouse_fresh = fresh_at(s->now_ns, s->mouse_last_ns);
    s->input_fresh_ok = s->keyboard_fresh && s->mouse_fresh;
    if (any_device_listed(s))
        s->input_fresh_ok = s->input_fresh_ok && has_keyboard_interface(s) && has_mouse_interface(s);

    /* A known physical controller coming back invalidates the old declaration
     * before launch.  After the GTA is confirmed open we only warn through the
     * physical fields; we do not pretend the game was un-launched. */
    if (s->physical_known && s->physical_on_count > 0 && !launch_done(s)) {
        s->physical_off_confirmed = 0;
        s->physical_off_confirmed_ns = 0;
    }
    /* v13: a physical-off declaration expires after 10 min without launch,
     * so a stale "already off" never authorizes a much later auto-launch. */
    if (s->physical_off_confirmed && s->physical_off_confirmed_ns && s->now_ns &&
        s->now_ns > s->physical_off_confirmed_ns &&
        s->now_ns - s->physical_off_confirmed_ns > 600ull * KBM_NS_PER_SEC &&
        !launch_done(s) && !kbm_test_launch_in_progress(s)) {
        s->physical_off_confirmed = 0;
        s->physical_off_confirmed_ns = 0;
    }

    char block_code[48], block_message[224];
    const char *blocked = launch_block_reason(s, block_code, sizeof(block_code),
                                              block_message, sizeof(block_message));
    s->launch_ok = !blocked && !kbm_test_launch_in_progress(s) && !launch_done(s);
    if (!kbm_test_launch_in_progress(s) && !launch_done(s) &&
        !state_is(s, "manual_fallback") && !state_is(s, "launch_failed")) {
        snprintf(s->launch_block_code, sizeof(s->launch_block_code), "%s", blocked ? block_code : "");
    }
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
        snprintf(s->message, sizeof(s->message), "Iniciando a LUNA. Deixe o DualSense físico ligado.");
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
        snprintf(s->message, sizeof(s->message), "%s",
                 s->paused
                     ? "Teclado e mouse OK, mas o DualSense virtual está pausado. Aperte F6 para voltar; não desligue o físico ainda."
                     : "Teclado e mouse OK. Ativando e provando o DualSense virtual; não desligue o físico ainda.");
    } else if (!launch_done(s) && !s->physical_off_confirmed &&
               (!kbm_test_title_valid(s->selected_title) ||
                (s->current_title[0] && strcmp(s->current_title, s->selected_title)) ||
                !s->input_fresh_ok)) {
        /* v13 pre-check: surface launch blockers BEFORE telling the user to
         * turn the physical DualSense off (that used to strand them). */
        snprintf(s->stage, sizeof(s->stage), "blocked");
        snprintf(s->error_code, sizeof(s->error_code), "%s", block_code);
        snprintf(s->message, sizeof(s->message),
                 "Não desligue o DualSense físico ainda. %.170s", block_message);
    } else if (s->physical_known && s->physical_on_count > 0 && !launch_done(s)) {
        snprintf(s->stage, sizeof(s->stage), "physical_off");
        snprintf(s->error_code, sizeof(s->error_code), "PHYSICAL_DUALSENSE_STILL_ON");
        snprintf(s->message, sizeof(s->message),
                 "Tudo provado, mas o DualSense físico ainda está ligado. Segure o botão PS dele por ~10 s até a luz apagar e aperte Enter no teclado.");
    } else if (!s->physical_off_confirmed && !launch_done(s)) {
        snprintf(s->stage, sizeof(s->stage), "physical_off");
        snprintf(s->error_code, sizeof(s->error_code), "PHYSICAL_DUALSENSE_CONFIRMATION_PENDING");
        snprintf(s->message, sizeof(s->message),
                 "Tudo provado. Agora segure o botão PS do DualSense físico por ~10 s até a luz apagar e aperte Enter no teclado: a LUNA abre o GTA sozinha.");
    } else if (state_is(s, "launching")) {
        snprintf(s->stage, sizeof(s->stage), "launching");
        snprintf(s->error_code, sizeof(s->error_code), "LAUNCHING");
        snprintf(s->message, sizeof(s->message), "%s",
                 s->launch_message[0] ? s->launch_message : "Abrindo o GTA VI automaticamente…");
    } else if (state_is(s, "confirming")) {
        snprintf(s->stage, sizeof(s->stage), "confirming");
        snprintf(s->error_code, sizeof(s->error_code), "LAUNCH_CONFIRMING");
        snprintf(s->message, sizeof(s->message), "%s",
                 s->launch_message[0] ? s->launch_message : "GTA solicitado. Confirmando se ele abriu…");
    } else if (launch_done(s)) {
        snprintf(s->stage, sizeof(s->stage), "launched");
        snprintf(s->error_code, sizeof(s->error_code), "OK");
        snprintf(s->message, sizeof(s->message), "%s",
                 s->launch_message[0] ? s->launch_message : "GTA VI aberto e confirmado. Bom jogo!");
    } else if (state_is(s, "manual_fallback") || state_is(s, "launch_failed")) {
        snprintf(s->stage, sizeof(s->stage), "manual_fallback");
        snprintf(s->error_code, sizeof(s->error_code), "%s",
                 s->launch_block_code[0] ? s->launch_block_code : "LAUNCH_MANUAL_FALLBACK");
        snprintf(s->message, sizeof(s->message), "%s",
                 s->launch_message[0] ? s->launch_message
                     : "Não consegui confirmar a abertura automática. Abra o GTA pelo menu com WASD/setas, Z/X e Enter; teclado/mouse continuam ativos.");
    } else if (blocked) {
        snprintf(s->stage, sizeof(s->stage), "blocked");
        snprintf(s->error_code, sizeof(s->error_code), "%s", block_code);
        snprintf(s->message, sizeof(s->message), "%s", block_message);
    } else {
        snprintf(s->stage, sizeof(s->stage), "ready");
        snprintf(s->error_code, sizeof(s->error_code), "OK");
        snprintf(s->message, sizeof(s->message),
                 "Pronto: a LUNA vai abrir o GTA VI automaticamente. Frame generation desligado nesta versão.");
    }

    if (!strcmp(s->stage, "physical_off") && !get_bit(s->keys_down, KBM_TEST_ENTER))
        s->enter_armed = 1;
    else if (strcmp(s->stage, "physical_off") && !s->enter_confirm_pending)
        s->enter_armed = 0;
}

int kbm_test_confirm_physical_off(KbmTestState *s, uint64_t now_ns) {
    if (!s) return -1;
    if (now_ns) s->now_ns = now_ns;
    kbm_test_evaluate(s);
    if (!s->prephysical_ok) return -1;
    if (s->physical_known && s->physical_on_count > 0) return -1;
    /* v13: same pre-checks as the stage gate, so Enter/button cannot confirm
     * into a known launch blocker or with stale kb/mouse. */
    if (!kbm_test_title_valid(s->selected_title)) return -1;
    if (s->current_title[0] && strcmp(s->current_title, s->selected_title)) return -1;
    if (!s->input_fresh_ok) return -1;
    if (s->physical_off_confirmed) return 0;
    s->physical_off_confirmed = 1;
    s->physical_off_confirmed_ns = now_ns;
    s->enter_armed = 0;
    s->enter_confirm_pending = 0;
    if (state_is(s, "blocked")) snprintf(s->launch_state, sizeof(s->launch_state), "not_requested");
    kbm_test_evaluate(s);
    return 1;
}

int kbm_test_take_enter_confirm(KbmTestState *s) {
    if (!s || !s->enter_confirm_pending) return 0;
    s->enter_confirm_pending = 0;
    return 1;
}

int kbm_test_select_title(KbmTestState *s, const char *title_id, uint64_t now_ns) {
    if (!s || !kbm_test_title_valid(title_id)) return -1;
    if (kbm_test_launch_in_progress(s)) return -1;
    if (now_ns) s->now_ns = now_ns;
    if (!strcmp(s->selected_title, title_id) && launch_done(s)) {
        kbm_test_evaluate(s);
        return 0;
    }
    snprintf(s->selected_title, sizeof(s->selected_title), "%s", title_id);
    s->launch_generation++;
    if (!s->launch_generation) s->launch_generation = 1;
    clear_launch_attempt(s);
    snprintf(s->launch_state, sizeof(s->launch_state), "not_requested");
    kbm_test_evaluate(s);
    return 0;
}

static void set_manual_fallback(KbmTestState *s, const char *code, const char *message) {
    snprintf(s->launch_state, sizeof(s->launch_state), "manual_fallback");
    snprintf(s->launch_block_code, sizeof(s->launch_block_code), "%s", code ? code : "LAUNCH_MANUAL_FALLBACK");
    snprintf(s->launch_message, sizeof(s->launch_message), "%s", message ? message :
             "Não consegui confirmar a abertura automática. Abra o GTA pelo menu com WASD/setas, Z/X e Enter; teclado/mouse continuam ativos.");
    s->launch_deadline_ns = 0;
    s->launch_next_attempt_ns = 0;
    s->launch_next_param_mode = KBM_LAUNCH_PARAM_NONE;
}

KbmLaunchAction kbm_test_launch_begin(KbmTestState *s, uint64_t now_ns,
                                      int explicit_retry,
                                      uint32_t *generation_out,
                                      int *param_mode_out) {
    if (generation_out) *generation_out = s ? s->launch_generation : 0;
    if (param_mode_out) *param_mode_out = KBM_LAUNCH_PARAM_NONE;
    if (!s) return KBM_LAUNCH_ACTION_BLOCKED;
    if (now_ns) s->now_ns = now_ns;
    kbm_test_evaluate(s);

    if (kbm_test_launch_in_progress(s) || launch_done(s))
        return KBM_LAUNCH_ACTION_ALREADY;

    if ((state_is(s, "manual_fallback") || state_is(s, "launch_failed")) && !explicit_retry)
        return KBM_LAUNCH_ACTION_FALLBACK;

    if (s->current_title[0] && !strcmp(s->current_title, s->selected_title) &&
        kbm_test_title_valid(s->selected_title) && s->prephysical_ok &&
        s->physical_off_confirmed && !(s->physical_known && s->physical_on_count > 0)) {
        snprintf(s->launch_state, sizeof(s->launch_state), "already_running");
        snprintf(s->launch_message, sizeof(s->launch_message),
                 "O GTA VI já está aberto (%s). Teclado e mouse já estão no controle virtual.", s->selected_title);
        s->launch_confirmed_ns = now_ns;
        s->launch_block_code[0] = 0;
        kbm_test_evaluate(s);
        return KBM_LAUNCH_ACTION_CONFIRMED;
    }

    char code[48], message[224];
    if (launch_block_reason(s, code, sizeof(code), message, sizeof(message))) {
        if (!strcmp(code, "LAUNCH_AUTO_DISABLED")) {
            set_manual_fallback(s, code, message);
            kbm_test_evaluate(s);
            return KBM_LAUNCH_ACTION_FALLBACK;
        }
        snprintf(s->launch_state, sizeof(s->launch_state), "blocked");
        snprintf(s->launch_block_code, sizeof(s->launch_block_code), "%s", code);
        snprintf(s->launch_message, sizeof(s->launch_message), "%s", message);
        kbm_test_evaluate(s);
        return KBM_LAUNCH_ACTION_BLOCKED;
    }

    if (state_is(s, "manual_fallback") || state_is(s, "launch_failed")) {
        s->launch_generation++;
        if (!s->launch_generation) s->launch_generation = 1;
    }
    clear_launch_attempt(s);
    s->launch_attempts = 1;
    s->launch_param_mode = KBM_LAUNCH_PARAM_NULL;
    s->launch_requested_ns = now_ns;
    s->launch_deadline_ns = now_ns + KBM_LAUNCH_CONFIRM_NS;
    snprintf(s->launch_state, sizeof(s->launch_state), "launching");
    snprintf(s->launch_message, sizeof(s->launch_message),
             "Abrindo o GTA VI automaticamente (%s)…", s->selected_title);
    if (generation_out) *generation_out = s->launch_generation;
    if (param_mode_out) *param_mode_out = s->launch_param_mode;
    kbm_test_evaluate(s);
    return KBM_LAUNCH_ACTION_CALL;
}

static int launch_rc_no_retry(int32_t rc) {
    uint32_t u = (uint32_t)rc;
    return u == 0x816b000du || u == 0x816b000eu || u == 0x816b000fu ||
           u == 0x816b0010u || u == 0x80940031u;
}

int kbm_test_launch_result(KbmTestState *s, uint32_t generation, int32_t rc,
                           int symbol_available, uint64_t now_ns) {
    if (!s || generation != s->launch_generation) return -1;
    if (now_ns) s->now_ns = now_ns;
    if (launch_done(s)) { kbm_test_evaluate(s); return 0; }
    if (!state_is(s, "launching")) return -1;

    if (!symbol_available) {
        s->launch_rc = 0;
        s->launch_rc_valid = 0;
        set_manual_fallback(s, "LAUNCH_SYMBOL_UNAVAILABLE",
            "A abertura automática não está disponível neste build/console. Abra o GTA pelo menu com WASD/setas, Z/X e Enter; teclado/mouse continuam ativos.");
        kbm_test_evaluate(s);
        return 0;
    }

    s->launch_rc = rc;
    s->launch_rc_valid = 1;
    s->launch_next_attempt_ns = 0;
    s->launch_next_param_mode = KBM_LAUNCH_PARAM_NONE;

    if (rc > 0) {
        s->launch_app_id = rc;
        snprintf(s->launch_state, sizeof(s->launch_state), "confirming");
        s->launch_deadline_ns = now_ns + KBM_LAUNCH_CONFIRM_NS;
        snprintf(s->launch_message, sizeof(s->launch_message),
                 "GTA solicitado (%s). Confirmando se ele abriu…", s->selected_title);
    } else if (rc == 0) {
        /* Sources disagree: app-id positive vs zero-success.  Either way the
         * only proof is the running title, so confirm instead of retrying. */
        s->launch_app_id = 0;
        snprintf(s->launch_state, sizeof(s->launch_state), "confirming");
        s->launch_deadline_ns = now_ns + KBM_LAUNCH_CONFIRM_NS;
        snprintf(s->launch_message, sizeof(s->launch_message),
                 "GTA solicitado (%s). Confirmando se ele abriu…", s->selected_title);
    } else {
        snprintf(s->launch_state, sizeof(s->launch_state), "confirming");
        if (rc == KBM_LAUNCH_RC_SLOT_BUSY && s->launch_attempts < KBM_TEST_LAUNCH_MAX_ATTEMPTS) {
            s->launch_next_attempt_ns = now_ns + KBM_LAUNCH_BUSY_RETRY_NS;
            s->launch_next_param_mode = s->launch_param_mode;
            s->launch_deadline_ns = s->launch_next_attempt_ns + KBM_LAUNCH_CONFIRM_NS;
            snprintf(s->launch_message, sizeof(s->launch_message),
                     "O PS5 estava ocupado abrindo outro app. Tentando de novo em poucos segundos…");
        } else if (!launch_rc_no_retry(rc) &&
                   s->launch_param_mode == KBM_LAUNCH_PARAM_NULL &&
                   s->launch_attempts < KBM_TEST_LAUNCH_MAX_ATTEMPTS) {
            s->launch_next_attempt_ns = now_ns + KBM_LAUNCH_ALT_RETRY_NS;
            s->launch_next_param_mode = KBM_LAUNCH_PARAM_CTX32;
            s->launch_deadline_ns = s->launch_next_attempt_ns + KBM_LAUNCH_CONFIRM_NS;
            snprintf(s->launch_message, sizeof(s->launch_message),
                     "A primeira forma de abertura foi recusada (rc=0x%08x). Confirmando e tentando a forma alternativa…",
                     (unsigned)rc);
        } else {
            s->launch_deadline_ns = now_ns + KBM_LAUNCH_SHORT_CONFIRM_NS;
            snprintf(s->launch_message, sizeof(s->launch_message),
                     "O PS5 recusou abrir %s (rc=0x%08x). Confirmando por alguns segundos antes do fallback manual…",
                     s->selected_title, (unsigned)rc);
        }
    }
    kbm_test_evaluate(s);
    return 0;
}

KbmLaunchAction kbm_test_launch_observe(KbmTestState *s, const char *current_title,
                                        int current_app_id, uint64_t now_ns,
                                        uint32_t *generation_out,
                                        int *param_mode_out) {
    if (generation_out) *generation_out = s ? s->launch_generation : 0;
    if (param_mode_out) *param_mode_out = KBM_LAUNCH_PARAM_NONE;
    if (!s) return KBM_LAUNCH_ACTION_NONE;
    if (now_ns) s->now_ns = now_ns;
    char observed_title[12];
    snprintf(observed_title, sizeof(observed_title), "%s", current_title ? current_title : "");
    snprintf(s->current_title, sizeof(s->current_title), "%s", observed_title);
    s->launch_current_app_id = current_app_id;
    kbm_test_evaluate(s);

    if (!kbm_test_launch_in_progress(s)) return KBM_LAUNCH_ACTION_NONE;

    if (s->current_title[0] && !strcmp(s->current_title, s->selected_title)) {
        snprintf(s->launch_state, sizeof(s->launch_state), "launched");
        snprintf(s->launch_message, sizeof(s->launch_message),
                 "GTA VI aberto e confirmado (%s). Bom jogo!", s->selected_title);
        s->launch_confirmed_ns = now_ns;
        s->launch_deadline_ns = 0;
        s->launch_next_attempt_ns = 0;
        s->launch_next_param_mode = KBM_LAUNCH_PARAM_NONE;
        s->launch_block_code[0] = 0;
        if (current_app_id > 0) s->launch_app_id = current_app_id;
        kbm_test_evaluate(s);
        return KBM_LAUNCH_ACTION_CONFIRMED;
    }

    if (s->current_title[0] && strcmp(s->current_title, s->selected_title)) {
        char msg[224];
        snprintf(msg, sizeof(msg),
                 "Outro título abriu (%s), então parei a abertura automática. Feche ele ou abra o GTA pelo menu; teclado/mouse continuam ativos.",
                 s->current_title);
        set_manual_fallback(s, "OTHER_TITLE_RUNNING", msg);
        kbm_test_evaluate(s);
        return KBM_LAUNCH_ACTION_FALLBACK;
    }

    if (s->physical_known && s->physical_on_count > 0) {
        set_manual_fallback(s, "PHYSICAL_DUALSENSE_STILL_ON",
            "O DualSense físico voltou a ligar durante a abertura. Desligue ele e aperte Enter para tentar de novo; teclado/mouse continuam ativos.");
        kbm_test_evaluate(s);
        return KBM_LAUNCH_ACTION_FALLBACK;
    }

    if (s->launch_next_attempt_ns && now_ns >= s->launch_next_attempt_ns) {
        char code[48], message[224];
        /* current_title is empty here; physical/gates/freshness still apply. */
        if (launch_block_reason(s, code, sizeof(code), message, sizeof(message))) {
            set_manual_fallback(s, code, message);
            kbm_test_evaluate(s);
            return KBM_LAUNCH_ACTION_FALLBACK;
        }
        if (s->launch_attempts >= KBM_TEST_LAUNCH_MAX_ATTEMPTS) {
            set_manual_fallback(s, "LAUNCH_ATTEMPTS_EXHAUSTED",
                "Tentei abrir o GTA algumas vezes sem confirmar. Abra pelo menu com WASD/setas, Z/X e Enter; teclado/mouse continuam ativos.");
            kbm_test_evaluate(s);
            return KBM_LAUNCH_ACTION_FALLBACK;
        }
        s->launch_attempts++;
        s->launch_param_mode = s->launch_next_param_mode ? s->launch_next_param_mode : KBM_LAUNCH_PARAM_NULL;
        s->launch_next_param_mode = KBM_LAUNCH_PARAM_NONE;
        s->launch_next_attempt_ns = 0;
        s->launch_requested_ns = now_ns;
        s->launch_deadline_ns = now_ns + KBM_LAUNCH_CONFIRM_NS;
        snprintf(s->launch_state, sizeof(s->launch_state), "launching");
        snprintf(s->launch_message, sizeof(s->launch_message),
                 "Tentando abrir o GTA VI de novo (%s, tentativa %d)…",
                 s->selected_title, s->launch_attempts);
        if (generation_out) *generation_out = s->launch_generation;
        if (param_mode_out) *param_mode_out = s->launch_param_mode;
        kbm_test_evaluate(s);
        return KBM_LAUNCH_ACTION_CALL;
    }

    if (s->launch_deadline_ns && now_ns >= s->launch_deadline_ns) {
        char msg[224];
        if (s->launch_rc_valid && s->launch_rc < 0)
            snprintf(msg, sizeof(msg),
                     "O PS5 recusou abrir %s (rc=0x%08x) e ele não apareceu. Confira o title ID/instalação ou abra pelo menu com WASD/setas, Z/X e Enter; teclado/mouse continuam ativos.",
                     s->selected_title, (unsigned)s->launch_rc);
        else
            snprintf(msg, sizeof(msg),
                     "Pedi para abrir %s, mas não confirmei o GTA rodando. Abra pelo menu com WASD/setas, Z/X e Enter; teclado/mouse continuam ativos.",
                     s->selected_title);
        set_manual_fallback(s, "LAUNCH_NOT_CONFIRMED", msg);
        kbm_test_evaluate(s);
        return KBM_LAUNCH_ACTION_FALLBACK;
    }

    return KBM_LAUNCH_ACTION_NONE;
}

int kbm_test_launch_fail(KbmTestState *s, uint32_t generation,
                         const char *block_code, const char *message,
                         uint64_t now_ns) {
    if (!s || generation != s->launch_generation) return -1;
    if (now_ns) s->now_ns = now_ns;
    if (launch_done(s)) { kbm_test_evaluate(s); return 0; }
    set_manual_fallback(s, block_code, message);
    kbm_test_evaluate(s);
    return 0;
}

int kbm_test_recovery_request(KbmTestState *s, uint64_t now_ns) {
    if (!s) return 0;
    const uint64_t window_ns = 300ull * KBM_NS_PER_SEC;
    static const int spacing_s[KBM_TEST_RECOVERY_MAX] = {0, 2, 5};
    if (!s->recovery_window_start_ns || now_ns - s->recovery_window_start_ns >= window_ns) {
        s->recovery_window_start_ns = now_ns;
        s->recovery_attempts = 0;
        s->recovery_last_ns = 0;
    }
    if (s->recovery_attempts >= KBM_TEST_RECOVERY_MAX) {
        uint64_t until = s->recovery_window_start_ns + window_ns;
        s->recovery_cooldown_s = until > now_ns ? (int)((until - now_ns + 999999999ull) / KBM_NS_PER_SEC) : 0;
        snprintf(s->recovery_state, sizeof(s->recovery_state), "limit");
        return 0;
    }
    int wait_s = spacing_s[s->recovery_attempts];
    if (s->recovery_last_ns && wait_s > 0) {
        uint64_t until = s->recovery_last_ns + (uint64_t)wait_s * KBM_NS_PER_SEC;
        if (now_ns < until) {
            s->recovery_cooldown_s = (int)((until - now_ns + 999999999ull) / KBM_NS_PER_SEC);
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
                                 int mouse_green_fresh, int retake_pending) {
    if (retake_pending) return KBM_F8_NOOP;
    /* v13: activate only when the mouse is proven AND fresh; a mouse that
     * responded once long ago (stale/not green) makes F8 a USB retake. */
    if (!diag_only && !activation_requested && mouse_green_fresh) return KBM_F8_ACTIVATE;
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

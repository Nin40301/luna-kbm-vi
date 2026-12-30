/* SPDX-License-Identifier: GPL-3.0-or-later
 * Input codes: HID keyboard usages 0x04..0xE7 (positional, US names),
 * plus virtual codes for mouse buttons and wheel.
 */
#pragma once
#include <stdint.h>

#define KBM_KEY_NONE        0x00
#define KBM_KEY_LCTRL       0xE0   /* modifiers: 0xE0 + bit index */
#define KBM_KEY_LSHIFT      0xE1
#define KBM_KEY_MOUSE1      0xF0   /* left   */
#define KBM_KEY_MOUSE2      0xF1   /* right  */
#define KBM_KEY_MOUSE3      0xF2   /* middle */
#define KBM_KEY_MOUSE4      0xF3
#define KBM_KEY_MOUSE5      0xF4
#define KBM_KEY_MOUSE6      0xF5
#define KBM_KEY_MOUSE7      0xF6
#define KBM_KEY_MOUSE8      0xF7
#define KBM_KEY_WHEEL_UP    0xF8
#define KBM_KEY_WHEEL_DOWN  0xF9
#define KBM_KEY_WHEEL_LEFT  0xFA
#define KBM_KEY_WHEEL_RIGHT 0xFB
/* v42 consumer/media virtual codes: 0xE8..0xEF sits between the
 * modifiers (0xE0..0xE7) and the mouse codes, outside the keyboard
 * usage range a keyboard report rewrites — media held + WASD held
 * never clear each other. */
#define KBM_KEY_MEDIA_MUTE       0xE8
#define KBM_KEY_MEDIA_VOL_UP     0xE9
#define KBM_KEY_MEDIA_VOL_DOWN   0xEA
#define KBM_KEY_MEDIA_PLAY_PAUSE 0xEB
#define KBM_KEY_MEDIA_NEXT       0xEC
#define KBM_KEY_MEDIA_PREV       0xED
#define KBM_KEY_MEDIA_STOP       0xEE
#define KBM_KEY_MEDIA_HOME       0xEF

#define KBM_KEY_A     0x04
#define KBM_KEY_B     0x05
#define KBM_KEY_C     0x06
#define KBM_KEY_E     0x08
#define KBM_KEY_F     0x09
#define KBM_KEY_R     0x15
#define KBM_KEY_T     0x17
#define KBM_KEY_V     0x19
#define KBM_KEY_P     0x13
#define KBM_KEY_CAPSLOCK 0x39
#define KBM_KEY_TAB   0x2B
#define KBM_KEY_SPACE 0x2C
#define KBM_KEY_LBRACKET 0x2F
#define KBM_KEY_RBRACKET 0x30
#define KBM_KEY_D     0x07
#define KBM_KEY_S     0x16
#define KBM_KEY_W     0x1A
#define KBM_KEY_RIGHT 0x4F
#define KBM_KEY_LEFT  0x50
#define KBM_KEY_DOWN  0x51
#define KBM_KEY_UP    0x52
#define KBM_KEY_LGUI  0xE3
#define KBM_KEY_RGUI  0xE7
#define KBM_KEY_F6   0x3F
#define KBM_KEY_F7   0x40
#define KBM_KEY_F8   0x41
#define KBM_KEY_F9   0x42
#define KBM_KEY_F10  0x43
#define KBM_KEY_F11  0x44
#define KBM_KEY_F12  0x45

/* "W", "LSHIFT", "MOUSE1", "WHEEL_UP"... NULL if unnamed. */
const char *kbm_key_name(uint8_t code);
/* Case-insensitive; returns 0 (NONE) for "" / "NONE", -1 if unknown. */
int kbm_key_from_name(const char *name);
/* Keys the user may not bind: F6 (pause: real DualSense), F7 (GTA VI stick mode), F8 (manual start), F9 (pointer mode), F10 (dead zone), F11 (settings page), F12 (stop). */
int kbm_key_reserved(uint8_t code);

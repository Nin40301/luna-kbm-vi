/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v41 — NKRO sem corte de 6 teclas (roadmap v41–50 HID amplo).
 *
 * Pure helpers: priority ranking for the 8-byte boot view that guided
 * setup / hotkeys / test state still consume, while the engine receives
 * the full decoded key set. No allocation, host-testable.
 */
#pragma once
#include <stdint.h>

#define KBM_V41_MAX_KEYS 32

/* Lower = kept first in the boot view. Movement/action keys outrank
 * letters that only matter in menus, so W+A+Shift+Space+E+R+Tab+Q
 * never loses WASD to descriptor order. */
int kbm_v41_key_priority(uint8_t usage);

/* Build out[8] = [modifiers, 0, key1..key6] choosing the 6 highest
 * priority keys (stable for equal priority). Rollover fills 0x01.
 * Returns how many keys did not fit the boot view (0 when all fit);
 * those keys still reach the engine through the full set. */
int kbm_v41_boot_view(uint8_t modifiers, const uint8_t *keys, int count,
                      int rollover, uint8_t out[8]);

/* Remove every occurrence of usage from keys[0..count); returns the
 * new count. Used so guided/hotkey suppression applies to the full
 * NKRO set, not only to the 6 keys visible in the boot view. */
int kbm_v41_remove_key(uint8_t *keys, int count, uint8_t usage);

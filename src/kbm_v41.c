/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v41.h"

#include <string.h>

int kbm_v41_key_priority(uint8_t usage) {
    switch (usage) {
    /* Tier 0: movement cluster (W A S D) — never dropped. */
    case 0x1A: case 0x04: case 0x16: case 0x07: return 0;
    /* Tier 1: jump/interact first, then wheel/reload, vehicle/cover. */
    case 0x2C: /* Space */ case 0x08: /* E */ return 1;
    case 0x2B: /* Tab   */ case 0x15: /* R */ return 2;
    case 0x09: /* F     */ case 0x14: /* Q */ return 3;
    /* Tier 4: confirm/back/map/pause + arrows (menu + map index). */
    case 0x28: /* Enter */ case 0x29: /* Esc */ case 0x10: /* M */
    case 0x13: /* P     */ case 0x52: case 0x51: case 0x50: case 0x4F:
        return 4;
    /* Tier 5: other action letters (T talk, V strike, C look back,
     * G/H/Z/Y/X/B/N/U/I/J/K/L/O). */
    case 0x17: case 0x19: case 0x06: case 0x0A: case 0x0B:
    case 0x1D: case 0x1C: case 0x1B: case 0x05: case 0x11:
    case 0x18: case 0x0C: case 0x0D: case 0x0E: case 0x0F:
    case 0x12:
        return 5;
    default:
        return 6;
    }
}

int kbm_v41_boot_view(uint8_t modifiers, const uint8_t *keys, int count,
                      int rollover, uint8_t out[8]) {
    if (!out) return 0;
    memset(out, 0, 8);
    out[0] = modifiers;
    if (rollover) {
        for (int i = 0; i < 6; i++) out[2 + i] = 0x01;
        return 0;
    }
    if (!keys || count <= 0) return 0;
    if (count > KBM_V41_MAX_KEYS) count = KBM_V41_MAX_KEYS;
    /* Selection by (priority, original order): 32 keys max, O(n*6). */
    uint8_t used[KBM_V41_MAX_KEYS];
    memset(used, 0, sizeof(used));
    int placed = 0;
    for (int slot = 0; slot < 6 && placed < count; slot++) {
        int best = -1, best_pri = 99;
        for (int i = 0; i < count; i++) {
            if (used[i] || keys[i] < 0x04 || keys[i] >= 0xE0) continue;
            int pri = kbm_v41_key_priority(keys[i]);
            if (pri < best_pri) { best_pri = pri; best = i; }
        }
        if (best < 0) break;
        used[best] = 1;
        out[2 + slot] = keys[best];
        placed++;
    }
    int valid = 0;
    for (int i = 0; i < count; i++)
        if (keys[i] >= 0x04 && keys[i] < 0xE0) valid++;
    return valid > placed ? valid - placed : 0;
}

int kbm_v41_remove_key(uint8_t *keys, int count, uint8_t usage) {
    if (!keys || count <= 0) return 0;
    int w = 0;
    for (int i = 0; i < count; i++)
        if (keys[i] != usage) keys[w++] = keys[i];
    return w;
}

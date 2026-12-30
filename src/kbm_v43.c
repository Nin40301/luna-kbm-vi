/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v43 — LED lock sync helpers (see kbm_v43.h). */
#include "kbm_v43.h"
#include <string.h>

void kbm_v43_lock_init(KbmV43LockState *st) {
    if (!st) return;
    st->caps = 0;
    st->num = 1;
    st->scroll = 0;
    st->prev_down = 0;
}

unsigned kbm_v43_lock_feed(KbmV43LockState *st, unsigned down_mask) {
    if (!st) return 0;
    down_mask &= KBM_V43_DOWN_CAPS | KBM_V43_DOWN_NUM | KBM_V43_DOWN_SCROLL;
    unsigned rising = down_mask & ~st->prev_down;
    st->prev_down = down_mask;
    if (rising & KBM_V43_DOWN_CAPS) st->caps = !st->caps;
    if (rising & KBM_V43_DOWN_NUM) st->num = !st->num;
    if (rising & KBM_V43_DOWN_SCROLL) st->scroll = !st->scroll;
    return rising;
}

unsigned kbm_v43_down_mask(const uint8_t *keys, int count) {
    unsigned mask = 0;
    if (!keys || count <= 0) return 0;
    for (int i = 0; i < count; ++i) {
        if (keys[i] == KBM_V43_KEY_CAPS) mask |= KBM_V43_DOWN_CAPS;
        else if (keys[i] == KBM_V43_KEY_NUM) mask |= KBM_V43_DOWN_NUM;
        else if (keys[i] == KBM_V43_KEY_SCROLL) mask |= KBM_V43_DOWN_SCROLL;
    }
    return mask;
}

static int led_value(const KbmV43LockState *st, uint16_t usage) {
    switch (usage) {
    case KBM_V43_LED_NUM: return st->num ? 1 : 0;
    case KBM_V43_LED_CAPS: return st->caps ? 1 : 0;
    case KBM_V43_LED_SCROLL: return st->scroll ? 1 : 0;
    default: return 0; /* Compose/Kana: never claimed on */
    }
}

int kbm_v43_build_led_report(const KbmHidReportMap *map,
                             const KbmV43LockState *st,
                             uint8_t *out, size_t cap,
                             uint8_t *report_id) {
    if (!map || !st || !out || cap == 0) return 0;
    if (!map->has_leds || map->led_count == 0) return 0;
    size_t len = map->led_output_bytes;
    if (len == 0 || len > cap) return 0;
    memset(out, 0, len);
    for (int i = 0; i < map->led_count; ++i) {
        const KbmHidLedField *f = &map->leds[i];
        if (f->report_id != map->led_report_id) continue;
        if (!led_value(st, f->usage)) continue;
        /* LED fields are 1-bit in practice; honour wider fields by
         * setting the low bit only (value 1), never all-ones. */
        size_t bit = f->bit_offset;
        if (bit / 8 >= len) return 0; /* descriptor lied: refuse */
        out[bit / 8] |= (uint8_t)(1u << (bit % 8));
    }
    if (report_id) *report_id = map->led_report_id;
    return (int)len;
}

uint8_t kbm_v43_boot_led_byte(const KbmV43LockState *st) {
    if (!st) return 0;
    return (uint8_t)((st->num ? 0x01 : 0) | (st->caps ? 0x02 : 0) |
                     (st->scroll ? 0x04 : 0));
}

uint16_t kbm_v43_set_report_wvalue(uint8_t report_id, uint8_t *b_request) {
    if (b_request) *b_request = 0x09; /* SET_REPORT */
    return (uint16_t)((2u << 8) | report_id); /* type 2 = Output */
}

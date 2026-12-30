/* SPDX-License-Identifier: GPL-3.0-or-later
 * v41 NKRO: >6 simultaneous keys reach the engine; boot view keeps
 * movement/action keys by priority; suppression filters the full set. */
#include "../src/kbm_v41.h"
#include "../src/kbm_hidcompat.h"
#include "../src/kbm_engine.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

/* NKRO keyboard: modifier byte + 120-bit key bitmap (16-byte report). */
static const uint8_t DESC_NKRO[] = {
    0x05,0x01, 0x09,0x06, 0xA1,0x01,
    0x05,0x07, 0x19,0xE0, 0x29,0xE7, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x08, 0x81,0x02,
    0x19,0x00, 0x29,0x77, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x78, 0x81,0x02,
    0xC0
};

static int has(const uint8_t *keys, int n, uint8_t u) {
    for (int i = 0; i < n; i++) if (keys[i] == u) return 1;
    return 0;
}

int main(void) {
    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_NKRO, sizeof(DESC_NKRO), &map) == 0);

    /* W A S D Space E R Tab Q F + Shift = 10 keys + modifier.
     * Before v41 only the first 6 in bitmap order survived. */
    const uint8_t want[] = {0x1A,0x04,0x16,0x07,0x2C,0x08,0x15,0x2B,0x14,0x09};
    uint8_t rep[16]; memset(rep, 0, sizeof(rep));
    rep[0] = 0x02; /* LShift */
    for (size_t i = 0; i < sizeof(want); i++)
        rep[1 + want[i] / 8] |= (uint8_t)(1u << (want[i] % 8));
    KbmHidKeyboardState st;
    CHECK(kbm_hid_decode_keyboard_full(&map, rep, 16, &st) == 1);
    CHECK(st.modifiers == 0x02 && st.count == 10 && st.total == 10);
    CHECK(!st.rollover && !st.truncated);
    for (size_t i = 0; i < sizeof(want); i++) CHECK(has(st.keys, st.count, want[i]));

    /* Engine receives all 10, not 6. */
    static KbmEngine e; kbm_init(&e);
    CHECK(kbm_keyboard_keys(&e, 0, st.modifiers, st.keys, st.count, st.rollover) == 1);
    for (size_t i = 0; i < sizeof(want); i++) CHECK(e.down[want[i]]);
    CHECK(e.down[0xE1]); /* LShift */

    /* Release of the 7th+ key is seen too (no stuck Tab/Q/F). */
    uint8_t fewer[] = {0x1A,0x04,0x2C};
    CHECK(kbm_keyboard_keys(&e, 0, 0, fewer, 3, 0) == 1);
    CHECK(e.down[0x1A] && !e.down[0x2B] && !e.down[0x14] && !e.down[0x09]);
    CHECK(!e.down[0xE1]);

    /* Rollover keeps previous state. */
    CHECK(kbm_keyboard_keys(&e, 0, 0, fewer, 3, 1) == 0);
    CHECK(e.down[0x1A] && e.down[0x04]);

    /* Boot view priority: descriptor order would keep A..F letters;
     * WASD + Space + E must win the 6 slots, 4 keys overflow to the
     * full set only. */
    uint8_t view[8];
    int overflow = kbm_v41_boot_view(st.modifiers, st.keys, st.count, 0, view);
    CHECK(overflow == 4);
    CHECK(view[0] == 0x02);
    CHECK(has(view + 2, 6, 0x1A) && has(view + 2, 6, 0x04));
    CHECK(has(view + 2, 6, 0x16) && has(view + 2, 6, 0x07));
    CHECK(has(view + 2, 6, 0x2C) && has(view + 2, 6, 0x08));
    /* Legacy 8-byte decode still works (first six, compat). */
    uint8_t legacy[8];
    CHECK(kbm_hid_decode_keyboard(&map, rep, 16, legacy) == 1);
    CHECK(legacy[0] == 0x02 && legacy[2] != 0);

    /* Suppression removes from the full set (guided Enter / triple M). */
    uint8_t keys2[] = {0x1A,0x28,0x10,0x04,0x28};
    int n2 = kbm_v41_remove_key(keys2, 5, 0x28);
    CHECK(n2 == 3 && !has(keys2, n2, 0x28) && has(keys2, n2, 0x10));
    n2 = kbm_v41_remove_key(keys2, n2, 0x10);
    CHECK(n2 == 2 && has(keys2, n2, 0x1A) && has(keys2, n2, 0x04));

    /* Cap: 40 bitmap keys -> count 32, total 40, truncated flagged. */
    memset(rep, 0, sizeof(rep));
    for (int u = 0x04; u < 0x04 + 40; u++)
        rep[1 + u / 8] |= (uint8_t)(1u << (u % 8));
    CHECK(kbm_hid_decode_keyboard_full(&map, rep, 16, &st) == 1);
    CHECK(st.count == 32 && st.total == 40 && st.truncated);

    /* Priority tiers are ordered movement < action < menu < other. */
    CHECK(kbm_v41_key_priority(0x1A) < kbm_v41_key_priority(0x2C));
    CHECK(kbm_v41_key_priority(0x2C) < kbm_v41_key_priority(0x28));
    CHECK(kbm_v41_key_priority(0x28) < kbm_v41_key_priority(0x3A));

    printf("PASS v41 NKRO: %d checks\n", checks);
    return 0;
}

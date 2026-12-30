/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v43 tests: LED lock state + descriptor LED output
 * capture + SET_REPORT report building. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v43.h"

static int checks, fails;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

/* Standard boot keyboard descriptor with LED output:
 * modifiers, reserved, LED output (page 0x08 usages 1..5 + 3 pad),
 * key array 6. */
static const uint8_t desc_boot_led[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x03,
    0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05,
    0x91, 0x02,
    0x95, 0x01, 0x75, 0x03, 0x91, 0x03,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65,
    0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
    0xC0
};

/* Report-ID keyboard: input ID 1, LED output ID 2 with explicit
 * usages in nonstandard order (Caps, Num, Scroll) + padding. */
static const uint8_t desc_id_led[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,
    0x85, 0x01,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65,
    0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
    0x85, 0x02,
    0x05, 0x08, 0x09, 0x02, 0x09, 0x01, 0x09, 0x03,
    0x75, 0x01, 0x95, 0x03, 0x91, 0x02,
    0x95, 0x01, 0x75, 0x05, 0x91, 0x03,
    0xC0
};

/* No LED output at all (mouse-ish / LED-less keyboard). */
static const uint8_t desc_no_led[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65,
    0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
    0xC0
};

int main(void) {
    /* lock state machine: defaults + edge-only toggle */
    KbmV43LockState st;
    kbm_v43_lock_init(&st);
    CHECK(st.num == 1 && st.caps == 0 && st.scroll == 0);
    CHECK(kbm_v43_lock_feed(&st, 0) == 0);
    CHECK(kbm_v43_lock_feed(&st, KBM_V43_DOWN_CAPS) == KBM_V43_DOWN_CAPS);
    CHECK(st.caps == 1);
    CHECK(kbm_v43_lock_feed(&st, KBM_V43_DOWN_CAPS) == 0); /* held */
    CHECK(st.caps == 1);
    CHECK(kbm_v43_lock_feed(&st, 0) == 0);                 /* release */
    CHECK(kbm_v43_lock_feed(&st, KBM_V43_DOWN_CAPS) == KBM_V43_DOWN_CAPS);
    CHECK(st.caps == 0);
    unsigned both = KBM_V43_DOWN_NUM | KBM_V43_DOWN_SCROLL;
    CHECK(kbm_v43_lock_feed(&st, both) == both);
    CHECK(st.num == 0 && st.scroll == 1);
    CHECK(kbm_v43_lock_feed(&st, 0xFF) ==
          (KBM_V43_DOWN_CAPS)); /* junk bits masked, num/scroll held */
    CHECK(st.caps == 1 && st.num == 0 && st.scroll == 1);
    kbm_v43_lock_init(NULL);
    CHECK(kbm_v43_lock_feed(NULL, KBM_V43_DOWN_CAPS) == 0);

    /* down-mask from key sets */
    const uint8_t keys1[] = {0x1A, 0x39, 0x04, 0x53};
    CHECK(kbm_v43_down_mask(keys1, 4) ==
          (KBM_V43_DOWN_CAPS | KBM_V43_DOWN_NUM));
    const uint8_t keys2[] = {0x47};
    CHECK(kbm_v43_down_mask(keys2, 1) == KBM_V43_DOWN_SCROLL);
    CHECK(kbm_v43_down_mask(keys2, 0) == 0);
    CHECK(kbm_v43_down_mask(NULL, 3) == 0);

    /* boot LED byte */
    kbm_v43_lock_init(&st);
    CHECK(kbm_v43_boot_led_byte(&st) == 0x01); /* Num only */
    st.caps = 1; st.scroll = 1;
    CHECK(kbm_v43_boot_led_byte(&st) == 0x07);
    st.num = 0;
    CHECK(kbm_v43_boot_led_byte(&st) == 0x06);
    CHECK(kbm_v43_boot_led_byte(NULL) == 0);

    /* SET_REPORT params */
    uint8_t breq = 0;
    CHECK(kbm_v43_set_report_wvalue(0, &breq) == 0x0200 && breq == 0x09);
    CHECK(kbm_v43_set_report_wvalue(2, &breq) == 0x0202 && breq == 0x09);
    CHECK(kbm_v43_set_report_wvalue(2, NULL) == 0x0202);

    /* descriptor LED capture: boot layout */
    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(desc_boot_led,
          sizeof(desc_boot_led), &map) == KBM_HID_OK);
    CHECK(map.has_keyboard && map.has_leds);
    CHECK(map.led_count == 5 && map.led_report_id == 0);
    CHECK(map.led_output_bytes == 1);
    CHECK(map.leds[0].usage == 1 && map.leds[0].bit_offset == 0);
    CHECK(map.leds[1].usage == 2 && map.leds[1].bit_offset == 1);
    CHECK(map.leds[2].usage == 3 && map.leds[2].bit_offset == 2);
    /* input decode unaffected by the output items */
    CHECK(map.max_input_bytes == 8);

    uint8_t out[8]; uint8_t rid = 0xFF;
    kbm_v43_lock_init(&st); /* Num on */
    CHECK(kbm_v43_build_led_report(&map, &st, out, sizeof(out), &rid) == 1);
    CHECK(out[0] == 0x01 && rid == 0);
    st.caps = 1; st.num = 0; st.scroll = 1;
    CHECK(kbm_v43_build_led_report(&map, &st, out, sizeof(out), &rid) == 1);
    CHECK(out[0] == 0x06); /* Compose/Kana bits never set */
    CHECK(kbm_v43_build_led_report(&map, &st, out, 0, &rid) == 0);
    CHECK(kbm_v43_build_led_report(NULL, &st, out, sizeof(out), &rid) == 0);
    CHECK(kbm_v43_build_led_report(&map, NULL, out, sizeof(out), &rid) == 0);

    /* report-ID LED output, explicit usages reordered */
    CHECK(kbm_hid_parse_report_descriptor(desc_id_led,
          sizeof(desc_id_led), &map) == KBM_HID_OK);
    CHECK(map.has_leds && map.led_count == 3 && map.led_report_id == 2);
    CHECK(map.led_output_bytes == 1);
    CHECK(map.leds[0].usage == 2 && map.leds[0].bit_offset == 0);
    CHECK(map.leds[1].usage == 1 && map.leds[1].bit_offset == 1);
    CHECK(map.leds[2].usage == 3 && map.leds[2].bit_offset == 2);
    kbm_v43_lock_init(&st); /* Num on -> bit1 in this layout */
    CHECK(kbm_v43_build_led_report(&map, &st, out, sizeof(out), &rid) == 1);
    CHECK(out[0] == 0x02 && rid == 2);
    st.caps = 1; st.scroll = 1; st.num = 0;
    CHECK(kbm_v43_build_led_report(&map, &st, out, sizeof(out), &rid) == 1);
    CHECK(out[0] == 0x05);

    /* no LED output: refuse, never invent */
    CHECK(kbm_hid_parse_report_descriptor(desc_no_led,
          sizeof(desc_no_led), &map) == KBM_HID_OK);
    CHECK(!map.has_leds && map.led_count == 0);
    CHECK(kbm_v43_build_led_report(&map, &st, out, sizeof(out), &rid) == 0);

    printf("test_v43: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

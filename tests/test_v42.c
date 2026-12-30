/* SPDX-License-Identifier: GPL-3.0-or-later
 * v42 HID amplo: consumer/media extra interface + SET_IDLE params.
 * Media keys merge with keyboard state (neither clears the other),
 * are bindable by name and capturable, one owner at a time. */
#include "../src/kbm_v42.h"
#include "../src/kbm_hidcompat.h"
#include "../src/kbm_engine.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

/* Consumer Control, 7 variable 1-bit usages + 1 padding bit. */
static const uint8_t DESC_CONSUMER[] = {
    0x05,0x0C, 0x09,0x01, 0xA1,0x01,
    0x0A,0xE2,0x00, 0x0A,0xE9,0x00, 0x0A,0xEA,0x00,
    0x0A,0xCD,0x00, 0x0A,0xB5,0x00, 0x0A,0xB6,0x00,
    0x0A,0xB7,0x00,
    0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x07, 0x81,0x02,
    0x95,0x01, 0x81,0x03,
    0xC0
};
/* Consumer array: two 16-bit usage values. */
static const uint8_t DESC_CONSUMER_ARRAY[] = {
    0x05,0x0C, 0x09,0x01, 0xA1,0x01,
    0x1A,0x00,0x00, 0x2A,0xFF,0x02,
    0x16,0x00,0x00, 0x26,0xFF,0x02,
    0x75,0x10, 0x95,0x02, 0x81,0x00,
    0xC0
};
/* Consumer with report ID 3 (rides a shared interface). */
static const uint8_t DESC_CONSUMER_ID[] = {
    0x05,0x0C, 0x09,0x01, 0xA1,0x01,
    0x85,0x03,
    0x0A,0xE9,0x00, 0x0A,0xEA,0x00,
    0x15,0x00, 0x25,0x01, 0x75,0x01, 0x95,0x02, 0x81,0x02,
    0x95,0x06, 0x81,0x03,
    0xC0
};
/* Mouse-only map with AC Pan: hwheel, never consumer/media. */
static const uint8_t DESC_PAN[] = {
    0x05,0x01, 0x09,0x02, 0xA1,0x01, 0x09,0x01, 0xA1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x03, 0x15,0x00, 0x25,0x01,
    0x95,0x03, 0x75,0x01, 0x81,0x02, 0x95,0x01, 0x75,0x05, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x38,
    0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x03, 0x81,0x06,
    0x05,0x0C, 0x0A,0x38,0x02,
    0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x01, 0x81,0x06,
    0xC0, 0xC0
};

static int has(const uint8_t *keys, int n, uint8_t u) {
    for (int i = 0; i < n; i++) if (keys[i] == u) return 1;
    return 0;
}

int main(void) {
    /* Usage -> virtual code table; AC Pan and unknowns unmapped. */
    CHECK(kbm_v42_consumer_code(0x00E2) == KBM_KEY_MEDIA_MUTE);
    CHECK(kbm_v42_consumer_code(0x00E9) == KBM_KEY_MEDIA_VOL_UP);
    CHECK(kbm_v42_consumer_code(0x00EA) == KBM_KEY_MEDIA_VOL_DOWN);
    CHECK(kbm_v42_consumer_code(0x00CD) == KBM_KEY_MEDIA_PLAY_PAUSE);
    CHECK(kbm_v42_consumer_code(0x00B0) == KBM_KEY_MEDIA_PLAY_PAUSE);
    CHECK(kbm_v42_consumer_code(0x00B5) == KBM_KEY_MEDIA_NEXT);
    CHECK(kbm_v42_consumer_code(0x00B6) == KBM_KEY_MEDIA_PREV);
    CHECK(kbm_v42_consumer_code(0x00B7) == KBM_KEY_MEDIA_STOP);
    CHECK(kbm_v42_consumer_code(0x0223) == KBM_KEY_MEDIA_HOME);
    CHECK(kbm_v42_consumer_code(0x0238) == 0);
    CHECK(kbm_v42_consumer_code(0x0192) == 0); /* calculator: unknown */
    /* Bindable by name, roundtrip. */
    CHECK(kbm_key_from_name("MEDIA_VOL_UP") == KBM_KEY_MEDIA_VOL_UP);
    CHECK(kbm_key_from_name("media_play_pause") == KBM_KEY_MEDIA_PLAY_PAUSE);
    CHECK(!strcmp(kbm_key_name(KBM_KEY_MEDIA_NEXT), "MEDIA_NEXT"));
    CHECK(!kbm_key_reserved(KBM_KEY_MEDIA_MUTE));

    /* Variable-bit consumer descriptor. */
    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_CONSUMER,
                                          sizeof(DESC_CONSUMER), &map) == 0);
    CHECK(map.has_consumer && !map.has_keyboard && !map.has_mouse);
    CHECK(kbm_v42_map_has_consumer(&map));
    CHECK(kbm_v42_map_consumer_only(&map));
    KbmV42ConsumerState cs;
    uint8_t rep = 0x02 | 0x08; /* Vol+ and Play/Pause */
    CHECK(kbm_v42_decode_consumer(&map, &rep, 1, &cs) == 1);
    CHECK(cs.count == 2 && cs.unknown == 0);
    CHECK(has(cs.keys, cs.count, KBM_KEY_MEDIA_VOL_UP));
    CHECK(has(cs.keys, cs.count, KBM_KEY_MEDIA_PLAY_PAUSE));
    rep = 0; /* all released is still a consumer report */
    CHECK(kbm_v42_decode_consumer(&map, &rep, 1, &cs) == 1 && cs.count == 0);
    CHECK(kbm_v42_decode_consumer(&map, &rep, 0, &cs) < 0);
    CHECK(kbm_v42_decode_consumer(NULL, &rep, 1, &cs) < 0);

    /* Array consumer descriptor + unknown usage counted, not bound. */
    KbmHidReportMap amap;
    CHECK(kbm_hid_parse_report_descriptor(DESC_CONSUMER_ARRAY,
                                          sizeof(DESC_CONSUMER_ARRAY),
                                          &amap) == 0);
    CHECK(amap.has_consumer && kbm_v42_map_consumer_only(&amap));
    const uint8_t arep[4] = {0xE9,0x00, 0x92,0x01}; /* Vol+, Calculator */
    CHECK(kbm_v42_decode_consumer(&amap, arep, 4, &cs) == 1);
    CHECK(cs.count == 1 && cs.keys[0] == KBM_KEY_MEDIA_VOL_UP);
    CHECK(cs.unknown == 1);
    const uint8_t arep0[4] = {0,0,0,0};
    CHECK(kbm_v42_decode_consumer(&amap, arep0, 4, &cs) == 1);
    CHECK(cs.count == 0 && cs.unknown == 0);

    /* Report-ID consumer: wrong ID is not a consumer report. */
    KbmHidReportMap imap;
    CHECK(kbm_hid_parse_report_descriptor(DESC_CONSUMER_ID,
                                          sizeof(DESC_CONSUMER_ID),
                                          &imap) == 0);
    const uint8_t irep[2] = {0x03, 0x01}; /* id 3, Vol+ */
    CHECK(kbm_v42_decode_consumer(&imap, irep, 2, &cs) == 1);
    CHECK(cs.count == 1 && cs.keys[0] == KBM_KEY_MEDIA_VOL_UP);
    const uint8_t irep_bad[2] = {0x02, 0x01};
    CHECK(kbm_v42_decode_consumer(&imap, irep_bad, 2, &cs) == 0);

    /* AC Pan mouse map is not consumer-only and not media. */
    KbmHidReportMap pmap;
    CHECK(kbm_hid_parse_report_descriptor(DESC_PAN, sizeof(DESC_PAN),
                                          &pmap) == 0);
    CHECK(pmap.has_mouse && !pmap.has_consumer);
    CHECK(!kbm_v42_map_has_consumer(&pmap));
    CHECK(!kbm_v42_map_consumer_only(&pmap));

    /* Engine merge: WASD held survives media, media held survives kb. */
    static KbmEngine e; kbm_init(&e);
    const uint8_t wasd[] = {0x1A,0x04};
    CHECK(kbm_keyboard_keys(&e, 0, 0, wasd, 2, 0) == 1);
    const uint8_t vol[] = {KBM_KEY_MEDIA_VOL_UP};
    CHECK(kbm_consumer_keys(&e, 0, vol, 1) == 1);
    CHECK(e.down[0x1A] && e.down[0x04] && e.down[KBM_KEY_MEDIA_VOL_UP]);
    CHECK(kbm_keyboard_keys(&e, 0, 0, wasd, 2, 0) == 1);
    CHECK(e.down[KBM_KEY_MEDIA_VOL_UP]); /* kb report did not clear it */
    CHECK(kbm_consumer_keys(&e, 0, NULL, 0) == 1);
    CHECK(!e.down[KBM_KEY_MEDIA_VOL_UP] && e.down[0x1A]);
    /* Non-media codes are ignored, never injected as keyboard keys. */
    const uint8_t bogus[] = {0x1A, 0x04};
    CHECK(kbm_consumer_keys(&e, 0, bogus, 2) == 1);
    CHECK(e.down[0x1A] && e.down[0x04]); /* unchanged, from keyboard */

    /* Arbitration: other owner cannot steal while held, can after. */
    CHECK(kbm_consumer_keys(&e, 0, vol, 1) == 1);
    const uint8_t mute[] = {KBM_KEY_MEDIA_MUTE};
    CHECK(kbm_consumer_keys(&e, 1, mute, 1) == 0);
    CHECK(e.down[KBM_KEY_MEDIA_VOL_UP] && !e.down[KBM_KEY_MEDIA_MUTE]);
    CHECK(kbm_consumer_keys(&e, 0, NULL, 0) == 1);
    CHECK(kbm_consumer_keys(&e, 1, mute, 1) == 1);
    CHECK(e.down[KBM_KEY_MEDIA_MUTE] && e.consumer_owner == 1);
    /* Disconnect of the consumer owner releases media, keeps WASD
     * only if keyboard owner differs (here same worker 0 for kb). */
    kbm_disconnect(&e, 1);
    CHECK(!e.down[KBM_KEY_MEDIA_MUTE] && e.consumer_owner == -1);
    CHECK(e.down[0x1A]); /* keyboard owner 0 untouched */

    /* Capture: media press is capturable for binding. */
    kbm_capture_arm(&e);
    const uint8_t nxt[] = {KBM_KEY_MEDIA_NEXT};
    CHECK(kbm_consumer_keys(&e, 2, nxt, 1) == 1);
    CHECK(e.captured == KBM_KEY_MEDIA_NEXT);
    CHECK(e.suppress[KBM_KEY_MEDIA_NEXT]); /* must not reach game */
    kbm_consumer_keys(&e, 2, NULL, 0);
    CHECK(!e.suppress[KBM_KEY_MEDIA_NEXT]);

    /* Candidate eligibility: extra HID iface yes; best/alt/vendor no. */
    KbmHidInventory inv; memset(&inv, 0, sizeof(inv));
    inv.candidate_count = 4;
    inv.best_keyboard = 0; inv.best_mouse = 1;
    for (int i = 0; i < 4; i++) {
        inv.candidates[i].interface_number = (uint8_t)i;
        inv.candidates[i].interface_class = 0x03;
        inv.candidates[i].kind = KBM_HID_KIND_UNKNOWN;
        inv.candidates[i].flags = KBM_HID_CAND_HAS_EP |
                                  KBM_HID_CAND_REPORT_ONLY;
        inv.candidates[i].endpoint_count = 1;
        inv.candidates[i].best_endpoint = 0;
        inv.candidates[i].report_desc_len = 64;
    }
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 2) == 1);
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 0) == 0); /* best kb */
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 1) == 0); /* best mouse */
    inv.candidates[3].interface_number = 0; /* alt of keyboard iface */
    inv.candidates[3].alt_setting = 1;
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 3) == 0);
    inv.candidates[2].kind = KBM_HID_KIND_VENDOR;
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 2) == 0);
    inv.candidates[2].kind = KBM_HID_KIND_UNKNOWN;
    inv.candidates[2].interface_class = 0xFF;
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 2) == 0);
    inv.candidates[2].interface_class = 0x03;
    inv.candidates[2].report_desc_len = 0;
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 2) == 0);
    CHECK(kbm_v42_candidate_maybe_consumer(&inv, 9) == 0);
    CHECK(kbm_v42_candidate_maybe_consumer(NULL, 0) == 0);

    /* SET_IDLE parameters: duration 0, report 0 = all, request 0x0A. */
    uint8_t breq = 0;
    CHECK(kbm_v42_set_idle_wvalue(0, 0, &breq) == 0 && breq == 0x0A);
    CHECK(kbm_v42_set_idle_wvalue(1, 3, &breq) == 0x0103 && breq == 0x0A);
    CHECK(kbm_v42_set_idle_wvalue(0, 0, NULL) == 0);

    printf("test_v42: %d checks PASS\n", checks);
    return 0;
}

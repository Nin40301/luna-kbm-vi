/* Host tests for src/kbm_hidcompat.c — fixtures only, no console involved.
 * Build: cc -std=c11 -O2 -Wall -Wextra -Werror \
 *          -o /tmp/test_hidcompat tests/test_hidcompat.c src/kbm_hidcompat.c
 */
#include "../src/kbm_hidcompat.h"
#include <stdio.h>
#include <string.h>

static int failures = 0, checks = 0;
#define CHECK(cond) do { \
        checks++; \
        if (!(cond)) { \
            failures++; \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

/* ---- config-descriptor fixture builder ---------------------------------- */
typedef struct { uint8_t buf[512]; size_t len; } Cfg;

static void cfg_init(Cfg *c) {
    memset(c, 0, sizeof(*c));
    uint8_t hdr[9] = {9, 0x02, 0, 0, 0, 1, 0, 0x80, 50};
    memcpy(c->buf, hdr, 9);
    c->len = 9;
}
static void cfg_add(Cfg *c, const uint8_t *d, size_t n) {
    memcpy(c->buf + c->len, d, n);
    c->len += n;
}
static void cfg_iface(Cfg *c, int num, int alt, int cls, int sub, int proto) {
    uint8_t d[9] = {9, 0x04, (uint8_t)num, (uint8_t)alt, 0,
                    (uint8_t)cls, (uint8_t)sub, (uint8_t)proto, 0};
    cfg_add(c, d, 9);
    c->buf[4]++; /* bNumInterfaces (approx: alt settings counted too) */
}
static void cfg_hid(Cfg *c, int report_len) {
    uint8_t d[9] = {9, 0x21, 0x11, 0x01, 0, 1, 0x22,
                    (uint8_t)(report_len & 0xFF),
                    (uint8_t)(report_len >> 8)};
    cfg_add(c, d, 9);
}
static void cfg_ep(Cfg *c, int addr, int attr, int max_packet, int interval) {
    uint8_t d[7] = {7, 0x05, (uint8_t)addr, (uint8_t)attr,
                    (uint8_t)(max_packet & 0xFF),
                    (uint8_t)(max_packet >> 8), (uint8_t)interval};
    cfg_add(c, d, 7);
}
static void cfg_finish(Cfg *c) {
    c->buf[2] = (uint8_t)(c->len & 0xFF);
    c->buf[3] = (uint8_t)(c->len >> 8);
}

/* ---- report-descriptor fixtures ------------------------------------------ */
static const uint8_t DESC_BOOT_KB[] = {
    0x05,0x01, 0x09,0x06, 0xA1,0x01,
    0x05,0x07, 0x19,0xE0, 0x29,0xE7, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x08, 0x81,0x02,
    0x95,0x01, 0x75,0x08, 0x81,0x03,
    0x95,0x05, 0x75,0x01, 0x05,0x08, 0x19,0x01, 0x29,0x05, 0x91,0x02,
    0x95,0x01, 0x75,0x03, 0x91,0x03,
    0x95,0x06, 0x75,0x08, 0x15,0x00, 0x25,0x65,
    0x05,0x07, 0x19,0x00, 0x29,0x65, 0x81,0x00,
    0xC0
};
static const uint8_t DESC_BOOT_MOUSE[] = {
    0x05,0x01, 0x09,0x02, 0xA1,0x01, 0x09,0x01, 0xA1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x03, 0x15,0x00, 0x25,0x01,
    0x95,0x03, 0x75,0x01, 0x81,0x02,
    0x95,0x01, 0x75,0x05, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x38,
    0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x03, 0x81,0x06,
    0xC0, 0xC0
};
/* Report-only mouse with report ID 3. */
static const uint8_t DESC_MOUSE_ID3[] = {
    0x05,0x01, 0x09,0x02, 0xA1,0x01, 0x85,0x03, 0x09,0x01, 0xA1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x03, 0x15,0x00, 0x25,0x01,
    0x95,0x03, 0x75,0x01, 0x81,0x02,
    0x95,0x01, 0x75,0x05, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x38,
    0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x03, 0x81,0x06,
    0xC0, 0xC0
};
/* Mouse with 16-bit X/Y. */
static const uint8_t DESC_MOUSE_16[] = {
    0x05,0x01, 0x09,0x02, 0xA1,0x01, 0x09,0x01, 0xA1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x05, 0x15,0x00, 0x25,0x01,
    0x95,0x05, 0x75,0x01, 0x81,0x02,
    0x95,0x01, 0x75,0x03, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31,
    0x16,0x01,0x80, 0x26,0xFF,0x7F, 0x75,0x10, 0x95,0x02, 0x81,0x06,
    0x09,0x38, 0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x01, 0x81,0x06,
    0xC0, 0xC0
};
/* Mouse with packed 12-bit X/Y. */
static const uint8_t DESC_MOUSE_12[] = {
    0x05,0x01, 0x09,0x02, 0xA1,0x01, 0x09,0x01, 0xA1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x03, 0x15,0x00, 0x25,0x01,
    0x95,0x03, 0x75,0x01, 0x81,0x02,
    0x95,0x01, 0x75,0x05, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31,
    0x16,0x00,0xF8, 0x26,0xFF,0x07, 0x75,0x0C, 0x95,0x02, 0x81,0x06,
    0x09,0x38, 0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x01, 0x81,0x06,
    0xC0, 0xC0
};
/* NKRO keyboard: modifier byte + 120-bit key bitmap. */
static const uint8_t DESC_NKRO[] = {
    0x05,0x01, 0x09,0x06, 0xA1,0x01,
    0x05,0x07, 0x19,0xE0, 0x29,0xE7, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x08, 0x81,0x02,
    0x19,0x00, 0x29,0x77, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x78, 0x81,0x02,
    0xC0
};
/* Single-interface receiver: report ID 1 = keyboard, ID 2 = mouse. */
static const uint8_t DESC_RECEIVER[] = {
    0x05,0x01, 0x09,0x06, 0xA1,0x01, 0x85,0x01,
    0x05,0x07, 0x19,0xE0, 0x29,0xE7, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x08, 0x81,0x02,
    0x95,0x01, 0x75,0x08, 0x81,0x03,
    0x95,0x06, 0x75,0x08, 0x15,0x00, 0x25,0x65,
    0x19,0x00, 0x29,0x65, 0x81,0x00,
    0xC0,
    0x05,0x01, 0x09,0x02, 0xA1,0x01, 0x85,0x02, 0x09,0x01, 0xA1,0x00,
    0x05,0x09, 0x19,0x01, 0x29,0x03, 0x15,0x00, 0x25,0x01,
    0x95,0x03, 0x75,0x01, 0x81,0x02,
    0x95,0x01, 0x75,0x05, 0x81,0x03,
    0x05,0x01, 0x09,0x30, 0x09,0x31, 0x09,0x38,
    0x15,0x81, 0x25,0x7F, 0x75,0x08, 0x95,0x03, 0x81,0x06,
    0xC0, 0xC0
};

static void test_boot_keyboard(void) {
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0x03, 0x01, 0x01);
    cfg_hid(&c, (int)sizeof(DESC_BOOT_KB));
    cfg_ep(&c, 0x81, 0x03, 8, 10);
    cfg_finish(&c);

    KbmHidInventory inv;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == 0);
    CHECK(inv.candidate_count == 1);
    CHECK(inv.best_keyboard == 0);
    CHECK(inv.best_mouse == -1);
    const KbmHidCandidate *k = &inv.candidates[0];
    CHECK(k->kind == KBM_HID_KIND_KEYBOARD);
    CHECK(k->flags & KBM_HID_CAND_BOOT);
    CHECK(k->flags & KBM_HID_CAND_SELECTED_KB);
    CHECK(k->report_desc_len == sizeof(DESC_BOOT_KB));
    CHECK(k->endpoint_count == 1 && k->best_endpoint == 0);
    CHECK(k->endpoints[0].address == 0x81);
    CHECK(k->endpoints[0].max_packet == 8);
    CHECK(k->endpoints[0].interval == 10);
    CHECK(k->score_keyboard > k->score_mouse);

    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_BOOT_KB,
                                          sizeof(DESC_BOOT_KB), &map) == 0);
    CHECK(map.has_keyboard && !map.has_mouse && !map.has_report_id);
    CHECK(map.max_input_bytes == 8);

    uint8_t out[8];
    const uint8_t rep[8] = {0x03, 0, 0x04, 0x05, 0x04, 0, 0, 0}; /* dup key */
    CHECK(kbm_hid_decode_keyboard(&map, rep, 8, out) == 1);
    CHECK(out[0] == 0x03 && out[1] == 0);
    CHECK(out[2] == 0x04 && out[3] == 0x05 && out[4] == 0);
    /* Modifier inside the array folds into the modifier byte. */
    const uint8_t rep2[8] = {0, 0, 0xE1, 0x04, 0, 0, 0, 0};
    CHECK(kbm_hid_decode_keyboard(&map, rep2, 8, out) == 1);
    CHECK(out[0] == 0x02 && out[2] == 0x04);
    /* ErrorRollOver fills all slots. */
    const uint8_t rep3[8] = {0, 0, 0x01, 0x01, 0x01, 0, 0, 0};
    CHECK(kbm_hid_decode_keyboard(&map, rep3, 8, out) == 1);
    CHECK(out[2] == 0x01 && out[7] == 0x01);
    /* Truncated report and mouse decode on a keyboard map. */
    /* v13 partial decode: short report keeps the decoded half. */
    CHECK(kbm_hid_decode_keyboard(&map, rep, 4, out) == 1);
    CHECK(out[0] == 0x03 && out[2] == 0x04 && out[3] == 0x05);
    uint8_t mout[4];
    CHECK(kbm_hid_decode_mouse(&map, rep, 8, mout) == 0);
}

static void test_boot_mouse(void) {
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0x03, 0x01, 0x02);
    cfg_hid(&c, (int)sizeof(DESC_BOOT_MOUSE));
    cfg_ep(&c, 0x81, 0x03, 4, 1);
    cfg_finish(&c);

    KbmHidInventory inv;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == 0);
    CHECK(inv.best_mouse == 0 && inv.best_keyboard == -1);
    CHECK(inv.candidates[0].kind == KBM_HID_KIND_MOUSE);
    CHECK(inv.candidates[0].flags & KBM_HID_CAND_BOOT);

    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_BOOT_MOUSE,
                                          sizeof(DESC_BOOT_MOUSE),
                                          &map) == 0);
    CHECK(map.has_mouse && !map.has_keyboard);
    uint8_t out[4];
    const uint8_t rep[4] = {0x05, 0xFE, 0x02, 0xFF};
    CHECK(kbm_hid_decode_mouse(&map, rep, 4, out) == 1);
    CHECK(out[0] == 0x05);
    CHECK((int8_t)out[1] == -2 && (int8_t)out[2] == 2);
    CHECK((int8_t)out[3] == -1);
    CHECK(kbm_hid_decode_mouse(&map, rep, 2, out) == 1); /* buttons+dx partial */
    CHECK(out[0] == 0x05 && (int8_t)out[1] == -2 && out[2] == 0);
}

static void test_single_receiver(void) {
    /* One report-only interface carrying both functions via report IDs. */
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0x03, 0x00, 0x00);
    cfg_hid(&c, (int)sizeof(DESC_RECEIVER));
    cfg_ep(&c, 0x81, 0x03, 16, 1);
    cfg_finish(&c);

    KbmHidInventory inv;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == 0);
    CHECK(inv.best_keyboard == 0 && inv.best_mouse == 0);
    CHECK(inv.flags & KBM_HID_INV_SINGLE_RECEIVER);
    CHECK(inv.flags & KBM_HID_INV_SINGLE_INTERFACE);
    CHECK(!(inv.flags & KBM_HID_INV_COMPOSITE));
    CHECK(inv.candidates[0].flags & KBM_HID_CAND_REPORT_ONLY);
    CHECK(!(inv.candidates[0].flags & KBM_HID_CAND_IGNORED));

    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_RECEIVER,
                                          sizeof(DESC_RECEIVER), &map) == 0);
    CHECK(map.has_report_id && map.has_keyboard && map.has_mouse);
    CHECK(map.max_input_bytes == 9);

    uint8_t kout[8], mout[4];
    const uint8_t krep[9] = {0x01, 0x01, 0, 0x04, 0, 0, 0, 0, 0};
    CHECK(kbm_hid_decode_keyboard(&map, krep, 9, kout) == 1);
    CHECK(kout[0] == 0x01 && kout[2] == 0x04);
    CHECK(kbm_hid_decode_mouse(&map, krep, 9, mout) == 0);
    const uint8_t mrep[5] = {0x02, 0x01, 0x05, 0xFB, 0x01};
    CHECK(kbm_hid_decode_mouse(&map, mrep, 5, mout) == 1);
    CHECK(mout[0] == 0x01 && (int8_t)mout[1] == 5);
    CHECK((int8_t)mout[2] == -5 && (int8_t)mout[3] == 1);
    CHECK(kbm_hid_decode_keyboard(&map, mrep, 5, kout) == 0);

    /* Two-interface wireless receiver: composite + single receiver. */
    Cfg c2; cfg_init(&c2);
    cfg_iface(&c2, 0, 0, 0x03, 0x01, 0x01);
    cfg_hid(&c2, (int)sizeof(DESC_BOOT_KB));
    cfg_ep(&c2, 0x81, 0x03, 8, 10);
    cfg_iface(&c2, 1, 0, 0x03, 0x01, 0x02);
    cfg_hid(&c2, (int)sizeof(DESC_BOOT_MOUSE));
    cfg_ep(&c2, 0x82, 0x03, 4, 1);
    cfg_finish(&c2);
    CHECK(kbm_hid_parse_config(c2.buf, c2.len, &inv) == 0);
    CHECK(inv.best_keyboard == 0 && inv.best_mouse == 1);
    CHECK(inv.flags & KBM_HID_INV_COMPOSITE);
    CHECK(inv.flags & KBM_HID_INV_SINGLE_RECEIVER);
    CHECK(!(inv.flags & KBM_HID_INV_SINGLE_INTERFACE));
}

static void test_composite_macro(void) {
    /* Vendor/macro interface first, real mouse as second interface. */
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0xFF, 0x00, 0x00);
    cfg_ep(&c, 0x81, 0x03, 64, 1);
    cfg_iface(&c, 1, 0, 0x03, 0x01, 0x02);
    cfg_hid(&c, (int)sizeof(DESC_BOOT_MOUSE));
    cfg_ep(&c, 0x82, 0x03, 4, 1);
    cfg_finish(&c);

    KbmHidInventory inv;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == 0);
    CHECK(inv.best_mouse == 1);
    CHECK(inv.candidates[0].kind == KBM_HID_KIND_VENDOR);
    CHECK(inv.candidates[0].flags & KBM_HID_CAND_IGNORED);
    CHECK(inv.ignored_count == 1);

    /* Boot kb + boot mouse + surplus report-only HID = macro suspect. */
    Cfg c2; cfg_init(&c2);
    cfg_iface(&c2, 0, 0, 0x03, 0x01, 0x01);
    cfg_hid(&c2, (int)sizeof(DESC_BOOT_KB));
    cfg_ep(&c2, 0x81, 0x03, 8, 10);
    cfg_iface(&c2, 1, 0, 0x03, 0x01, 0x02);
    cfg_hid(&c2, (int)sizeof(DESC_BOOT_MOUSE));
    cfg_ep(&c2, 0x82, 0x03, 4, 1);
    cfg_iface(&c2, 2, 0, 0x03, 0x00, 0x00);
    cfg_hid(&c2, 64);
    cfg_ep(&c2, 0x83, 0x03, 64, 1);
    cfg_finish(&c2);
    CHECK(kbm_hid_parse_config(c2.buf, c2.len, &inv) == 0);
    CHECK(inv.best_keyboard == 0 && inv.best_mouse == 1);
    /* Extra report-only iface is suspect but not ignored: it may be the
     * NKRO interface of a gaming keyboard (HID review H14). */
    CHECK(!(inv.candidates[2].flags & KBM_HID_CAND_IGNORED));
    CHECK(inv.candidates[2].flags & KBM_HID_CAND_MACRO_SUSPECT);

    /* Vendor-only device: nothing selectable. */
    Cfg c3; cfg_init(&c3);
    cfg_iface(&c3, 0, 0, 0xFF, 0x00, 0x00);
    cfg_ep(&c3, 0x81, 0x03, 64, 1);
    cfg_finish(&c3);
    CHECK(kbm_hid_parse_config(c3.buf, c3.len, &inv) == 0);
    CHECK(inv.best_keyboard == -1 && inv.best_mouse == -1);
}

static void test_multiple_endpoints(void) {
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0x03, 0x01, 0x02);
    cfg_hid(&c, (int)sizeof(DESC_BOOT_MOUSE));
    cfg_ep(&c, 0x01, 0x03, 8, 1);   /* interrupt OUT: not stored */
    cfg_ep(&c, 0x82, 0x02, 64, 0);  /* bulk IN: not stored       */
    cfg_ep(&c, 0x83, 0x03, 4, 10);  /* interrupt IN, slow        */
    cfg_ep(&c, 0x84, 0x03, 8, 1);   /* interrupt IN, fast: best  */
    cfg_finish(&c);

    KbmHidInventory inv;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == 0);
    const KbmHidCandidate *m = &inv.candidates[0];
    CHECK(m->total_endpoint_count == 4);
    CHECK(m->endpoint_count == 2);
    CHECK(m->flags & KBM_HID_CAND_MULTI_EP);
    CHECK(m->best_endpoint == 1);
    CHECK(m->endpoints[m->best_endpoint].address == 0x84);
    CHECK(m->endpoints[m->best_endpoint].interval == 1);
}

static void test_report_only_mouse_id(void) {
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0x03, 0x00, 0x00);
    cfg_hid(&c, (int)sizeof(DESC_MOUSE_ID3));
    cfg_ep(&c, 0x81, 0x03, 8, 1);
    cfg_finish(&c);

    KbmHidInventory inv;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == 0);
    CHECK(inv.best_mouse == 0);
    CHECK(inv.candidates[0].flags & KBM_HID_CAND_REPORT_ONLY);
    CHECK(inv.candidates[0].score_mouse >= 40);

    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_MOUSE_ID3,
                                          sizeof(DESC_MOUSE_ID3), &map) == 0);
    CHECK(map.has_report_id && map.has_mouse && !map.has_keyboard);
    uint8_t out[4];
    const uint8_t rep[5] = {0x03, 0x05, 0xFE, 0x02, 0xFF};
    CHECK(kbm_hid_decode_mouse(&map, rep, 5, out) == 1);
    CHECK(out[0] == 0x05 && (int8_t)out[1] == -2);
    CHECK((int8_t)out[2] == 2 && (int8_t)out[3] == -1);
    const uint8_t wrong_id[5] = {0x04, 0x05, 0xFE, 0x02, 0xFF};
    CHECK(kbm_hid_decode_mouse(&map, wrong_id, 5, out) == 0);
}

static void test_mouse_16_and_12(void) {
    KbmHidReportMap map;
    uint8_t out[4];
    CHECK(kbm_hid_parse_report_descriptor(DESC_MOUSE_16,
                                          sizeof(DESC_MOUSE_16), &map) == 0);
    CHECK(map.max_input_bytes == 6);
    /* buttons=0x03, X=+300, Y=-300, wheel=-5 -> clamped axes. */
    const uint8_t rep[6] = {0x03, 0x2C, 0x01, 0xD4, 0xFE, 0xFB};
    CHECK(kbm_hid_decode_mouse(&map, rep, 6, out) == 1);
    CHECK(out[0] == 0x03);
    CHECK((int8_t)out[1] == 127 && (int8_t)out[2] == -127);
    CHECK((int8_t)out[3] == -5);
    /* v17 vector clamp: (300,200) scales to (127,84), never (127,127);
     * the remainder vector is carried to the next report. */
    {
        KbmHidMouseState st = {0};
        const uint8_t repv[6] = {0x00, 0x2C, 0x01, 0xC8, 0x00, 0x00}; /* 300,200 */
        CHECK(kbm_hid_decode_mouse_ex(&map, repv, 6, out, NULL, &st) == 1);
        CHECK((int8_t)out[1] == 127 && (int8_t)out[2] == 84);
        const uint8_t rep0[6] = {0,0,0,0,0,0};
        CHECK(kbm_hid_decode_mouse_ex(&map, rep0, 6, out, NULL, &st) == 1);
        CHECK((int8_t)out[1] == 127 && (int8_t)out[2] == 85);
        CHECK(kbm_hid_decode_mouse_ex(&map, rep0, 6, out, NULL, &st) == 1);
        CHECK((int8_t)out[1] == 46 && (int8_t)out[2] == 31);
    }
    /* Small 16-bit deltas pass through exactly. */
    const uint8_t rep2[6] = {0x00, 0xFB, 0xFF, 0x07, 0x00, 0x00};
    CHECK(kbm_hid_decode_mouse(&map, rep2, 6, out) == 1);
    CHECK((int8_t)out[1] == -5 && (int8_t)out[2] == 7);

    CHECK(kbm_hid_parse_report_descriptor(DESC_MOUSE_12,
                                          sizeof(DESC_MOUSE_12), &map) == 0);
    CHECK(map.max_input_bytes == 5);
    /* buttons=2, X=-100 (12-bit), Y=+50 (12-bit), wheel=3. */
    const uint8_t rep3[5] = {0x02, 0x9C, 0x2F, 0x03, 0x03};
    CHECK(kbm_hid_decode_mouse(&map, rep3, 5, out) == 1);
    CHECK(out[0] == 0x02);
    CHECK((int8_t)out[1] == -100 && (int8_t)out[2] == 50);
    CHECK((int8_t)out[3] == 3);
}

static void test_nkro(void) {
    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_NKRO,
                                          sizeof(DESC_NKRO), &map) == 0);
    CHECK(map.has_keyboard && map.max_input_bytes == 16);
    CHECK(map.field_count == 128);

    uint8_t rep[16];
    memset(rep, 0, sizeof(rep));
    rep[0] = 0x02; /* left shift */
    const uint8_t usages[4] = {0x04, 0x16, 0x28, 0x3A}; /* A S Enter F1 */
    for (int i = 0; i < 4; i++)
        rep[1 + usages[i] / 8] |= (uint8_t)(1u << (usages[i] % 8));
    uint8_t out[8];
    CHECK(kbm_hid_decode_keyboard(&map, rep, 16, out) == 1);
    CHECK(out[0] == 0x02 && out[1] == 0);
    CHECK(out[2] == 0x04 && out[3] == 0x16);
    CHECK(out[4] == 0x28 && out[5] == 0x3A && out[6] == 0);

    /* More than six keys: first six in bitmap order are kept. */
    memset(rep, 0, sizeof(rep));
    for (int u = 0x04; u <= 0x0B; u++)
        rep[1 + u / 8] |= (uint8_t)(1u << (u % 8));
    CHECK(kbm_hid_decode_keyboard(&map, rep, 16, out) == 1);
    CHECK(out[2] == 0x04 && out[7] == 0x09);
}

static void test_alt_setting(void) {
    /* Alt 0 has no endpoint; alt 1 is the usable fallback. */
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0x03, 0x01, 0x01);
    cfg_hid(&c, (int)sizeof(DESC_BOOT_KB));
    cfg_iface(&c, 0, 1, 0x03, 0x01, 0x01);
    cfg_hid(&c, (int)sizeof(DESC_BOOT_KB));
    cfg_ep(&c, 0x81, 0x03, 8, 10);
    cfg_finish(&c);

    KbmHidInventory inv;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == 0);
    CHECK(inv.candidate_count == 2);
    CHECK(inv.best_keyboard == 1);
    CHECK(inv.candidates[1].alt_setting == 1);
    CHECK(inv.candidates[1].flags & KBM_HID_CAND_ALT);
    CHECK(inv.candidates[1].score_keyboard >
          inv.candidates[0].score_keyboard);

    /* Both usable (alt 1 listed first): alt 0 still wins on score. */
    Cfg c2; cfg_init(&c2);
    cfg_iface(&c2, 0, 1, 0x03, 0x01, 0x01);
    cfg_hid(&c2, (int)sizeof(DESC_BOOT_KB));
    cfg_ep(&c2, 0x81, 0x03, 8, 10);
    cfg_iface(&c2, 0, 0, 0x03, 0x01, 0x01);
    cfg_hid(&c2, (int)sizeof(DESC_BOOT_KB));
    cfg_ep(&c2, 0x81, 0x03, 8, 10);
    cfg_finish(&c2);
    CHECK(kbm_hid_parse_config(c2.buf, c2.len, &inv) == 0);
    CHECK(inv.best_keyboard == 1);
    CHECK(inv.candidates[inv.best_keyboard].alt_setting == 0);
}

static void test_invalid(void) {
    KbmHidInventory inv;
    KbmHidReportMap map;

    /* NULL / empty. */
    CHECK(kbm_hid_parse_config(NULL, 9, &inv) < 0);
    CHECK(kbm_hid_parse_report_descriptor(NULL, 1, &map) < 0);

    /* Config: wTotalLength beyond the buffer. */
    Cfg c; cfg_init(&c);
    cfg_iface(&c, 0, 0, 0x03, 0x01, 0x01);
    cfg_ep(&c, 0x81, 0x03, 8, 10);
    cfg_finish(&c);
    CHECK(kbm_hid_parse_config(c.buf, c.len - 3, &inv) ==
          KBM_HID_ERR_TRUNCATED);
    /* Config: zero-length sub-descriptor. */
    c.buf[9] = 0;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == KBM_HID_ERR_INVALID);
    /* Config: not a configuration descriptor. */
    c.buf[9] = 9; c.buf[1] = 0x04;
    CHECK(kbm_hid_parse_config(c.buf, c.len, &inv) == KBM_HID_ERR_INVALID);

    /* Report descriptor: truncated item data. */
    const uint8_t trunc1[] = {0x05};
    CHECK(kbm_hid_parse_report_descriptor(trunc1, sizeof(trunc1), &map) ==
          KBM_HID_ERR_TRUNCATED);
    /* Report descriptor: unbalanced collection (missing End). */
    CHECK(kbm_hid_parse_report_descriptor(DESC_BOOT_MOUSE,
                                          sizeof(DESC_BOOT_MOUSE) - 1,
                                          &map) == KBM_HID_ERR_INVALID);
    /* Report descriptor: Input with report size 0. */
    const uint8_t zero_size[] = {
        0x05,0x01, 0x09,0x06, 0xA1,0x01, 0x75,0x00, 0x95,0x01, 0x81,0x02, 0xC0
    };
    CHECK(kbm_hid_parse_report_descriptor(zero_size, sizeof(zero_size),
                                          &map) == KBM_HID_ERR_INVALID);
    /* Report descriptor: truncated long item. */
    const uint8_t long_trunc[] = {0xFE, 0x05, 0x01, 0xAA};
    CHECK(kbm_hid_parse_report_descriptor(long_trunc, sizeof(long_trunc),
                                          &map) == KBM_HID_ERR_TRUNCATED);
    /* Report descriptor: absurd report count. */
    const uint8_t huge[] = {
        0x05,0x07, 0x19,0x00, 0x29,0xFF, 0x75,0x01,
        0x96,0xFF,0xFF, 0x81,0x02
    };
    CHECK(kbm_hid_parse_report_descriptor(huge, sizeof(huge), &map) < 0);
}

/* v21: int32 decode keeps a 400,200 flick whole, no carry ghost after. */
static void test_mouse_i32_flick(void) {
    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(DESC_MOUSE_16,
                                          sizeof(DESC_MOUSE_16), &map) == 0);
    CHECK(map.max_input_bytes > 4); /* rich descriptor */
    uint8_t buttons = 0; int32_t dx = 0, dy = 0, wheel = 0, hw = 0;
    /* buttons=0, pad, X=400 (0x0190), Y=200 (0x00c8), wheel=0 */
    const uint8_t flick[6] = {0x00, 0x90, 0x01, 0xc8, 0x00, 0x00};
    CHECK(kbm_hid_decode_mouse_i32(&map, flick, sizeof(flick),
                                   &buttons, &dx, &dy, &wheel, &hw) == 1);
    CHECK(dx == 400 && dy == 200 && wheel == 0);
    const uint8_t still[6] = {0, 0, 0, 0, 0, 0};
    CHECK(kbm_hid_decode_mouse_i32(&map, still, sizeof(still),
                                   &buttons, &dx, &dy, &wheel, &hw) == 1);
    CHECK(dx == 0 && dy == 0); /* no carry ghost */
    /* Legacy wrapper still clamps+carries for old callers. */
    KbmHidMouseState st = {0, 0, 0, 0};
    uint8_t out[4]; int8_t hw8 = 0;
    CHECK(kbm_hid_decode_mouse_ex(&map, flick, sizeof(flick), out, &hw8, &st) == 1);
    CHECK((int8_t)out[1] == 127 && (int8_t)out[2] == 63); /* vector-scaled */
    CHECK(st.carry_x != 0 || st.carry_y != 0);
}


/* v22: mouse protocol choice. Report protocol is preferred whenever the
 * descriptor decodes X/Y (16/12/8-bit), so deltas are not clipped at
 * +-127 and extra buttons survive; boot is the fallback for a missing or
 * undecodable descriptor, and a shared kb+mouse interface only switches
 * when both halves decode. */
static void test_protocol_choice(void) {
    KbmHidReportMap map;
    KbmHidCandidate cand;
    memset(&cand, 0, sizeof(cand));
    int bx = 0, by = 0;

    CHECK(kbm_hid_parse_report_descriptor(DESC_MOUSE_16,
                                          sizeof(DESC_MOUSE_16), &map) == 0);
    CHECK(kbm_hid_mouse_xy_bits(&map, &bx, &by) == 1 && bx == 16 && by == 16);
    CHECK(kbm_hid_choose_mouse_protocol(&cand, &map, 1, 0) == 1);
    /* 16-bit delta survives whole in report protocol (no +-127 clip). */
    uint8_t buttons = 0; int32_t dx = 0, dy = 0, wheel = 0, hw = 0;
    const uint8_t flick[6] = {0x10, 0xF4, 0x01, 0x0C, 0xFE, 0x01}; /* dx=500 dy=-500 */
    CHECK(kbm_hid_decode_mouse_i32(&map, flick, sizeof(flick),
                                   &buttons, &dx, &dy, &wheel, &hw) == 1);
    CHECK(dx == 500 && dy == -500 && buttons == 0x10);

    CHECK(kbm_hid_parse_report_descriptor(DESC_MOUSE_12,
                                          sizeof(DESC_MOUSE_12), &map) == 0);
    CHECK(kbm_hid_mouse_xy_bits(&map, &bx, &by) == 1 && bx == 12 && by == 12);
    CHECK(kbm_hid_choose_mouse_protocol(&cand, &map, 1, 0) == 1);

    /* Valid 8-bit boot descriptor: report still preferred (buttons). */
    CHECK(kbm_hid_parse_report_descriptor(DESC_BOOT_MOUSE,
                                          sizeof(DESC_BOOT_MOUSE), &map) == 0);
    CHECK(kbm_hid_mouse_xy_bits(&map, &bx, &by) == 1 && bx == 8 && by == 8);
    CHECK(kbm_hid_choose_mouse_protocol(&cand, &map, 1, 0) == 1);

    /* No descriptor / invalid map: boot fallback. */
    CHECK(kbm_hid_choose_mouse_protocol(&cand, NULL, 0, 0) == 0);
    CHECK(kbm_hid_choose_mouse_protocol(&cand, &map, 0, 0) == 0);
    CHECK(kbm_hid_choose_mouse_protocol(NULL, NULL, 0, 0) == 0);
    CHECK(kbm_hid_mouse_xy_bits(NULL, &bx, &by) == 0);

    /* Keyboard-only descriptor is not a mouse: boot. */
    CHECK(kbm_hid_parse_report_descriptor(DESC_BOOT_KB,
                                          sizeof(DESC_BOOT_KB), &map) == 0);
    CHECK(kbm_hid_mouse_xy_bits(&map, &bx, &by) == 0);
    CHECK(kbm_hid_choose_mouse_protocol(&cand, &map, 1, 0) == 0);

    /* Report-only candidate always uses report protocol. */
    cand.flags |= KBM_HID_CAND_REPORT_ONLY;
    CHECK(kbm_hid_choose_mouse_protocol(&cand, NULL, 0, 0) == 1);
    cand.flags = 0;

    /* Shared interface: mouse-only descriptor stays boot (keyboard half
     * would break); kb+mouse descriptor switches to report. */
    CHECK(kbm_hid_parse_report_descriptor(DESC_MOUSE_16,
                                          sizeof(DESC_MOUSE_16), &map) == 0);
    CHECK(kbm_hid_choose_mouse_protocol(&cand, &map, 1, 1) == 0);
    CHECK(kbm_hid_parse_report_descriptor(DESC_RECEIVER,
                                          sizeof(DESC_RECEIVER), &map) == 0);
    CHECK(map.has_keyboard && map.has_mouse);
    CHECK(kbm_hid_choose_mouse_protocol(&cand, &map, 1, 1) == 1);
}

int main(void) {
    test_boot_keyboard();
    test_boot_mouse();
    test_single_receiver();
    test_composite_macro();
    test_multiple_endpoints();
    test_report_only_mouse_id();
    test_mouse_16_and_12();
    test_nkro();
    test_alt_setting();
    test_invalid();
    test_mouse_i32_flick();
    test_protocol_choice();
    printf("%s: %d checks, %d failures\n",
           failures ? "FAIL" : "OK", checks, failures);
    return failures ? 1 : 0;
}

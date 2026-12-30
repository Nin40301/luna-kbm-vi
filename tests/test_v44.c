/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v44 tests: receiver resync decision (held + silence,
 * rate limit, attempt cap/escalation, reset on real report),
 * GET_REPORT parameters, response classification, report-ID lookup
 * and mouse-motion zeroing. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v44.h"

static int checks, fails;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

#define SEC 1000000000ull

/* Report-ID keyboard: input ID 1 (modifiers + 6 key slots). */
static const uint8_t desc_kb_id[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,
    0x85, 0x01,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65,
    0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
    0xC0
};

/* Report-ID mouse: input ID 2, 5 buttons + pad, X/Y/wheel 8-bit. */
static const uint8_t desc_mouse_id[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01,
    0x09, 0x01, 0xA1, 0x00,
    0x85, 0x02,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x05,
    0x15, 0x00, 0x25, 0x01, 0x95, 0x05, 0x75, 0x01, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x03, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38,
    0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
    0xC0, 0xC0
};

/* Boot keyboard, no report IDs. */
static const uint8_t desc_kb_boot[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x03,
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65,
    0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
    0xC0
};

int main(void) {
    KbmV44Resync st;
    const uint64_t last = 100 * SEC;

    /* --- decision edges --- */
    kbm_v44_init(&st);
    CHECK(st.attempts == 0 && st.ok == 0 && st.fail == 0 &&
          st.consec_fail == 0 && !st.escalated && !st.last_attempt_ns);
    CHECK(kbm_v44_decide(&st, 0, last, last + 10 * SEC, 1) == KBM_V44_NONE);
    CHECK(kbm_v44_decide(&st, 1, last, last + 10 * SEC, 0) == KBM_V44_NONE);
    CHECK(kbm_v44_decide(&st, 1, 0, last + 10 * SEC, 1) == KBM_V44_NONE);
    CHECK(kbm_v44_decide(&st, 1, last, last, 1) == KBM_V44_NONE);
    CHECK(kbm_v44_decide(&st, 1, last, last - SEC, 1) == KBM_V44_NONE);
    /* silence must exceed 2 s, exactly 2 s is still a legit hold */
    CHECK(kbm_v44_decide(&st, 1, last, last + 2 * SEC, 1) == KBM_V44_NONE);
    CHECK(kbm_v44_decide(&st, 1, last, last + 2 * SEC + 1, 1) ==
          KBM_V44_GET_REPORT);
    CHECK(kbm_v44_decide(NULL, 1, last, last + 10 * SEC, 1) == KBM_V44_NONE);
    kbm_v44_init(NULL);
    kbm_v44_note_attempt(NULL, last, 1);
    kbm_v44_note_real_report(NULL);

    /* --- rate limit: minimum 1 s between attempts --- */
    kbm_v44_init(&st);
    uint64_t t = last + 3 * SEC;
    CHECK(kbm_v44_decide(&st, 1, last, t, 1) == KBM_V44_GET_REPORT);
    kbm_v44_note_attempt(&st, t, 0); /* stall: counted, non-fatal */
    CHECK(st.attempts == 1 && st.fail == 1 && st.ok == 0 &&
          st.consec_fail == 1 && st.last_attempt_ns == t);
    CHECK(kbm_v44_decide(&st, 1, last, t + SEC / 2, 1) == KBM_V44_NONE);
    CHECK(kbm_v44_decide(&st, 1, last, t + SEC - 1, 1) == KBM_V44_NONE);
    CHECK(kbm_v44_decide(&st, 1, last, t + SEC, 1) == KBM_V44_GET_REPORT);

    /* --- attempt cap: 5 consecutive failures escalate once --- */
    kbm_v44_init(&st);
    t = last + 3 * SEC;
    for (int i = 0; i < KBM_V44_MAX_CONSEC_FAIL; ++i) {
        CHECK(kbm_v44_decide(&st, 1, last, t, 1) == KBM_V44_GET_REPORT);
        kbm_v44_note_attempt(&st, t, 0);
        t += SEC;
    }
    CHECK(st.attempts == 5 && st.fail == 5 && st.consec_fail == 5);
    CHECK(kbm_v44_decide(&st, 1, last, t, 1) == KBM_V44_ESCALATE);
    CHECK(st.escalated == 1);
    CHECK(kbm_v44_decide(&st, 1, last, t + 60 * SEC, 1) == KBM_V44_NONE);
    /* a real report resets streak/latch/rate limit, counters stay */
    kbm_v44_note_real_report(&st);
    CHECK(st.consec_fail == 0 && !st.escalated && !st.last_attempt_ns);
    CHECK(st.attempts == 5 && st.fail == 5);
    CHECK(kbm_v44_decide(&st, 1, last, t + 61 * SEC, 1) ==
          KBM_V44_GET_REPORT);

    /* --- success clears the streak; release ends the episode --- */
    kbm_v44_init(&st);
    t = last + 3 * SEC;
    kbm_v44_note_attempt(&st, t, 0);
    kbm_v44_note_attempt(&st, t + SEC, 0);
    CHECK(st.consec_fail == 2);
    kbm_v44_note_attempt(&st, t + 2 * SEC, 1);
    CHECK(st.ok == 1 && st.consec_fail == 0 && !st.escalated);
    kbm_v44_note_attempt(&st, t + 3 * SEC, 0);
    kbm_v44_note_attempt(&st, t + 4 * SEC, 0);
    CHECK(kbm_v44_decide(&st, 0, last, t + 30 * SEC, 1) == KBM_V44_NONE);
    CHECK(st.consec_fail == 0 && !st.escalated);

    /* --- GET_REPORT parameters --- */
    uint8_t breq = 0;
    CHECK(kbm_v44_get_report_wvalue(0, &breq) == 0x0100 && breq == 0x01);
    CHECK(kbm_v44_get_report_wvalue(2, &breq) == 0x0102 && breq == 0x01);
    CHECK(kbm_v44_get_report_wvalue(0xFF, NULL) == 0x01FF);

    /* --- response classification --- */
    const uint8_t zero8[8] = {0};
    const uint8_t id_zero[8] = {1, 0, 0, 0, 0, 0, 0, 0};
    const uint8_t id_key[8] = {1, 0, 0, 0x1A, 0, 0, 0, 0}; /* W held */
    const uint8_t boot_key[8] = {0, 0, 0x1A, 0, 0, 0, 0, 0};
    const uint8_t id_only[1] = {2};
    CHECK(kbm_v44_classify(-1, id_key, 8, 1) == KBM_V44_RESP_ERROR);
    CHECK(kbm_v44_classify(0, id_key, -1, 1) == KBM_V44_RESP_ERROR);
    CHECK(kbm_v44_classify(0, NULL, 8, 1) == KBM_V44_RESP_ERROR);
    CHECK(kbm_v44_classify(0, zero8, 0, 0) == KBM_V44_RESP_EMPTY);
    CHECK(kbm_v44_classify(0, zero8, 8, 0) == KBM_V44_RESP_EMPTY);
    CHECK(kbm_v44_classify(0, id_zero, 8, 1) == KBM_V44_RESP_EMPTY);
    CHECK(kbm_v44_classify(0, id_only, 1, 1) == KBM_V44_RESP_EMPTY);
    CHECK(kbm_v44_classify(0, id_key, 8, 1) == KBM_V44_RESP_STATE);
    CHECK(kbm_v44_classify(0, boot_key, 8, 0) == KBM_V44_RESP_STATE);
    /* without the ID flag the ID byte itself is payload state */
    CHECK(kbm_v44_classify(0, id_zero, 8, 0) == KBM_V44_RESP_STATE);
    CHECK(!strcmp(kbm_v44_resp_name(KBM_V44_RESP_EMPTY), "released"));
    CHECK(!strcmp(kbm_v44_resp_name(KBM_V44_RESP_STATE), "held"));
    CHECK(!strcmp(kbm_v44_resp_name(KBM_V44_RESP_ERROR), "error"));

    /* --- report-ID lookup from descriptor maps --- */
    KbmHidReportMap map;
    CHECK(kbm_hid_parse_report_descriptor(desc_kb_id, sizeof(desc_kb_id),
                                          &map) == KBM_HID_OK);
    CHECK(map.has_keyboard && map.has_report_id);
    CHECK(kbm_v44_report_id(&map, 1) == 1);
    CHECK(kbm_v44_report_id(&map, 2) == 0); /* no mouse fields proven */
    CHECK(kbm_hid_parse_report_descriptor(desc_mouse_id,
                                          sizeof(desc_mouse_id),
                                          &map) == KBM_HID_OK);
    CHECK(map.has_mouse && map.has_report_id);
    CHECK(kbm_v44_report_id(&map, 2) == 2);
    CHECK(kbm_v44_report_id(&map, 1) == 0);
    CHECK(kbm_hid_parse_report_descriptor(desc_kb_boot,
                                          sizeof(desc_kb_boot),
                                          &map) == KBM_HID_OK);
    CHECK(!map.has_report_id && kbm_v44_report_id(&map, 1) == 0);
    CHECK(kbm_v44_report_id(NULL, 1) == 0);

    /* --- mouse motion zeroing: descriptor layout --- */
    CHECK(kbm_hid_parse_report_descriptor(desc_mouse_id,
                                          sizeof(desc_mouse_id),
                                          &map) == KBM_HID_OK);
    uint8_t mrep[5] = {2, 0x05, 0x34, 0xF0, 0x01}; /* id,btn,dx,dy,wheel */
    CHECK(kbm_v44_zero_mouse_motion(&map, mrep, sizeof(mrep)) == 3);
    CHECK(mrep[0] == 2 && mrep[1] == 0x05);       /* buttons preserved */
    CHECK(mrep[2] == 0 && mrep[3] == 0 && mrep[4] == 0);

    /* --- mouse motion zeroing: boot layout / no map --- */
    uint8_t brep[4] = {0x03, 10, 0xFB, 0x01};
    CHECK(kbm_v44_zero_mouse_motion(NULL, brep, sizeof(brep)) == 3);
    CHECK(brep[0] == 0x03 && brep[1] == 0 && brep[2] == 0 && brep[3] == 0);
    CHECK(kbm_v44_zero_mouse_motion(NULL, NULL, 4) == 0);
    CHECK(kbm_v44_zero_mouse_motion(NULL, brep, 0) == 0);

    printf("test_v44: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

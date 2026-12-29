/* Validates the proposed APIs in patches/work (decode_both, mouse_ex). */
#include <stdio.h>
#include <string.h>
#include "patches/work/kbm_hidcompat.h"
#include "fixtures.h"
static int fails;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } \
                      else printf("OK %s\n", #c); } while (0)
int main(void) {
    KbmHidReportMap m; uint8_t k[8], ms[4]; int8_t hw = 0;
    KbmHidMouseState st; memset(&st, 0, sizeof(st));

    kbm_hid_parse_report_descriptor(FIX_COMBINED_KB_MOUSE, sizeof(FIX_COMBINED_KB_MOUSE), &m);
    const uint8_t rep[12] = {1,0,0x04,0,0,0,0,0, 1,5,(uint8_t)-3,1};
    int both = kbm_hid_decode_both(&m, rep, sizeof(rep), k, ms, &hw, &st);
    CHECK(both == 3 && k[2] == 0x04 && ms[0] == 1 && (int8_t)ms[1] == 5);

    kbm_hid_parse_report_descriptor(FIX_MOUSE_AC_PAN, sizeof(FIX_MOUSE_AC_PAN), &m);
    const uint8_t pan[4] = {0,1,2,(uint8_t)-1};
    memset(&st, 0, sizeof(st));
    CHECK(kbm_hid_decode_mouse_ex(&m, pan, sizeof(pan), ms, &hw, &st) == 1 && hw == -1);

    kbm_hid_parse_report_descriptor(FIX_MOUSE_16, sizeof(FIX_MOUSE_16), &m);
    const uint8_t flick[6] = {0,0x2C,0x01,0xD4,0xFE,0};      /* +300,-300 */
    const uint8_t idle[6] = {0,0,0,0,0,0};
    memset(&st, 0, sizeof(st));
    kbm_hid_decode_mouse_ex(&m, flick, sizeof(flick), ms, &hw, &st);
    CHECK((int8_t)ms[1] == 127 && (int8_t)ms[2] == -127);
    kbm_hid_decode_mouse_ex(&m, idle, sizeof(idle), ms, &hw, &st);
    CHECK((int8_t)ms[1] == 127 && (int8_t)ms[2] == -127);    /* carry drains */
    kbm_hid_decode_mouse_ex(&m, idle, sizeof(idle), ms, &hw, &st);
    CHECK((int8_t)ms[1] == 46 && (int8_t)ms[2] == -46);      /* 300=127+127+46 */
    printf("%s\n", fails ? "FAIL" : "OK patched API");
    return fails;
}

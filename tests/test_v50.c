/* v50: large HID descriptor/report caps (8192 B / 768 fields / 128 B). */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v50.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static uint8_t desc[9000];
static size_t n;
static void put(const uint8_t *b, size_t len) {
    memcpy(desc + n, b, len); n += len;
}
/* Keyboard collection: modifiers + NKRO bitmap usages 0..511
 * (512 variable 1-bit fields = 64 report bytes + modifier byte). */
static void kb_head(void) {
    static const uint8_t head[] = {
        0x05, 0x01,       /* usage page generic */
        0x09, 0x06,       /* usage keyboard */
        0xA1, 0x01,       /* collection application */
        0x05, 0x07,       /* usage page key codes */
        0x19, 0xE0,       /* usage min E0 */
        0x29, 0xE7,       /* usage max E7 */
        0x15, 0x00,       /* logical min 0 */
        0x25, 0x01,       /* logical max 1 */
        0x75, 0x01,       /* report size 1 */
        0x95, 0x08,       /* report count 8 */
        0x81, 0x02,       /* input variable */
    };
    put(head, sizeof(head));
}
static void nkro_bitmap(unsigned usages) {
    /* usage min 0, usage max usages-1 (2-byte), size 1, count usages */
    uint8_t b[] = {
        0x19, 0x00,
        0x2A, (uint8_t)((usages - 1) & 0xff), (uint8_t)((usages - 1) >> 8),
        0x15, 0x00, 0x25, 0x01,
        0x75, 0x01,
        0x96, (uint8_t)(usages & 0xff), (uint8_t)(usages >> 8),
        0x81, 0x02,
    };
    put(b, sizeof(b));
}
static void kb_tail(void) {
    static const uint8_t tail[] = { 0xC0 }; /* end collection */
    put(tail, sizeof(tail));
}

int main(void) {
    static KbmHidReportMap map;
    KbmV50State s; KbmV50Diag d;

    /* caps in force are the doubled v50 caps */
    CHECK(KBM_HID_MAX_DESC_BYTES == 8192);
    CHECK(KBM_HID_MAX_FIELDS == 768);
    CHECK(KBM_HID_MAX_REPORT_BYTES == 128);

    /* classify boundaries */
    CHECK(kbm_v50_classify(0, 0, 0) == KBM_V50_VERDICT_UNKNOWN);
    CHECK(kbm_v50_classify(4096, 384, 64) == KBM_V50_VERDICT_STANDARD);
    CHECK(kbm_v50_classify(4097, 10, 8) == KBM_V50_VERDICT_LARGE_OK);
    CHECK(kbm_v50_classify(100, 385, 8) == KBM_V50_VERDICT_LARGE_OK);
    CHECK(kbm_v50_classify(100, 10, 65) == KBM_V50_VERDICT_LARGE_OK);
    CHECK(kbm_v50_classify(8192, 768, 128) == KBM_V50_VERDICT_LARGE_OK);
    CHECK(kbm_v50_classify(8193, 10, 8) == KBM_V50_VERDICT_OVER_CAP);
    CHECK(kbm_v50_classify(100, 769, 8) == KBM_V50_VERDICT_OVER_CAP);
    CHECK(kbm_v50_classify(100, 10, 129) == KBM_V50_VERDICT_OVER_CAP);

    /* diag without state: unknown, caps reported, nothing invented */
    kbm_v50_diag(NULL, &d);
    CHECK(!strcmp(d.verdict, "unknown_no_descriptor"));
    CHECK(d.parsed == 0 && d.cap_desc == 8192 && d.cap_fields == 768 &&
          d.cap_report == 128 && !d.large_active);

    /* >384 fields: 512-usage NKRO bitmap + 8 modifiers = 520 fields,
     * report = 1 + 64 = 65 bytes (>64 old cap). v49 dropped fields
     * past 384 and truncated the report; v50 keeps all. */
    n = 0; kb_head(); nkro_bitmap(512); kb_tail();
    CHECK(kbm_hid_parse_report_descriptor(desc, n, &map) == KBM_HID_OK);
    CHECK(map.field_count == 520);
    CHECK(map.max_input_bytes == 65);
    CHECK(map.has_keyboard);
    /* a key past the old field cap decodes: usage 0x04 = A is bit 4
     * of the bitmap (byte 1+0); usage 500 is byte 1+62 bit 4 */
    {
        uint8_t rep[65]; KbmHidKeyboardState kb;
        memset(rep, 0, sizeof(rep));
        rep[1 + 500 / 8] |= (uint8_t)(1u << (500 % 8));
        CHECK(kbm_hid_decode_keyboard_full(&map, rep, sizeof(rep), &kb) == 1);
        /* usage 500 is not a bindable key code byte; decoder must not
         * crash and must report the truncated/unknown honestly */
        CHECK(kb.total >= 0);
        memset(rep, 0, sizeof(rep));
        rep[1] |= (uint8_t)(1u << 4); /* usage 4 = A */
        CHECK(kbm_hid_decode_keyboard_full(&map, rep, sizeof(rep), &kb) == 1);
        CHECK(kb.count == 1 && kb.keys[0] == 0x04);
    }
    kbm_v50_init(&s);
    kbm_v50_record(&s, (uint32_t)n, map.field_count, map.max_input_bytes, 1);
    kbm_v50_diag(&s, &d);
    CHECK(!strcmp(d.verdict, "large_accepted_v50") && d.large_active);
    CHECK(d.parsed == 1 && d.large_ok == 1 && d.max_fields == 520 &&
          d.max_report == 65);

    /* >4096-byte descriptor: pad with long items (skipped safely)
     * between head and bitmap; total >4096 and <8192 parses. */
    n = 0; kb_head();
    while (n < 5000) {
        uint8_t pad[3 + 200];
        pad[0] = 0xFE; pad[1] = 200; pad[2] = 0x00;
        memset(pad + 3, 0, 200);
        put(pad, sizeof(pad));
    }
    nkro_bitmap(64); kb_tail();
    CHECK(n > 4096 && n < 8192);
    CHECK(kbm_hid_parse_report_descriptor(desc, n, &map) == KBM_HID_OK);
    CHECK(map.field_count == 72 && map.has_keyboard);
    kbm_v50_record(&s, (uint32_t)n, map.field_count, map.max_input_bytes, 1);
    kbm_v50_diag(&s, &d);
    CHECK(d.max_desc_len == n && d.large_ok == 2);

    /* over the v50 descriptor cap: refused, named over_cap */
    CHECK(kbm_hid_parse_report_descriptor(desc, 8193, &map) ==
          KBM_HID_ERR_TOO_MANY);
    kbm_v50_record(&s, 8193, 0, 0, 0);
    kbm_v50_diag(&s, &d);
    CHECK(!strcmp(d.verdict, "over_v50_cap_refused") && d.over_cap == 1 &&
          !d.large_active);

    /* standard device stays standard; parse failure is not over_cap */
    kbm_v50_init(&s);
    kbm_v50_record(&s, 200, 40, 8, 1);
    kbm_v50_diag(&s, &d);
    CHECK(!strcmp(d.verdict, "standard_within_v49_caps") && d.large_ok == 0);
    kbm_v50_record(&s, 200, 0, 0, 0);
    kbm_v50_diag(&s, &d);
    CHECK(d.parse_fail == 1 && d.over_cap == 0);
    kbm_v50_record(NULL, 1, 1, 1, 1); /* NULL-safe */

    printf("test_v50: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

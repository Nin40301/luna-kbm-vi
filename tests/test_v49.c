/* v49: absolute pointer (trackball/trackpad/tablet) -> relative delta. */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v49.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

/* Map: buttons(8) + absolute X u16 0..32767 + Y u16 0..32767,
 * optional tip switch bit after Y. Report: [btn][x lo][x hi][y lo][y hi]([tip]) */
static void make_map(KbmHidReportMap *m, int tip, int relative,
                     int32_t lmax) {
    memset(m, 0, sizeof(*m));
    int i = 0;
    m->fields[i++] = (KbmHidField){0, 0x09, 1, 1, 8, 0, 1, 8,
        KBM_HID_FIELD_VARIABLE | KBM_HID_FIELD_RANGE, 0, 1};
    /* button bits expanded by parser in real maps; one field is
     * enough here because v49 only reads axes/tip. */
    m->fields[i++] = (KbmHidField){0, 0x01, 0x30, 0, 0, 8, 16, 1,
        KBM_HID_FIELD_VARIABLE | (relative ? KBM_HID_FIELD_RELATIVE : 0),
        relative ? -32767 : 0, lmax};
    m->fields[i++] = (KbmHidField){0, 0x01, 0x31, 0, 0, 24, 16, 1,
        KBM_HID_FIELD_VARIABLE | (relative ? KBM_HID_FIELD_RELATIVE : 0),
        relative ? -32767 : 0, lmax};
    if (tip)
        m->fields[i++] = (KbmHidField){0, 0x0D, 0x42, 0, 0, 40, 1, 1,
            KBM_HID_FIELD_VARIABLE, 0, 1};
    m->field_count = (uint16_t)i;
    m->has_mouse = 1;
    m->max_input_bytes = 6;
}

static void report(uint8_t r[6], unsigned x, unsigned y, int tip) {
    r[0] = 0; r[1] = x & 0xff; r[2] = x >> 8;
    r[3] = y & 0xff; r[4] = y >> 8; r[5] = tip ? 1 : 0;
}

int main(void) {
    KbmHidReportMap m; KbmV49State s; KbmV49Diag d;
    uint8_t r[6]; int32_t dx = 9, dy = 9, sx = 0, sy = 0;
    const uint64_t ms = 1000000ull;

    /* diag without state: unknown, zeros, never invented */
    kbm_v49_diag(NULL, &d);
    CHECK(!strcmp(d.reason, "unknown_no_sample") && d.reports == 0 &&
          !d.active);

    make_map(&m, 0, 0, 32767);
    CHECK(kbm_v49_map_has_absolute(&m, &sx, &sy) == 1);
    CHECK(sx == 32767 && sy == 32767);

    /* first sample rebases, emits nothing */
    kbm_v49_init(&s);
    report(r, 16384, 16384, 0);
    CHECK(kbm_v49_decode(&s, &m, r, 5, 1000 * ms, &dx, &dy) == 1);
    CHECK(dx == 0 && dy == 0 && s.reason == KBM_V49_REASON_FIRST_SAMPLE);

    /* half-span sweep = half of FULL_SWEEP counts, but >span/4 in
     * one report is a reposition jump: suppressed + rebased */
    report(r, 16384 + 16384, 16384, 0);
    CHECK(kbm_v49_decode(&s, &m, r, 5, 1010 * ms, &dx, &dy) == 1);
    CHECK(dx == 0 && s.jumps == 1 &&
          s.reason == KBM_V49_REASON_JUMP_REBASE);

    /* small move: 1024/32767 of span -> 1024*2048/32767 = 64 counts */
    report(r, 32768 - 1024, 16384 + 512, 0);
    /* pos_x clamped to 32767 first (report value 31744 is in range) */
    CHECK(kbm_v49_decode(&s, &m, r, 5, 1020 * ms, &dx, &dy) == 1);
    CHECK(dx == -63 && dy == 32); /* baseline clamped to 32767 */
    CHECK(s.reason == KBM_V49_REASON_ACTIVE && s.emitted == 1);

    /* sub-count remainder: 8 pos/report = 0.5 counts; two reports
     * must emit 1 count total, not quantize to zero forever */
    kbm_v49_init(&s);
    report(r, 10000, 10000, 0);
    kbm_v49_decode(&s, &m, r, 5, 2000 * ms, &dx, &dy);
    int total = 0;
    for (int i = 1; i <= 10; i++) {
        report(r, 10000 + 8 * i, 10000, 0);
        kbm_v49_decode(&s, &m, r, 5, (2000 + i * 10) * ms, &dx, &dy);
        total += dx;
    }
    CHECK(total == 5); /* 80 pos * 2048 / 32767 = 4.99 -> 5 with carry */

    /* negative remainder is sign-consistent */
    total = 0;
    for (int i = 1; i <= 10; i++) {
        report(r, 10080 - 8 * i, 10000, 0);
        kbm_v49_decode(&s, &m, r, 5, (2200 + i * 10) * ms, &dx, &dy);
        total += dx;
    }
    CHECK(total == -5);

    /* stale gap rebases: no flick after silence */
    report(r, 20000, 10000, 0);
    CHECK(kbm_v49_decode(&s, &m, r, 5, 3000 * ms, &dx, &dy) == 1);
    CHECK(dx == 0 && s.stale == 1 &&
          s.reason == KBM_V49_REASON_STALE_REBASE);
    report(r, 20000 + 1024, 10000, 0);
    kbm_v49_decode(&s, &m, r, 5, 3010 * ms, &dx, &dy);
    CHECK(dx == 64);

    /* out-of-range position clamped + counted */
    report(r, 40000, 10000, 0); /* clamped to 32767; also a jump */
    kbm_v49_decode(&s, &m, r, 5, 3020 * ms, &dx, &dy);
    CHECK(s.clamped == 1 && dx == 0 &&
          s.reason == KBM_V49_REASON_JUMP_REBASE);

    /* short report: no decode, baseline kept */
    CHECK(kbm_v49_decode(&s, &m, r, 3, 3030 * ms, &dx, &dy) == 0);

    /* tip switch: release rebases, next touch is a first sample */
    make_map(&m, 1, 0, 32767);
    kbm_v49_init(&s);
    report(r, 5000, 5000, 1);
    kbm_v49_decode(&s, &m, r, 6, 4000 * ms, &dx, &dy);
    report(r, 5000 + 1024, 5000, 1);
    kbm_v49_decode(&s, &m, r, 6, 4010 * ms, &dx, &dy);
    CHECK(dx == 64);
    report(r, 6024, 5000, 0); /* lifted */
    CHECK(kbm_v49_decode(&s, &m, r, 6, 4020 * ms, &dx, &dy) == 1);
    CHECK(dx == 0 && s.tip_releases == 1 &&
          s.reason == KBM_V49_REASON_TIP_RELEASED);
    report(r, 20000, 5000, 1); /* put down elsewhere: no flick */
    kbm_v49_decode(&s, &m, r, 6, 4030 * ms, &dx, &dy);
    CHECK(dx == 0 && s.reason == KBM_V49_REASON_FIRST_SAMPLE);

    /* relative axes win: v49 stays out of the way */
    make_map(&m, 0, 1, 32767);
    CHECK(kbm_v49_map_has_absolute(&m, NULL, NULL) == 0);
    kbm_v49_init(&s);
    report(r, 100, 100, 0);
    CHECK(kbm_v49_decode(&s, &m, r, 5, 5000 * ms, &dx, &dy) == 0);
    CHECK(s.relative_seen == 1 && s.reason == KBM_V49_REASON_RELATIVE);

    /* narrow unsigned axis (0..255) is not a position */
    make_map(&m, 0, 0, 255);
    CHECK(kbm_v49_map_has_absolute(&m, NULL, NULL) == 0);

    /* reset (disconnect): next sample rebases */
    make_map(&m, 0, 0, 32767);
    kbm_v49_init(&s);
    report(r, 10000, 10000, 0);
    kbm_v49_decode(&s, &m, r, 5, 6000 * ms, &dx, &dy);
    report(r, 11024, 10000, 0);
    kbm_v49_decode(&s, &m, r, 5, 6010 * ms, &dx, &dy);
    CHECK(dx == 64);
    kbm_v49_reset(&s);
    report(r, 30000, 10000, 0);
    kbm_v49_decode(&s, &m, r, 5, 6020 * ms, &dx, &dy);
    CHECK(dx == 0 && s.reason == KBM_V49_REASON_FIRST_SAMPLE);

    /* diag mirrors state */
    kbm_v49_diag(&s, &d);
    CHECK(d.reports == 3 && d.emitted == 1 && d.range_x == 32767);
    CHECK(!strcmp(d.reason, "first_sample_rebase"));

    /* NULL safety */
    CHECK(kbm_v49_decode(NULL, &m, r, 5, 0, &dx, &dy) == 0);
    CHECK(kbm_v49_decode(&s, NULL, r, 5, 0, &dx, &dy) == 0);
    CHECK(kbm_v49_map_has_absolute(NULL, NULL, NULL) == 0);
    kbm_v49_diag(&s, NULL);

    printf("test_v49: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

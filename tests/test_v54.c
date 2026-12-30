/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v54 AOB collector tests: streaming scanner (chunk-split and
 * range-gap hits), original vs our-jump separation, and the rung-2
 * verdict rules (complete scan only; XO/truncated/drift refuse).
 */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v54.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static const uint8_t JUMP[KBM_V54_SIG_LEN] = {
    0xe9, 0x12, 0x34, 0x56, 0x78, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90
};
#define BASE 0x400000ull

static KbmV54Diag finish_with(int orig, int jump) {
    KbmV54Diag d;
    kbm_v54_diag_default(&d);
    d.collected = 1;
    d.complete = 1;
    d.identity_ok = 1;
    d.text_bytes = d.text_readable = 1u << 20;
    d.orig_hits = orig;
    d.jump_hits = jump;
    kbm_v54_finish(&d);
    return d;
}

int main(void) {
    uint8_t buf[256];
    KbmV54Scanner s;

    /* One original hit, RVA recorded. */
    memset(buf, 0xcc, sizeof buf);
    memcpy(buf + 100, KBM_V54_SIG_ORIG, KBM_V54_SIG_LEN);
    kbm_v54_scanner_init(&s, BASE, JUMP);
    kbm_v54_scanner_feed(&s, BASE + 0x1000, buf, sizeof buf);
    CHECK(s.orig_hits == 1 && s.jump_hits == 0);
    CHECK(s.orig_first_rva == 0x1000 + 100);
    CHECK(s.bytes_scanned == sizeof buf && s.ranges_scanned == 1);

    /* Hit split across a chunk boundary: found exactly once. */
    kbm_v54_scanner_init(&s, BASE, JUMP);
    kbm_v54_scanner_feed(&s, BASE, buf, 105);
    kbm_v54_scanner_feed(&s, BASE + 105, buf + 105, sizeof buf - 105);
    CHECK(s.orig_hits == 1);
    CHECK(s.orig_first_rva == 100);

    /* Byte-at-a-time feeding still finds it once. */
    kbm_v54_scanner_init(&s, BASE, JUMP);
    for (size_t i = 0; i < sizeof buf; ++i)
        kbm_v54_scanner_feed(&s, BASE + i, buf + i, 1);
    CHECK(s.orig_hits == 1 && s.orig_first_rva == 100);

    /* A signature never spans a range gap. */
    kbm_v54_scanner_init(&s, BASE, JUMP);
    kbm_v54_scanner_feed(&s, BASE, buf, 105);
    kbm_v54_scanner_feed(&s, BASE + 0x8000, buf + 105,
                         sizeof buf - 105);
    CHECK(s.orig_hits == 0 && s.ranges_scanned == 2);

    /* Two originals + one jump: all counted, RVAs kept. */
    memset(buf, 0xcc, sizeof buf);
    memcpy(buf + 10, KBM_V54_SIG_ORIG, KBM_V54_SIG_LEN);
    memcpy(buf + 60, JUMP, KBM_V54_SIG_LEN);
    memcpy(buf + 120, KBM_V54_SIG_ORIG, KBM_V54_SIG_LEN);
    kbm_v54_scanner_init(&s, BASE, JUMP);
    kbm_v54_scanner_feed(&s, BASE, buf, sizeof buf);
    CHECK(s.orig_hits == 2 && s.jump_hits == 1);
    CHECK(s.orig_first_rva == 10 && s.orig_second_rva == 120);
    CHECK(s.jump_first_rva == 60);

    /* Without jump bytes, jump pattern is not a hit. */
    kbm_v54_scanner_init(&s, BASE, NULL);
    kbm_v54_scanner_feed(&s, BASE, buf, sizeof buf);
    CHECK(s.orig_hits == 2 && s.jump_hits == 0);

    /* Verdicts. */
    KbmV54Diag d;
    kbm_v54_diag_default(&d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.orig_hits == -1 && d.aob_hits_for_ladder == -1);

    d = finish_with(1, 0);
    CHECK(!strcmp(d.verdict, "aob_one_hit"));
    CHECK(d.rung2_may_count == 1 && d.aob_hits_for_ladder == 1);

    d = finish_with(0, 1);
    CHECK(!strcmp(d.verdict, "hooked_site_found"));
    CHECK(d.rung2_may_count == 0 && d.aob_hits_for_ladder == -1);

    d = finish_with(0, 0);
    CHECK(!strcmp(d.verdict, "aob_zero"));
    CHECK(d.aob_hits_for_ladder == -2 && !d.rung2_may_count);

    d = finish_with(3, 0);
    CHECK(!strcmp(d.verdict, "aob_not_unique"));
    CHECK(d.aob_hits_for_ladder == -2);

    /* XO text: hits unknown even if a readable island had one. */
    d = finish_with(1, 0);
    d.text_readable = 0;
    d.text_xo = d.text_bytes;
    kbm_v54_finish(&d);
    CHECK(!strcmp(d.verdict, "xo_no_aob"));
    CHECK(d.aob_hits_for_ladder == -1 && !d.rung2_may_count);

    /* Partially XO / truncated / drift / read error: no proof. */
    d = finish_with(1, 0);
    d.text_xo = 4096;
    kbm_v54_finish(&d);
    CHECK(!strcmp(d.verdict, "incomplete_scan"));
    CHECK(d.aob_hits_for_ladder == -1);

    d = finish_with(1, 0);
    d.complete = 0;
    d.truncated = 1;
    kbm_v54_finish(&d);
    CHECK(!strcmp(d.verdict, "truncated_scan"));

    d = finish_with(1, 0);
    d.identity_ok = 0;
    kbm_v54_finish(&d);
    CHECK(!strcmp(d.verdict, "identity_drift"));

    d = finish_with(1, 0);
    d.read_errors = 2;
    kbm_v54_finish(&d);
    CHECK(!strcmp(d.verdict, "read_error"));
    CHECK(d.aob_hits_for_ladder == -1);

    printf("test_v54: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

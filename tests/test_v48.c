/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v48 tests: extended ugen scan range (primary box
 * unchanged, extended box sliced), coverage exactly once per slice
 * cycle, measured-cost adaptive slicing with hysteresis, honest
 * verdicts/diag. Injected durations throughout. */
#include "../src/kbm_v48.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

/* Run one full pass through the iterator, noting every coordinate
 * as a probe with no find, then end it with duration_ms. Returns
 * the number of coordinates visited. */
static unsigned run_pass(KbmV48State *s, uint32_t duration_ms) {
    kbm_v48_begin_pass(s);
    unsigned cursor = 0, n = 0;
    KbmV48Coord c;
    while (kbm_v48_next(s, &cursor, &c)) {
        kbm_v48_note(s, c.extended, 0, 0);
        n++;
    }
    kbm_v48_end_pass(s, duration_ms);
    return n;
}

int main(void) {
    KbmV48Coord c;
    KbmV48State s;
    KbmV48Diag d;

    /* ---- verdict names ---- */
    CHECK(!strcmp(kbm_v48_verdict_name(KBM_V48_VERDICT_UNKNOWN),
                  "unknown_no_pass"));
    CHECK(!strcmp(kbm_v48_verdict_name(KBM_V48_VERDICT_OK),
                  "scan_cost_ok"));
    CHECK(!strcmp(kbm_v48_verdict_name(KBM_V48_VERDICT_COST),
                  "scan_cost_high_backoff"));

    /* ---- canonical coordinates: primary == v47 box/order ---- */
    CHECK(kbm_v48_coord_at(0, &c) && c.bus == 0 && c.dev == 2 &&
          !c.extended);
    CHECK(kbm_v48_coord_at(29, &c) && c.bus == 0 && c.dev == 31 &&
          !c.extended);
    CHECK(kbm_v48_coord_at(30, &c) && c.bus == 1 && c.dev == 2 &&
          !c.extended);
    CHECK(kbm_v48_coord_at(89, &c) && c.bus == 2 && c.dev == 31 &&
          !c.extended);
    /* extended: bus 3 first, then dev 32-63 on bus 0-2 */
    CHECK(kbm_v48_coord_at(90, &c) && c.bus == 3 && c.dev == 2 &&
          c.extended);
    CHECK(kbm_v48_coord_at(151, &c) && c.bus == 3 && c.dev == 63 &&
          c.extended);
    CHECK(kbm_v48_coord_at(152, &c) && c.bus == 0 && c.dev == 32 &&
          c.extended);
    CHECK(kbm_v48_coord_at(247, &c) && c.bus == 2 && c.dev == 63 &&
          c.extended);
    CHECK(!kbm_v48_coord_at(248, &c));
    CHECK(!kbm_v48_coord_at(0, NULL));
    /* every coordinate unique and inside the declared space */
    {
        unsigned seen[4][64];
        memset(seen, 0, sizeof(seen));
        for (unsigned i = 0; i < KBM_V48_TOTAL_PATHS; i++) {
            CHECK(kbm_v48_coord_at(i, &c));
            CHECK(c.bus >= 0 && c.bus <= 3);
            CHECK(c.dev >= 2 && c.dev <= 63);
            CHECK(!seen[c.bus][c.dev]);
            seen[c.bus][c.dev] = 1;
            CHECK(c.extended == kbm_v48_is_extended(c.bus, c.dev));
        }
    }
    CHECK(!kbm_v48_is_extended(2, 31));
    CHECK(kbm_v48_is_extended(3, 2));
    CHECK(kbm_v48_is_extended(0, 32));
    CHECK(!kbm_v48_is_extended(4, 2));  /* outside space */
    CHECK(!kbm_v48_is_extended(0, 64));
    CHECK(!kbm_v48_is_extended(0, 1));

    /* ---- sliced coverage: primary every pass, extended exactly
     * once per slice cycle ---- */
    kbm_v48_init(&s);
    CHECK(s.slices == KBM_V48_SLICES_DEFAULT);
    CHECK(s.verdict == KBM_V48_VERDICT_UNKNOWN);
    CHECK(kbm_v48_extended_per_pass(&s) == 20); /* ceil(158/8) */
    {
        unsigned ext_seen[4][64];
        memset(ext_seen, 0, sizeof(ext_seen));
        for (unsigned pass = 0; pass < KBM_V48_SLICES_DEFAULT; pass++) {
            unsigned slice = kbm_v48_begin_pass(&s);
            CHECK(slice == pass);
            unsigned cursor = 0, primary = 0, extended = 0;
            while (kbm_v48_next(&s, &cursor, &c)) {
                kbm_v48_note(&s, c.extended, 0, 0);
                if (c.extended) {
                    extended++;
                    CHECK(!ext_seen[c.bus][c.dev]);
                    ext_seen[c.bus][c.dev] = 1;
                } else {
                    primary++;
                }
            }
            CHECK(primary == KBM_V48_PRIMARY_PATHS);
            CHECK(extended == 19 || extended == 20);
            CHECK(kbm_v48_end_pass(&s, 100) == KBM_V48_VERDICT_OK);
        }
        unsigned total_ext = 0;
        for (int b = 0; b < 4; b++)
            for (int dv = 0; dv < 64; dv++)
                total_ext += ext_seen[b][dv];
        CHECK(total_ext == KBM_V48_EXTENDED_PATHS);
        CHECK(s.passes == KBM_V48_SLICES_DEFAULT);
        CHECK(s.total_probes ==
              KBM_V48_SLICES_DEFAULT * KBM_V48_PRIMARY_PATHS +
              KBM_V48_EXTENDED_PATHS);
        CHECK(s.slices == KBM_V48_SLICES_DEFAULT); /* 100 ms: no adapt */
    }

    /* ---- note(): skips are not probes, finds counted, extended
     * finds separated ---- */
    kbm_v48_init(&s);
    kbm_v48_begin_pass(&s);
    kbm_v48_note(&s, 0, 1, 0); /* primary cache skip */
    kbm_v48_note(&s, 1, 1, 0); /* extended cache skip */
    kbm_v48_note(&s, 0, 0, 1); /* primary find */
    kbm_v48_note(&s, 1, 0, 1); /* extended find (hub device) */
    kbm_v48_note(&s, 1, 0, 0); /* extended probe, no match */
    CHECK(kbm_v48_end_pass(&s, 120) == KBM_V48_VERDICT_OK);
    kbm_v48_diag(&s, &d);
    CHECK(d.last_paths == 5 && d.last_probes == 3 && d.last_skips == 2);
    CHECK(d.last_finds == 2 && d.last_extended_finds == 1);
    CHECK(d.total_extended_finds == 1 && d.passes == 1);
    CHECK(d.primary_paths == 90 && d.extended_paths == 158);
    CHECK(!strcmp(d.verdict, "scan_cost_ok"));
    CHECK(d.last_duration_ms == 120 && d.max_duration_ms == 120);

    /* ---- slow pass: backoff doubles slices, verdict named,
     * capped at max; boundary 250 ms is not slow ---- */
    kbm_v48_init(&s);
    CHECK(run_pass(&s, KBM_V48_COST_HIGH_MS) == 110); /* 90 + 20 */
    CHECK(s.slices == KBM_V48_SLICES_DEFAULT && s.backoffs == 0);
    run_pass(&s, KBM_V48_COST_HIGH_MS + 1);
    CHECK(s.slices == 16 && s.backoffs == 1);
    CHECK(s.verdict == KBM_V48_VERDICT_COST);
    CHECK(kbm_v48_extended_per_pass(&s) == 10); /* ceil(158/16) */
    run_pass(&s, 900); /* already at max: no overflow, still cost */
    CHECK(s.slices == KBM_V48_SLICES_MAX && s.backoffs == 1);
    CHECK(s.max_duration_ms == 900);
    CHECK(s.verdict == KBM_V48_VERDICT_COST);

    /* ---- fast streak: hysteresis, halving only after 8 fast
     * passes, floor at min, mid-cost pass resets the streak ---- */
    kbm_v48_init(&s);
    s.slices = 16;
    for (int i = 0; i < 7; i++) run_pass(&s, 10);
    CHECK(s.slices == 16 && s.speedups == 0); /* streak not yet 8 */
    run_pass(&s, 100);                        /* mid-cost resets */
    for (int i = 0; i < 7; i++) run_pass(&s, 10);
    CHECK(s.slices == 16 && s.speedups == 0);
    run_pass(&s, 10);                         /* 8th fast in a row */
    CHECK(s.slices == 8 && s.speedups == 1);
    for (int i = 0; i < 8; i++) run_pass(&s, 10);
    CHECK(s.slices == 4 && s.speedups == 2);
    CHECK(kbm_v48_extended_per_pass(&s) == 40); /* ceil(158/4) */
    for (int i = 0; i < 8; i++) run_pass(&s, 10);
    CHECK(s.slices == KBM_V48_SLICES_MIN);    /* floor holds */
    CHECK(s.verdict == KBM_V48_VERDICT_OK);
    /* boundary: exactly COST_LOW_MS is not fast */
    kbm_v48_init(&s);
    s.slices = 16;
    for (int i = 0; i < 8; i++) run_pass(&s, KBM_V48_COST_LOW_MS);
    CHECK(s.slices == 16 && s.speedups == 0);

    /* ---- diag without any pass: unknown, zeros, defaults ---- */
    kbm_v48_init(&s);
    kbm_v48_diag(&s, &d);
    CHECK(!strcmp(d.verdict, "unknown_no_pass"));
    CHECK(d.passes == 0 && d.slices == KBM_V48_SLICES_DEFAULT);
    CHECK(d.extended_per_pass == 20 && d.last_paths == 0);
    kbm_v48_diag(NULL, &d);
    CHECK(!strcmp(d.verdict, "unknown_no_pass") && d.passes == 0);
    kbm_v48_diag(&s, NULL); /* must not crash */

    /* ---- iterator without begin_pass: slice 0 defaults ---- */
    {
        KbmV48State fresh;
        memset(&fresh, 0, sizeof(fresh));
        unsigned cursor = 0, n = 0;
        while (kbm_v48_next(&fresh, &cursor, &c)) n++;
        CHECK(n == 110); /* 90 primary + 20 of slice 0 */
        CHECK(!kbm_v48_next(&fresh, NULL, &c));
        CHECK(!kbm_v48_next(&fresh, &cursor, NULL));
    }

    printf("PASS test_v48: %d checks\n", checks);
    return 0;
}

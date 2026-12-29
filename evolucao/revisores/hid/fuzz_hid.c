/* Deterministic mutational + structured fuzz for the HID parsers/decoders.
 * Host only, allocation-free targets, ASan/UBSan friendly.
 * Usage: ./fuzz_hid [iterations] [seed]   (defaults 200000, 0x4C554E41)
 * Also exposes LLVMFuzzerTestOneInput when built with -DFUZZ_LIBFUZZER.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snapshot/kbm_hidcompat.h"
#include "fixtures.h"

static uint64_t rng_state;
static uint32_t rnd(void) {           /* xorshift64* */
    uint64_t x = rng_state;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    rng_state = x;
    return (uint32_t)((x * 0x2545F4914F6CDD1Dull) >> 32);
}

#ifndef FUZZ_LIBFUZZER
static const uint8_t *seeds[] = {
    FIX_COMBINED_KB_MOUSE, FIX_SPLIT_MOUSE, FIX_MOUSE_WHEEL, FIX_MOUSE_AC_PAN,
    FIX_MOUSE_16, FIX_MOUSE_12, FIX_NKRO_256, FIX_VENDOR64_MOUSE,
    FIX_BIG_VENDOR_ID_MOUSE, FIX_BUTTONS_RANGE_COUNT8, FIX_BOOT_KB,
};
static const size_t seed_lens[] = {
    sizeof(FIX_COMBINED_KB_MOUSE), sizeof(FIX_SPLIT_MOUSE), sizeof(FIX_MOUSE_WHEEL),
    sizeof(FIX_MOUSE_AC_PAN), sizeof(FIX_MOUSE_16), sizeof(FIX_MOUSE_12),
    sizeof(FIX_NKRO_256), sizeof(FIX_VENDOR64_MOUSE),
    sizeof(FIX_BIG_VENDOR_ID_MOUSE), sizeof(FIX_BUTTONS_RANGE_COUNT8),
    sizeof(FIX_BOOT_KB),
};
#define NSEEDS (sizeof(seeds) / sizeof(seeds[0]))
#endif

static int invariant_fail(const char *what) {
    fprintf(stderr, "INVARIANT FAIL: %s\n", what);
    return 1;
}

static int exercise(const uint8_t *buf, size_t len) {
    KbmHidReportMap m;
    if (kbm_hid_parse_report_descriptor(buf, len, &m) == 0) {
        if (m.field_count > KBM_HID_MAX_FIELDS) return invariant_fail("field_count");
        if (m.max_input_bytes > KBM_HID_MAX_REPORT_BYTES) return invariant_fail("max_input_bytes");
        for (int i = 0; i < m.field_count; i++) {
            const KbmHidField *f = &m.fields[i];
            if (f->bit_size == 0 || f->bit_size > 32) return invariant_fail("bit_size");
            uint32_t end = (uint32_t)f->bit_offset +
                           (uint32_t)f->bit_size * f->report_count;
            if (end > (uint32_t)KBM_HID_MAX_REPORT_BYTES * 8)
                return invariant_fail("field end past report cap");
        }
        for (int t = 0; t < 8; t++) {
            uint8_t rep[80], k[8], ms[4];
            size_t rl = rnd() % (sizeof(rep) + 1);
            for (size_t i = 0; i < rl; i++) rep[i] = (uint8_t)rnd();
            int kr = kbm_hid_decode_keyboard(&m, rep, rl, k);
            int mr = kbm_hid_decode_mouse(&m, rep, rl, ms);
            if (kr > 1 || mr > 1) return invariant_fail("decode rc");
            if (kr == 1 && k[1] != 0) return invariant_fail("kb reserved byte");
        }
    }
    KbmHidInventory inv;
    if (kbm_hid_parse_config(buf, len, &inv) == 0) {
        if (inv.candidate_count > KBM_HID_MAX_CANDIDATES) return invariant_fail("candidates");
        if (inv.best_keyboard >= inv.candidate_count) return invariant_fail("best_kb");
        if (inv.best_mouse >= inv.candidate_count) return invariant_fail("best_mouse");
        for (int i = 0; i < inv.candidate_count; i++) {
            const KbmHidCandidate *c = &inv.candidates[i];
            if (c->endpoint_count > KBM_HID_MAX_ENDPOINTS) return invariant_fail("eps");
            if (c->best_endpoint >= c->endpoint_count) return invariant_fail("best_ep");
        }
    }
    return 0;
}

#ifdef FUZZ_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t len) {
    rng_state = 0x9E3779B97F4A7C15ull ^ len;
    return exercise(data, len);
}
#else
int main(int argc, char **argv) {
    long iters = argc > 1 ? atol(argv[1]) : 200000;
    rng_state = argc > 2 ? strtoull(argv[2], NULL, 0) : 0x4C554E41ull;
    if (!rng_state) rng_state = 1;
    long parsed_ok = 0;
    for (long it = 0; it < iters; it++) {
        uint8_t buf[512];
        size_t len;
        unsigned mode = rnd() % 3;
        if (mode == 0) {                       /* mutate a seed */
            size_t s = rnd() % NSEEDS;
            len = seed_lens[s];
            memcpy(buf, seeds[s], len);
            unsigned muts = 1 + rnd() % 8;
            for (unsigned i = 0; i < muts; i++) {
                unsigned what = rnd() % 4;
                if (what == 0 && len) buf[rnd() % len] = (uint8_t)rnd();
                else if (what == 1 && len > 1) len = rnd() % len;      /* truncate */
                else if (what == 2 && len < sizeof(buf)) buf[len++] = (uint8_t)rnd();
                else if (len) buf[rnd() % len] ^= (uint8_t)(1u << (rnd() % 8));
            }
        } else if (mode == 1) {                /* structured items */
            static const uint8_t items[][3] = {
                {0x05,0x01,0},{0x05,0x07,0},{0x05,0x09,0},{0x06,0x00,0xFF},
                {0x09,0x02,0},{0x09,0x06,0},{0x09,0x30,0},{0x09,0x38,0},
                {0x19,0x00,0},{0x19,0xE0,0},{0x29,0xE7,0},{0x2A,0xFF,0x00},
                {0x15,0x81,0},{0x15,0x00,0},{0x25,0x7F,0},{0x25,0x01,0},
                {0x75,0x01,0},{0x75,0x08,0},{0x75,0x0C,0},{0x75,0x40,0},
                {0x95,0x01,0},{0x95,0x08,0},{0x96,0x00,0x01},{0x85,0x01,0},
                {0x81,0x02,0},{0x81,0x06,0},{0x81,0x00,0},{0x81,0x03,0},
                {0x91,0x02,0},{0xB1,0x02,0},{0xA1,0x01,0},{0xA1,0x00,0},
                {0xC0,0,0},{0xA4,0,0},{0xB4,0,0},{0xFE,0x02,0x01},
            };
            len = 0;
            unsigned n = 1 + rnd() % 40;
            for (unsigned i = 0; i < n && len + 3 <= sizeof(buf); i++) {
                const uint8_t *it3 = items[rnd() % (sizeof(items) / sizeof(items[0]))];
                unsigned ilen = (it3[0] & 3) == 3 ? 3 : (it3[0] & 3) + 1;
                if (it3[0] == 0xFE) ilen = 3;
                memcpy(buf + len, it3, ilen); len += ilen;
            }
        } else {                               /* raw random */
            len = rnd() % 160;
            for (size_t i = 0; i < len; i++) buf[i] = (uint8_t)rnd();
        }
        KbmHidReportMap probe;
        if (kbm_hid_parse_report_descriptor(buf, len, &probe) == 0) parsed_ok++;
        if (exercise(buf, len)) {
            fprintf(stderr, "iteration %ld len %zu\n", it, len);
            return 1;
        }
    }
    printf("fuzz OK: %ld iterations, %ld descriptors parsed, no invariant/ASan failure\n",
           iters, parsed_ok);
    return 0;
}
#endif

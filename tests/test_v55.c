/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v55 site-context tests: rung 3 counts only with a complete
 * v54 scan, a unique original hit, a full +-32 window whose site
 * bytes still match on re-read, and a frozen expected context
 * (bytes or hash) that matches. Unknown context collects a hash
 * and counts nothing; our jump never proves the originals under
 * it; truncated/XO/drift/mismatch refuse with named verdicts.
 * The synthetic context bytes below are test fixtures only: no
 * neighbouring game bytes are known or claimed by this release.
 */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v55.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static const uint8_t JUMP[KBM_V55_SITE_LEN] = {
    0xe9, 0x12, 0x34, 0x56, 0x78, 0x90, 0x90, 0x90, 0x90,
    0x90, 0x90, 0x90, 0x90
};
/* Synthetic fixture context (NOT game bytes). */
static uint8_t PRE[KBM_V55_PRE_LEN], POST[KBM_V55_POST_LEN];

static void build_window(uint8_t *win, const uint8_t *site) {
    memcpy(win, PRE, KBM_V55_PRE_LEN);
    memcpy(win + KBM_V55_PRE_LEN, site, KBM_V55_SITE_LEN);
    memcpy(win + KBM_V55_PRE_LEN + KBM_V55_SITE_LEN, POST,
           KBM_V55_POST_LEN);
}

static KbmV55Input base_input(const uint8_t *win) {
    KbmV55Input in;
    memset(&in, 0, sizeof in);
    in.aob_collected = 1;
    in.aob_complete = 1;
    in.identity_ok = 1;
    in.orig_hits = 1;
    in.jump_hits = 0;
    in.site_kind = KBM_V55_SITE_ORIG;
    in.site_rva = 0x4b97483ull;
    in.jump = JUMP;
    in.window = win;
    in.pre_len = KBM_V55_PRE_LEN;
    in.post_len = KBM_V55_POST_LEN;
    in.window_read_ok = 1;
    memcpy(in.title_id, "PPSA38500", sizeof "PPSA38500");
    return in;
}

int main(void) {
    for (size_t i = 0; i < KBM_V55_PRE_LEN; ++i)
        PRE[i] = (uint8_t)(0x40 + i);
    for (size_t i = 0; i < KBM_V55_POST_LEN; ++i)
        POST[i] = (uint8_t)(0x90 + i);
    uint8_t win[KBM_V55_WINDOW_LEN];
    KbmV55Diag d;
    KbmV55Input in;

    /* FNV-1a-64 standard vectors. */
    CHECK(kbm_v55_fnv1a(NULL, 0) == 14695981039346656037ull);
    CHECK(kbm_v55_fnv1a((const uint8_t *)"a", 1) ==
          0xaf63dc4c8601ec8cull);
    /* Context hash framing: kind and lengths change the hash. */
    uint64_t h_full = kbm_v55_context_hash(PRE, 32, KBM_V55_SITE_ORIG,
                                           POST, 32);
    CHECK(h_full != kbm_v55_context_hash(PRE, 32, KBM_V55_SITE_JUMP,
                                         POST, 32));
    CHECK(h_full != kbm_v55_context_hash(PRE, 31, KBM_V55_SITE_ORIG,
                                         POST, 32));
    CHECK(h_full != kbm_v55_context_hash(PRE, 32, KBM_V55_SITE_ORIG,
                                         POST, 31));

    /* Not collected: honest default, nothing counts. */
    kbm_v55_diag_default(&d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.rung3_may_count);
    CHECK(d.expected_bytes_for_ladder == -1 && d.context_hash == 0);
    in = base_input(win);
    in.aob_collected = 0;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "not_collected") && !d.collected);
    kbm_v55_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));

    /* Today's real case: unique original hit, full window, site
     * re-proven, but no frozen expected context exists for any
     * combo -> context_unknown, hash collected, rung 3 NOT counted. */
    build_window(win, KBM_V54_SIG_ORIG);
    in = base_input(win);
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_unknown"));
    CHECK(d.collected && !d.rung3_may_count);
    CHECK(d.expected_bytes_for_ladder == -1);
    CHECK(d.site_match == 1 && d.context_match == -1);
    CHECK(d.context_hash == h_full && d.window_hash != 0);
    CHECK(d.site_rva == 0x4b97483ull && !strcmp(d.title_id, "PPSA38500"));
    CHECK(!strcmp(d.context_proof, "none"));

    /* Frozen expected bytes match -> the only rung-3 proof path. */
    in.expected_known = 1;
    in.expected_pre = PRE;
    in.expected_post = POST;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_match") && d.rung3_may_count);
    CHECK(d.expected_bytes_for_ladder == 1 && d.context_match == 1);
    CHECK(!strcmp(d.context_proof, "bytes") && d.mismatch_index == -1);

    /* Frozen context hash match -> also counts (future freeze). */
    in = base_input(win);
    in.have_expected_hash = 1;
    in.expected_hash = h_full;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_match") && d.rung3_may_count);
    CHECK(!strcmp(d.context_proof, "hash"));

    /* Context mismatch: named, index in context, known-no. */
    uint8_t bad_pre[KBM_V55_PRE_LEN], bad_post[KBM_V55_POST_LEN];
    memcpy(bad_pre, PRE, sizeof PRE);
    memcpy(bad_post, POST, sizeof POST);
    bad_pre[KBM_V55_PRE_LEN - 1] ^= 0xff; /* byte just before site */
    in = base_input(win);
    in.expected_known = 1;
    in.expected_pre = bad_pre;
    in.expected_post = POST;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_mismatch") && !d.rung3_may_count);
    CHECK(d.expected_bytes_for_ladder == 0 && d.context_match == 0);
    CHECK(d.mismatch_index == KBM_V55_PRE_LEN - 1);
    bad_post[0] ^= 0xff; /* first byte after the site */
    in.expected_pre = PRE;
    in.expected_post = bad_post;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_mismatch"));
    CHECK(d.mismatch_index == KBM_V55_PRE_LEN);
    in = base_input(win);
    in.have_expected_hash = 1;
    in.expected_hash = h_full ^ 1;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_mismatch") && !d.rung3_may_count);
    CHECK(d.expected_bytes_for_ladder == 0);

    /* Our jump: context collects/matches, rung 3 NEVER counts
     * (original bytes under the jump are unprovable). */
    build_window(win, JUMP);
    in = base_input(win);
    in.orig_hits = 0;
    in.jump_hits = 1;
    in.site_kind = KBM_V55_SITE_JUMP;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "hooked_context_unknown"));
    CHECK(!d.rung3_may_count && d.expected_bytes_for_ladder == -1);
    CHECK(d.site_match == 1 && d.context_hash != 0);
    in.expected_known = 1;
    in.expected_pre = PRE;
    in.expected_post = POST;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "hooked_context_match"));
    CHECK(!d.rung3_may_count && d.expected_bytes_for_ladder == -1);
    CHECK(d.context_match == 1);

    /* Site changed between scan and window read: drift, named. */
    build_window(win, JUMP); /* scan said orig, window says jump */
    in = base_input(win);
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "site_changed_to_jump"));
    CHECK(d.site_match == 0 && !d.rung3_may_count);
    build_window(win, KBM_V54_SIG_ORIG); /* scan said jump */
    in = base_input(win);
    in.orig_hits = 0;
    in.jump_hits = 1;
    in.site_kind = KBM_V55_SITE_JUMP;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "site_changed_to_orig"));
    win[KBM_V55_PRE_LEN + 3] ^= 0xff; /* neither orig nor jump */
    in = base_input(win);
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "site_mismatch") && d.site_match == 0);

    /* Truncated window (range boundary): partial hash kept,
     * rung 3 refused even with frozen expected bytes. */
    build_window(win, KBM_V54_SIG_ORIG);
    in = base_input(win + 16); /* only 16 pre bytes available */
    in.pre_len = 16;
    in.expected_known = 1;
    in.expected_pre = PRE;
    in.expected_post = POST;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_truncated") && !d.rung3_may_count);
    CHECK(d.context_hash != 0 && d.context_hash != h_full);
    in = base_input(win);
    in.post_len = 0;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "context_truncated"));

    /* XO window / XO text / incomplete / truncated scan / read
     * error / identity drift: all refuse, none counts. */
    build_window(win, KBM_V54_SIG_ORIG);
    in = base_input(win);
    in.window_xo = 1;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "xo_context_refused") && !d.rung3_may_count);
    in = base_input(win);
    in.text_xo = 1u << 20;
    in.aob_complete = 0;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "xo_no_context"));
    in = base_input(win);
    in.aob_complete = 0;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aob_incomplete"));
    in = base_input(win);
    in.aob_complete = 0;
    in.truncated = 1;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aob_truncated"));
    in = base_input(win);
    in.read_errors = 1;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aob_incomplete") && !d.rung3_may_count);
    in = base_input(win);
    in.identity_ok = 0;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "identity_drift"));
    in = base_input(win);
    in.window_read_ok = 0;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "window_read_error"));
    in = base_input(NULL);
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "window_read_error"));

    /* No unique candidate: zero, not-unique, ambiguous both. */
    in = base_input(win);
    in.orig_hits = 0;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aob_zero"));
    CHECK(d.expected_bytes_for_ladder == 0 && !d.rung3_may_count);
    in = base_input(win);
    in.orig_hits = 2;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aob_not_unique"));
    in = base_input(win);
    in.jump_hits = 1; /* orig 1 + jump 1: two sites, refuse */
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aob_ambiguous_sites"));
    CHECK(d.expected_bytes_for_ladder == 0);
    in = base_input(win);
    in.orig_hits = -1;
    kbm_v55_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "aob_not_unique") && !d.rung3_may_count);

    /* Even a perfect context cannot count without the complete
     * scan + unique hit above it (rungs do not skip). */
    build_window(win, KBM_V54_SIG_ORIG);
    in = base_input(win);
    in.aob_complete = 0;
    in.expected_known = 1;
    in.expected_pre = PRE;
    in.expected_post = POST;
    kbm_v55_evaluate(&in, &d);
    CHECK(!d.rung3_may_count && d.expected_bytes_for_ladder == -1);

    printf("%s: %d checks, %d fails\n",
           fails ? "FAIL" : "PASS", checks, fails);
    return fails != 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v56 cave/state tests: rung 4 counts only with proven
 * candidate provenance (unique site at the known HOOK_RVA, or
 * our verified hook live in this process) AND cave/state each
 * all-zero or provably ours. A candidate probe on an unproven
 * combo classifies and hashes but never counts; foreign/corrupt
 * bytes under proven provenance are known-no; XO/drift/error
 * stay unknown; our jump over a zero cave is inconsistent.
 * Synthetic cave/state fixtures only: no game bytes claimed.
 */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v56.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static uint8_t CAVE[KBM_V56_CAVE_LEN]; /* synthetic "ours" fixture */

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void build_state_ours(uint8_t *st) {
    memset(st, 0, KBM_V56_STATE_LEN);
    wr32(st, KBM_V56_RAW_MAGIC);
    wr32(st + 4, 1);          /* enabled */
    wr32(st + 8, 0x3f800000); /* total_yaw 1.0f */
    wr32(st + 28, 7);         /* reset_req */
    wr32(st + 32, 7);         /* last_reset */
    wr32(st + 48, 0x3f800000); /* zoom_x 1.0f */
    wr32(st + 52, 0x3f800000); /* zoom_y 1.0f */
}

static KbmV56Input base_input(const uint8_t *cave, const uint8_t *st) {
    KbmV56Input in;
    memset(&in, 0, sizeof in);
    in.collected = 1;
    in.collector_ok = 1;
    in.identity_ok = 1;
    in.provenance = KBM_V56_PROV_SITE_RVA_MATCH;
    in.site_kind = KBM_V55_SITE_ORIG;
    in.cave_rva = 0x8f6a000ull;
    in.state_rva = 0xe7c2100ull;
    in.cave = cave;
    in.expected_cave = CAVE;
    in.cave_read_ok = 1;
    in.state = st;
    in.state_read_ok = 1;
    memcpy(in.title_id, "PPSA38500", sizeof "PPSA38500");
    return in;
}

int main(void) {
    for (size_t i = 0; i < KBM_V56_CAVE_LEN; ++i)
        CAVE[i] = (uint8_t)(0x30 + (i % 61));
    uint8_t cave[KBM_V56_CAVE_LEN], st[KBM_V56_STATE_LEN];
    KbmV56Diag d;
    KbmV56Input in;

    /* Not collected / collector failure / drift: unknown. */
    kbm_v56_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected") &&
          d.cave_clean_for_ladder == -1 && !d.rung4_may_count);
    memset(cave, 0, sizeof cave); memset(st, 0, sizeof st);
    in = base_input(cave, st); in.collector_ok = 0;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "vmmap_failed") &&
          d.cave_clean_for_ladder == -1);
    in = base_input(cave, st); in.identity_ok = 0;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "identity_drift") &&
          d.cave_clean_for_ladder == -1);

    /* Clean zero under proven provenance counts. */
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "clean_zero") && d.rung4_may_count &&
          d.cave_clean_for_ladder == 1 &&
          d.cave_class == KBM_V56_CLASS_ZERO &&
          d.state_class == KBM_V56_CLASS_ZERO &&
          d.cave_hash != 0 && d.state_hash != 0);

    /* Ours/ours, ours/zero, zero/ours all count. */
    memcpy(cave, CAVE, sizeof cave); build_state_ours(st);
    in = base_input(cave, st); in.site_kind = KBM_V55_SITE_JUMP;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "ours") && d.rung4_may_count &&
          d.state_magic_ok == 1 && d.state_enabled == 1);
    memset(st, 0, sizeof st);
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "cave_ours_state_zero") &&
          d.rung4_may_count);
    memset(cave, 0, sizeof cave); build_state_ours(st);
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "state_ours_cave_zero") &&
          d.rung4_may_count);

    /* Our jump over a zero cave: inconsistent, known-no. */
    in = base_input(cave, st); in.site_kind = KBM_V55_SITE_JUMP;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "jump_without_cave") &&
          !d.rung4_may_count && d.cave_clean_for_ladder == 0);

    /* Foreign cave (another patch) / foreign state: known-no. */
    memcpy(cave, CAVE, sizeof cave); cave[40] ^= 0xff;
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "cave_foreign") &&
          d.cave_clean_for_ladder == 0 &&
          d.cave_mismatch_index == 40 && d.cave_nonzero > 0);
    memset(cave, 0, sizeof cave); memset(st, 0xcc, 64);
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "state_foreign") &&
          d.cave_clean_for_ladder == 0 && d.state_magic_ok == 0);

    /* Our magic with insane fields is corrupt, never ours. */
    build_state_ours(st); wr32(st + 4, 9); /* enabled */
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "state_corrupt") &&
          d.cave_clean_for_ladder == 0);
    build_state_ours(st); wr32(st + 48, 0x7fc00000); /* NaN zoom */
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "state_corrupt") &&
          d.state_class == KBM_V56_CLASS_CORRUPT);
    build_state_ours(st); wr32(st + 32, 99); /* last_reset ahead */
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "state_corrupt"));

    /* Candidate probe: even perfect ours/ours never counts, and
     * foreign at a guessed RVA is not known-no either. */
    memcpy(cave, CAVE, sizeof cave); build_state_ours(st);
    in = base_input(cave, st);
    in.provenance = KBM_V56_PROV_CANDIDATE;
    memcpy(in.title_id, "PPSA01547", sizeof "PPSA01547");
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown") &&
          !d.rung4_may_count && d.cave_clean_for_ladder == -1 &&
          d.cave_class == KBM_V56_CLASS_OURS &&
          d.state_class == KBM_V56_CLASS_OURS && d.cave_hash != 0);
    cave[0] ^= 0xff;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown") &&
          d.cave_clean_for_ladder == -1 &&
          d.cave_class == KBM_V56_CLASS_FOREIGN);
    in.provenance = KBM_V56_PROV_NONE;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "candidate_unknown") &&
          !d.rung4_may_count);

    /* XO / read error under site provenance: unknown, named. */
    memset(cave, 0, sizeof cave); build_state_ours(st);
    in = base_input(cave, st);
    in.cave_read_ok = 0; in.cave_xo = 1; in.cave = NULL;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "xo_no_cave") &&
          d.cave_clean_for_ladder == -1 && !d.rung4_may_count &&
          d.state_class == KBM_V56_CLASS_OURS);
    in = base_input(cave, st);
    in.state_read_ok = 0; in.state_xo = 1; in.state = NULL;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "xo_no_state") &&
          d.cave_clean_for_ladder == -1);
    in = base_input(cave, st);
    in.cave_read_ok = 0; in.cave = NULL;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "cave_read_error") &&
          d.cave_clean_for_ladder == -1);

    /* Installed-by-us with unreadable cave still proves rung 4,
     * but a readable foreign cave overrides the flag, and an
     * original site contradicts the installed claim. */
    in = base_input(cave, st);
    in.provenance = KBM_V56_PROV_INSTALLED;
    in.site_kind = KBM_V55_SITE_JUMP;
    in.cave_read_ok = 0; in.cave_xo = 1; in.cave = NULL;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "installed_ours_unreadable") &&
          d.rung4_may_count && d.cave_clean_for_ladder == 1);
    memcpy(cave, CAVE, sizeof cave); cave[3] ^= 0xff;
    in = base_input(cave, st);
    in.provenance = KBM_V56_PROV_INSTALLED;
    in.site_kind = KBM_V55_SITE_JUMP;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "cave_foreign") &&
          d.cave_clean_for_ladder == 0 && !d.rung4_may_count);
    memset(cave, 0, sizeof cave);
    in = base_input(cave, st);
    in.provenance = KBM_V56_PROV_INSTALLED;
    in.site_kind = KBM_V55_SITE_ORIG;
    in.cave_read_ok = 0; in.cave_xo = 1; in.cave = NULL;
    kbm_v56_evaluate(&in, &d);
    CHECK(!strcmp(d.verdict, "xo_no_cave") && !d.rung4_may_count);

    /* Hash framing: cave and state domains never collide on the
     * same leading bytes, and names are stable for API/UI. */
    memset(cave, 0, sizeof cave); memset(st, 0, sizeof st);
    in = base_input(cave, st);
    kbm_v56_evaluate(&in, &d);
    CHECK(d.cave_hash != d.state_hash);
    CHECK(!strcmp(kbm_v56_provenance_name(KBM_V56_PROV_INSTALLED),
                  "installed_by_us"));
    CHECK(!strcmp(kbm_v56_class_name(KBM_V56_CLASS_CORRUPT),
                  "corrupt"));

    printf("%s: %d checks, %d fails\n",
           fails ? "FAIL" : "PASS", checks, fails);
    return fails != 0;
}

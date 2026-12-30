/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v53 system-identity collector tests: candidate probing with
 * a fake filesystem; only system-path bytes that pass v52 attest;
 * wrong/malformed files refuse and probing continues; bounded
 * rounds/cooldown; proof never carries across titles.
 */
#include <stdio.h>
#include <string.h>
#include "../src/kbm_v53.h"

static int checks, fails;
#define CHECK(x) do { ++checks; if (!(x)) { ++fails; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static const char *PARAM_MIGUEL =
    "{\n"
    "  \"contentId\": \"UP9000-PPSA38500_00-GTA6ULTIMATE0000\",\n"
    "  \"contentVersion\": \"01.002.001\",\n"
    "  \"titleId\": \"PPSA38500\"\n"
    "}\n";
static const char *PARAM_OTHER_TITLE =
    "{\"contentId\":\"UP9000-PPSA01547_00-GTA6ULTIMATE0000\","
    "\"contentVersion\":\"01.002.001\",\"titleId\":\"PPSA01547\"}";

typedef struct {
    const char *path[KBM_V53_CANDIDATES];
    const char *body[KBM_V53_CANDIDATES];
    KbmV53ReadResult err[KBM_V53_CANDIDATES];
    int calls;
} FakeFs;

static KbmV53ReadResult fake_read(void *ctx, const char *path,
                                  char *buf, size_t cap,
                                  size_t *len_out) {
    FakeFs *fs = ctx;
    ++fs->calls;
    for (int i = 0; i < KBM_V53_CANDIDATES; ++i) {
        if (!fs->path[i] || strcmp(fs->path[i], path)) continue;
        if (fs->err[i] != KBM_V53_READ_OK) return fs->err[i];
        size_t n = strlen(fs->body[i]);
        if (n > cap) return KBM_V53_READ_TOO_BIG;
        memcpy(buf, fs->body[i], n);
        *len_out = n;
        return KBM_V53_READ_OK;
    }
    return KBM_V53_READ_NOT_FOUND;
}

static char g_buf[KBM_V52_PARAM_JSON_MAX];

int main(void) {
    char path[KBM_V53_PATH_MAX];
    CHECK(kbm_v53_candidate_path(0, "PPSA38500", path, sizeof path) == 0);
    CHECK(!strcmp(path, "/user/appmeta/PPSA38500/param.json"));
    CHECK(kbm_v53_candidate_path(KBM_V53_CANDIDATES, "PPSA38500",
                                 path, sizeof path) < 0);
    CHECK(kbm_v53_candidate_path(0, "../etc", path, sizeof path) < 0);
    CHECK(kbm_v53_candidate_path(0, "PPSA3850", path, sizeof path) < 0);

    /* Nothing readable: not_collected, all candidates tried, rung 1
     * unproven, cooldown and round cap bound the probing. */
    KbmV53Collector c;
    kbm_v53_collector_init(&c);
    FakeFs fs; memset(&fs, 0, sizeof fs);
    CHECK(kbm_v53_should_collect(&c, "PPSA38500", 1000));
    CHECK(!kbm_v53_collect(&c, "PPSA38500", 0x1423, 1000,
                           fake_read, &fs, g_buf, sizeof g_buf));
    CHECK(!strcmp(c.diag.verdict, "not_collected"));
    CHECK(c.diag.candidates_tried == KBM_V53_CANDIDATES);
    CHECK(c.diag.rung1_may_count == 0 && !c.diag.proven);
    CHECK(!strcmp(c.diag.last_error, "not_found"));
    CHECK(!kbm_v53_should_collect(&c, "PPSA38500", 1000 + 1000000000ull));
    CHECK(kbm_v53_should_collect(&c, "PPSA38500",
                                 1000 + KBM_V53_COOLDOWN_NS));
    for (int r = 1; r < KBM_V53_MAX_ROUNDS; ++r)
        kbm_v53_collect(&c, "PPSA38500", 0x1423,
                        1000 + (uint64_t)r * KBM_V53_COOLDOWN_NS,
                        fake_read, &fs, g_buf, sizeof g_buf);
    CHECK(c.rounds == KBM_V53_MAX_ROUNDS);
    CHECK(!kbm_v53_should_collect(&c, "PPSA38500",
                                  1000 + 99 * KBM_V53_COOLDOWN_NS));

    /* Miguel's combo readable at candidate 2: proven, source
     * recorded, cached (no re-probe for the same title). */
    kbm_v53_collector_init(&c);
    memset(&fs, 0, sizeof fs);
    char p2[KBM_V53_PATH_MAX];
    kbm_v53_candidate_path(2, "PPSA38500", p2, sizeof p2);
    fs.path[2] = p2; fs.body[2] = PARAM_MIGUEL;
    CHECK(kbm_v53_collect(&c, "PPSA38500", 0x1423, 5000,
                          fake_read, &fs, g_buf, sizeof g_buf));
    CHECK(!strcmp(c.diag.verdict, "system_identity_proven"));
    CHECK(!strcmp(c.diag.cls, "known"));
    CHECK(!strcmp(c.diag.game_version, "01.002.001"));
    CHECK(c.diag.rung1_may_count == 1 && c.diag.identity_system == 1);
    CHECK(c.diag.source_index == 2);
    CHECK(!strcmp(c.diag.source_path, p2));
    int calls = fs.calls;
    CHECK(!kbm_v53_should_collect(&c, "PPSA38500", 6000));
    CHECK(kbm_v53_collect(&c, "PPSA38500", 0x1423, 6000,
                          fake_read, &fs, g_buf, sizeof g_buf));
    CHECK(fs.calls == calls); /* cached proof: no file IO */

    /* Proof never carries across titles. */
    CHECK(kbm_v53_should_collect(&c, "PPSA01547", 7000));
    CHECK(!c.diag.proven && c.rounds == 0);

    /* Readable but wrong title at candidate 0, right file at
     * candidate 1: refusal does not stop the probe. */
    kbm_v53_collector_init(&c);
    memset(&fs, 0, sizeof fs);
    char p0[KBM_V53_PATH_MAX], p1[KBM_V53_PATH_MAX];
    kbm_v53_candidate_path(0, "PPSA38500", p0, sizeof p0);
    kbm_v53_candidate_path(1, "PPSA38500", p1, sizeof p1);
    fs.path[0] = p0; fs.body[0] = PARAM_OTHER_TITLE;
    fs.path[1] = p1; fs.body[1] = PARAM_MIGUEL;
    CHECK(kbm_v53_collect(&c, "PPSA38500", 0x1423, 8000,
                          fake_read, &fs, g_buf, sizeof g_buf));
    CHECK(c.diag.source_index == 1 && c.diag.proven);

    /* Only the wrong-title file readable: named refusal, no proof. */
    kbm_v53_collector_init(&c);
    memset(&fs, 0, sizeof fs);
    fs.path[0] = p0; fs.body[0] = PARAM_OTHER_TITLE;
    CHECK(!kbm_v53_collect(&c, "PPSA38500", 0x1423, 9000,
                           fake_read, &fs, g_buf, sizeof g_buf));
    CHECK(!strcmp(c.diag.verdict, "title_mismatch"));
    CHECK(!strcmp(c.diag.last_error, "refused"));
    CHECK(c.diag.rung1_may_count == 0);

    /* Denied everywhere: failure class recorded, still bounded. */
    kbm_v53_collector_init(&c);
    memset(&fs, 0, sizeof fs);
    for (int i = 0; i < KBM_V53_CANDIDATES; ++i) {
        static char paths[KBM_V53_CANDIDATES][KBM_V53_PATH_MAX];
        kbm_v53_candidate_path(i, "PPSA38500", paths[i],
                               sizeof paths[i]);
        fs.path[i] = paths[i];
        fs.err[i] = KBM_V53_READ_DENIED;
    }
    CHECK(!kbm_v53_collect(&c, "PPSA38500", 0x1423, 10000,
                           fake_read, &fs, g_buf, sizeof g_buf));
    CHECK(!strcmp(c.diag.last_error, "denied"));
    CHECK(!strcmp(c.diag.verdict, "not_collected"));

    /* Unlisted firmware: file is real but rung 1 still refuses. */
    kbm_v53_collector_init(&c);
    memset(&fs, 0, sizeof fs);
    fs.path[0] = p0; fs.body[0] = PARAM_MIGUEL;
    CHECK(!kbm_v53_collect(&c, "PPSA38500", 0x1430, 11000,
                           fake_read, &fs, g_buf, sizeof g_buf));
    CHECK(!strcmp(c.diag.verdict, "firmware_unlisted"));
    CHECK(c.diag.rung1_may_count == 0);

    /* Invalid title never probes. */
    kbm_v53_collector_init(&c);
    CHECK(!kbm_v53_should_collect(&c, "", 0));
    CHECK(!kbm_v53_should_collect(&c, "NPXS40087", 0));

    printf("%s: %d checks, %d fails\n",
           fails ? "FAIL" : "PASS", checks, fails);
    return fails ? 1 : 0;
}

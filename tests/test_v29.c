/* SPDX-License-Identifier: GPL-3.0-or-later
 * v29: candidato por offset (ASLR entre boots), uniao E/F,
 * retencao que preserva boot, parcial time_cap sem rotulo,
 * cobertura negativa por cena, trava ao concluir. */
#include "../src/kbm_v28.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond, msg) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); } } while (0)

/* One prompt page at base+0x100000 whose hash depends on scene,
 * plus filler pages stable across scenes. */
static KbmExfCapture make_cap(KbmExfScene scene, uint32_t boot,
                              uint64_t base, const char *reason) {
    KbmExfCapture c;
    memset(&c, 0, sizeof c);
    c.scene = scene;
    c.boot_id = boot;
    c.identity.pid = 42;
    snprintf(c.identity.title_id, sizeof c.identity.title_id, "PPSA38500");
    c.identity.base = base;
    c.identity.cr3 = 0x1000 + boot;
    snprintf(c.reason, sizeof c.reason, "%s", reason);
    c.page_count = 4;
    c.pages = malloc(4 * sizeof *c.pages);
    for (int i = 0; i < 4; i++) {
        c.pages[i].addr = base + 0x100000 + (uint64_t)i * 4096;
        c.pages[i].hash = 777 + (uint64_t)i;
    }
    c.pages[0].hash = scene == KBM_EXF_SCENE_E ? 111
                      : scene == KBM_EXF_SCENE_F ? 222 : 333;
    return c;
}
static void accept(KbmExfSession *s, KbmExfScene sc, uint32_t boot,
                   uint64_t base, const char *reason) {
    KbmExfCapture c = make_cap(sc, boot, base, reason);
    CHECK(kbm_exf_session_accept(s, &c) == 1, "accept");
    free(c.pages);
}

int main(void) {
    /* ASLR: boot1 base A, boot2 base B, same offset survives. */
    KbmExfSession s;
    kbm_exf_session_init(&s);
    const uint64_t base1 = 0x800000000ull, base2 = 0x900000000ull;
    for (int r = 0; r < 3; r++) {
        accept(&s, KBM_EXF_SCENE_N, 1, base1, "ok");
        accept(&s, KBM_EXF_SCENE_E, 1, base1, "ok");
        accept(&s, KBM_EXF_SCENE_N, 1, base1, "ok");
        accept(&s, KBM_EXF_SCENE_F, 1, base1, "ok");
        accept(&s, KBM_EXF_SCENE_N, 1, base1, "ok");
        accept(&s, KBM_EXF_SCENE_V, 1, base1, "ok");
        accept(&s, KBM_EXF_SCENE_N, 1, base1, "ok");
        accept(&s, KBM_EXF_SCENE_M, 1, base1, "ok");
    }
    /* Boot 2 with different base: eviction must keep boot1 evidence. */
    accept(&s, KBM_EXF_SCENE_E, 2, base2, "ok");
    accept(&s, KBM_EXF_SCENE_F, 2, base2, "ok");
    accept(&s, KBM_EXF_SCENE_N, 2, base2, "ok");
    int e_has_boot1 = 0, e_has_boot2 = 0;
    for (unsigned i = 0; i < s.capture_count[KBM_EXF_SCENE_E]; i++) {
        if (s.captures[KBM_EXF_SCENE_E][i].boot_id == 1) e_has_boot1 = 1;
        if (s.captures[KBM_EXF_SCENE_E][i].boot_id == 2) e_has_boot2 = 1;
    }
    CHECK(e_has_boot1 && e_has_boot2, "eviction preserves both boots");

    KbmExfPageCandidate cands[16];
    size_t dropped = 999;
    size_t nc = kbm_exf_session_candidates_ex(&s, cands, 16, &dropped);
    CHECK(nc >= 1, "candidate found across ASLR bases");
    CHECK(cands[0].survives == 1, "offset candidate survives A-B-A");
    CHECK(cands[0].key_is_offset == 1, "key is offset");
    CHECK(cands[0].addr == 0x100000, "offset value");
    CHECK(dropped == 0, "dropped counted");

    /* Per-scene negatives tracked; M present. */
    CHECK(s.wizard.cov.labelled_m == 3, "M counted per scene");
    CHECK(s.wizard.cov.labelled_n >= 3, "N counted per scene");

    /* Partial time_cap: stored, never labelled. */
    unsigned e_before = s.wizard.cov.labelled_e;
    KbmExfScene want = s.wizard.scene;
    accept(&s, want, 2, base2, "time_cap");
    CHECK(s.wizard.cov.labelled_e == e_before, "partial does not label");
    CHECK(strstr(s.last_reason, "accepted_partial") != NULL,
          "partial reason named");
    kbm_exf_session_reset(&s);

    /* Coverage without M does not close. */
    KbmExfCoverage cov;
    memset(&cov, 0, sizeof cov);
    cov.labelled_e = 20; cov.labelled_f = 20; cov.labelled_neg = 10;
    cov.labelled_n = 10; cov.labelled_m = 0;
    cov.repeats_e = 3; cov.repeats_f = 3; cov.boots = 2;
    CHECK(!kbm_exf_coverage_met(&cov), "no M = not met");
    cov.labelled_m = 2;
    CHECK(kbm_exf_coverage_met(&cov), "with M = met");

    /* Finished collection locks against eviction. */
    KbmExfSession f;
    kbm_exf_session_init(&f);
    f.wizard.cov = cov;
    f.wizard.finished = 1;
    KbmExfCapture c = make_cap(KBM_EXF_SCENE_E, 1, base1, "ok");
    CHECK(kbm_exf_session_accept(&f, &c) == 0, "finished locks");
    CHECK(strstr(f.last_reason, "collection_complete") != NULL,
          "lock reason named");
    free(c.pages);
    kbm_exf_session_reset(&f);

    /* Persistence format 2 roundtrip keeps per-scene counts. */
    KbmExfSession p;
    kbm_exf_session_init(&p);
    accept(&p, KBM_EXF_SCENE_N, 1, base1, "ok");
    accept(&p, KBM_EXF_SCENE_E, 1, base1, "ok");
    size_t cap = kbm_v28_session_blob_size(&p);
    uint8_t *blob = malloc(cap);
    int len = kbm_v28_session_serialize(&p, blob, cap);
    KbmExfSession p2;
    kbm_exf_session_init(&p2);
    CHECK(len > 0 && kbm_v28_session_deserialize(&p2, blob, len) == 1,
          "v2 blob roundtrip");
    CHECK(p2.wizard.cov.labelled_n == 1, "per-scene survived persist");
    free(blob);
    kbm_exf_session_reset(&p);
    kbm_exf_session_reset(&p2);

    printf("%s test_v29: %d checks, %d failures\n",
           failures ? "FAIL" : "PASS", checks, failures);
    return failures ? 1 : 0;
}

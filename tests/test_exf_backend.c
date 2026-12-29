/* SPDX-License-Identifier: GPL-3.0-or-later
 * v25 scanner backend session: vmmap summary, capture acceptance,
 * A-B-A candidate pages, wizard advance, hashes-only export. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/kbm_exf_backend.h"

static int checks;
#define CHECK(x) do { checks++; assert(x); } while (0)

/* Build a capture with 3 pages: candidate 0x10000 (value per scene),
 * noise 0x11000 (same everywhere), churn 0x12000 (differs always). */
static KbmExfCapture make_cap(KbmExfScene scene, uint32_t boot,
                              uint64_t cand_hash, uint64_t churn) {
    KbmExfCapture c;
    memset(&c, 0, sizeof c);
    c.scene = scene;
    c.boot_id = boot;
    c.identity.pid = 500;
    strcpy(c.identity.title_id, "PPSA38500");
    c.identity.base = 0x800000000ull;
    c.identity.cr3 = 0x1234000ull;
    strcpy(c.reason, "ok");
    c.pages = malloc(3 * sizeof *c.pages);
    c.page_count = 3;
    c.pages[0] = (KbmExfPageHash){ 0x10000, cand_hash };
    c.pages[1] = (KbmExfPageHash){ 0x11000, 0xAAAA };
    c.pages[2] = (KbmExfPageHash){ 0x12000, churn };
    c.bytes_read = 3 * 4096;
    return c;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return x < y ? -1 : x > y;
}

int main(void) {
    /* kbm_exf_sort replaces libc qsort (payload import regression) */
    {
        uint64_t v[257];
        for (int i = 0; i < 257; i++) v[i] = (uint64_t)((i * 73) % 257);
        kbm_exf_sort(v, 257, sizeof v[0], cmp_u64);
        for (int i = 0; i < 257; i++) CHECK(v[i] == (uint64_t)i);
        uint64_t one = 42;
        kbm_exf_sort(&one, 1, sizeof one, cmp_u64);
        CHECK(one == 42);
        kbm_exf_sort(NULL, 0, sizeof one, cmp_u64);
    }
    KbmExfSession s;
    kbm_exf_session_init(&s);

    /* vmmap summary: XO + DEVICE refused, writable counted */
    KbmExfVma vmas[] = {
        { 0x800000000ull, 0x801000000ull, 4, KBM_EXF_VMA_DEFAULT, 1 }, /* XO text */
        { 0x900000000ull, 0x900100000ull, 3, KBM_EXF_VMA_DEFAULT, 0 }, /* heap rw */
        { 0xA00000000ull, 0xA00001000ull, 3, KBM_EXF_VMA_DEVICE, 0 },
        { 0xB00000000ull, 0xB00001000ull, 0, KBM_EXF_VMA_UNKNOWN, 0 },
    };
    kbm_exf_session_set_vmmap(&s, vmas, 4);
    CHECK(s.vmmap.vmmap_valid && s.vmmap.vma_xo == 1);
    CHECK(s.vmmap.vma_device == 1 && s.vmmap.vma_unknown == 1);
    CHECK(s.vmmap.vma_readable == 1);
    CHECK(s.vmmap.bytes_writable == 0x100000ull);
    CHECK(!strcmp(s.vmmap.text_prot, "xo_no_aob"));

    /* rejected captures never count as evidence */
    KbmExfCapture bad = make_cap(KBM_EXF_SCENE_N, 1, 0x1111, 1);
    strcpy(bad.reason, "identity_drift");
    CHECK(kbm_exf_session_accept(&s, &bad) == 0);
    CHECK(s.captures_rejected == 1 && s.wizard.cov.labelled_neg == 0);
    free(bad.pages);

    /* wizard asks N first; feeding the rotation advances it */
    CHECK(s.wizard.scene == KBM_EXF_SCENE_N);
    /* 3 rounds, 2 boots: candidate stable per scene, N baseline,
     * M carries neither E nor F hash. */
    /* Follow the wizard rotation exactly (automatic collection):
     * 24 captures = 3 full N/E/N/F/N/V/N/M rotations, 2 boots. */
    for (int i = 0; i < 24; i++) {
        KbmExfScene sc = s.wizard.scene;
        uint64_t cand = sc == KBM_EXF_SCENE_E ? 0x2222 :
                        sc == KBM_EXF_SCENE_F ? 0x3333 :
                        sc == KBM_EXF_SCENE_V ? 0x4444 :
                        sc == KBM_EXF_SCENE_M ? 0x5555 : 0x1111;
        KbmExfCapture c = make_cap(sc, i >= 16 ? 2 : 1, cand, 100 + i);
        CHECK(kbm_exf_session_accept(&s, &c) == 1);
    }
    CHECK(s.captures_accepted == 24);
    CHECK(s.wizard.cov.labelled_e >= 3 && s.wizard.cov.labelled_f >= 3);
    CHECK(s.wizard.cov.boots == 2);

    KbmExfPageCandidate cands[16];
    size_t nc = kbm_exf_session_candidates(&s, cands, 16);
    CHECK(nc >= 1);
    CHECK(cands[0].addr == 0x10000 && cands[0].survives == 1);
    CHECK(cands[0].hash_e == 0x2222 && cands[0].hash_f == 0x3333);
    CHECK(cands[0].hash_n == 0x1111);
    /* noise page (same hash) and churn page (unstable) never survive */
    for (size_t i = 0; i < nc; i++)
        CHECK(cands[i].addr == 0x10000 || !cands[i].survives);

    /* status + export JSON: hashes/candidates only */
    char buf[16384];
    int len = kbm_exf_session_status_json(&s, buf, sizeof buf);
    CHECK(len > 0 && strstr(buf, "\"backend\":\"ps5_guarded_scanner\""));
    CHECK(strstr(buf, "\"text_prot\":\"xo_no_aob\""));
    CHECK(strstr(buf, "\"candidates_surviving\":1"));
    CHECK(strstr(buf, "\"renderer_ready\":0"));
    len = kbm_exf_session_export_json(&s, buf, sizeof buf);
    CHECK(len > 0 && strstr(buf, "\"addr\":\"0x10000\""));
    CHECK(strstr(buf, "hashes_and_candidates_only_no_dump"));
    CHECK(kbm_exf_session_export_json(&s, buf, 32) == -1);

    /* reset frees and returns to honest defaults */
    kbm_exf_session_reset(&s);
    CHECK(s.captures_accepted == 0 && s.wizard.scene == KBM_EXF_SCENE_N);
    CHECK(kbm_exf_session_candidates(&s, cands, 16) == 0);

    printf("PASS test_exf_backend (%d checks)\n", checks);
    return 0;
}

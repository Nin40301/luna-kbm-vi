/* SPDX-License-Identifier: GPL-3.0-or-later
 * v28: coleta/sombra E x F estavel — persistencia/retomada entre
 * boots, desfazer ultima captura, sombra so-log, resumo real. */
#include "../src/kbm_v28.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond, msg) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); } } while (0)

static KbmExfCapture make_cap(KbmExfScene scene, uint32_t boot,
                              uint64_t seed, size_t pages) {
    KbmExfCapture c;
    memset(&c, 0, sizeof c);
    c.scene = scene;
    c.boot_id = boot;
    c.at_ms = 1000 + seed;
    c.identity.pid = 42;
    snprintf(c.identity.title_id, sizeof c.identity.title_id, "PPSA38500");
    c.identity.base = 0x800000000ull;
    c.identity.cr3 = 0x12345000ull;
    c.bytes_read = pages * 4096;
    snprintf(c.reason, sizeof c.reason, "ok");
    c.pages = malloc(pages * sizeof *c.pages);
    c.page_count = pages;
    for (size_t i = 0; i < pages; i++) {
        c.pages[i].addr = 0x900000000ull + i * 4096;
        c.pages[i].hash = seed * 1000003ull + i * 97 + 1;
    }
    return c;
}

static void accept(KbmExfSession *s, KbmExfScene scene, uint32_t boot,
                   uint64_t seed) {
    KbmExfCapture c = make_cap(scene, boot, seed, 8);
    CHECK(kbm_exf_session_accept(s, &c) == 1, "capture accepted");
    free(c.pages);
}

int main(void) {
    /* --- coleta completa alcancavel + persistencia entre boots --- */
    KbmExfSession s;
    kbm_exf_session_init(&s);
    /* wizard rotation N E N F N V N M, boot 1 */
    uint64_t seed = 1;
    for (int round = 0; round < 3; round++) {
        KbmExfScene rot[8] = { KBM_EXF_SCENE_N, KBM_EXF_SCENE_E,
            KBM_EXF_SCENE_N, KBM_EXF_SCENE_F, KBM_EXF_SCENE_N,
            KBM_EXF_SCENE_V, KBM_EXF_SCENE_N, KBM_EXF_SCENE_M };
        for (int i = 0; i < 8; i++) {
            CHECK(s.wizard.scene == rot[i], "wizard rotation");
            accept(&s, rot[i], 1, seed++);
        }
    }
    CHECK(s.wizard.cov.labelled_e == 3, "E counted");
    CHECK(s.wizard.cov.labelled_f == 3, "F counted");
    CHECK(s.wizard.cov.boots == 1, "one boot so far");
    CHECK(s.history_count == 24, "history recorded");

    size_t cap = kbm_v28_session_blob_size(&s);
    CHECK(cap > 0 && cap <= KBM_V28_MAX_BLOB, "blob size sane");
    uint8_t *blob = malloc(cap);
    int len = kbm_v28_session_serialize(&s, blob, cap);
    CHECK(len > 0, "serialize ok");
    CHECK(kbm_v28_session_serialize(&s, blob, 16) == -1,
          "small cap refused");

    /* Simulate console reboot: fresh session, restore from disk. */
    KbmExfSession s2;
    kbm_exf_session_init(&s2);
    CHECK(kbm_v28_session_deserialize(&s2, blob, (size_t)len) == 1,
          "restore ok");
    CHECK(s2.resumed == 1, "resumed flag");
    CHECK(s2.wizard.cov.labelled_e == 3, "coverage survived reboot");
    CHECK(s2.capture_count[KBM_EXF_SCENE_E] == 3, "captures survived");
    CHECK(s2.captures[KBM_EXF_SCENE_E][0].page_count == 8,
          "page hashes survived");
    CHECK(s2.captures[KBM_EXF_SCENE_E][0].pages[0].hash ==
          s.captures[KBM_EXF_SCENE_E][0].pages[0].hash,
          "hash identical after restore");
    CHECK(s2.history_count == 24, "history survived");

    /* Boot 2 continues where boot 1 stopped. */
    accept(&s2, s2.wizard.scene, 2, 999);
    CHECK(s2.wizard.cov.boots == 2, "second boot counted after resume");

    /* Corrupt blob refused whole, session reset, reason named. */
    blob[len / 2] ^= 0xff;
    KbmExfSession s3;
    kbm_exf_session_init(&s3);
    CHECK(kbm_v28_session_deserialize(&s3, blob, (size_t)len) == 0,
          "corrupt refused");
    CHECK(s3.captures_accepted == 0, "corrupt leaves clean session");
    CHECK(strstr(s3.persist_reason, "restore_refused") != NULL,
          "refusal reason named");
    free(blob);
    kbm_exf_session_reset(&s3);

    /* --- desfazer ultima (cena errada nao conta) --- */
    unsigned e_before = s2.wizard.cov.labelled_e;
    unsigned hist_before = s2.history_count;
    CHECK(kbm_v28_session_undo_last(&s2) == 1, "undo ok");
    CHECK(s2.history_count == hist_before - 1, "history popped");
    CHECK(s2.wizard.cov.boots == 1, "boot 2 uncounted by undo");
    (void)e_before;
    KbmExfSession empty;
    kbm_exf_session_init(&empty);
    CHECK(kbm_v28_session_undo_last(&empty) == 0, "undo empty refused");
    kbm_exf_session_reset(&empty);

    /* Undo of an E capture decrements E and re-asks E. */
    KbmExfSession u;
    kbm_exf_session_init(&u);
    accept(&u, KBM_EXF_SCENE_N, 1, 1);
    accept(&u, KBM_EXF_SCENE_E, 1, 2);
    CHECK(u.wizard.cov.labelled_e == 1, "E=1 before undo");
    CHECK(kbm_v28_session_undo_last(&u) == 1, "undo E ok");
    CHECK(u.wizard.cov.labelled_e == 0, "E decremented");
    CHECK(u.wizard.scene == KBM_EXF_SCENE_E, "wizard re-asks E");
    CHECK(u.capture_count[KBM_EXF_SCENE_E] == 0, "stored E removed");
    kbm_exf_session_reset(&u);

    /* --- sombra so-log: contadores, nunca desenha/altera input --- */
    KbmExfEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.source = KBM_EXF_SRC_BUTTON_ONLY;
    KbmPrGate gate;
    memset(&gate, 0, sizeof gate);
    KbmExfShadow sh = kbm_exf_shadow_decide(&ev, NULL, 0, &gate, 5000, 0);
    CHECK(sh.would_show == KBM_PR_SHOW_KEEP,
          "button_only shadow keeps triangle");
    kbm_v28_shadow_log(&s2, &sh);
    CHECK(s2.shadow.events == 1 && s2.shadow.keep == 1,
          "shadow counters move");
    CHECK(s2.shadow.show_e == 0 && s2.shadow.show_f == 0,
          "no unproven show counted");

    /* --- resumo real + progresso PT --- */
    KbmV28Summary sum;
    kbm_v28_session_summary(&s2, &sum);
    CHECK(sum.coverage.labelled_e == s2.wizard.cov.labelled_e,
          "summary coverage real");
    CHECK(sum.resumed == 1, "summary resumed real");
    CHECK(sum.shadow.events == 1, "summary shadow real");
    char prog[256];
    CHECK(kbm_v28_progress_pt(&s2, prog, sizeof prog) > 0,
          "progress pt renders");
    CHECK(strstr(prog, "retomada") != NULL, "progress says resumed");

    /* Status JSON carries v28 fields. */
    char json[65536];
    int jl = kbm_exf_session_status_json(&s2, json, sizeof json);
    CHECK(jl > 0, "status json ok");
    CHECK(strstr(json, "\"resumed\":1") != NULL, "json resumed");
    CHECK(strstr(json, "\"undo_available\":1") != NULL, "json undo");
    CHECK(strstr(json, "\"draws_nothing\":1") != NULL, "json shadow honest");
    CHECK(strstr(json, "\"renderer_ready\":0") != NULL,
          "renderer still not ready");

    kbm_exf_session_reset(&s);
    kbm_exf_session_reset(&s2);
    printf("%s test_v28: %d checks, %d failures\n",
           failures ? "FAIL" : "PASS", checks, failures);
    return failures ? 1 : 0;
}

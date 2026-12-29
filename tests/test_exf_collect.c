/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host tests for kbm_exf_collect: pre-console E x F collection layer.
 * Synthetic only: no console, no game memory, no invented tuples used
 * as evidence (test tuples are fixtures proving the machine refuses
 * everything except an exact proven match). */
#include "../src/kbm_exf_collect.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmExfEvent ev_fixture(KbmExfSource src) {
    KbmExfEvent e;
    memset(&e, 0, sizeof e);
    e.source = src;
    e.ev.at_ms = 1000;
    e.ev.frame_id = 7;
    e.ev.site_id = 1;
    e.ev.icon_id = 3; /* triangle */
    e.ev.action_hash = 0xABC;
    e.ev.in_vehicle = 0;
    e.ev.in_menu = 0;
    e.ev.hold_variant = 0;
    e.control_id = 42;
    e.generation = 5;
    e.prompt_count = 1;
    e.hold_ring = 0;
    e.combo_mask = 0;
    return e;
}

static KbmExfTuple tuple_fixture(KbmExfSource src, KbmPrShow show) {
    KbmExfTuple t;
    memset(&t, 0, sizeof t);
    t.source = src;
    t.base.site_id = 1;
    t.base.icon_id = 3;
    t.base.action_hash = 0xABC;
    t.base.caller_id = src == KBM_EXF_SRC_CALLER ? 9 : 0;
    t.base.in_vehicle = 0;
    t.base.in_menu = 0;
    t.base.hold_variant = 0;
    t.base.show = show;
    t.control_id = 42;
    t.generation = 5;
    t.prompt_count = 1;
    t.hold_ring = 0;
    t.combo_mask = 0;
    return t;
}

static void test_shadow(void) {
    KbmPrGate gate = {1, KBM_PR_OWNER_KBM};
    KbmExfTuple tuples[1] = {tuple_fixture(KBM_EXF_SRC_TOKEN, KBM_PR_SHOW_F)};

    /* button_only / none never decide, even with a matching tuple. */
    KbmExfEvent e = ev_fixture(KBM_EXF_SRC_BUTTON_ONLY);
    KbmExfShadow s = kbm_exf_shadow_decide(&e, tuples, 1, &gate, 1010, 7);
    CHECK(s.would_show == KBM_PR_SHOW_KEEP);
    CHECK(strcmp(s.reason, "button_only_never_decides") == 0);
    e = ev_fixture(KBM_EXF_SRC_NONE);
    s = kbm_exf_shadow_decide(&e, tuples, 1, &gate, 1010, 7);
    CHECK(s.would_show == KBM_PR_SHOW_KEEP);

    /* Exact proven token tuple -> would_show F, blocks E. */
    e = ev_fixture(KBM_EXF_SRC_TOKEN);
    s = kbm_exf_shadow_decide(&e, tuples, 1, &gate, 1010, 7);
    CHECK(s.would_show == KBM_PR_SHOW_F && s.block_e == 1 && s.block_f == 0);
    CHECK(s.age_ms == 10);

    /* Generation/count/hold/combo mismatches refuse. */
    KbmExfEvent bad = e; bad.generation = 6;
    CHECK(kbm_exf_shadow_decide(&bad, tuples, 1, &gate, 1010, 7).would_show
          == KBM_PR_SHOW_KEEP);
    bad = e; bad.prompt_count = 2;
    CHECK(kbm_exf_shadow_decide(&bad, tuples, 1, &gate, 1010, 7).would_show
          == KBM_PR_SHOW_KEEP);
    bad = e; bad.hold_ring = 1;
    CHECK(kbm_exf_shadow_decide(&bad, tuples, 1, &gate, 1010, 7).would_show
          == KBM_PR_SHOW_KEEP);
    bad = e; bad.combo_mask = 0x10;
    CHECK(kbm_exf_shadow_decide(&bad, tuples, 1, &gate, 1010, 7).would_show
          == KBM_PR_SHOW_KEEP);

    /* Stale, toggle OFF, DualSense owner, menu: all keep. */
    CHECK(kbm_exf_shadow_decide(&e, tuples, 1, &gate, 2000, 7).state
          == KBM_PR_STATE_STALE);
    KbmPrGate off = {0, KBM_PR_OWNER_KBM};
    CHECK(kbm_exf_shadow_decide(&e, tuples, 1, &off, 1010, 7).would_show
          == KBM_PR_SHOW_KEEP);
    KbmPrGate ds = {1, KBM_PR_OWNER_DUALSENSE};
    CHECK(kbm_exf_shadow_decide(&e, tuples, 1, &ds, 1010, 7).would_show
          == KBM_PR_SHOW_KEEP);
    bad = e; bad.ev.in_menu = 1;
    CHECK(kbm_exf_shadow_decide(&bad, tuples, 1, &gate, 1010, 7).would_show
          == KBM_PR_SHOW_KEEP);

    /* Ambiguous same tuple E and F. */
    KbmExfTuple amb[2] = {tuple_fixture(KBM_EXF_SRC_TOKEN, KBM_PR_SHOW_E),
                           tuple_fixture(KBM_EXF_SRC_TOKEN, KBM_PR_SHOW_F)};
    s = kbm_exf_shadow_decide(&e, amb, 2, &gate, 1010, 7);
    CHECK(s.state == KBM_PR_STATE_AMBIGUOUS &&
          s.would_show == KBM_PR_SHOW_KEEP);

    /* control_id source needs its field; caller needs caller_id. */
    KbmExfTuple ct = tuple_fixture(KBM_EXF_SRC_CONTROL_ID, KBM_PR_SHOW_E);
    e = ev_fixture(KBM_EXF_SRC_CONTROL_ID);
    CHECK(kbm_exf_shadow_decide(&e, &ct, 1, &gate, 1010, 7).would_show
          == KBM_PR_SHOW_E);
    ct.control_id = 0;
    CHECK(!kbm_exf_tuple_valid(&ct));
    KbmExfTuple bt = tuple_fixture(KBM_EXF_SRC_BUTTON_ONLY, KBM_PR_SHOW_F);
    CHECK(!kbm_exf_tuple_valid(&bt));
}

/* ---- scanner fakes ---- */
typedef struct {
    KbmExfIdentity id;
    int drift_after;      /* chunks before identity changes, -1 never */
    int reads;
    int phantom;          /* return success without touching buffer */
    int fail_read;
    uint64_t now;
    uint64_t hashes[64];
    int nhashes;
} Fake;

static int fake_read(void *ctx, uint64_t addr, uint8_t *buf, size_t len) {
    Fake *f = ctx;
    (void)addr;
    f->reads++;
    if (f->fail_read) return -1;
    if (f->phantom) return (int)len;
    memset(buf, 0x11, len);
    buf[0] = 0x22;
    return (int)len;
}
static int fake_identity(void *ctx, KbmExfIdentity *out) {
    Fake *f = ctx;
    *out = f->id;
    if (f->drift_after >= 0 && f->reads > f->drift_after) out->cr3 ^= 1;
    return 1;
}
static uint64_t fake_now(void *ctx) { return ((Fake *)ctx)->now; }
static void fake_chunk(void *ctx, uint64_t a, size_t l, uint64_t h) {
    Fake *f = ctx; (void)a; (void)l;
    if (f->nhashes < 64) f->hashes[f->nhashes++] = h;
}

static void test_scanner(void) {
    static uint8_t buf[KBM_EXF_CHUNK_BYTES];
    KbmExfIdentity id = {123, "PPSA38500", 0x100000, 0xABC000};
    KbmExfVma vmas[] = {
        {0x100000, 0x130000, KBM_EXF_PROT_READ | KBM_EXF_PROT_EXEC,
         KBM_EXF_VMA_VNODE, 1},
        {0x200000, 0x210000, KBM_EXF_PROT_EXEC, KBM_EXF_VMA_VNODE, 1}, /* XO */
        {0x300000, 0x310000, KBM_EXF_PROT_READ, KBM_EXF_VMA_DEVICE, 0},
        {0x400000, 0x410000, KBM_EXF_PROT_READ, KBM_EXF_VMA_PHYS, 0},
        {0x500000, 0x510000, KBM_EXF_PROT_READ, KBM_EXF_VMA_UNKNOWN, 0},
        {0x600000, 0x600000, KBM_EXF_PROT_READ, KBM_EXF_VMA_DEFAULT, 0},
    };
    CHECK(kbm_exf_vma_readable(&vmas[0]));
    CHECK(!kbm_exf_vma_readable(&vmas[1]));
    CHECK(strcmp(kbm_exf_vma_refuse_reason(&vmas[1]),
                 "xo_execute_only") == 0);
    CHECK(!kbm_exf_vma_readable(&vmas[2]));
    CHECK(!kbm_exf_vma_readable(&vmas[3]));
    CHECK(!kbm_exf_vma_readable(&vmas[4]));
    CHECK(strcmp(kbm_exf_text_prot_name(vmas, 6), "xo_no_aob") == 0);

    Fake f; memset(&f, 0, sizeof f); f.id = id; f.drift_after = -1;
    KbmExfScanResult r = kbm_exf_scan_guarded(
        vmas, 6, &id, NULL, buf, sizeof buf,
        fake_read, fake_identity, fake_now, fake_chunk, &f);
    CHECK(r.completed && strcmp(r.reason, "ok") == 0);
    CHECK(r.bytes_read == 0x30000 && r.chunks == 3);
    CHECK(r.vmas_scanned == 1 && r.vmas_refused == 5);
    CHECK(f.nhashes == 3);

    /* Identity drift aborts. */
    memset(&f, 0, sizeof f); f.id = id; f.drift_after = 1;
    r = kbm_exf_scan_guarded(vmas, 6, &id, NULL, buf, sizeof buf,
                             fake_read, fake_identity, fake_now,
                             fake_chunk, &f);
    CHECK(!r.completed && strcmp(r.reason, "identity_drift") == 0);

    /* Phantom read caught by sentinel. */
    memset(&f, 0, sizeof f); f.id = id; f.drift_after = -1; f.phantom = 1;
    r = kbm_exf_scan_guarded(vmas, 6, &id, NULL, buf, sizeof buf,
                             fake_read, fake_identity, fake_now,
                             fake_chunk, &f);
    CHECK(!r.completed && strcmp(r.reason, "sentinel") == 0);

    /* Cancel + caps. */
    volatile int cancel = 1;
    KbmExfScanLimits lim = {0, 0, &cancel};
    memset(&f, 0, sizeof f); f.id = id; f.drift_after = -1;
    r = kbm_exf_scan_guarded(vmas, 6, &id, &lim, buf, sizeof buf,
                             fake_read, fake_identity, fake_now,
                             fake_chunk, &f);
    CHECK(strcmp(r.reason, "cancelled") == 0);
    KbmExfScanLimits cap = {KBM_EXF_CHUNK_BYTES, 0, NULL};
    memset(&f, 0, sizeof f); f.id = id; f.drift_after = -1;
    r = kbm_exf_scan_guarded(vmas, 6, &id, &cap, buf, sizeof buf,
                             fake_read, fake_identity, fake_now,
                             fake_chunk, &f);
    CHECK(strcmp(r.reason, "total_cap") == 0 && r.bytes_read == KBM_EXF_CHUNK_BYTES);

    /* Signature verdicts. */
    KbmPrAobResult ok; memset(&ok, 0, sizeof ok); ok.ok = 1; ok.count = 1;
    CHECK(kbm_exf_signature_verdict(&ok, "readable") == KBM_EXF_SIG_UNIQUE);
    CHECK(kbm_exf_signature_verdict(NULL, "xo_no_aob")
          == KBM_EXF_SIG_XO_NO_AOB);
    KbmPrAobResult two; memset(&two, 0, sizeof two); two.count = 2;
    CHECK(kbm_exf_signature_verdict(&two, "readable")
          == KBM_EXF_SIG_REFUSED);
}

static void test_differential(void) {
    KbmExfSample s[64];
    size_t n = 0;
    for (int i = 0; i < 3; i++) {
        s[n++] = (KbmExfSample){KBM_EXF_SCENE_E, 77, 0xE1, 1};
        s[n++] = (KbmExfSample){KBM_EXF_SCENE_F, 77, 0xF1, 2};
        s[n++] = (KbmExfSample){KBM_EXF_SCENE_N, 77, 0x00, 1};
    }
    s[n++] = (KbmExfSample){KBM_EXF_SCENE_M, 77, 0x99, 1};
    s[n++] = (KbmExfSample){KBM_EXF_SCENE_V, 77, 0xF1, 2};
    KbmExfCandidate c = kbm_exf_differential(s, n, 77);
    CHECK(c.survives && strcmp(c.reason, "aba_survivor") == 0);

    /* Menu pollution kills it. */
    s[n++] = (KbmExfSample){KBM_EXF_SCENE_M, 77, 0xE1, 1};
    c = kbm_exf_differential(s, n, 77);
    CHECK(!c.survives && strcmp(c.reason, "present_in_menu") == 0);

    /* Single boot refuses. */
    KbmExfSample one[16]; size_t m = 0;
    for (int i = 0; i < 3; i++) {
        one[m++] = (KbmExfSample){KBM_EXF_SCENE_E, 1, 0xE1, 1};
        one[m++] = (KbmExfSample){KBM_EXF_SCENE_F, 1, 0xF1, 1};
        one[m++] = (KbmExfSample){KBM_EXF_SCENE_N, 1, 0x00, 1};
    }
    c = kbm_exf_differential(one, m, 1);
    CHECK(!c.survives && strcmp(c.reason, "single_boot") == 0);

    /* E == F refuses. */
    one[1].value_hash = 0xE1; one[4].value_hash = 0xE1;
    one[7].value_hash = 0xE1;
    c = kbm_exf_differential(one, m, 1);
    CHECK(!c.survives);
}

static void test_wizard(void) {
    KbmExfWizard w;
    kbm_exf_wizard_init(&w);
    CHECK(w.scene == KBM_EXF_SCENE_N);
    CHECK(kbm_exf_scene_instruction_pt(KBM_EXF_SCENE_F) != NULL);
    /* Drive the wizard through rotation until coverage targets met. */
    for (int i = 0; i < 400 && !kbm_exf_coverage_met(&w.cov); i++)
        kbm_exf_wizard_record(&w, i < 200 ? 1u : 2u);
    CHECK(w.cov.labelled_e >= KBM_EXF_TARGET_E);
    CHECK(w.cov.labelled_f >= KBM_EXF_TARGET_F);
    CHECK(w.cov.labelled_neg >= KBM_EXF_TARGET_NEG);
    CHECK(w.cov.boots >= 2);
    CHECK(kbm_exf_coverage_permille(&w.cov) == 1000);
    kbm_exf_wizard_divergence(&w);
    CHECK(!kbm_exf_coverage_met(&w.cov));

    KbmExfProvenance p = kbm_exf_provenance_default();
    CHECK(p.renderer_ready == 0 && p.collect_only == 1);
    CHECK(p.would_show == KBM_PR_SHOW_KEEP);
    CHECK(p.signal_source == KBM_EXF_SRC_NONE);
}

int main(void) {
    test_shadow();
    test_scanner();
    test_differential();
    test_wizard();
    printf("%s: test_exf_collect %d checks, %d fails\n",
           fails ? "FAIL" : "PASS", checks, fails);
    return fails ? 1 : 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v51 — promotion ladder evaluator. See kbm_v51.h.
 * Fail-closed: missing/unknown evidence never counts as a rung,
 * rungs cannot be skipped, and no combo is promoted at runtime.
 */
#include "kbm_v51.h"
#include <string.h>

static const char *const STEP_NAMES[KBM_V51_STEP_COUNT] = {
    "identity_system", "aob_one_hit", "expected_bytes", "cave_clean",
    "writable", "rollback_rehearsed", "console_proof"
};
static const char *const STEP_PT[KBM_V51_STEP_COUNT] = {
    "identidade title/versao/firmware vinda do sistema",
    "assinatura AOB com exatamente 1 hit no modulo",
    "bytes esperados e contexto vizinho conferidos",
    "cave/state zerados ou comprovadamente nossos",
    "escrita provada neste firmware/instalacao (XO recusa)",
    "rollback ensaiado: kill switch drena, restaura e verifica",
    "prova no console do combo exato (foto/log)"
};

const char *kbm_v51_step_name(int step) {
    if (step < 1 || step > KBM_V51_STEP_COUNT) return "none";
    return STEP_NAMES[step - 1];
}

static int nonempty(const char *s) { return s && s[0]; }

KbmV51Result kbm_v51_evaluate(const KbmV51Input *in) {
    KbmV51Result r;
    memset(&r, 0, sizeof r);
    r.collect_only = 1;

    const char *title = in ? in->title_id : NULL;
    const char *version = in ? in->game_version : NULL;
    uint32_t fw = in ? in->firmware : 0;
    KbmV31Classification cls = kbm_v31_classify(title, version, fw);
    r.cls = cls.cls;

    /* Raw per-rung evidence, before sequencing. */
    int raw[KBM_V51_STEP_COUNT];
    raw[0] = in && in->identity_source == KBM_V51_IDENTITY_SYSTEM &&
             nonempty(title) && nonempty(version) && fw != 0 &&
             cls.cls != KBM_V31_CLASS_UNKNOWN;
    raw[1] = in && in->aob_hits == 1;
    raw[2] = in && in->expected_bytes_ok == 1;
    raw[3] = in && in->cave_clean == 1;
    raw[4] = in && in->writable_ok == 1;
    raw[5] = in && in->rollback_rehearsed == 1;
    raw[6] = in && in->console_proof == 1;

    /* Sequential: stop at the first missing rung; anything proven
     * past the gap is out-of-order evidence, not progress. */
    int gap = 0;
    for (int i = 0; i < KBM_V51_STEP_COUNT; i++) {
        if (!gap && raw[i]) {
            r.steps_done |= (1u << i);
            r.steps_done_count++;
        } else {
            if (!gap) { gap = 1; r.next_step = i + 1; }
            else if (raw[i]) r.out_of_order = 1;
            r.steps_missing |= (1u << i);
        }
    }
    r.next_step_name = kbm_v51_step_name(r.next_step);
    r.next_step_pt = r.next_step ? STEP_PT[r.next_step - 1]
                                 : "escada completa neste combo";

    int ladder_full = r.steps_done == KBM_V51_STEPS_ALL;
    int key_ok = in && in->profile_key_complete == 1;

    switch (cls.cls) {
    case KBM_V31_CLASS_UNKNOWN:
        r.verdict = "unknown_combo";
        break;
    case KBM_V31_CLASS_REFUSED:
        /* A refused combo stays refused even with a full ladder:
         * promotion needs a code release changing the matrix row. */
        r.verdict = ladder_full && key_ok ? "candidate_for_promotion"
                                          : "refused_collect_only";
        break;
    case KBM_V31_CLASS_COMPAT:
        r.verdict = ladder_full && key_ok ? "candidate_for_promotion"
                                          : "compat_collect_only";
        break;
    case KBM_V31_CLASS_KNOWN:
    default:
        if (ladder_full && key_ok) {
            r.verdict = "known_proven";
            r.collect_only = 0;
            r.write_may_be_gated = 1;
        } else {
            r.verdict = "known_collecting";
        }
        break;
    }
    return r;
}

void kbm_v51_diag(const KbmV51Input *in, KbmV51Diag *out) {
    if (!out) return;
    KbmV51Result r = kbm_v51_evaluate(in);
    memset(out, 0, sizeof *out);
    /* Bounded copies without snprintf format machinery. */
    size_t n = strlen(r.verdict);
    if (n >= sizeof out->verdict) n = sizeof out->verdict - 1;
    memcpy(out->verdict, r.verdict, n);
    const char *cls = kbm_v31_class_name(r.cls);
    n = strlen(cls);
    if (n >= sizeof out->cls) n = sizeof out->cls - 1;
    memcpy(out->cls, cls, n);
    n = strlen(r.next_step_name);
    if (n >= sizeof out->next_step_name) n = sizeof out->next_step_name - 1;
    memcpy(out->next_step_name, r.next_step_name, n);
    out->steps_done = r.steps_done;
    out->steps_missing = r.steps_missing;
    out->steps_done_count = r.steps_done_count;
    out->next_step = r.next_step;
    out->out_of_order = r.out_of_order;
    out->collect_only = r.collect_only;
    out->write_may_be_gated = r.write_may_be_gated;
}

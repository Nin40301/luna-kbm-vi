/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_exf_collect.h"
#include <string.h>

/* ---- 1. signal source ---------------------------------------------------- */

const char *kbm_exf_source_name(KbmExfSource s) {
    switch (s) {
    case KBM_EXF_SRC_TOKEN: return "token";
    case KBM_EXF_SRC_CONTROL_ID: return "control_id";
    case KBM_EXF_SRC_CALLER: return "caller";
    case KBM_EXF_SRC_BUTTON_ONLY: return "button_only";
    default: return "none";
    }
}

int kbm_exf_source_can_prove(KbmExfSource s) {
    return s == KBM_EXF_SRC_TOKEN || s == KBM_EXF_SRC_CONTROL_ID ||
           s == KBM_EXF_SRC_CALLER;
}

/* ---- 2. extended tuple --------------------------------------------------- */

int kbm_exf_tuple_valid(const KbmExfTuple *t) {
    if (!t) return 0;
    if (!kbm_exf_source_can_prove(t->source)) return 0;
    if (t->base.show != KBM_PR_SHOW_E && t->base.show != KBM_PR_SHOW_F)
        return 0;
    if (t->base.site_id == 0 || t->base.icon_id == 0) return 0;
    if (t->base.in_vehicle != 0 && t->base.in_vehicle != 1) return 0;
    if (t->base.in_menu != 0) return 0;
    if (t->base.hold_variant < -1 || t->base.hold_variant > 1) return 0;
    if (t->hold_ring < -1 || t->hold_ring > 1) return 0;
    /* The proving field for the declared source must be present. */
    switch (t->source) {
    case KBM_EXF_SRC_TOKEN:
        if (!t->base.action_hash && !t->base.label_hash) return 0;
        break;
    case KBM_EXF_SRC_CONTROL_ID:
        if (!t->control_id) return 0;
        break;
    case KBM_EXF_SRC_CALLER:
        if (!t->base.caller_id) return 0;
        break;
    default:
        return 0;
    }
    return 1;
}

int kbm_exf_tuple_matches(const KbmExfTuple *t, const KbmExfEvent *ev) {
    if (!kbm_exf_tuple_valid(t) || !ev) return 0;
    if (ev->source != t->source) return 0;
    const KbmPrEvent *e = &ev->ev;
    if (t->base.site_id != e->site_id || t->base.icon_id != e->icon_id)
        return 0;
    if (t->base.action_hash != e->action_hash) return 0;
    if (t->base.label_hash != e->label_hash) return 0;
    if (t->base.caller_id != e->caller_id) return 0;
    if (t->base.in_vehicle != e->in_vehicle) return 0;
    if (t->base.in_menu != e->in_menu) return 0;
    if (t->base.hold_variant != -1 &&
        t->base.hold_variant != e->hold_variant) return 0;
    if (t->control_id != ev->control_id) return 0;
    /* generation/prompt_count 0 in the tuple = proven not distinguished;
     * otherwise exact, so an unknown event value never matches. */
    if (t->generation && t->generation != ev->generation) return 0;
    if (t->prompt_count && t->prompt_count != ev->prompt_count) return 0;
    if (t->hold_ring != -1 && t->hold_ring != ev->hold_ring) return 0;
    if (t->combo_mask != ev->combo_mask) return 0;
    return 1;
}

/* ---- 6. shadow ----------------------------------------------------------- */

static KbmExfShadow shadow_keep(KbmPrState st, const char *reason,
                                KbmExfSource src, uint64_t age) {
    KbmExfShadow s;
    memset(&s, 0, sizeof s);
    s.would_show = KBM_PR_SHOW_KEEP;
    s.state = st;
    s.reason = reason;
    s.source = src;
    s.age_ms = age;
    return s;
}

KbmExfShadow kbm_exf_shadow_decide(const KbmExfEvent *ev,
                                   const KbmExfTuple *tuples,
                                   size_t tuple_count,
                                   const KbmPrGate *gate,
                                   uint64_t now_ms, uint64_t now_frame) {
    if (!ev || !gate)
        return shadow_keep(KBM_PR_STATE_REFUSED, "no_event",
                           KBM_EXF_SRC_NONE, UINT64_MAX);
    uint64_t age = now_ms >= ev->ev.at_ms ? now_ms - ev->ev.at_ms
                                          : UINT64_MAX;
    if (!gate->toggle_on)
        return shadow_keep(KBM_PR_STATE_REFUSED, "toggle_off",
                           ev->source, age);
    if (gate->owner != KBM_PR_OWNER_KBM)
        return shadow_keep(KBM_PR_STATE_REFUSED, "owner_not_kbm",
                           ev->source, age);
    /* The core rule: button alone / no signal never decides on foot. */
    if (!kbm_exf_source_can_prove(ev->source))
        return shadow_keep(KBM_PR_STATE_REFUSED,
                           ev->source == KBM_EXF_SRC_BUTTON_ONLY
                               ? "button_only_never_decides"
                               : "no_signal",
                           ev->source, age);
    if (age == UINT64_MAX || age > KBM_PROMPT_RENDER_MAX_AGE_MS)
        return shadow_keep(KBM_PR_STATE_STALE, "stale_event",
                           ev->source, age);
    if (ev->ev.frame_id && now_frame && ev->ev.frame_id != now_frame)
        return shadow_keep(KBM_PR_STATE_STALE, "stale_frame",
                           ev->source, age);
    if (ev->ev.in_menu != 0)
        return shadow_keep(KBM_PR_STATE_REFUSED, "in_menu", ev->source, age);
    if (ev->ev.in_vehicle != 0 && ev->ev.in_vehicle != 1)
        return shadow_keep(KBM_PR_STATE_REFUSED, "context_unknown",
                           ev->source, age);
    if (ev->hold_ring < -1 || ev->hold_ring > 1)
        return shadow_keep(KBM_PR_STATE_REFUSED, "hold_invalid",
                           ev->source, age);
    if (!tuples || tuple_count == 0)
        return shadow_keep(KBM_PR_STATE_UNKNOWN, "no_tuples",
                           ev->source, age);

    KbmPrShow found = KBM_PR_SHOW_KEEP;
    for (size_t i = 0; i < tuple_count; i++) {
        if (!kbm_exf_tuple_matches(&tuples[i], ev)) continue;
        if (found == KBM_PR_SHOW_KEEP) found = tuples[i].base.show;
        else if (found != tuples[i].base.show)
            return shadow_keep(KBM_PR_STATE_AMBIGUOUS, "ambiguous_tuple",
                               ev->source, age);
    }
    if (found == KBM_PR_SHOW_KEEP)
        return shadow_keep(KBM_PR_STATE_UNKNOWN, "unknown_tuple",
                           ev->source, age);

    KbmExfShadow s;
    memset(&s, 0, sizeof s);
    s.would_show = found;
    s.state = found == KBM_PR_SHOW_E ? KBM_PR_STATE_PROVEN_E
                                     : KBM_PR_STATE_PROVEN_F;
    s.reason = found == KBM_PR_SHOW_E ? "would_show_e" : "would_show_f";
    s.source = ev->source;
    s.age_ms = age;
    s.block_e = (found == KBM_PR_SHOW_F);
    s.block_f = (found == KBM_PR_SHOW_E);
    return s;
}

/* ---- 3. guarded scanner --------------------------------------------------- */

const char *kbm_exf_vma_refuse_reason(const KbmExfVma *vma) {
    if (!vma) return "no_vma";
    if (vma->end <= vma->start) return "empty_range";
    switch (vma->type) {
    case KBM_EXF_VMA_DEVICE:
    case KBM_EXF_VMA_PHYS:
    case KBM_EXF_VMA_MGTDEVICE:
        return "device_excluded";
    case KBM_EXF_VMA_DEFAULT:
    case KBM_EXF_VMA_VNODE:
    case KBM_EXF_VMA_SWAP:
        break;
    default:
        return "unclassified_excluded";
    }
    if (!(vma->prot & KBM_EXF_PROT_READ))
        return (vma->prot & KBM_EXF_PROT_EXEC) ? "xo_execute_only"
                                               : "not_readable";
    return NULL; /* readable */
}

int kbm_exf_vma_readable(const KbmExfVma *vma) {
    return kbm_exf_vma_refuse_reason(vma) == NULL;
}

int kbm_exf_identity_equal(const KbmExfIdentity *a, const KbmExfIdentity *b) {
    if (!a || !b) return 0;
    return a->pid == b->pid && a->base == b->base && a->cr3 == b->cr3 &&
           strncmp(a->title_id, b->title_id, sizeof a->title_id) == 0;
}

uint64_t kbm_exf_fnv1a(const uint8_t *buf, size_t len) {
    uint64_t h = 1469598103934665603ull;
    if (!buf) return h;
    for (size_t i = 0; i < len; i++) {
        h ^= buf[i];
        h *= 1099511628211ull;
    }
    return h;
}

KbmExfScanResult kbm_exf_scan_guarded(const KbmExfVma *vmas, size_t vma_count,
                                      const KbmExfIdentity *expected,
                                      const KbmExfScanLimits *limits,
                                      uint8_t *chunk_buf, size_t chunk_buf_len,
                                      KbmExfReadFn read_fn,
                                      KbmExfIdentityFn identity_fn,
                                      KbmExfNowFn now_fn,
                                      KbmExfChunkFn chunk_fn, void *ctx) {
    KbmExfScanResult r;
    memset(&r, 0, sizeof r);
    r.reason = "no_readable_vma";
    if (!vmas || !expected || !chunk_buf ||
        chunk_buf_len < KBM_EXF_CHUNK_BYTES || !read_fn || !identity_fn)
        return r;
    uint64_t total_cap = limits && limits->total_cap
                             ? limits->total_cap : KBM_EXF_MAX_TOTAL;
    uint32_t time_cap = limits && limits->time_cap_ms
                            ? limits->time_cap_ms : KBM_EXF_MAX_MS;
    uint64_t t0 = now_fn ? now_fn(ctx) : 0;
    int any_readable = 0;

    for (size_t v = 0; v < vma_count; v++) {
        if (!kbm_exf_vma_readable(&vmas[v])) {
            r.vmas_refused++;
            continue;
        }
        any_readable = 1;
        uint64_t addr = vmas[v].start;
        while (addr < vmas[v].end) {
            if (limits && limits->cancel && *limits->cancel) {
                r.reason = "cancelled";
                return r;
            }
            if (now_fn && now_fn(ctx) - t0 > time_cap) {
                r.reason = "time_cap";
                return r;
            }
            if (r.bytes_read >= total_cap) {
                r.reason = "total_cap";
                return r;
            }
            /* Revalidate process identity before EVERY chunk. */
            KbmExfIdentity cur;
            memset(&cur, 0, sizeof cur);
            if (!identity_fn(ctx, &cur) ||
                !kbm_exf_identity_equal(&cur, expected)) {
                r.reason = "identity_drift";
                return r;
            }
            uint64_t remain = vmas[v].end - addr;
            size_t want = remain > KBM_EXF_CHUNK_BYTES
                              ? KBM_EXF_CHUNK_BYTES : (size_t)remain;
            if (want > total_cap - r.bytes_read)
                want = (size_t)(total_cap - r.bytes_read);
            memset(chunk_buf, KBM_EXF_SENTINEL, want);
            int got = read_fn(ctx, addr, chunk_buf, want);
            if (got < 0 || (size_t)got != want) {
                r.reason = "read_error";
                return r;
            }
            /* Phantom-read guard: buffer still all sentinel = the
             * backend claimed success without delivering bytes. */
            size_t i = 0;
            while (i < want && chunk_buf[i] == KBM_EXF_SENTINEL) i++;
            if (i == want) {
                r.reason = "sentinel";
                return r;
            }
            if (chunk_fn)
                chunk_fn(ctx, addr, want, kbm_exf_fnv1a(chunk_buf, want));
            r.bytes_read += want;
            r.chunks++;
            addr += want;
        }
        r.vmas_scanned++;
    }
    if (!any_readable) return r;
    r.completed = 1;
    r.reason = "ok";
    return r;
}

const char *kbm_exf_text_prot_name(const KbmExfVma *vmas, size_t count) {
    int readable_text = 0;
    if (!vmas) return "unknown";
    for (size_t i = 0; i < count; i++) {
        if (!vmas[i].is_text) continue;
        if ((vmas[i].prot & KBM_EXF_PROT_EXEC) &&
            !(vmas[i].prot & KBM_EXF_PROT_READ))
            return "xo_no_aob";
        if (vmas[i].prot & KBM_EXF_PROT_READ) readable_text = 1;
    }
    return readable_text ? "readable" : "unknown";
}

KbmExfSignature kbm_exf_signature_verdict(const KbmPrAobResult *aob,
                                          const char *text_prot) {
    if (aob && aob->ok) return KBM_EXF_SIG_UNIQUE;
    if (text_prot && strcmp(text_prot, "xo_no_aob") == 0 && !aob)
        return KBM_EXF_SIG_XO_NO_AOB;
    if (text_prot && strcmp(text_prot, "xo_no_aob") == 0 && aob &&
        aob->count == 0)
        return KBM_EXF_SIG_XO_NO_AOB;
    return KBM_EXF_SIG_REFUSED;
}

const char *kbm_exf_signature_name(KbmExfSignature s) {
    switch (s) {
    case KBM_EXF_SIG_UNIQUE: return "unique_expected_ok";
    case KBM_EXF_SIG_XO_NO_AOB: return "xo_no_aob";
    default: return "refused_not_collected";
    }
}

/* ---- 4. A-B-A differential ------------------------------------------------- */

const char *kbm_exf_scene_name(KbmExfScene s) {
    switch (s) {
    case KBM_EXF_SCENE_E: return "E";
    case KBM_EXF_SCENE_F: return "F";
    case KBM_EXF_SCENE_V: return "V";
    case KBM_EXF_SCENE_M: return "M";
    default: return "N";
    }
}

const char *kbm_exf_scene_instruction_pt(KbmExfScene s) {
    switch (s) {
    case KBM_EXF_SCENE_E:
        return "Fique longe de qualquer veiculo, olhando um prompt de "
               "interagir (triangulo). Nao aperte nada.";
    case KBM_EXF_SCENE_F:
        return "Fique a pe ao lado da porta de um veiculo, com o prompt "
               "de entrar visivel. Nao entre ainda.";
    case KBM_EXF_SCENE_V:
        return "Entre no veiculo e fique parado com o prompt de sair "
               "visivel.";
    case KBM_EXF_SCENE_M:
        return "Abra o mapa ou o menu e fique nele alguns segundos.";
    default:
        return "Fique a pe sem nenhum prompt na tela, longe de veiculo "
               "e de itens.";
    }
}

KbmExfCandidate kbm_exf_differential(const KbmExfSample *samples,
                                     size_t count, uint64_t slot_id) {
    KbmExfCandidate c;
    memset(&c, 0, sizeof c);
    c.slot_id = slot_id;
    c.reason = "insufficient_samples";
    if (!samples) return c;
    uint64_t h_e = 0, h_f = 0, h_n = 0;
    int e_stable = 1, f_stable = 1, n_stable = 1, m_polluted = 0;
    uint32_t boot_a = 0, boot_b = 0;
    for (size_t i = 0; i < count; i++) {
        const KbmExfSample *s = &samples[i];
        if (s->slot_id != slot_id) continue;
        if (!boot_a) boot_a = s->boot_id;
        else if (s->boot_id != boot_a) boot_b = s->boot_id;
        switch (s->scene) {
        case KBM_EXF_SCENE_E:
            if (!c.n_e) h_e = s->value_hash;
            else if (s->value_hash != h_e) e_stable = 0;
            c.n_e++;
            break;
        case KBM_EXF_SCENE_F:
            if (!c.n_f) h_f = s->value_hash;
            else if (s->value_hash != h_f) f_stable = 0;
            c.n_f++;
            break;
        case KBM_EXF_SCENE_N:
            if (!c.n_n) h_n = s->value_hash;
            else if (s->value_hash != h_n) n_stable = 0;
            c.n_n++;
            break;
        case KBM_EXF_SCENE_V: c.n_v++; break;
        case KBM_EXF_SCENE_M:
            c.n_m++;
            if ((c.n_e && s->value_hash == h_e) ||
                (c.n_f && s->value_hash == h_f))
                m_polluted = 1;
            break;
        default: break;
        }
    }
    /* Second pass for M: E/F hashes may be learned after M samples. */
    if (!m_polluted && c.n_e && c.n_f) {
        for (size_t i = 0; i < count; i++) {
            const KbmExfSample *s = &samples[i];
            if (s->slot_id == slot_id && s->scene == KBM_EXF_SCENE_M &&
                (s->value_hash == h_e || s->value_hash == h_f))
                m_polluted = 1;
        }
    }
    if (c.n_e < KBM_EXF_TARGET_REPEATS || c.n_f < KBM_EXF_TARGET_REPEATS ||
        c.n_n < 1)
        return c;
    if (!e_stable || !f_stable || !n_stable) {
        c.reason = "unstable_in_scene";
        return c;
    }
    if (h_e == h_f) { c.reason = "e_equals_f"; return c; }
    if (h_n == h_e || h_n == h_f) {
        c.reason = "no_return_to_baseline";
        return c;
    }
    if (m_polluted) { c.reason = "present_in_menu"; return c; }
    if (!boot_b) { c.reason = "single_boot"; return c; }
    c.survives = 1;
    c.reason = "aba_survivor";
    return c;
}

/* ---- 5. wizard + coverage --------------------------------------------------- */

void kbm_exf_wizard_init(KbmExfWizard *w) {
    if (!w) return;
    memset(w, 0, sizeof *w);
    w->scene = KBM_EXF_SCENE_N;
}

int kbm_exf_coverage_met(const KbmExfCoverage *cov) {
    if (!cov) return 0;
    return cov->labelled_e >= KBM_EXF_TARGET_E &&
           cov->labelled_f >= KBM_EXF_TARGET_F &&
           cov->labelled_neg >= KBM_EXF_TARGET_NEG &&
           cov->repeats_e >= KBM_EXF_TARGET_REPEATS &&
           cov->repeats_f >= KBM_EXF_TARGET_REPEATS &&
           cov->boots >= KBM_EXF_TARGET_BOOTS &&
           cov->labelled_n >= 3 && cov->labelled_m >= 2 &&
           cov->divergences == 0;
}

unsigned kbm_exf_coverage_permille(const KbmExfCoverage *cov) {
    if (!cov) return 0;
    unsigned parts[6];
    parts[0] = cov->labelled_e > KBM_EXF_TARGET_E ? 1000
               : cov->labelled_e * 1000 / KBM_EXF_TARGET_E;
    parts[1] = cov->labelled_f > KBM_EXF_TARGET_F ? 1000
               : cov->labelled_f * 1000 / KBM_EXF_TARGET_F;
    parts[2] = cov->labelled_neg > KBM_EXF_TARGET_NEG ? 1000
               : cov->labelled_neg * 1000 / KBM_EXF_TARGET_NEG;
    parts[3] = cov->repeats_e > KBM_EXF_TARGET_REPEATS ? 1000
               : cov->repeats_e * 1000 / KBM_EXF_TARGET_REPEATS;
    parts[4] = cov->repeats_f > KBM_EXF_TARGET_REPEATS ? 1000
               : cov->repeats_f * 1000 / KBM_EXF_TARGET_REPEATS;
    parts[5] = cov->boots > KBM_EXF_TARGET_BOOTS ? 1000
               : cov->boots * 1000 / KBM_EXF_TARGET_BOOTS;
    unsigned sum = 0;
    for (int i = 0; i < 6; i++) sum += parts[i];
    return sum / 6;
}

/* Scene rotation: N interleaved between labelled scenes so baseline
 * return is proven repeatedly, then V/M negatives. */
static const KbmExfScene kRotation[] = {
    KBM_EXF_SCENE_N, KBM_EXF_SCENE_E, KBM_EXF_SCENE_N, KBM_EXF_SCENE_F,
    KBM_EXF_SCENE_N, KBM_EXF_SCENE_V, KBM_EXF_SCENE_N, KBM_EXF_SCENE_M
};

KbmExfScene kbm_exf_wizard_record(KbmExfWizard *w, uint32_t boot_id) {
    if (!w) return KBM_EXF_SCENE_N;
    switch (w->scene) {
    case KBM_EXF_SCENE_E:
        w->cov.labelled_e++;
        if (w->cov.repeats_e < KBM_EXF_TARGET_REPEATS) w->cov.repeats_e++;
        break;
    case KBM_EXF_SCENE_F:
        w->cov.labelled_f++;
        if (w->cov.repeats_f < KBM_EXF_TARGET_REPEATS) w->cov.repeats_f++;
        break;
    case KBM_EXF_SCENE_N:
        w->cov.labelled_neg++; w->cov.labelled_n++;
        break;
    case KBM_EXF_SCENE_V:
        w->cov.labelled_neg++; w->cov.labelled_v++;
        break;
    case KBM_EXF_SCENE_M:
        w->cov.labelled_neg++; w->cov.labelled_m++;
        break;
    default:
        w->cov.labelled_neg++;
        break;
    }
    if (boot_id) {
        int seen = 0;
        for (int i = 0; i < 4; i++) if (w->boot_ids[i] == boot_id) seen = 1;
        if (!seen) {
            for (int i = 0; i < 4; i++)
                if (!w->boot_ids[i]) { w->boot_ids[i] = boot_id; break; }
            unsigned n = 0;
            for (int i = 0; i < 4; i++) if (w->boot_ids[i]) n++;
            w->cov.boots = n;
        }
    }
    w->scene_done++;
    /* Advance: next rotation scene still below its target. */
    size_t idx = w->rotation_idx;
    for (size_t step = 1; step <= sizeof kRotation / sizeof kRotation[0];
         step++) {
        KbmExfScene next =
            kRotation[(idx + step) % (sizeof kRotation / sizeof kRotation[0])];
        int needs = 1;
        if (next == KBM_EXF_SCENE_E &&
            w->cov.labelled_e >= KBM_EXF_TARGET_E) needs = 0;
        if (next == KBM_EXF_SCENE_F &&
            w->cov.labelled_f >= KBM_EXF_TARGET_F) needs = 0;
        if ((next == KBM_EXF_SCENE_N || next == KBM_EXF_SCENE_V ||
             next == KBM_EXF_SCENE_M) &&
            w->cov.labelled_neg >= KBM_EXF_TARGET_NEG &&
            w->cov.labelled_e >= KBM_EXF_TARGET_E &&
            w->cov.labelled_f >= KBM_EXF_TARGET_F)
            needs = 0;
        if (needs) {
            if (next != w->scene) w->scene_done = 0;
            w->scene = next;
            w->rotation_idx = (unsigned)((idx + step) %
                (sizeof kRotation / sizeof kRotation[0]));
            break;
        }
    }
    w->finished = kbm_exf_coverage_met(&w->cov);
    return w->scene;
}

void kbm_exf_wizard_divergence(KbmExfWizard *w) {
    if (!w) return;
    w->cov.divergences++;
    w->finished = 0;
}

/* ---- 7. provenance ---------------------------------------------------------- */

KbmExfProvenance kbm_exf_provenance_default(void) {
    KbmExfProvenance p;
    memset(&p, 0, sizeof p);
    p.signal_source = KBM_EXF_SRC_NONE;
    p.text_prot = "unknown";
    p.signature = KBM_EXF_SIG_REFUSED;
    p.would_show = KBM_PR_SHOW_KEEP;
    p.would_reason = "not_collected_pre_console";
    p.renderer_ready = 0;
    p.collect_only = 1;
    return p;
}

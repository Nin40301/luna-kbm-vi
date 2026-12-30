/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_exf_backend.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Heapsort, no libc qsort (see header note). */
void kbm_exf_sort(void *base, size_t n, size_t size,
                  int (*cmp)(const void *, const void *)) {
    unsigned char *b = base;
    if (!b || n < 2 || !size || !cmp) return;
    for (size_t start = n / 2; start-- > 0;) {
        size_t root = start;
        for (;;) {
            size_t child = root * 2 + 1;
            if (child >= n) break;
            if (child + 1 < n && cmp(b + child * size, b + (child + 1) * size) < 0)
                child++;
            if (cmp(b + root * size, b + child * size) >= 0) break;
            for (size_t k = 0; k < size; k++) {
                unsigned char t = b[root * size + k];
                b[root * size + k] = b[child * size + k];
                b[child * size + k] = t;
            }
            root = child;
        }
    }
    for (size_t end = n - 1; end > 0; end--) {
        for (size_t k = 0; k < size; k++) {
            unsigned char t = b[k];
            b[k] = b[end * size + k];
            b[end * size + k] = t;
        }
        size_t root = 0;
        for (;;) {
            size_t child = root * 2 + 1;
            if (child >= end) break;
            if (child + 1 < end && cmp(b + child * size, b + (child + 1) * size) < 0)
                child++;
            if (cmp(b + root * size, b + child * size) >= 0) break;
            for (size_t k = 0; k < size; k++) {
                unsigned char t = b[root * size + k];
                b[root * size + k] = b[child * size + k];
                b[child * size + k] = t;
            }
            root = child;
        }
    }
}

void kbm_exf_session_init(KbmExfSession *s) {
    if (!s) return;
    memset(s, 0, sizeof *s);
    kbm_exf_wizard_init(&s->wizard);
    snprintf(s->last_reason, sizeof s->last_reason, "idle");
    snprintf(s->vmmap.text_prot, sizeof s->vmmap.text_prot, "unknown");
    snprintf(s->shadow.last_reason, sizeof s->shadow.last_reason,
             "not_collected");
    snprintf(s->shadow.last_source, sizeof s->shadow.last_source, "none");
    snprintf(s->persist_reason, sizeof s->persist_reason, "not_saved_yet");
}

void kbm_exf_session_reset(KbmExfSession *s) {
    if (!s) return;
    for (int sc = 0; sc < KBM_EXF_SCENE_COUNT; sc++)
        for (unsigned i = 0; i < KBM_EXF_MAX_CAPTURES_PER_SCENE; i++)
            free(s->captures[sc][i].pages);
    kbm_exf_session_init(s);
}

void kbm_exf_session_set_vmmap(KbmExfSession *s,
                               const KbmExfVma *vmas, size_t count) {
    if (!s || !vmas) return;
    KbmExfVmmapSummary *m = &s->vmmap;
    memset(m, 0, sizeof *m);
    m->vmmap_valid = 1;
    m->vma_total = count;
    for (size_t i = 0; i < count; i++) {
        const KbmExfVma *v = &vmas[i];
        uint64_t len = v->end > v->start ? v->end - v->start : 0;
        const char *why = kbm_exf_vma_refuse_reason(v);
        if (!why) {
            m->vma_readable++;
            m->bytes_readable += len;
            if (v->prot & KBM_EXF_PROT_WRITE) m->bytes_writable += len;
        } else if (!strcmp(why, "xo_execute_only")) m->vma_xo++;
        else if (!strcmp(why, "device_excluded")) m->vma_device++;
        else m->vma_unknown++;
    }
    snprintf(m->text_prot, sizeof m->text_prot, "%s",
             kbm_exf_text_prot_name(vmas, count));
}

static int cmp_page(const void *a, const void *b) {
    uint64_t x = ((const KbmExfPageHash *)a)->addr;
    uint64_t y = ((const KbmExfPageHash *)b)->addr;
    return x < y ? -1 : x > y;
}

int kbm_exf_session_accept(KbmExfSession *s, KbmExfCapture *cap) {
    if (!s || !cap) return 0;
    /* v29: finished collection is locked: export/reset before more
     * captures can evict proven evidence. */
    if (s->wizard.finished) {
        s->captures_rejected++;
        snprintf(s->last_reason, sizeof s->last_reason,
                 "rejected:collection_complete");
        return 0;
    }
    int partial = !strcmp(cap->reason, "time_cap");
    int scan_ok = !strcmp(cap->reason, "ok") ||
                  !strcmp(cap->reason, "total_cap") || partial;
    if (!scan_ok || !cap->pages || cap->page_count == 0 ||
        cap->scene < 0 || cap->scene >= KBM_EXF_SCENE_COUNT) {
        s->captures_rejected++;
        snprintf(s->last_reason, sizeof s->last_reason, "rejected:%.20s",
                 cap->reason[0] ? cap->reason : "no_pages");
        return 0;
    }
    if (cap->page_count > KBM_EXF_MAX_PAGES_PER_CAPTURE)
        cap->page_count = KBM_EXF_MAX_PAGES_PER_CAPTURE;
    kbm_exf_sort(cap->pages, cap->page_count, sizeof *cap->pages, cmp_page);
    /* Dedupe same page (overlapping VMAs): keep first hash. */
    size_t w = 0;
    for (size_t i = 0; i < cap->page_count; i++) {
        if (w && cap->pages[i].addr == cap->pages[w - 1].addr) continue;
        cap->pages[w++] = cap->pages[i];
    }
    cap->page_count = w;

    cap->partial = partial;
    unsigned slot = s->capture_count[cap->scene];
    if (slot >= KBM_EXF_MAX_CAPTURES_PER_SCENE) {
        /* v29 boot-diverse eviction: never evict the only capture of
         * a boot while another boot has a duplicate in this scene. */
        unsigned victim = 0;
        for (unsigned i = 0; i < KBM_EXF_MAX_CAPTURES_PER_SCENE; i++) {
            unsigned same = 0;
            for (unsigned k = 0; k < KBM_EXF_MAX_CAPTURES_PER_SCENE; k++)
                if (s->captures[cap->scene][k].boot_id ==
                    s->captures[cap->scene][i].boot_id)
                    same++;
            if (same > 1 || s->captures[cap->scene][i].boot_id ==
                                cap->boot_id) {
                victim = i;
                break;
            }
        }
        free(s->captures[cap->scene][victim].pages);
        memmove(&s->captures[cap->scene][victim],
                &s->captures[cap->scene][victim + 1],
                sizeof(KbmExfCapture) *
                    (KBM_EXF_MAX_CAPTURES_PER_SCENE - victim - 1));
        slot = KBM_EXF_MAX_CAPTURES_PER_SCENE - 1;
    } else {
        s->capture_count[cap->scene]++;
    }
    s->captures[cap->scene][slot] = *cap;
    cap->pages = NULL;
    cap->page_count = 0;
    s->captures_accepted++;
    snprintf(s->last_reason, sizeof s->last_reason, "%s:%s",
             partial ? "accepted_partial" : "accepted",
             kbm_exf_scene_name(s->captures[cap->scene][slot].scene));
    /* Wizard only advances when the capture is the scene it asked
     * for; out-of-order manual captures still store evidence. */
    /* Partial (time_cap) evidence is stored but never labelled. */
    int advanced = !partial &&
        s->captures[cap->scene][slot].scene == s->wizard.scene;
    if (advanced)
        kbm_exf_wizard_record(&s->wizard,
                              s->captures[cap->scene][slot].boot_id);
    /* v28: history for undo/persistence. Ring: drop oldest entry;
     * coverage counts stay (they are the acceptance record). */
    if (s->history_count >= KBM_EXF_HISTORY_MAX) {
        memmove(&s->history[0], &s->history[1],
                sizeof(KbmExfHistoryEntry) * (KBM_EXF_HISTORY_MAX - 1));
        s->history_count = KBM_EXF_HISTORY_MAX - 1;
    }
    s->history[s->history_count].scene = s->captures[cap->scene][slot].scene;
    s->history[s->history_count].boot_id =
        s->captures[cap->scene][slot].boot_id;
    s->history[s->history_count].wizard_advanced = advanced;
    s->history_count++;
    return 1;
}

/* Hash of addr in one capture, 0 = absent (FNV of a real page is
 * never 0 in practice; absent is distinguished by the return). */
static int capture_hash(const KbmExfCapture *c, uint64_t addr,
                        uint64_t *hash) {
    size_t lo = 0, hi = c->page_count;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (c->pages[mid].addr < addr) lo = mid + 1;
        else if (c->pages[mid].addr > addr) hi = mid;
        else { *hash = c->pages[mid].hash; return 1; }
    }
    return 0;
}

static int cmp_candidate(const void *a, const void *b) {
    const KbmExfPageCandidate *x = a, *y = b;
    if (x->survives != y->survives) return y->survives - x->survives;
    return x->addr < y->addr ? -1 : x->addr > y->addr;
}

/* v29 candidate key: offset from image base when the page is inside
 * the image window, so the same field survives ASLR between boots.
 * Heap pages keep absolute addr and key_is_offset=0 (declared). */
#define KBM_EXF_IMAGE_WINDOW 0x40000000ull
static uint64_t capture_key(const KbmExfCapture *c, uint64_t addr,
                            int *is_offset) {
    if (c->identity.base && addr >= c->identity.base &&
        addr - c->identity.base < KBM_EXF_IMAGE_WINDOW) {
        *is_offset = 1;
        return addr - c->identity.base;
    }
    *is_offset = 0;
    return addr;
}
typedef struct { uint64_t key; int is_offset; } ExfKey;
static int cmp_key(const void *a, const void *b) {
    const ExfKey *x = a, *y = b;
    if (x->key != y->key) return x->key < y->key ? -1 : 1;
    return x->is_offset - y->is_offset;
}

size_t kbm_exf_session_candidates_ex(const KbmExfSession *s,
                                     KbmExfPageCandidate *out, size_t max,
                                     size_t *dropped) {
    if (dropped) *dropped = 0;
    if (!s || !out || !max) return 0;
    if (!s->capture_count[KBM_EXF_SCENE_E] ||
        !s->capture_count[KBM_EXF_SCENE_F] ||
        !s->capture_count[KBM_EXF_SCENE_N])
        return 0;
    /* Discovery set: union of E and F capture keys (v29; was first
     * E capture only, by absolute address). */
    size_t key_cap = 0;
    for (int sc = KBM_EXF_SCENE_E; sc <= KBM_EXF_SCENE_F; sc++)
        for (unsigned i = 0; i < s->capture_count[sc]; i++)
            key_cap += s->captures[sc][i].page_count;
    ExfKey *keys = malloc(key_cap * sizeof *keys);
    if (!keys) return 0;
    size_t nk = 0;
    for (int sc = KBM_EXF_SCENE_E; sc <= KBM_EXF_SCENE_F; sc++)
        for (unsigned i = 0; i < s->capture_count[sc]; i++) {
            const KbmExfCapture *c = &s->captures[sc][i];
            for (size_t p = 0; p < c->page_count; p++) {
                int off;
                keys[nk].key = capture_key(c, c->pages[p].addr, &off);
                keys[nk].is_offset = off;
                nk++;
            }
        }
    kbm_exf_sort(keys, nk, sizeof *keys, cmp_key);
    size_t found = 0, prefiltered = 0;
    for (size_t p = 0; p < nk; p++) {
        if (p && keys[p].key == keys[p - 1].key &&
            keys[p].is_offset == keys[p - 1].is_offset)
            continue;
        uint64_t key = keys[p].key;
        int key_is_offset = keys[p].is_offset;
        KbmExfSample samples[KBM_EXF_SCENE_COUNT *
                              KBM_EXF_MAX_CAPTURES_PER_SCENE];
        size_t ns = 0;
        uint64_t h_e = 0, h_f = 0, h_n = 0;
        for (int sc = 0; sc < KBM_EXF_SCENE_COUNT; sc++)
            for (unsigned i = 0; i < s->capture_count[sc]; i++) {
                const KbmExfCapture *c = &s->captures[sc][i];
                if (c->partial) continue; /* never labelled evidence */
                uint64_t addr = key_is_offset && c->identity.base
                                    ? c->identity.base + key
                                    : key;
                uint64_t h;
                if (!capture_hash(c, addr, &h)) continue;
                samples[ns].scene = (KbmExfScene)sc;
                samples[ns].slot_id = key;
                samples[ns].value_hash = h;
                samples[ns].boot_id = c->boot_id;
                ns++;
                if (sc == KBM_EXF_SCENE_E && !h_e) h_e = h;
                if (sc == KBM_EXF_SCENE_F && !h_f) h_f = h;
                if (sc == KBM_EXF_SCENE_N && !h_n) h_n = h;
            }
        if (!h_e || !h_f || !h_n || h_e == h_f || h_n == h_e ||
            h_n == h_f)
            continue;
        prefiltered++;
        KbmExfCandidate d = kbm_exf_differential(samples, ns, key);
        KbmExfPageCandidate pc;
        memset(&pc, 0, sizeof pc);
        pc.addr = key;
        pc.key_is_offset = key_is_offset;
        pc.hash_e = h_e; pc.hash_f = h_f; pc.hash_n = h_n;
        pc.n_e = d.n_e; pc.n_f = d.n_f; pc.n_n = d.n_n;
        pc.n_v = d.n_v; pc.n_m = d.n_m;
        pc.survives = d.survives;
        pc.reason = d.reason;
        if (found < max) out[found++] = pc;
        else {
            size_t worst = max;
            for (size_t i = 0; i < max; i++)
                if (!out[i].survives) { worst = i; break; }
            if (pc.survives && worst < max) out[worst] = pc;
        }
    }
    free(keys);
    if (dropped) *dropped = prefiltered > found ? prefiltered - found : 0;
    kbm_exf_sort(out, found, sizeof *out, cmp_candidate);
    return found;
}

size_t kbm_exf_session_candidates(const KbmExfSession *s,
                                  KbmExfPageCandidate *out, size_t max) {
    return kbm_exf_session_candidates_ex(s, out, max, NULL);
}


/* ---- JSON ------------------------------------------------------------------ */

typedef struct { char *buf; size_t n, len; int overflow; } Jw;
static void jw(Jw *j, const char *fmt, ...) {
    if (j->overflow) return;
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(j->buf + j->len, j->n - j->len, fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= j->n - j->len) { j->overflow = 1; return; }
    j->len += (size_t)w;
}

static void status_body(const KbmExfSession *s, Jw *j, int full) {
    const KbmExfCoverage *cov = &s->wizard.cov;
    KbmExfPageCandidate cands[KBM_EXF_MAX_CANDIDATES];
    size_t dropped = 0;
    size_t nc = kbm_exf_session_candidates_ex(s, cands,
                                           KBM_EXF_MAX_CANDIDATES,
                                           &dropped);
    size_t survivors = 0;
    for (size_t i = 0; i < nc; i++) survivors += cands[i].survives != 0;
    jw(j, "{\"ok\":true,\"schema_version\":2,\"backend\":\"ps5_guarded_scanner\","
          "\"running\":%d,\"running_scene\":\"%s\","
          "\"progress_bytes\":%llu,\"progress_pages\":%llu,"
          "\"last_reason\":\"%s\",\"captures_accepted\":%u,"
          "\"captures_rejected\":%u,"
          "\"wizard\":{\"scene\":\"%s\",\"instruction_pt\":\"%s\","
          "\"finished\":%d},"
          "\"coverage\":{\"labelled_e\":%u,\"labelled_f\":%u,"
          "\"labelled_neg\":%u,\"target_e\":%u,\"target_f\":%u,"
          "\"target_neg\":%u,\"boots\":%u,\"divergences\":%u,"
          "\"permille\":%u,\"met\":%d},"
          "\"vmmap\":{\"valid\":%d,\"vma_total\":%llu,"
          "\"vma_readable\":%llu,\"vma_xo\":%llu,\"vma_device\":%llu,"
          "\"vma_unknown\":%llu,\"bytes_readable\":%llu,"
          "\"bytes_writable\":%llu,\"text_prot\":\"%s\"},"
          "\"captures\":{",
       s->running, kbm_exf_scene_name(s->running_scene),
       (unsigned long long)s->progress_bytes,
       (unsigned long long)s->progress_pages, s->last_reason,
       s->captures_accepted, s->captures_rejected,
       kbm_exf_scene_name(s->wizard.scene),
       kbm_exf_scene_instruction_pt(s->wizard.scene),
       s->wizard.finished, cov->labelled_e, cov->labelled_f,
       cov->labelled_neg, KBM_EXF_TARGET_E, KBM_EXF_TARGET_F,
       KBM_EXF_TARGET_NEG, cov->boots, cov->divergences,
       kbm_exf_coverage_permille(cov), kbm_exf_coverage_met(cov),
       s->vmmap.vmmap_valid,
       (unsigned long long)s->vmmap.vma_total,
       (unsigned long long)s->vmmap.vma_readable,
       (unsigned long long)s->vmmap.vma_xo,
       (unsigned long long)s->vmmap.vma_device,
       (unsigned long long)s->vmmap.vma_unknown,
       (unsigned long long)s->vmmap.bytes_readable,
       (unsigned long long)s->vmmap.bytes_writable, s->vmmap.text_prot);
    for (int sc = 0; sc < KBM_EXF_SCENE_COUNT; sc++) {
        jw(j, "%s\"%s\":[", sc ? "," : "", kbm_exf_scene_name((KbmExfScene)sc));
        for (unsigned i = 0; i < s->capture_count[sc]; i++) {
            const KbmExfCapture *c = &s->captures[sc][i];
            jw(j, "%s{\"boot\":%u,\"at_ms\":%llu,\"pid\":%d,"
                  "\"title\":\"%s\",\"base\":\"0x%llx\",\"cr3\":\"0x%llx\","
                  "\"bytes\":%llu,\"pages\":%zu,\"truncated\":%d,"
                  "\"reason\":\"%s\"}",
               i ? "," : "", c->boot_id, (unsigned long long)c->at_ms,
               c->identity.pid, c->identity.title_id,
               (unsigned long long)c->identity.base,
               (unsigned long long)c->identity.cr3,
               (unsigned long long)c->bytes_read, c->page_count,
               c->truncated, c->reason);
        }
        jw(j, "]");
    }
    jw(j, "},\"candidates_total\":%zu,\"candidates_surviving\":%zu,"
          "\"candidates_dropped\":%zu",
       nc, survivors, dropped);
    if (full) {
        jw(j, ",\"candidates\":[");
        for (size_t i = 0; i < nc; i++) {
            const KbmExfPageCandidate *c = &cands[i];
            jw(j, "%s{\"addr\":\"0x%llx\",\"hash_e\":\"0x%016llx\","
                  "\"hash_f\":\"0x%016llx\",\"hash_n\":\"0x%016llx\","
                  "\"n_e\":%u,\"n_f\":%u,\"n_n\":%u,\"n_v\":%u,\"n_m\":%u,"
                  "\"survives\":%d,\"reason\":\"%s\"}",
               i ? "," : "", (unsigned long long)c->addr,
               (unsigned long long)c->hash_e,
               (unsigned long long)c->hash_f,
               (unsigned long long)c->hash_n, c->n_e, c->n_f, c->n_n,
               c->n_v, c->n_m, c->survives, c->reason);
        }
        jw(j, "]");
    }
    jw(j, ",\"resumed\":%d,\"persisted\":%d,\"persist_reason\":\"%s\","
          "\"history\":%u,\"undo_available\":%d,"
          "\"shadow\":{\"events\":%llu,\"keep\":%llu,\"show_e\":%llu,"
          "\"show_f\":%llu,\"stale\":%llu,\"button_only\":%llu,"
          "\"no_tuple\":%llu,\"gate_closed\":%llu,"
          "\"last_reason\":\"%s\",\"last_source\":\"%s\","
          "\"draws_nothing\":1,\"alters_input\":0}",
       s->resumed, s->persisted, s->persist_reason, s->history_count,
       s->history_count > 0,
       s->shadow.events, s->shadow.keep, s->shadow.show_e,
       s->shadow.show_f, s->shadow.stale, s->shadow.button_only,
       s->shadow.no_tuple, s->shadow.gate_closed,
       s->shadow.last_reason, s->shadow.last_source);
    jw(j, ",\"export\":\"hashes_and_candidates_only_no_dump\","
          "\"renderer_ready\":0,\"collect_only\":1}");
}

int kbm_exf_session_status_json(const KbmExfSession *s, char *buf, size_t n) {
    if (!s || !buf || n < 64) return -1;
    Jw j = { buf, n, 0, 0 };
    status_body(s, &j, 0);
    return j.overflow ? -1 : (int)j.len;
}

int kbm_exf_session_export_json(const KbmExfSession *s, char *buf, size_t n) {
    if (!s || !buf || n < 64) return -1;
    Jw j = { buf, n, 0, 0 };
    status_body(s, &j, 1);
    return j.overflow ? -1 : (int)j.len;
}

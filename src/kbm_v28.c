/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v28.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Little-endian writer/reader with bounds; no libc beyond the set
 * already proven in the payload (malloc/free/memset/snprintf). */
typedef struct { uint8_t *buf; size_t cap, len; int err; } Wr;
static void w_bytes(Wr *w, const void *p, size_t n) {
    if (w->err || w->len + n > w->cap) { w->err = 1; return; }
    memcpy(w->buf + w->len, p, n);
    w->len += n;
}
static void w_u32(Wr *w, uint32_t v) {
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16),
                     (uint8_t)(v >> 24) };
    w_bytes(w, b, 4);
}
static void w_u64(Wr *w, uint64_t v) {
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)(v >> (8 * i));
    w_bytes(w, b, 8);
}
static void w_str(Wr *w, const char *s, size_t max) {
    size_t n = 0;
    while (n < max && s[n]) n++;
    w_u32(w, (uint32_t)n);
    w_bytes(w, s, n);
}

typedef struct { const uint8_t *buf; size_t len, pos; int err; } Rd;
static void r_bytes(Rd *r, void *p, size_t n) {
    if (r->err || r->pos + n > r->len) { r->err = 1; return; }
    memcpy(p, r->buf + r->pos, n);
    r->pos += n;
}
static uint32_t r_u32(Rd *r) {
    uint8_t b[4] = {0, 0, 0, 0};
    r_bytes(r, b, 4);
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) |
           ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
static uint64_t r_u64(Rd *r) {
    uint8_t b[8] = {0};
    r_bytes(r, b, 8);
    uint64_t v = 0;
    for (int i = 7; i >= 0; i--) v = (v << 8) | b[i];
    return v;
}
static void r_str(Rd *r, char *out, size_t cap) {
    uint32_t n = r_u32(r);
    if (r->err || n >= cap) { r->err = 1; return; }
    r_bytes(r, out, n);
    out[n] = 0;
    /* Strings land in JSON unescaped: only safe charset survives. */
    for (uint32_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)out[i];
        if (!(c >= 32 && c < 127 && c != '"' && c != '\\')) r->err = 1;
    }
}

size_t kbm_v28_session_blob_size(const KbmExfSession *s) {
    if (!s) return 0;
    size_t n = 4096;
    for (int sc = 0; sc < KBM_EXF_SCENE_COUNT; sc++) {
        if (s->capture_count[sc] > KBM_EXF_MAX_CAPTURES_PER_SCENE) return 0;
        for (unsigned i = 0; i < s->capture_count[sc]; i++) {
            const KbmExfCapture *c = &s->captures[sc][i];
            if (c->page_count > KBM_EXF_MAX_PAGES_PER_CAPTURE) return 0;
            n += 256 + c->page_count * 16;
        }
    }
    n += (size_t)s->history_count * 16;
    return n <= KBM_V28_MAX_BLOB ? n : 0;
}

int kbm_v28_session_serialize(const KbmExfSession *s, uint8_t *buf,
                              size_t cap) {
    if (!s || !buf || !kbm_v28_session_blob_size(s) ||
        cap < kbm_v28_session_blob_size(s))
        return -1;
    Wr w = { buf, cap, 0, 0 };
    w_bytes(&w, KBM_V28_SESSION_MAGIC, 8);
    w_u32(&w, KBM_V28_SESSION_FORMAT);
    const KbmExfWizard *z = &s->wizard;
    w_u32(&w, (uint32_t)z->scene);
    w_u32(&w, z->scene_done);
    w_u32(&w, z->cov.labelled_e); w_u32(&w, z->cov.labelled_f);
    w_u32(&w, z->cov.labelled_neg);
    w_u32(&w, z->cov.repeats_e); w_u32(&w, z->cov.repeats_f);
    w_u32(&w, z->cov.boots); w_u32(&w, z->cov.divergences);
    w_u32(&w, z->cov.labelled_n); w_u32(&w, z->cov.labelled_v);
    w_u32(&w, z->cov.labelled_m);
    w_u32(&w, (uint32_t)z->finished);
    for (int i = 0; i < 4; i++) w_u32(&w, z->boot_ids[i]);
    w_u32(&w, z->rotation_idx);
    w_u32(&w, s->captures_accepted);
    w_u32(&w, s->captures_rejected);
    w_str(&w, s->last_reason, sizeof s->last_reason);
    const KbmExfVmmapSummary *m = &s->vmmap;
    w_u64(&w, m->vma_total); w_u64(&w, m->vma_readable);
    w_u64(&w, m->vma_xo); w_u64(&w, m->vma_device);
    w_u64(&w, m->vma_unknown); w_u64(&w, m->bytes_readable);
    w_u64(&w, m->bytes_writable);
    w_str(&w, m->text_prot, sizeof m->text_prot);
    w_u32(&w, (uint32_t)m->vmmap_valid);
    const KbmExfShadowStats *sh = &s->shadow;
    w_u64(&w, sh->events); w_u64(&w, sh->keep);
    w_u64(&w, sh->show_e); w_u64(&w, sh->show_f);
    w_u64(&w, sh->stale); w_u64(&w, sh->button_only);
    w_u64(&w, sh->no_tuple); w_u64(&w, sh->gate_closed);
    w_str(&w, sh->last_reason, sizeof sh->last_reason);
    w_str(&w, sh->last_source, sizeof sh->last_source);
    w_u32(&w, s->history_count);
    for (unsigned i = 0; i < s->history_count; i++) {
        w_u32(&w, (uint32_t)s->history[i].scene);
        w_u32(&w, s->history[i].boot_id);
        w_u32(&w, (uint32_t)s->history[i].wizard_advanced);
    }
    for (int sc = 0; sc < KBM_EXF_SCENE_COUNT; sc++) {
        w_u32(&w, s->capture_count[sc]);
        for (unsigned i = 0; i < s->capture_count[sc]; i++) {
            const KbmExfCapture *c = &s->captures[sc][i];
            w_u32(&w, (uint32_t)c->scene);
            w_u32(&w, c->boot_id);
            w_u64(&w, c->at_ms);
            w_u32(&w, (uint32_t)c->identity.pid);
            w_str(&w, c->identity.title_id, sizeof c->identity.title_id);
            w_u64(&w, c->identity.base);
            w_u64(&w, c->identity.cr3);
            w_u64(&w, c->bytes_read);
            w_u64(&w, c->vmas_scanned);
            w_u64(&w, c->vmas_refused);
            w_u32(&w, (uint32_t)c->truncated);
            w_str(&w, c->reason, sizeof c->reason);
            w_u32(&w, (uint32_t)c->page_count);
            for (size_t p = 0; p < c->page_count; p++) {
                w_u64(&w, c->pages[p].addr);
                w_u64(&w, c->pages[p].hash);
            }
        }
    }
    if (w.err || w.len + 8 > cap) return -1;
    uint64_t sum = kbm_exf_fnv1a(buf, w.len);
    Wr tail = { buf, cap, w.len, 0 };
    w_u64(&tail, sum);
    return tail.err ? -1 : (int)tail.len;
}

int kbm_v28_session_deserialize(KbmExfSession *s, const uint8_t *buf,
                                size_t len) {
    if (!s) return 0;
    kbm_exf_session_reset(s);
    if (!buf || len < 32 || len > KBM_V28_MAX_BLOB ||
        memcmp(buf, KBM_V28_SESSION_MAGIC, 8)) {
        snprintf(s->persist_reason, sizeof s->persist_reason,
                 "restore_refused:bad_blob");
        return 0;
    }
    uint64_t want = 0;
    for (int i = 7; i >= 0; i--) want = (want << 8) | buf[len - 8 + i];
    if (kbm_exf_fnv1a(buf, len - 8) != want) {
        snprintf(s->persist_reason, sizeof s->persist_reason,
                 "restore_refused:checksum");
        return 0;
    }
    Rd r = { buf, len - 8, 8, 0 };
    uint32_t fmt = r_u32(&r);
    if (fmt != 1 && fmt != KBM_V28_SESSION_FORMAT) r.err = 1;
    KbmExfWizard *z = &s->wizard;
    uint32_t scene = r_u32(&r);
    if (scene >= KBM_EXF_SCENE_COUNT) r.err = 1;
    z->scene = (KbmExfScene)scene;
    z->scene_done = r_u32(&r);
    z->cov.labelled_e = r_u32(&r); z->cov.labelled_f = r_u32(&r);
    z->cov.labelled_neg = r_u32(&r);
    z->cov.repeats_e = r_u32(&r); z->cov.repeats_f = r_u32(&r);
    z->cov.boots = r_u32(&r); z->cov.divergences = r_u32(&r);
    if (fmt >= 2) {
        z->cov.labelled_n = r_u32(&r);
        z->cov.labelled_v = r_u32(&r);
        z->cov.labelled_m = r_u32(&r);
    }
    if (z->cov.labelled_e > 100000 || z->cov.labelled_f > 100000 ||
        z->cov.labelled_neg > 100000 || z->cov.boots > 4)
        r.err = 1;
    z->finished = (int)r_u32(&r);
    for (int i = 0; i < 4; i++) z->boot_ids[i] = r_u32(&r);
    z->rotation_idx = r_u32(&r);
    if (z->rotation_idx >= 8) r.err = 1;
    s->captures_accepted = r_u32(&r);
    s->captures_rejected = r_u32(&r);
    r_str(&r, s->last_reason, sizeof s->last_reason);
    KbmExfVmmapSummary *m = &s->vmmap;
    m->vma_total = r_u64(&r); m->vma_readable = r_u64(&r);
    m->vma_xo = r_u64(&r); m->vma_device = r_u64(&r);
    m->vma_unknown = r_u64(&r); m->bytes_readable = r_u64(&r);
    m->bytes_writable = r_u64(&r);
    r_str(&r, m->text_prot, sizeof m->text_prot);
    m->vmmap_valid = (int)r_u32(&r);
    KbmExfShadowStats *sh = &s->shadow;
    sh->events = r_u64(&r); sh->keep = r_u64(&r);
    sh->show_e = r_u64(&r); sh->show_f = r_u64(&r);
    sh->stale = r_u64(&r); sh->button_only = r_u64(&r);
    sh->no_tuple = r_u64(&r); sh->gate_closed = r_u64(&r);
    r_str(&r, sh->last_reason, sizeof sh->last_reason);
    r_str(&r, sh->last_source, sizeof sh->last_source);
    s->history_count = r_u32(&r);
    if (s->history_count > KBM_EXF_HISTORY_MAX) r.err = 1;
    for (unsigned i = 0; !r.err && i < s->history_count; i++) {
        uint32_t sc = r_u32(&r);
        if (sc >= KBM_EXF_SCENE_COUNT) r.err = 1;
        s->history[i].scene = (KbmExfScene)sc;
        s->history[i].boot_id = r_u32(&r);
        s->history[i].wizard_advanced = (int)r_u32(&r);
    }
    for (int sc = 0; !r.err && sc < KBM_EXF_SCENE_COUNT; sc++) {
        uint32_t count = r_u32(&r);
        if (count > KBM_EXF_MAX_CAPTURES_PER_SCENE) { r.err = 1; break; }
        s->capture_count[sc] = count;
        for (unsigned i = 0; !r.err && i < count; i++) {
            KbmExfCapture *c = &s->captures[sc][i];
            uint32_t csc = r_u32(&r);
            if (csc != (uint32_t)sc) r.err = 1;
            c->scene = (KbmExfScene)csc;
            c->boot_id = r_u32(&r);
            c->at_ms = r_u64(&r);
            c->identity.pid = (int)r_u32(&r);
            r_str(&r, c->identity.title_id, sizeof c->identity.title_id);
            c->identity.base = r_u64(&r);
            c->identity.cr3 = r_u64(&r);
            c->bytes_read = r_u64(&r);
            c->vmas_scanned = r_u64(&r);
            c->vmas_refused = r_u64(&r);
            c->truncated = (int)r_u32(&r);
            r_str(&r, c->reason, sizeof c->reason);
            uint32_t pages = r_u32(&r);
            if (pages > KBM_EXF_MAX_PAGES_PER_CAPTURE) { r.err = 1; break; }
            c->page_count = pages;
            c->pages = pages ? malloc(pages * sizeof *c->pages) : NULL;
            if (pages && !c->pages) { r.err = 1; break; }
            for (uint32_t p = 0; p < pages; p++) {
                c->pages[p].addr = r_u64(&r);
                c->pages[p].hash = r_u64(&r);
            }
        }
    }
    if (r.err || r.pos != r.len) {
        kbm_exf_session_reset(s);
        snprintf(s->persist_reason, sizeof s->persist_reason,
                 "restore_refused:corrupt");
        return 0;
    }
    z->finished = kbm_exf_coverage_met(&z->cov);
    s->resumed = s->captures_accepted > 0;
    s->persisted = 1;
    snprintf(s->persist_reason, sizeof s->persist_reason,
             s->resumed ? "resumed_from_disk" : "restored_empty");
    return 1;
}

int kbm_v28_session_undo_last(KbmExfSession *s) {
    if (!s || !s->history_count || s->running) return 0;
    KbmExfHistoryEntry h = s->history[--s->history_count];
    /* Remove the newest stored capture of that scene/boot, if the
     * ring still holds it. */
    unsigned n = s->capture_count[h.scene];
    for (unsigned i = n; i-- > 0;) {
        if (s->captures[h.scene][i].boot_id == h.boot_id) {
            free(s->captures[h.scene][i].pages);
            memmove(&s->captures[h.scene][i],
                    &s->captures[h.scene][i + 1],
                    sizeof(KbmExfCapture) * (n - i - 1));
            memset(&s->captures[h.scene][n - 1], 0,
                   sizeof(KbmExfCapture));
            s->capture_count[h.scene]--;
            break;
        }
    }
    if (s->captures_accepted) s->captures_accepted--;
    if (h.wizard_advanced) {
        KbmExfCoverage *cov = &s->wizard.cov;
        switch (h.scene) {
        case KBM_EXF_SCENE_E:
            if (cov->labelled_e) cov->labelled_e--;
            if (cov->repeats_e > cov->labelled_e)
                cov->repeats_e = cov->labelled_e;
            break;
        case KBM_EXF_SCENE_F:
            if (cov->labelled_f) cov->labelled_f--;
            if (cov->repeats_f > cov->labelled_f)
                cov->repeats_f = cov->labelled_f;
            break;
        case KBM_EXF_SCENE_N:
            if (cov->labelled_neg) cov->labelled_neg--;
            if (cov->labelled_n) cov->labelled_n--;
            break;
        case KBM_EXF_SCENE_V:
            if (cov->labelled_neg) cov->labelled_neg--;
            if (cov->labelled_v) cov->labelled_v--;
            break;
        case KBM_EXF_SCENE_M:
            if (cov->labelled_neg) cov->labelled_neg--;
            if (cov->labelled_m) cov->labelled_m--;
            break;
        default:
            if (cov->labelled_neg) cov->labelled_neg--;
            break;
        }
        /* Boots recomputed from remaining history. */
        uint32_t seen[4] = {0, 0, 0, 0};
        unsigned boots = 0;
        for (unsigned i = 0; i < s->history_count; i++) {
            if (!s->history[i].wizard_advanced || !s->history[i].boot_id)
                continue;
            int dup = 0;
            for (unsigned k = 0; k < boots; k++)
                if (seen[k] == s->history[i].boot_id) dup = 1;
            if (!dup && boots < 4) seen[boots++] = s->history[i].boot_id;
        }
        memcpy(s->wizard.boot_ids, seen, sizeof seen);
        cov->boots = boots;
        s->wizard.finished = kbm_exf_coverage_met(cov);
        /* Ask for the undone scene again. */
        s->wizard.scene = h.scene;
        s->wizard.scene_done = 0;
    }
    snprintf(s->last_reason, sizeof s->last_reason, "undo:%s",
             kbm_exf_scene_name(h.scene));
    return 1;
}

void kbm_v28_shadow_log(KbmExfSession *s, const KbmExfShadow *d) {
    if (!s || !d) return;
    KbmExfShadowStats *sh = &s->shadow;
    sh->events++;
    if (d->would_show == KBM_PR_SHOW_E) sh->show_e++;
    else if (d->would_show == KBM_PR_SHOW_F) sh->show_f++;
    else sh->keep++;
    const char *r = d->reason ? d->reason : "unknown";
    if (strstr(r, "stale")) sh->stale++;
    else if (strstr(r, "button_only")) sh->button_only++;
    else if (strstr(r, "tuple") || strstr(r, "not_collected") ||
             strstr(r, "no_match"))
        sh->no_tuple++;
    else if (strstr(r, "gate") || strstr(r, "toggle") ||
             strstr(r, "owner") || strstr(r, "menu"))
        sh->gate_closed++;
    snprintf(sh->last_reason, sizeof sh->last_reason, "%s", r);
    snprintf(sh->last_source, sizeof sh->last_source, "%s",
             kbm_exf_source_name(d->source));
}

int kbm_v28_progress_pt(const KbmExfSession *s, char *buf, size_t n) {
    if (!s || !buf || !n) return -1;
    const KbmExfCoverage *c = &s->wizard.cov;
    int len = snprintf(
        buf, n,
        "Coleta E×F: E %u/%u · F %u/%u · negativos %u/%u · boots %u/%u"
        " · cena %s%s",
        c->labelled_e, KBM_EXF_TARGET_E, c->labelled_f, KBM_EXF_TARGET_F,
        c->labelled_neg, KBM_EXF_TARGET_NEG, c->boots, KBM_EXF_TARGET_BOOTS,
        kbm_exf_scene_name(s->wizard.scene),
        s->resumed ? " (retomada do disco)" : "");
    return (len < 0 || (size_t)len >= n) ? -1 : len;
}

void kbm_v28_session_summary(const KbmExfSession *s, KbmV28Summary *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    snprintf(out->text_prot, sizeof out->text_prot, "unknown");
    snprintf(out->shadow.last_reason, sizeof out->shadow.last_reason,
             "not_collected");
    snprintf(out->shadow.last_source, sizeof out->shadow.last_source,
             "none");
    if (!s) return;
    out->coverage = s->wizard.cov;
    out->scene = s->wizard.scene;
    snprintf(out->text_prot, sizeof out->text_prot, "%s",
             s->vmmap.text_prot);
    out->resumed = s->resumed;
    out->persisted = s->persisted;
    out->history_count = s->history_count;
    out->captures_accepted = s->captures_accepted;
    out->shadow = s->shadow;
}

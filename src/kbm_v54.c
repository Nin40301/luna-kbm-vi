/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v54 — AOB signature collector (ladder rung 2).
 * See kbm_v54.h. Pure C, no allocation, read-only.
 */
#include <string.h>
#include "kbm_v54.h"

const uint8_t KBM_V54_SIG_ORIG[KBM_V54_SIG_LEN] = {
    0xc5, 0xf8, 0x10, 0x43, 0x30, 0xc5, 0xf8, 0x59, 0x03,
    0xc5, 0xf8, 0x11, 0x03
};

void kbm_v54_scanner_init(KbmV54Scanner *s, uint64_t base,
                          const uint8_t *jump) {
    memset(s, 0, sizeof *s);
    s->base = base;
    if (jump) {
        memcpy(s->jump, jump, KBM_V54_SIG_LEN);
        s->have_jump = 1;
    }
}

static void note_hit(KbmV54Scanner *s, int is_jump, uint64_t addr) {
    uint64_t rva = addr >= s->base ? addr - s->base : addr;
    if (is_jump) {
        if (!s->jump_hits) s->jump_first_rva = rva;
        ++s->jump_hits;
    } else {
        if (!s->orig_hits) s->orig_first_rva = rva;
        else if (s->orig_hits == 1) s->orig_second_rva = rva;
        ++s->orig_hits;
    }
}

static void scan_window(KbmV54Scanner *s, uint64_t addr,
                        const uint8_t *buf, size_t len) {
    if (len < KBM_V54_SIG_LEN) return;
    for (size_t i = 0; i + KBM_V54_SIG_LEN <= len; ++i) {
        if (buf[i] != KBM_V54_SIG_ORIG[0] &&
            (!s->have_jump || buf[i] != s->jump[0]))
            continue;
        if (!memcmp(buf + i, KBM_V54_SIG_ORIG, KBM_V54_SIG_LEN))
            note_hit(s, 0, addr + i);
        else if (s->have_jump &&
                 !memcmp(buf + i, s->jump, KBM_V54_SIG_LEN))
            note_hit(s, 1, addr + i);
    }
}

void kbm_v54_scanner_feed(KbmV54Scanner *s, uint64_t addr,
                          const uint8_t *buf, size_t len) {
    if (!s || !buf || !len) return;
    if (!s->range_end || addr != s->range_end) {
        /* New range: overlap from the previous range must not
         * complete a signature across the gap. */
        s->tail_len = 0;
        ++s->ranges_scanned;
    }
    if (s->tail_len) {
        /* Window = previous tail + head of this chunk, so a hit
         * split across the chunk boundary is found exactly once:
         * only starts inside the tail are new. */
        uint8_t win[KBM_V54_SIG_LEN - 1 + KBM_V54_SIG_LEN];
        size_t head = len < KBM_V54_SIG_LEN ? len : KBM_V54_SIG_LEN;
        memcpy(win, s->tail, s->tail_len);
        memcpy(win + s->tail_len, buf, head);
        size_t win_len = s->tail_len + head;
        if (win_len >= KBM_V54_SIG_LEN) {
            size_t starts = s->tail_len;
            if (starts > win_len - KBM_V54_SIG_LEN + 1)
                starts = win_len - KBM_V54_SIG_LEN + 1;
            for (size_t i = 0; i < starts; ++i) {
                if (!memcmp(win + i, KBM_V54_SIG_ORIG,
                            KBM_V54_SIG_LEN))
                    note_hit(s, 0, s->tail_addr + i);
                else if (s->have_jump &&
                         !memcmp(win + i, s->jump, KBM_V54_SIG_LEN))
                    note_hit(s, 1, s->tail_addr + i);
            }
        }
    }
    scan_window(s, addr, buf, len);
    /* Keep the last SIG_LEN-1 bytes as the next overlap. When the
     * chunk is shorter than that, the tail is tail+chunk trimmed. */
    if (len >= KBM_V54_SIG_LEN - 1) {
        s->tail_len = KBM_V54_SIG_LEN - 1;
        memcpy(s->tail, buf + len - s->tail_len, s->tail_len);
        s->tail_addr = addr + len - s->tail_len;
    } else {
        uint8_t joined[KBM_V54_SIG_LEN - 1 + KBM_V54_SIG_LEN];
        size_t total = s->tail_len + len;
        memcpy(joined, s->tail, s->tail_len);
        memcpy(joined + s->tail_len, buf, len);
        size_t keep = total < KBM_V54_SIG_LEN - 1
                          ? total : KBM_V54_SIG_LEN - 1;
        memcpy(s->tail, joined + total - keep, keep);
        s->tail_addr = addr + len - keep;
        s->tail_len = keep;
    }
    s->range_end = addr + len;
    s->bytes_scanned += len;
}

void kbm_v54_diag_default(KbmV54Diag *out) {
    memset(out, 0, sizeof *out);
    out->orig_hits = -1;
    out->jump_hits = -1;
    out->aob_hits_for_ladder = -1;
    memcpy(out->verdict, "not_collected", sizeof "not_collected");
}

static void set_verdict(KbmV54Diag *d, const char *v) {
    size_t n = strlen(v);
    if (n >= sizeof d->verdict) n = sizeof d->verdict - 1;
    memcpy(d->verdict, v, n);
    d->verdict[n] = '\0';
}

void kbm_v54_finish(KbmV54Diag *d) {
    d->rung2_may_count = 0;
    d->aob_hits_for_ladder = -1;
    if (!d->collected) { set_verdict(d, "not_collected"); return; }
    if (!d->identity_ok) { set_verdict(d, "identity_drift"); return; }
    if (d->text_bytes && !d->text_readable) {
        set_verdict(d, "xo_no_aob");
        return;
    }
    if (d->text_xo || !d->complete) {
        /* Unreadable text or a cut scan: hits are a lower bound,
         * uniqueness is unproven either way. */
        set_verdict(d, d->truncated ? "truncated_scan"
                                    : "incomplete_scan");
        return;
    }
    if (d->read_errors) { set_verdict(d, "read_error"); return; }
    /* Complete scan of every executable range. */
    if (d->orig_hits == 1) {
        set_verdict(d, "aob_one_hit");
        d->rung2_may_count = 1;
        d->aob_hits_for_ladder = 1;
    } else if (d->orig_hits == 0 && d->jump_hits == 1) {
        /* Our own hook is in this process; the original bytes are
         * under the jump. Proves the site, not rung 2. */
        set_verdict(d, "hooked_site_found");
    } else if (d->orig_hits == 0) {
        set_verdict(d, "aob_zero");
        d->aob_hits_for_ladder = -2;
    } else {
        set_verdict(d, "aob_not_unique");
        d->aob_hits_for_ladder = -2;
    }
}

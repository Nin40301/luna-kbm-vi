/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI — HID compatibility layer. See kbm_hidcompat.h.
 * Pure C11, allocation-free, bounds-checked; host-testable.
 */
#include "kbm_hidcompat.h"
#include <string.h>

/* ============================ config descriptor ============================ */

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static int clamp_score(int s) { return s < 0 ? 0 : s; }

/* Endpoint quality for a role needing `need` bytes: sufficient packet size
 * first, then larger packets, then shorter polling interval. */
static int endpoint_quality(const KbmHidEndpoint *ep, int need) {
    int q = 0;
    if ((int)ep->max_packet >= need) q += 1000;
    q += ep->max_packet > 64 ? 64 : (int)ep->max_packet;
    q -= ep->interval > 32 ? 32 : (int)ep->interval;
    return q;
}

static void score_candidate(KbmHidCandidate *c) {
    int kb = 0, ms = 0;
    int boot = (c->interface_subclass == 0x01);

    if (c->interface_class == 0x03) {                    /* HID */
        if (c->interface_protocol == 0x01) {             /* keyboard */
            c->kind = KBM_HID_KIND_KEYBOARD;
            kb = boot ? 100 : 80;
        } else if (c->interface_protocol == 0x02) {      /* mouse */
            c->kind = KBM_HID_KIND_MOUSE;
            ms = boot ? 100 : 80;
        } else if (c->interface_protocol == 0x00) {      /* report-only */
            c->kind = KBM_HID_KIND_UNKNOWN;
            kb = 55; ms = 55;
        } else {
            c->kind = KBM_HID_KIND_UNKNOWN;
            kb = 15; ms = 15;
        }
        if (boot && (c->interface_protocol == 0x01 ||
                     c->interface_protocol == 0x02))
            c->flags |= KBM_HID_CAND_BOOT;
        else
            c->flags |= KBM_HID_CAND_REPORT_ONLY;
    } else if (c->interface_class == 0xFF) {
        c->kind = KBM_HID_KIND_VENDOR;
        kb = 5; ms = 5;
    } else {
        c->kind = KBM_HID_KIND_OTHER;
    }

    if (c->alt_setting > 0) c->flags |= KBM_HID_CAND_ALT;
    if (c->endpoint_count > 1) c->flags |= KBM_HID_CAND_MULTI_EP;

    if (c->endpoint_count > 0) {
        int need = (c->kind == KBM_HID_KIND_MOUSE) ? 4 : 8;
        int best = 0, best_q = endpoint_quality(&c->endpoints[0], need);
        c->flags |= KBM_HID_CAND_HAS_EP;
        for (int i = 1; i < c->endpoint_count; i++) {
            int q = endpoint_quality(&c->endpoints[i], need);
            if (q > best_q) { best_q = q; best = i; }
        }
        c->best_endpoint = (int8_t)best;
        kb += 10; ms += 10;
        if (c->endpoints[best].max_packet >= 8) kb += 5;
        if (c->endpoints[best].max_packet >= 4) ms += 5;
        if (c->endpoints[best].interval <= 1) { kb += 3; ms += 3; }
        else if (c->endpoints[best].interval <= 10) { kb += 1; ms += 1; }
    } else {
        /* Without an interrupt-IN endpoint it cannot deliver reports;
         * cap the score so an alternate setting with one wins. */
        if (kb > 20) kb = 20;
        if (ms > 20) ms = 20;
    }

    if (c->report_desc_len > 0) { kb += 2; ms += 2; }
    else if (c->flags & KBM_HID_CAND_REPORT_ONLY) { kb -= 10; ms -= 10; }

    kb -= (int)c->alt_setting * 3;   /* prefer alt 0 when both usable */
    ms -= (int)c->alt_setting * 3;

    c->score_keyboard = clamp_score(kb);
    c->score_mouse = clamp_score(ms);
    c->score = c->score_keyboard > c->score_mouse
             ? c->score_keyboard : c->score_mouse;
}

int kbm_hid_parse_config(const uint8_t *raw, size_t len, KbmHidInventory *out) {
    if (!raw || !out || len == 0) return KBM_HID_ERR_ARG;
    memset(out, 0, sizeof(*out));
    out->best_keyboard = -1;
    out->best_mouse = -1;
    if (len < 9) return KBM_HID_ERR_TRUNCATED;
    if (raw[0] < 9 || raw[1] != 0x02) return KBM_HID_ERR_INVALID;
    size_t total = le16(raw + 2);
    if (total < 9) return KBM_HID_ERR_INVALID;
    if (total > len) return KBM_HID_ERR_TRUNCATED;

    int current = -1;
    size_t off = 0;
    while (off < total) {
        if (total - off < 2) return KBM_HID_ERR_TRUNCATED;
        uint8_t blen = raw[off];
        uint8_t type = raw[off + 1];
        if (blen < 2) return KBM_HID_ERR_INVALID;
        if ((size_t)blen > total - off) return KBM_HID_ERR_TRUNCATED;
        const uint8_t *d = raw + off;

        if (type == 0x04) {                              /* interface */
            if (blen < 9) return KBM_HID_ERR_INVALID;
            if (out->candidate_count >= KBM_HID_MAX_CANDIDATES) {
                current = -1; /* skip surplus candidate, keep the rest */
                off += blen;
                continue;
            }
            KbmHidCandidate *c = &out->candidates[out->candidate_count];
            memset(c, 0, sizeof(*c));
            c->interface_number   = d[2];
            c->alt_setting        = d[3];
            c->interface_class    = d[5];
            c->interface_subclass = d[6];
            c->interface_protocol = d[7];
            c->best_endpoint = -1;
            current = out->candidate_count++;
        } else if (type == 0x21) {                       /* HID */
            if (blen < 9) return KBM_HID_ERR_INVALID;
            if (current >= 0) {
                KbmHidCandidate *c = &out->candidates[current];
                for (int o = 6; o + 2 < blen && c->report_desc_len == 0; o += 3)
                    if (d[o] == 0x22)
                        c->report_desc_len = le16(d + o + 1);
            }
        } else if (type == 0x05) {                       /* endpoint */
            if (blen < 7) return KBM_HID_ERR_INVALID;
            if (current >= 0) {
                KbmHidCandidate *c = &out->candidates[current];
                c->total_endpoint_count++;
                int interrupt = (d[3] & 0x03) == 0x03;
                int in = (d[2] & 0x80) != 0;
                if (interrupt && in) {
                    KbmHidEndpoint cand;
                    cand.address = d[2];
                    cand.max_packet = (uint16_t)(le16(d + 4) & 0x07FF);
                    cand.interval = d[6];
                    if (c->endpoint_count < KBM_HID_MAX_ENDPOINTS) {
                        c->endpoints[c->endpoint_count++] = cand;
                    } else {
                        c->flags |= KBM_HID_CAND_MULTI_EP;
                        int worst = 0;
                        for (int i = 1; i < c->endpoint_count; i++)
                            if (endpoint_quality(&c->endpoints[i], 8) <
                                endpoint_quality(&c->endpoints[worst], 8)) worst = i;
                        if (endpoint_quality(&cand, 8) >
                            endpoint_quality(&c->endpoints[worst], 8))
                            c->endpoints[worst] = cand;
                    }
                }
            }
        }
        /* All other descriptor types are skipped. */
        off += blen;
    }

    for (int i = 0; i < out->candidate_count; i++)
        score_candidate(&out->candidates[i]);

    /* Is there a useful HID interface at all? And boot kb/ms specifically? */
    int useful = 0, boot_kb = 0, boot_ms = 0;
    for (int i = 0; i < out->candidate_count; i++) {
        const KbmHidCandidate *c = &out->candidates[i];
        if (c->interface_class == 0x03 &&
            (c->flags & KBM_HID_CAND_HAS_EP) && c->score >= 40)
            useful = 1;
        if ((c->flags & KBM_HID_CAND_BOOT) &&
            (c->flags & KBM_HID_CAND_HAS_EP)) {
            if (c->kind == KBM_HID_KIND_KEYBOARD) boot_kb = 1;
            if (c->kind == KBM_HID_KIND_MOUSE) boot_ms = 1;
        }
    }

    /* Ignore vendor/other interfaces, and surplus report-only HID ones
     * (macro interfaces), when a useful HID interface exists. A report-only
     * interface is only surplus when boot interfaces already cover both
     * roles; otherwise it may be the missing keyboard or mouse. */
    if (useful) {
        for (int i = 0; i < out->candidate_count; i++) {
            KbmHidCandidate *c = &out->candidates[i];
            if (c->kind == KBM_HID_KIND_VENDOR ||
                c->kind == KBM_HID_KIND_OTHER) {
                c->flags |= KBM_HID_CAND_IGNORED;
            } else if (c->kind == KBM_HID_KIND_UNKNOWN &&
                       (c->flags & KBM_HID_CAND_REPORT_ONLY) &&
                       boot_kb && boot_ms) {
                /* Suspect only: may be NKRO/consumer. Do not ignore until
                 * its report descriptor has been classified. */
                c->flags |= KBM_HID_CAND_MACRO_SUSPECT;
            }
        }
    }

    for (int i = 0; i < out->candidate_count; i++) {
        KbmHidCandidate *c = &out->candidates[i];
        if (c->flags & KBM_HID_CAND_IGNORED) { out->ignored_count++; continue; }
        if (!(c->flags & KBM_HID_CAND_HAS_EP)) continue;
        if (c->score_keyboard >= 40 &&
            (out->best_keyboard < 0 ||
             c->score_keyboard >
                 out->candidates[out->best_keyboard].score_keyboard))
            out->best_keyboard = (int8_t)i;
        if (c->score_mouse >= 40 &&
            (out->best_mouse < 0 ||
             c->score_mouse >
                 out->candidates[out->best_mouse].score_mouse))
            out->best_mouse = (int8_t)i;
        if (c->score >= 40) out->useful_count++;
    }

    if (out->best_keyboard >= 0 && out->best_mouse >= 0 &&
        out->best_keyboard != out->best_mouse) {
        KbmHidCandidate *kb = &out->candidates[out->best_keyboard];
        KbmHidCandidate *ms = &out->candidates[out->best_mouse];
        if (kb->interface_number == ms->interface_number &&
            kb->alt_setting != ms->alt_setting) {
            /* One interface can only be in one alt setting at a time. */
            if (kb->score_keyboard >= ms->score_mouse) out->best_mouse = -1;
            else out->best_keyboard = -1;
        }
    }
    if (out->best_keyboard >= 0)
        out->candidates[out->best_keyboard].flags |= KBM_HID_CAND_SELECTED_KB;
    if (out->best_mouse >= 0)
        out->candidates[out->best_mouse].flags |= KBM_HID_CAND_SELECTED_MS;

    /* Composite: useful candidates span more than one interface number. */
    int first_iface = -1;
    for (int i = 0; i < out->candidate_count; i++) {
        const KbmHidCandidate *c = &out->candidates[i];
        if ((c->flags & KBM_HID_CAND_IGNORED) ||
            !(c->flags & KBM_HID_CAND_HAS_EP) || c->score < 40)
            continue;
        if (first_iface < 0) first_iface = c->interface_number;
        else if (c->interface_number != first_iface)
            out->flags |= KBM_HID_INV_COMPOSITE;
    }
    if (out->best_keyboard >= 0 && out->best_mouse >= 0) {
        out->flags |= KBM_HID_INV_SINGLE_RECEIVER;
        if (out->best_keyboard == out->best_mouse)
            out->flags |= KBM_HID_INV_SINGLE_INTERFACE;
    }
    return KBM_HID_OK;
}

/* ========================= report descriptor =============================== */

#define MAX_LOCAL_USAGES 128
#define MAX_GLOBAL_STACK 4
#define MAX_COLLECTION_DEPTH 16

typedef struct {
    uint16_t usage_page;
    int32_t logical_min, logical_max;
    uint16_t report_size;
    uint16_t report_count;
    uint8_t report_id;
} GlobalState;

typedef struct {
    uint16_t page;   /* 0 = use global usage page */
    uint16_t usage;
} LocalUsage;

static int32_t sign_extend_u(uint32_t v, unsigned bits) {
    if (bits == 0 || bits >= 32) return (int32_t)v;
    if (v & (1u << (bits - 1)))
        return (int32_t)(v | (~0u << bits));
    return (int32_t)v;
}

int kbm_hid_parse_report_descriptor(const uint8_t *raw, size_t len,
                                    KbmHidReportMap *out) {
    if (!raw || !out || len == 0) return KBM_HID_ERR_ARG;
    if (len > KBM_HID_MAX_DESC_BYTES) return KBM_HID_ERR_TOO_MANY;
    memset(out, 0, sizeof(*out));

    GlobalState g;
    memset(&g, 0, sizeof(g));
    GlobalState stack[MAX_GLOBAL_STACK];
    int stack_depth = 0;

    LocalUsage usages[MAX_LOCAL_USAGES];
    int usage_count = 0;
    int has_min = 0, has_max = 0;
    LocalUsage usage_min = {0, 0}, usage_max = {0, 0};

    uint32_t offsets[256];
    uint8_t offset_used[256];
    memset(offsets, 0, sizeof(offsets));
    memset(offset_used, 0, sizeof(offset_used));
    /* v43: output offsets tracked separately (LED report); output
     * report IDs live in their own space and never touch input. */
    uint32_t out_offsets[256];
    memset(out_offsets, 0, sizeof(out_offsets));
    int id_mode = -1;          /* -1 unknown, 0 no IDs, 1 report IDs */
    int collection_depth = 0;

    size_t i = 0;
    while (i < len) {
        uint8_t prefix = raw[i++];
        if (prefix == 0xFE) {                          /* long item */
            if (len - i < 2) return KBM_HID_ERR_TRUNCATED;
            uint8_t dlen = raw[i];
            i += 2;                                    /* length + tag */
            if ((size_t)dlen > len - i) return KBM_HID_ERR_TRUNCATED;
            i += dlen;
            continue;
        }
        unsigned size_code = prefix & 0x03;
        unsigned nbytes = size_code == 3 ? 4 : size_code;
        unsigned type = (prefix >> 2) & 0x03;
        unsigned tag = (prefix >> 4) & 0x0F;
        if ((size_t)nbytes > len - i) return KBM_HID_ERR_TRUNCATED;
        uint32_t value = 0;
        for (unsigned b = 0; b < nbytes; b++)
            value |= (uint32_t)raw[i + b] << (8 * b);
        i += nbytes;
        int32_t svalue = sign_extend_u(value, nbytes * 8);

        if (type == 1) {                               /* global */
            switch (tag) {
            case 0: /* usage page */
                if (value > 0xFFFF) return KBM_HID_ERR_INVALID;
                g.usage_page = (uint16_t)value;
                break;
            case 1: g.logical_min = svalue; break;
            case 2: g.logical_max = svalue; break;
            case 7: /* report size */
                if (value > 64) return KBM_HID_ERR_INVALID;
                g.report_size = (uint16_t)value;
                break;
            case 8: /* report ID */
                if (value == 0 || value > 255) return KBM_HID_ERR_INVALID;
                g.report_id = (uint8_t)value;
                break;
            case 9: /* report count */
                if (value > 512) return KBM_HID_ERR_TOO_MANY;
                g.report_count = (uint16_t)value;
                break;
            case 10: /* push */
                if (stack_depth >= MAX_GLOBAL_STACK)
                    return KBM_HID_ERR_TOO_MANY;
                stack[stack_depth++] = g;
                break;
            case 11: /* pop */
                if (stack_depth == 0) return KBM_HID_ERR_INVALID;
                g = stack[--stack_depth];
                break;
            default: break; /* physical range / unit: irrelevant here */
            }
        } else if (type == 2) {                        /* local */
            LocalUsage u;
            u.page = value > 0xFFFF ? (uint16_t)(value >> 16) : 0;
            u.usage = (uint16_t)(value & 0xFFFF);
            switch (tag) {
            case 0: /* usage */
                if (usage_count >= MAX_LOCAL_USAGES)
                    return KBM_HID_ERR_TOO_MANY;
                usages[usage_count++] = u;
                break;
            case 1: usage_min = u; has_min = 1; break;
            case 2: usage_max = u; has_max = 1; break;
            default: break; /* designator/string/delimiter: ignore */
            }
        } else if (type == 0) {                        /* main */
            if (tag == 8) {                            /* Input */
                if (g.report_size == 0 || g.report_count == 0)
                    return KBM_HID_ERR_INVALID;
                uint32_t total_bits =
                    (uint32_t)g.report_size * g.report_count;
                int this_id_mode = g.report_id != 0 ? 1 : 0;
                if (id_mode < 0) id_mode = this_id_mode;
                else if (id_mode != this_id_mode)
                    return KBM_HID_ERR_INVALID; /* mixed ID / no-ID */
                uint32_t *off = &offsets[g.report_id];
                uint32_t limit = (uint32_t)KBM_HID_MAX_REPORT_BYTES * 8 -
                                 (this_id_mode ? 8u : 0u);
                int skip_fields = (*off + total_bits > limit);
                (void)limit; /* oversized report: skip its fields, keep parsing */
                offset_used[g.report_id] = 1;

                int is_const = (value & 0x01) != 0;
                if (has_min && has_max && usage_min.usage > usage_max.usage &&
                    usage_min.page == usage_max.page)
                    return KBM_HID_ERR_INVALID;
                if (!is_const && !skip_fields && g.report_size <= 32) {
                    int variable = (value & 0x02) != 0;
                    uint8_t fflags = variable ? KBM_HID_FIELD_VARIABLE
                                              : KBM_HID_FIELD_ARRAY;
                    if (value & 0x04) fflags |= KBM_HID_FIELD_RELATIVE;
                    if (g.logical_min < 0) fflags |= KBM_HID_FIELD_SIGNED;
                    if (has_min && has_max) fflags |= KBM_HID_FIELD_RANGE;

                    if (!variable) {                   /* one array field */
                        if (out->field_count >= KBM_HID_MAX_FIELDS) goto advance_offset;
                        KbmHidField *f = &out->fields[out->field_count++];
                        memset(f, 0, sizeof(*f));
                        f->report_id = g.report_id;
                        f->usage_page = g.usage_page;
                        if (has_min && has_max) {
                            f->usage_min = usage_min.usage;
                            f->usage_max = usage_max.usage;
                            if (usage_min.page) f->usage_page = usage_min.page;
                        } else if (usage_count > 0) {
                            f->usage = usages[0].usage;
                            f->usage_min = f->usage_max = usages[0].usage;
                            if (usages[0].page) f->usage_page = usages[0].page;
                        }
                        f->bit_offset = *off;
                        f->bit_size = (uint8_t)g.report_size;
                        f->report_count = g.report_count;
                        f->flags = fflags;
                        f->logical_min = g.logical_min;
                        f->logical_max = g.logical_max;
                    } else {            /* expand one field per element */
                        for (int e = 0; e < g.report_count; e++) {
                            if (out->field_count >= KBM_HID_MAX_FIELDS) break;
                            if (!usage_count && has_min && has_max &&
                                (uint32_t)usage_min.usage + (uint32_t)e > usage_max.usage)
                                continue; /* padding past the range: no phantom usage */
                            KbmHidField *f = &out->fields[out->field_count++];
                            memset(f, 0, sizeof(*f));
                            f->report_id = g.report_id;
                            f->usage_page = g.usage_page;
                            if (e < usage_count) {
                                f->usage = usages[e].usage;
                                if (usages[e].page)
                                    f->usage_page = usages[e].page;
                            } else if (has_min && has_max) {
                                uint32_t u = (uint32_t)usage_min.usage + (uint32_t)e;
                                if (u > usage_max.usage) u = usage_max.usage;
                                f->usage = (uint16_t)u;
                                f->usage_min = usage_min.usage;
                                f->usage_max = usage_max.usage;
                                if (usage_min.page)
                                    f->usage_page = usage_min.page;
                            } else if (usage_count > 0) {
                                f->usage = usages[usage_count - 1].usage;
                                if (usages[usage_count - 1].page)
                                    f->usage_page = usages[usage_count - 1].page;
                            }
                            f->bit_offset =
                                (uint16_t)(*off + e * g.report_size);
                            f->bit_size = (uint8_t)g.report_size;
                            f->report_count = 1;
                            f->flags = fflags;
                            f->logical_min = g.logical_min;
                            f->logical_max = g.logical_max;
                        }
                    }
                }
                advance_offset:
                *off += total_bits;
            } else if (tag == 9) {                     /* Output */
                /* v43: record LED fields (page 0x08, usages 1..5) of
                 * the first LED output report; everything else only
                 * advances that report's offset. A descriptor with
                 * zero size/count here is tolerated (some vendor
                 * outputs are malformed) instead of rejecting the
                 * whole keyboard map over an LED. */
                if (g.report_size && g.report_count) {
                    uint32_t *ooff = &out_offsets[g.report_id];
                    int is_const = (value & 0x01) != 0;
                    int variable = (value & 0x02) != 0;
                    if (!is_const && variable) {
                        for (int e = 0; e < g.report_count; e++) {
                            uint16_t page = g.usage_page;
                            uint16_t usage = 0;
                            if (e < usage_count) {
                                usage = usages[e].usage;
                                if (usages[e].page) page = usages[e].page;
                            } else if (has_min && has_max) {
                                uint32_t u = (uint32_t)usage_min.usage +
                                             (uint32_t)e;
                                if (u > usage_max.usage) continue;
                                usage = (uint16_t)u;
                                if (usage_min.page) page = usage_min.page;
                            } else if (usage_count > 0) {
                                usage = usages[usage_count - 1].usage;
                                if (usages[usage_count - 1].page)
                                    page = usages[usage_count - 1].page;
                            }
                            if (page != 0x08 || usage < 1 || usage > 5)
                                continue;
                            if (!out->has_leds) {
                                out->has_leds = 1;
                                out->led_report_id = g.report_id;
                            }
                            if (g.report_id != out->led_report_id)
                                continue; /* first LED report wins */
                            if (out->led_count >= KBM_HID_MAX_LED_FIELDS)
                                continue;
                            KbmHidLedField *lf =
                                &out->leds[out->led_count++];
                            lf->report_id = g.report_id;
                            lf->usage = usage;
                            lf->bit_offset = (uint16_t)(*ooff +
                                                e * g.report_size);
                            lf->bit_size = (uint8_t)g.report_size;
                        }
                    }
                    *ooff += (uint32_t)g.report_size * g.report_count;
                    if (out->has_leds &&
                        g.report_id == out->led_report_id) {
                        uint32_t bytes = (*ooff + 7) / 8;
                        if (bytes > KBM_HID_MAX_REPORT_BYTES)
                            bytes = KBM_HID_MAX_REPORT_BYTES;
                        if (bytes > out->led_output_bytes)
                            out->led_output_bytes = (uint16_t)bytes;
                    }
                }
            } else if (tag == 11) {
                /* Feature: no input/output offset effect here. */
            } else if (tag == 10) {                    /* Collection */
                if (++collection_depth > MAX_COLLECTION_DEPTH)
                    return KBM_HID_ERR_TOO_MANY;
                if (usage_count > 0) {
                    uint16_t page = usages[0].page ? usages[0].page
                                                   : g.usage_page;
                    if (page == 0x01 && usages[0].usage == 0x06)
                        out->has_keyboard = 1;
                    if (page == 0x01 && usages[0].usage == 0x02)
                        out->has_mouse = 1;
                }
            } else if (tag == 12) {                    /* End Collection */
                if (collection_depth == 0) return KBM_HID_ERR_INVALID;
                collection_depth--;
            } else {
                return KBM_HID_ERR_INVALID;
            }
            /* Local state resets after every main item. */
            usage_count = 0;
            has_min = has_max = 0;
        } else {
            return KBM_HID_ERR_INVALID; /* reserved item type */
        }
    }

    if (collection_depth != 0) return KBM_HID_ERR_INVALID;
    if (out->field_count == 0) return KBM_HID_ERR_INVALID;
    out->has_report_id = id_mode == 1 ? 1 : 0;

    for (int id = 0; id < 256; id++) {
        if (!offset_used[id]) continue;
        uint32_t raw_bytes = (offsets[id] + 7) / 8 + (id ? 1 : 0);
        uint16_t bytes = (uint16_t)(raw_bytes > KBM_HID_MAX_REPORT_BYTES
                                    ? KBM_HID_MAX_REPORT_BYTES : raw_bytes);
        if (bytes > out->max_input_bytes) out->max_input_bytes = bytes;
    }
    for (int f = 0; f < out->field_count; f++) {
        const KbmHidField *fld = &out->fields[f];
        if (fld->usage_page == 0x07) out->has_keyboard = 1;
        if (fld->usage_page == 0x01 &&
            (fld->usage == 0x30 || fld->usage == 0x31))
            out->has_mouse = 1;
        /* v42: consumer/media fields; AC Pan alone is the mouse
         * horizontal wheel, not a media interface. Array fields
         * carry usages as values, so any 0x0C array counts. */
        if (fld->usage_page == 0x0C && fld->usage != 0x0238)
            out->has_consumer = 1;
    }
    return KBM_HID_OK;
}

/* ============================ decoding =================================== */

static int extract_bits(const uint8_t *report, size_t len, uint16_t bit_off,
                        uint8_t bit_size, uint32_t *out) {
    if (bit_size == 0 || bit_size > 32) return KBM_HID_ERR_INVALID;
    if ((size_t)bit_off + bit_size > len * 8) return KBM_HID_ERR_TRUNCATED;
    uint32_t v = 0;
    for (int b = 0; b < bit_size; b++) {
        size_t pos = (size_t)bit_off + (size_t)b;
        if (report[pos / 8] & (1u << (pos % 8)))
            v |= 1u << b;
    }
    *out = v;
    return KBM_HID_OK;
}

static uint16_t field_bit_off(const KbmHidReportMap *map,
                              const KbmHidField *f) {
    return (uint16_t)(f->bit_offset + (map->has_report_id ? 8 : 0));
}

/* 1 if this field belongs to the report at hand (report-ID match). */
static int field_in_report(const KbmHidReportMap *map, const KbmHidField *f,
                           const uint8_t *report, size_t len) {
    if (!map->has_report_id) return 1;
    return len >= 1 && report[0] == f->report_id;
}


int kbm_hid_decode_keyboard_full(const KbmHidReportMap *map,
                                 const uint8_t *report, size_t len,
                                 KbmHidKeyboardState *out) {
    if (!map || !report || !out || len == 0) return KBM_HID_ERR_ARG;
    memset(out, 0, sizeof(*out));
    uint8_t modifiers = 0;
    uint8_t *keys = out->keys;
    int key_count = 0, total = 0, rollover = 0, found = 0, decoded_any = 0;

    for (int i = 0; i < map->field_count; i++) {
        const KbmHidField *f = &map->fields[i];
        if (f->usage_page != 0x07) continue;
        if (!field_in_report(map, f, report, len)) continue;
        found = 1;
        uint16_t base = field_bit_off(map, f);

        if (f->flags & KBM_HID_FIELD_ARRAY) {
            for (int e = 0; e < f->report_count; e++) {
                uint32_t v;
                int rc = extract_bits(report, len,
                                      (uint16_t)(base + e * f->bit_size),
                                      f->bit_size, &v);
                if (rc != KBM_HID_OK) break; /* v13: short report, keep decoded half */
                decoded_any = 1;
                if (v <= 0x03 && v != 0x01) continue; /* 0, POSTFail, Undefined */
                if (v == 0x01) { rollover = 1; continue; }
                if (v >= 0xE0 && v <= 0xE7) {
                    modifiers |= (uint8_t)(1u << (v - 0xE0));
                    continue;
                }
                if (v > 0xFF) continue;
                int dup = 0;
                for (int k = 0; k < key_count; k++)
                    if (keys[k] == v) dup = 1;
                if (!dup) { total++; if (key_count < KBM_HID_MAX_KEYS) keys[key_count++] = (uint8_t)v; }
            }
        } else {                                       /* variable */
            uint32_t v;
            int rc = extract_bits(report, len, base, f->bit_size, &v);
            if (rc != KBM_HID_OK) continue; /* v13: field past short report */
            decoded_any = 1;
            if (f->usage >= 0xE0 && f->usage <= 0xE7) {
                if (f->bit_size == 1) {
                    if (v) modifiers |= (uint8_t)(1u << (f->usage - 0xE0));
                } else {
                    /* e.g. one 8-bit field starting at E0: modifier byte */
                    modifiers |= (uint8_t)(v << (f->usage - 0xE0));
                }
            } else if (f->bit_size == 1) {             /* NKRO bitmap bit */
                if (v && f->usage >= 0x04 && f->usage <= 0xDF) {
                    int dup = 0;
                    for (int k = 0; k < key_count; k++)
                        if (keys[k] == f->usage) dup = 1;
                    if (!dup) { total++; if (key_count < KBM_HID_MAX_KEYS) keys[key_count++] = (uint8_t)f->usage; }
                }
            } else if (v >= 0xE0 && v <= 0xE7) {
                modifiers |= (uint8_t)(1u << (v - 0xE0));
            } else if (v > 0x01 && v <= 0xFF) {
                int dup = 0;
                for (int k = 0; k < key_count; k++)
                    if (keys[k] == v) dup = 1;
                if (!dup) { total++; if (key_count < KBM_HID_MAX_KEYS) keys[key_count++] = (uint8_t)v; }
            }
        }
    }
    if (!found || !decoded_any) return 0;
    out->modifiers = modifiers;
    out->count = key_count;
    out->total = total;
    out->rollover = rollover;
    out->truncated = total > KBM_HID_MAX_KEYS;
    return 1;
}

int kbm_hid_decode_keyboard(const KbmHidReportMap *map, const uint8_t *report,
                            size_t len, uint8_t out[8]) {
    if (!out) return KBM_HID_ERR_ARG;
    memset(out, 0, 8);
    KbmHidKeyboardState st;
    int r = kbm_hid_decode_keyboard_full(map, report, len, &st);
    if (r != 1) return r;
    out[0] = st.modifiers;
    if (st.rollover) {
        for (int k = 0; k < 6; k++) out[2 + k] = 0x01;
    } else {
        int n = st.count < 6 ? st.count : 6;
        for (int k = 0; k < n; k++) out[2 + k] = st.keys[k];
    }
    return 1;
}


static int32_t clamp_carry_i8(int32_t v, int32_t *carry) {
    if (carry) v += *carry;
    int32_t o = v > 127 ? 127 : v < -127 ? -127 : v;
    if (carry) {
        int32_t rest = v - o;
        *carry = rest > 508 ? 508 : rest < -508 ? -508 : rest;
    }
    return o;
}
/* v17 vector clamp: a 16-bit flick such as (300,200) must not become
 * (127,127) (45 degrees instead of 34).  Scale the whole vector so the
 * larger component fits int8 and carry the exact remainder vector. */
static void clamp_carry_vector_i8(int32_t dx, int32_t dy, KbmHidMouseState *state,
                                  int8_t *out_x, int8_t *out_y) {
    int64_t x = dx + (state ? state->carry_x : 0);
    int64_t y = dy + (state ? state->carry_y : 0);
    int64_t ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    int64_t m = ax > ay ? ax : ay;
    int64_t ox = x, oy = y;
    if (m > 127) {
        ox = x * 127 / m;
        oy = y * 127 / m;
    }
    if (state) {
        int64_t rx = x - ox, ry = y - oy;
        state->carry_x = (int32_t)(rx > 508 ? 508 : rx < -508 ? -508 : rx);
        state->carry_y = (int32_t)(ry > 508 ? 508 : ry < -508 ? -508 : ry);
    }
    *out_x = (int8_t)ox;
    *out_y = (int8_t)oy;
}

int kbm_hid_decode_mouse_i32(const KbmHidReportMap *map, const uint8_t *report,
                             size_t len, uint8_t *buttons_out, int32_t *dx_out,
                             int32_t *dy_out, int32_t *wheel_out, int32_t *hwheel_out) {
    if (!map || !report || len == 0) return KBM_HID_ERR_ARG;
    if (buttons_out) *buttons_out = 0;
    if (dx_out) *dx_out = 0;
    if (dy_out) *dy_out = 0;
    if (wheel_out) *wheel_out = 0;
    if (hwheel_out) *hwheel_out = 0;
    uint8_t buttons = 0;
    int32_t dx = 0, dy = 0, wheel = 0, hw = 0;
    int have_x = 0, have_y = 0, have_wheel = 0, have_hw = 0, found = 0;

    for (int i = 0; i < map->field_count; i++) {
        const KbmHidField *f = &map->fields[i];
        int is_button = f->usage_page == 0x09;
        int is_hwheel = f->usage_page == 0x0C && f->usage == 0x0238;
        int is_axis = f->usage_page == 0x01 &&
                      (f->usage == 0x30 || f->usage == 0x31 || f->usage == 0x38);
        if (!is_button && !is_axis && !is_hwheel) continue;
        if (!field_in_report(map, f, report, len)) continue;
        /* Absolute, unsigned X/Y is a position, not a delta: do not feed
         * it to a relative-mouse pipeline. (Stateful absolute handling
         * belongs in the caller if a digitizer mouse must be supported.) */
        if (is_axis && f->usage != 0x38 &&
            !(f->flags & KBM_HID_FIELD_RELATIVE) &&
            !(f->flags & KBM_HID_FIELD_SIGNED))
            continue;
        uint16_t base = field_bit_off(map, f);

        if (is_button && (f->flags & KBM_HID_FIELD_ARRAY)) {
            found = 1;
            for (int e = 0; e < f->report_count; e++) {
                uint32_t v;
                int rc = extract_bits(report, len,
                                      (uint16_t)(base + e * f->bit_size),
                                      f->bit_size, &v);
                if (rc != KBM_HID_OK) break; /* v13: short report */
                if (v >= 1 && v <= 8)
                    buttons |= (uint8_t)(1u << (v - 1));
            }
            continue;
        }

        uint32_t raw_v;
        int rc = extract_bits(report, len, base, f->bit_size, &raw_v);
        if (rc != KBM_HID_OK) continue; /* v13: missing trailing field, keep rest */
        found = 1;

        if (is_button) {
            if (f->bit_size == 1) {
                if (raw_v && f->usage >= 1 && f->usage <= 8)
                    buttons |= (uint8_t)(1u << (f->usage - 1));
            } else if (f->usage >= 1 && f->usage <= 8) {
                uint32_t mask = f->bit_size >= 8 ? 0xFFu : ((1u << f->bit_size) - 1u);
                buttons |= (uint8_t)((raw_v & mask) << (f->usage - 1));
            }
            continue;
        }

        int32_t v;
        if ((f->flags & KBM_HID_FIELD_SIGNED) ||
            (f->flags & KBM_HID_FIELD_RELATIVE))
            v = sign_extend_u(raw_v, f->bit_size);
        else
            v = (int32_t)raw_v;
        if (is_hwheel && !have_hw) { hw = v; have_hw = 1; }
        else if (f->usage == 0x30 && !have_x) { dx = v; have_x = 1; }
        else if (f->usage == 0x31 && !have_y) { dy = v; have_y = 1; }
        else if (f->usage == 0x38 && !have_wheel) { wheel = v; have_wheel = 1; }
    }
    /* Button/wheel-only and XY-only split reports are both real mouse
     * reports; the caller merges state across report IDs. */
    if (!found) return 0;
    if (buttons_out) *buttons_out = buttons;
    if (dx_out) *dx_out = dx;
    if (dy_out) *dy_out = dy;
    if (wheel_out) *wheel_out = wheel;
    if (hwheel_out) *hwheel_out = hw;
    return 1;
}

int kbm_hid_decode_mouse_ex(const KbmHidReportMap *map, const uint8_t *report,
                            size_t len, uint8_t out[4], int8_t *hwheel,
                            KbmHidMouseState *state) {
    if (!out) return KBM_HID_ERR_ARG;
    uint8_t buttons = 0; int32_t dx = 0, dy = 0, wheel = 0, hw = 0;
    int r = kbm_hid_decode_mouse_i32(map, report, len, &buttons, &dx, &dy, &wheel, &hw);
    memset(out, 0, 4);
    if (hwheel) *hwheel = 0;
    if (r != 1) return r;
    out[0] = buttons;
    {
        int8_t ox, oy;
        clamp_carry_vector_i8(dx, dy, state, &ox, &oy);
        out[1] = (uint8_t)ox;
        out[2] = (uint8_t)oy;
    }
    out[3] = (uint8_t)clamp_carry_i8(wheel, state ? &state->carry_wheel : NULL);
    if (hwheel)
        *hwheel = (int8_t)clamp_carry_i8(hw, state ? &state->carry_hwheel : NULL);
    return 1;
}

int kbm_hid_decode_mouse(const KbmHidReportMap *map, const uint8_t *report,
                         size_t len, uint8_t out[4]) {
    return kbm_hid_decode_mouse_ex(map, report, len, out, NULL, NULL);
}

int kbm_hid_decode_both(const KbmHidReportMap *map, const uint8_t *report,
                        size_t len, uint8_t kb_out[8], uint8_t mouse_out[4],
                        int8_t *hwheel, KbmHidMouseState *state) {
    int kr = kbm_hid_decode_keyboard(map, report, len, kb_out);
    int mr = kbm_hid_decode_mouse_ex(map, report, len, mouse_out, hwheel, state);
    /* v13: one bad/short half never discards the other half. */
    int mask = (kr == 1 ? 1 : 0) | (mr == 1 ? 2 : 0);
    if (mask) return mask;
    return kr < 0 ? kr : mr;
}

int kbm_hid_decode_both_i32(const KbmHidReportMap *map, const uint8_t *report,
                            size_t len, uint8_t kb_out[8], uint8_t *buttons,
                            int32_t *dx, int32_t *dy, int32_t *wheel,
                            int32_t *hwheel) {
    int kr = kbm_hid_decode_keyboard(map, report, len, kb_out);
    int mr = kbm_hid_decode_mouse_i32(map, report, len, buttons, dx, dy, wheel, hwheel);
    int mask = (kr == 1 ? 1 : 0) | (mr == 1 ? 2 : 0);
    if (mask) return mask;
    return kr < 0 ? kr : mr;
}

int kbm_hid_decode_both_full_i32(const KbmHidReportMap *map,
                                 const uint8_t *report, size_t len,
                                 KbmHidKeyboardState *kb, uint8_t *buttons,
                                 int32_t *dx, int32_t *dy, int32_t *wheel,
                                 int32_t *hwheel) {
    int kr = kbm_hid_decode_keyboard_full(map, report, len, kb);
    int mr = kbm_hid_decode_mouse_i32(map, report, len, buttons, dx, dy, wheel, hwheel);
    int mask = (kr == 1 ? 1 : 0) | (mr == 1 ? 2 : 0);
    if (mask) return mask;
    return kr < 0 ? kr : mr;
}

/* ---- v22 mouse-maximum protocol choice (pure, host-tested) -------------- */

/* Widest X / Y field the descriptor declares (page 0x01, usages 0x30/0x31).
 * Returns 1 when both axes exist with a sane width, else 0. */
int kbm_hid_mouse_xy_bits(const KbmHidReportMap *map, int *bits_x, int *bits_y) {
    int bx = 0, by = 0;
    if (bits_x) *bits_x = 0;
    if (bits_y) *bits_y = 0;
    if (!map) return 0;
    for (int i = 0; i < map->field_count; ++i) {
        const KbmHidField *f = &map->fields[i];
        if (f->usage_page != 0x01 || f->bit_size == 0 || f->bit_size > 32) continue;
        if (f->usage == 0x30 && f->bit_size > bx) bx = f->bit_size;
        else if (f->usage == 0x31 && f->bit_size > by) by = f->bit_size;
    }
    if (bits_x) *bits_x = bx;
    if (bits_y) *bits_y = by;
    return bx >= 8 && by >= 8;
}

/* Which HID protocol the mouse interface should run: 1 = Report, 0 = Boot.
 * v22 prefers Report whenever the report descriptor parsed and declares
 * decodable X/Y axes: that is what unlocks 12/16-bit deltas (no +-127 boot
 * clip) and Mouse4/Mouse5 on boot-capable mice. Boot stays the safe
 * fallback when there is no usable descriptor; the bridge also falls back
 * at runtime if SET_PROTOCOL(1) fails or no report decodes. A combined
 * keyboard+mouse interface (shared_iface) only switches when the map also
 * carries the keyboard half, so the keyboard can never be stranded. */
int kbm_hid_choose_mouse_protocol(const KbmHidCandidate *cand,
                                  const KbmHidReportMap *map, int map_ok,
                                  int shared_iface) {
    if (cand && (cand->flags & KBM_HID_CAND_REPORT_ONLY)) return 1;
    if (!map_ok || !map || !map->has_mouse) return 0;
    if (shared_iface && !map->has_keyboard) return 0;
    return kbm_hid_mouse_xy_bits(map, NULL, NULL) ? 1 : 0;
}

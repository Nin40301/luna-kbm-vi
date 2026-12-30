/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v42.h"
#include "kbm_keys.h"
#include <string.h>

uint8_t kbm_v42_consumer_code(uint16_t usage) {
    switch (usage) {
    case 0x00E2: return KBM_KEY_MEDIA_MUTE;       /* Mute */
    case 0x00E9: return KBM_KEY_MEDIA_VOL_UP;     /* Volume Increment */
    case 0x00EA: return KBM_KEY_MEDIA_VOL_DOWN;   /* Volume Decrement */
    case 0x00B0:                                  /* Play */
    case 0x00B1:                                  /* Pause */
    case 0x00CD: return KBM_KEY_MEDIA_PLAY_PAUSE; /* Play/Pause */
    case 0x00B5: return KBM_KEY_MEDIA_NEXT;       /* Scan Next Track */
    case 0x00B6: return KBM_KEY_MEDIA_PREV;       /* Scan Previous Track */
    case 0x00B7: return KBM_KEY_MEDIA_STOP;       /* Stop */
    case 0x0223: return KBM_KEY_MEDIA_HOME;       /* AC Home */
    default: return 0;
    }
}

int kbm_v42_map_has_consumer(const KbmHidReportMap *map) {
    if (!map) return 0;
    for (int i = 0; i < map->field_count; i++) {
        const KbmHidField *f = &map->fields[i];
        if (f->usage_page != 0x0C) continue;
        if (f->flags & KBM_HID_FIELD_ARRAY) {
            /* Array values are usages; mappable when the declared
             * range can carry a known media usage. */
            if ((f->flags & KBM_HID_FIELD_RANGE) &&
                f->usage_min <= 0x0223 && f->usage_max >= 0x00B0)
                return 1;
            if (kbm_v42_consumer_code(f->usage)) return 1;
        } else if (kbm_v42_consumer_code(f->usage)) {
            return 1;
        }
    }
    return 0;
}

int kbm_v42_map_consumer_only(const KbmHidReportMap *map) {
    if (!map || map->has_keyboard || map->has_mouse) return 0;
    return kbm_v42_map_has_consumer(map);
}

int kbm_v42_candidate_maybe_consumer(const KbmHidInventory *inv, int idx) {
    if (!inv || idx < 0 || idx >= inv->candidate_count) return 0;
    if (idx == inv->best_keyboard || idx == inv->best_mouse) return 0;
    const KbmHidCandidate *c = &inv->candidates[idx];
    if (c->interface_class != 0x03) return 0;          /* HID only */
    if (c->kind == KBM_HID_KIND_VENDOR || c->kind == KBM_HID_KIND_OTHER)
        return 0;
    if (!(c->flags & KBM_HID_CAND_HAS_EP)) return 0;
    if (c->endpoint_count == 0 || c->best_endpoint < 0) return 0;
    if (c->report_desc_len == 0) return 0;
    /* Alt-setting of the chosen kb/mouse interface is the same
     * function in another mode, never an extra consumer device. */
    const int best[2] = {inv->best_keyboard, inv->best_mouse};
    for (int i = 0; i < 2; i++) {
        if (best[i] < 0) continue;
        if (inv->candidates[best[i]].interface_number ==
            c->interface_number)
            return 0;
    }
    return 1;
}

static int extract(const uint8_t *report, size_t len, uint32_t bit_off,
                   uint8_t bit_size, uint32_t *out) {
    if (bit_size == 0 || bit_size > 32) return -1;
    if ((size_t)bit_off + bit_size > len * 8) return -1;
    uint32_t v = 0;
    for (int b = 0; b < bit_size; b++) {
        size_t pos = (size_t)bit_off + (size_t)b;
        if (report[pos / 8] & (1u << (pos % 8))) v |= 1u << b;
    }
    *out = v;
    return 0;
}

static void add_key(KbmV42ConsumerState *out, uint8_t code) {
    for (int i = 0; i < out->count; i++)
        if (out->keys[i] == code) return;
    out->total++;
    if (out->count < KBM_V42_MAX_CONSUMER_KEYS)
        out->keys[out->count++] = code;
}

int kbm_v42_decode_consumer(const KbmHidReportMap *map,
                            const uint8_t *report, size_t len,
                            KbmV42ConsumerState *out) {
    if (!map || !report || !out || len == 0) return KBM_HID_ERR_ARG;
    memset(out, 0, sizeof(*out));
    int found = 0, decoded_any = 0;
    for (int i = 0; i < map->field_count; i++) {
        const KbmHidField *f = &map->fields[i];
        if (f->usage_page != 0x0C) continue;
        if (f->usage == 0x0238) continue; /* AC Pan: mouse hwheel */
        if (map->has_report_id && report[0] != f->report_id) continue;
        if (f->flags & KBM_HID_FIELD_RELATIVE) continue; /* knobs */
        found = 1;
        uint32_t base = (uint32_t)f->bit_offset +
                        (map->has_report_id ? 8u : 0u);
        if (f->flags & KBM_HID_FIELD_ARRAY) {
            for (int e = 0; e < f->report_count; e++) {
                uint32_t v;
                if (extract(report, len,
                            base + (uint32_t)e * f->bit_size,
                            f->bit_size, &v) != 0)
                    break; /* short report: keep decoded half */
                decoded_any = 1;
                if (v == 0) continue;
                uint8_t code = v <= 0xFFFF
                    ? kbm_v42_consumer_code((uint16_t)v) : 0;
                if (code) add_key(out, code);
                else out->unknown++;
            }
        } else {
            uint32_t v;
            if (extract(report, len, base, f->bit_size, &v) != 0)
                continue;
            decoded_any = 1;
            if (!v) continue;
            uint8_t code = kbm_v42_consumer_code(f->usage);
            if (code) add_key(out, code);
            else out->unknown++;
        }
    }
    if (!found || !decoded_any) return 0;
    return 1;
}

uint16_t kbm_v42_set_idle_wvalue(uint8_t duration_4ms, uint8_t report_id,
                                 uint8_t *b_request) {
    if (b_request) *b_request = 0x0A; /* SET_IDLE */
    return (uint16_t)(((uint16_t)duration_4ms << 8) | report_id);
}

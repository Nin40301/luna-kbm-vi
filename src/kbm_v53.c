/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v53 — system-identity collector (see kbm_v53.h).
 */
#include "kbm_v53.h"
#include <stdio.h>
#include <string.h>

/* Candidate system locations for a title's param.json, most
 * specific first. These are probe hypotheses for the PS5 stack
 * (internal appmeta, app sandbox mount, installed app tree, and
 * the same on external storage); which one is readable on
 * Miguel's console is exactly what the diag reports back. */
static const char *const k_candidates[KBM_V53_CANDIDATES] = {
    "/user/appmeta/%s/param.json",
    "/mnt/sandbox/%s_000/app0/sce_sys/param.json",
    "/user/app/%s/sce_sys/param.json",
    "/mnt/ext0/user/appmeta/%s/param.json",
    "/mnt/ext0/user/app/%s/sce_sys/param.json",
    "/system_ex/app/%s/sce_sys/param.json",
};

static int title_shape_ok(const char *t) {
    if (!t || strlen(t) != 9) return 0;
    if (memcmp(t, "PPSA", 4)) return 0;
    for (int i = 4; i < 9; ++i)
        if (t[i] < '0' || t[i] > '9') return 0;
    return 1;
}

static const char *read_error_name(KbmV53ReadResult r) {
    switch (r) {
    case KBM_V53_READ_OK: return "none";
    case KBM_V53_READ_NOT_FOUND: return "not_found";
    case KBM_V53_READ_DENIED: return "denied";
    case KBM_V53_READ_TOO_BIG: return "too_big";
    case KBM_V53_READ_EMPTY: return "empty";
    default: return "io_error";
    }
}

void kbm_v53_diag_default(KbmV53Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    snprintf(out->verdict, sizeof out->verdict, "not_collected");
    snprintf(out->cls, sizeof out->cls, "unknown");
    out->source_index = -1;
    snprintf(out->last_error, sizeof out->last_error, "none");
}

void kbm_v53_collector_init(KbmV53Collector *c) {
    if (!c) return;
    memset(c, 0, sizeof *c);
    kbm_v53_diag_default(&c->diag);
}

int kbm_v53_candidate_path(int index, const char *title_id,
                           char *out, size_t n) {
    if (index < 0 || index >= KBM_V53_CANDIDATES) return -1;
    if (!title_shape_ok(title_id) || !out || !n) return -1;
    int w = snprintf(out, n, k_candidates[index], title_id);
    return (w > 0 && (size_t)w < n) ? 0 : -1;
}

int kbm_v53_should_collect(KbmV53Collector *c, const char *title_id,
                           uint64_t now_ns) {
    if (!c || !title_shape_ok(title_id)) return 0;
    if (strcmp(c->title, title_id)) {
        /* New title: proof and rounds never carry across titles. */
        kbm_v53_collector_init(c);
        snprintf(c->title, sizeof c->title, "%s", title_id);
        return 1;
    }
    if (c->diag.proven) return 0;
    if (c->rounds >= KBM_V53_MAX_ROUNDS) return 0;
    if (c->rounds && now_ns >= c->last_round_ns &&
        now_ns - c->last_round_ns < KBM_V53_COOLDOWN_NS) return 0;
    return 1;
}

int kbm_v53_collect(KbmV53Collector *c, const char *title_id,
                    uint32_t firmware, uint64_t now_ns,
                    KbmV53Reader reader, void *ctx,
                    char *buf, size_t cap) {
    if (!c || !reader || !buf || !cap || !title_shape_ok(title_id))
        return 0;
    if (strcmp(c->title, title_id)) {
        kbm_v53_collector_init(c);
        snprintf(c->title, sizeof c->title, "%s", title_id);
    }
    if (c->diag.proven) return 1;

    ++c->rounds;
    c->last_round_ns = now_ns;
    KbmV53Diag d;
    kbm_v53_diag_default(&d);
    d.rounds = c->rounds;

    KbmV52Result refused;
    int have_refusal = 0;
    memset(&refused, 0, sizeof refused);

    for (int i = 0; i < KBM_V53_CANDIDATES; ++i) {
        char path[KBM_V53_PATH_MAX];
        if (kbm_v53_candidate_path(i, title_id, path, sizeof path))
            continue;
        ++d.candidates_tried;
        size_t len = 0;
        KbmV53ReadResult rr = reader(ctx, path, buf, cap, &len);
        if (rr != KBM_V53_READ_OK) {
            snprintf(d.last_error, sizeof d.last_error, "%s",
                     read_error_name(rr));
            continue;
        }
        if (!len) {
            snprintf(d.last_error, sizeof d.last_error, "empty");
            continue;
        }
        /* Bytes came from a system path for the running title: the
         * collector attests provenance, v52 decides if they count. */
        KbmV52Input in;
        memset(&in, 0, sizeof in);
        in.param_json = buf;
        in.param_json_len = len;
        in.firmware = firmware;
        in.provenance = KBM_V52_PROVENANCE_SYSTEM_PARAM_JSON;
        in.expected_title_id = title_id;
        KbmV52Result r = kbm_v52_evaluate(&in);
        if (r.rung1_may_count) {
            snprintf(d.verdict, sizeof d.verdict, "%s", r.verdict);
            snprintf(d.title_id, sizeof d.title_id, "%s", r.title_id);
            snprintf(d.game_version, sizeof d.game_version, "%s",
                     r.game_version);
            d.fields_found = r.fields_found;
            d.rung1_may_count = 1;
            d.identity_system = 1;
            d.proven = 1;
            d.source_index = i;
            snprintf(d.source_path, sizeof d.source_path, "%s", path);
            snprintf(d.last_error, sizeof d.last_error, "none");
            /* cls name via the v52 diag shape */
            KbmV52Diag vd;
            kbm_v52_diag(&in, &vd);
            snprintf(d.cls, sizeof d.cls, "%s", vd.cls);
            c->diag = d;
            return 1;
        }
        /* Readable but refused (wrong title, malformed, unlisted
         * firmware...): remember the refusal, keep probing. */
        refused = r;
        have_refusal = 1;
        snprintf(d.last_error, sizeof d.last_error, "refused");
    }

    if (have_refusal) {
        /* A readable-but-refused file outranks later not_founds. */
        snprintf(d.last_error, sizeof d.last_error, "refused");
        snprintf(d.verdict, sizeof d.verdict, "%s", refused.verdict);
        snprintf(d.title_id, sizeof d.title_id, "%s", refused.title_id);
        snprintf(d.game_version, sizeof d.game_version, "%s",
                 refused.game_version);
        d.fields_found = refused.fields_found;
        snprintf(d.cls, sizeof d.cls, "%s",
                 kbm_v31_class_name(refused.cls));
    }
    c->diag = d;
    return 0;
}

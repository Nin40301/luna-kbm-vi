/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v61 — frozen-proof registry (see kbm_v61.h). */
#include "kbm_v61.h"
#include "kbm_v31.h"
#include <string.h>

/* The frozen table. EMPTY today: no console proof has been
 * checked and frozen yet. Adding Miguel's first real proof is
 * one row here (with its proof_ref), no other code change.
 * The dummy row keeps the array non-empty for C11; count is 0
 * and the accessor never returns it. */
static const KbmV61Row kFrozenRows[1] = { { 0 } };
#define KBM_V61_FROZEN_COUNT 0

int kbm_v61_table_count(void) { return KBM_V61_FROZEN_COUNT; }

const KbmV61Row *kbm_v61_table_row(int index) {
    if (index < 0 || index >= KBM_V61_FROZEN_COUNT) return NULL;
    return &kFrozenRows[index];
}

static void set_reason(char *reason, size_t n, const char *s) {
    if (reason && n) {
        size_t i = 0;
        while (s[i] && i + 1 < n) { reason[i] = s[i]; i++; }
        reason[i] = 0;
    }
}

static int title_ok(const char *s) {
    if (!s || strlen(s) != 9) return 0;
    if (memcmp(s, "PPSA", 4)) return 0;
    for (int i = 4; i < 9; i++)
        if (s[i] < '0' || s[i] > '9') return 0;
    return 1;
}

static int version_ok(const char *s) {
    /* NN.NNN.NNN exactly (01.002.001). */
    if (!s || strlen(s) != 10) return 0;
    for (int i = 0; i < 10; i++) {
        if (i == 2 || i == 6) { if (s[i] != '.') return 0; }
        else if (s[i] < '0' || s[i] > '9') return 0;
    }
    return 1;
}

static int install_ok(const char *s) {
    static const char *const ok[] = {
        "", "internal", "external", "sandbox", "system",
        "internal_noxo", "external_noxo", "sandbox_noxo",
        "system_noxo", "internal_xo", "external_xo",
        "sandbox_xo", "system_xo",
    };
    if (!s) return 0;
    for (size_t i = 0; i < sizeof ok / sizeof ok[0]; i++)
        if (!strcmp(s, ok[i])) return 1;
    return 0;
}

static int token_ok(const char *s, size_t max) {
    /* Single token: no space, no '|', no control, bounded. */
    size_t len = s ? strlen(s) : 0;
    if (!len || len >= max) return 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c <= ' ' || c == '|' || c >= 0x7f) return 0;
    }
    return 1;
}

/* "name@version#hash": name/version tokens, hash >=8 hex. */
static int stack_part_ok(const char *s) {
    if (!s || !s[0]) return 1; /* absent is fine */
    const char *at = strchr(s, '@');
    const char *hash = at ? strchr(at, '#') : NULL;
    if (!at || at == s || !hash || hash == at + 1) return 0;
    if (strchr(hash + 1, '#') || strchr(at + 1, '@')) return 0;
    size_t hex = strlen(hash + 1);
    if (hex < 8 || hex > 32) return 0;
    for (size_t i = 0; i < hex; i++) {
        char c = hash[1 + i];
        int h = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                (c >= 'A' && c <= 'F');
        if (!h) return 0;
    }
    for (const char *p = s; p < hash; p++) {
        unsigned char c = (unsigned char)*p;
        if (c <= ' ' || c == '|' || c >= 0x7f) return 0;
    }
    return 1;
}

static int photo_code_ok(const char *s) {
    /* "LUNA-XXXX-XXXX", X = A-Z0-9 (v59 alphabet is a subset). */
    if (!s || strlen(s) != 14) return 0;
    if (memcmp(s, "LUNA-", 5) || s[9] != '-') return 0;
    for (int i = 0; i < 14; i++) {
        if (i < 5 || i == 9) continue;
        char c = s[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
            return 0;
    }
    return 1;
}

int kbm_v61_row_validate(const KbmV61Row *row, char *reason, size_t n) {
    if (!row) { set_reason(reason, n, "row_null"); return 0; }
    if (!kbm_v31_fw_listed(row->firmware)) {
        set_reason(reason, n, "firmware_not_listed"); return 0;
    }
    if (!title_ok(row->title_id)) {
        set_reason(reason, n, "title_format"); return 0;
    }
    if (!version_ok(row->game_version)) {
        set_reason(reason, n, "version_format"); return 0;
    }
    if (!install_ok(row->install)) {
        set_reason(reason, n, "install_not_whitelisted"); return 0;
    }
    if (strcmp(row->model, "") && strcmp(row->model, "base") &&
        strcmp(row->model, "pro")) {
        set_reason(reason, n, "model_not_whitelisted"); return 0;
    }
    if (!stack_part_ok(row->kstuff)) {
        set_reason(reason, n, "kstuff_format"); return 0;
    }
    if (!stack_part_ok(row->elfldr)) {
        set_reason(reason, n, "elfldr_format"); return 0;
    }
    if ((row->photo_code[0] != 0) != (row->photo_digest != 0)) {
        set_reason(reason, n, "photo_code_digest_pair"); return 0;
    }
    if (row->photo_code[0] && !photo_code_ok(row->photo_code)) {
        set_reason(reason, n, "photo_code_format"); return 0;
    }
    if (!token_ok(row->proof_ref, sizeof row->proof_ref)) {
        set_reason(reason, n, "proof_ref_required"); return 0;
    }
    if (!row->context_hash && !row->kstuff[0] && !row->elfldr[0] &&
        !row->photo_code[0]) {
        set_reason(reason, n, "row_freezes_nothing"); return 0;
    }
    set_reason(reason, n, "ok");
    return 1;
}

int kbm_v61_table_validate(const KbmV61Row *rows, int count,
                           char *reason, size_t n) {
    if (count < 0 || (count > 0 && !rows)) {
        set_reason(reason, n, "table_null"); return 0;
    }
    for (int i = 0; i < count; i++) {
        if (!kbm_v61_row_validate(&rows[i], reason, n)) return 0;
        for (int j = i + 1; j < count; j++) {
            const KbmV61Row *a = &rows[i], *b = &rows[j];
            if (a->firmware == b->firmware &&
                !strcmp(a->title_id, b->title_id) &&
                !strcmp(a->game_version, b->game_version) &&
                !strcmp(a->install, b->install) &&
                !strcmp(a->model, b->model)) {
                set_reason(reason, n, "duplicate_combo_row");
                return 0;
            }
        }
    }
    set_reason(reason, n, "ok");
    return 1;
}

void kbm_v61_diag_default(KbmV61Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    memcpy(out->verdict, "not_collected", sizeof "not_collected");
    memcpy(out->reason, "combo_not_collected",
           sizeof "combo_not_collected");
    out->row_index = -1;
}

static void copy_str(char *dst, size_t n, const char *src) {
    size_t i = 0;
    while (src[i] && i + 1 < n) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

void kbm_v61_lookup(const KbmV61Row *rows, int count,
                    const KbmV61Combo *combo, KbmV61Diag *out) {
    kbm_v61_diag_default(out);
    if (!out) return;
    out->table_rows = count > 0 ? count : 0;
    if (!combo || !combo->firmware || !title_ok(combo->title_id) ||
        !version_ok(combo->game_version))
        return; /* not_collected: combo itself unproven */
    out->collected = 1;
    if (!rows || count <= 0) {
        copy_str(out->verdict, sizeof out->verdict, "not_frozen");
        copy_str(out->reason, sizeof out->reason, "table_empty");
        return;
    }
    int applies = -1, refused = 0;
    char refuse_reason[64] = "";
    for (int i = 0; i < count; i++) {
        const KbmV61Row *r = &rows[i];
        if (r->firmware != combo->firmware ||
            strcmp(r->title_id, combo->title_id) ||
            strcmp(r->game_version, combo->game_version))
            continue; /* different combo: not a near miss */
        char why[64];
        if (!kbm_v61_row_validate(r, why, sizeof why)) {
            refused = 1;
            copy_str(refuse_reason, sizeof refuse_reason, why);
            continue;
        }
        if (r->install[0] && strcmp(r->install, combo->install)) {
            refused = 1;
            copy_str(refuse_reason, sizeof refuse_reason,
                     combo->install[0] ? "install_mismatch"
                                       : "install_unknown");
            continue;
        }
        if (r->model[0] && strcmp(r->model, combo->model)) {
            refused = 1;
            copy_str(refuse_reason, sizeof refuse_reason,
                     combo->model[0] ? "model_mismatch"
                                      : "model_unknown");
            continue;
        }
        if (applies >= 0) {
            copy_str(out->verdict, sizeof out->verdict,
                     "frozen_row_refused");
            copy_str(out->reason, sizeof out->reason,
                     "ambiguous_rows");
            return;
        }
        applies = i;
    }
    if (applies < 0) {
        if (refused) {
            copy_str(out->verdict, sizeof out->verdict,
                     "frozen_row_refused");
            copy_str(out->reason, sizeof out->reason, refuse_reason);
        } else {
            copy_str(out->verdict, sizeof out->verdict, "not_frozen");
            copy_str(out->reason, sizeof out->reason,
                     "no_row_for_combo");
        }
        return;
    }
    const KbmV61Row *r = &rows[applies];
    copy_str(out->verdict, sizeof out->verdict, "frozen_applies");
    copy_str(out->reason, sizeof out->reason, "ok");
    out->row_index = applies;
    out->context_hash = r->context_hash;
    out->photo_digest = r->photo_digest;
    copy_str(out->kstuff, sizeof out->kstuff, r->kstuff);
    copy_str(out->elfldr, sizeof out->elfldr, r->elfldr);
    copy_str(out->photo_code, sizeof out->photo_code, r->photo_code);
    copy_str(out->proof_ref, sizeof out->proof_ref, r->proof_ref);
    if (r->context_hash) out->applies_mask |= KBM_V61_BIT_CONTEXT;
    if (r->kstuff[0]) out->applies_mask |= KBM_V61_BIT_KSTUFF;
    if (r->elfldr[0]) out->applies_mask |= KBM_V61_BIT_ELFLDR;
    if (r->photo_code[0]) out->applies_mask |= KBM_V61_BIT_PHOTO;
}

int kbm_v61_context_rung3(const KbmV61Diag *diag,
                          const char *v55_verdict, int site_kind,
                          uint64_t collected_context_hash,
                          int current) {
    if (!diag || !(diag->applies_mask & KBM_V61_BIT_CONTEXT))
        return current;
    /* Only the undecided original-site state can be decided by a
     * frozen hash. Hooked/truncated/XO/drift verdicts stand. */
    if (!v55_verdict || strcmp(v55_verdict, "context_unknown"))
        return current;
    if (site_kind != 1 /* KBM_V55_SITE_ORIG */) return current;
    if (!collected_context_hash || !diag->context_hash)
        return current;
    return collected_context_hash == diag->context_hash ? 1 : 0;
}

static int ci_contains(const char *hay, const char *needle,
                       size_t needle_len) {
    size_t hl = strlen(hay);
    if (!needle_len || needle_len > hl) return 0;
    for (size_t i = 0; i + needle_len <= hl; i++) {
        size_t k = 0;
        while (k < needle_len) {
            char a = hay[i + k], b = needle[k];
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            if (a != b) break;
            k++;
        }
        if (k == needle_len) return 1;
    }
    return 0;
}

const char *kbm_v61_stack_part(const KbmV61Diag *diag, int which,
                               const char *seen) {
    if (!diag || !seen || !seen[0]) return "";
    const char *part;
    if (which == 0) {
        if (!(diag->applies_mask & KBM_V61_BIT_KSTUFF)) return "";
        part = diag->kstuff;
    } else if (which == 1) {
        if (!(diag->applies_mask & KBM_V61_BIT_ELFLDR)) return "";
        part = diag->elfldr;
    } else return "";
    const char *at = strchr(part, '@');
    if (!at || at - part < 3) return "";
    /* This console must have seen that name (either direction:
     * comm may be truncated or carry a suffix). */
    if (!ci_contains(seen, part, (size_t)(at - part)) &&
        !ci_contains(part, seen, strlen(seen)))
        return "";
    return part;
}

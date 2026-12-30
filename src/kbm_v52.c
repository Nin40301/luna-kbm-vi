/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v52 — strict system-identity evidence. See kbm_v52.h.
 * Fail-closed: anything unproven refuses rung 1 with a named reason.
 */
#include "kbm_v52.h"
#include <string.h>

static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int is_upper(char c) { return c >= 'A' && c <= 'Z'; }

/* Extract "key" : "value" occurrences. Returns count found (0,1,2+),
 * or -1 on malformed value (escape/control/oversize/non-string).
 * Only top-level-looking occurrences are considered: the key must be
 * preceded (ignoring whitespace) by '{' or ',' so a key name buried
 * inside another string value does not count. */
static int extract(const char *s, size_t len, const char *key,
                   char *out, size_t out_n) {
    size_t klen = strlen(key);
    int found = 0;
    for (size_t i = 0; i + klen + 2 <= len; i++) {
        if (s[i] != '"' || memcmp(s + i + 1, key, klen) != 0 ||
            s[i + 1 + klen] != '"')
            continue;
        /* Preceding non-space must open an object member. */
        size_t p = i;
        int ok_prev = 0;
        while (p > 0) {
            char c = s[--p];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
            ok_prev = (c == '{' || c == ',');
            break;
        }
        if (!ok_prev) continue;
        size_t j = i + 2 + klen;
        while (j < len && (s[j] == ' ' || s[j] == '\t' ||
                           s[j] == '\r' || s[j] == '\n')) j++;
        if (j >= len || s[j] != ':') continue; /* not a member: keep looking */
        j++;
        while (j < len && (s[j] == ' ' || s[j] == '\t' ||
                           s[j] == '\r' || s[j] == '\n')) j++;
        if (j >= len || s[j] != '"') return -1; /* non-string value */
        j++;
        size_t start = j;
        while (j < len && s[j] != '"') {
            unsigned char c = (unsigned char)s[j];
            if (c < 0x20 || c == '\\') return -1; /* escape/control: refuse */
            j++;
        }
        if (j >= len) return -1; /* unterminated */
        size_t vlen = j - start;
        if (vlen == 0 || vlen >= out_n) return -1;
        found++;
        if (found == 1) {
            memcpy(out, s + start, vlen);
            out[vlen] = '\0';
        }
        i = j; /* continue after this value (duplicate detection) */
    }
    return found;
}

static int valid_title_id(const char *s) {
    if (strlen(s) != 9 || memcmp(s, "PPSA", 4) != 0) return 0;
    for (int i = 4; i < 9; i++) if (!is_digit(s[i])) return 0;
    return 1;
}

static int valid_version(const char *s) {
    if (strlen(s) != 10 || s[2] != '.' || s[6] != '.') return 0;
    for (int i = 0; i < 10; i++) {
        if (i == 2 || i == 6) continue;
        if (!is_digit(s[i])) return 0;
    }
    return 1;
}

/* contentId shape: XX####-PPSA#####_##-################ (36 chars,
 * e.g. UP9000-PPSA51258_00-PS5KBMBRIDGE0000). The embedded title
 * must equal titleId — a param.json copied from another title
 * refuses instead of lending its identity. */
static int valid_content_id(const char *s, const char *title_id) {
    if (strlen(s) != 36 || s[6] != '-' || s[16] != '_' ||
        s[19] != '-')
        return 0;
    if (!is_upper(s[0]) || !is_upper(s[1])) return 0;
    for (int i = 2; i < 6; i++) if (!is_digit(s[i])) return 0;
    if (memcmp(s + 7, title_id, 9) != 0) return 0;
    if (!is_digit(s[17]) || !is_digit(s[18])) return 0;
    for (int i = 20; i < 36; i++) {
        char c = s[i];
        if (!is_upper(c) && !is_digit(c) && c != '_') return 0;
    }
    return 1;
}

static KbmV52Result refuse(KbmV52Result *r, const char *verdict,
                           const char *pt) {
    r->verdict = verdict;
    r->reason_pt = pt;
    r->rung1_may_count = 0;
    r->identity_source = KBM_V51_IDENTITY_NONE;
    return *r;
}

KbmV52Result kbm_v52_evaluate(const KbmV52Input *in) {
    KbmV52Result r;
    memset(&r, 0, sizeof r);
    r.cls = KBM_V31_CLASS_UNKNOWN;
    r.identity_source = KBM_V51_IDENTITY_NONE;

    if (!in || !in->param_json || in->param_json_len == 0 ||
        in->provenance == KBM_V52_PROVENANCE_NONE)
        return refuse(&r, "not_collected",
                      "identidade do sistema ainda nao coletada");
    if (in->provenance != KBM_V52_PROVENANCE_SYSTEM_PARAM_JSON)
        return refuse(&r, "provenance_refused",
                      "identidade sem fonte do sistema nao conta o degrau 1");
    if (in->param_json_len > KBM_V52_PARAM_JSON_MAX)
        return refuse(&r, "malformed",
                      "param.json grande demais para a coleta");

    const char *s = in->param_json;
    size_t len = in->param_json_len;
    /* Must look like one JSON object, not a fragment. */
    size_t a = 0, b = len;
    while (a < len && (s[a] == ' ' || s[a] == '\t' ||
                       s[a] == '\r' || s[a] == '\n')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' ||
                     s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    if (a >= b || s[a] != '{' || s[b - 1] != '}')
        return refuse(&r, "malformed", "param.json nao e um objeto JSON");

    int nt = extract(s, len, "titleId", r.title_id, sizeof r.title_id);
    int nv = extract(s, len, "contentVersion", r.game_version,
                     sizeof r.game_version);
    int nc = extract(s, len, "contentId", r.content_id,
                     sizeof r.content_id);
    if (nt < 0 || nv < 0 || nc < 0)
        return refuse(&r, "malformed",
                      "campo de identidade malformado no param.json");
    if (nt > 1 || nv > 1 || nc > 1)
        return refuse(&r, "duplicate_key",
                      "chave de identidade duplicada no param.json");
    if (nt == 1) r.fields_found |= KBM_V52_FIELD_TITLE;
    if (nv == 1) r.fields_found |= KBM_V52_FIELD_VERSION;
    if (nc == 1) r.fields_found |= KBM_V52_FIELD_CONTENT;
    if (r.fields_found != KBM_V52_FIELDS_ALL)
        return refuse(&r, "missing_field",
                      "param.json sem titleId/contentVersion/contentId");
    if (!valid_title_id(r.title_id) || !valid_version(r.game_version))
        return refuse(&r, "malformed",
                      "titleId ou contentVersion fora do formato do sistema");
    if (!valid_content_id(r.content_id, r.title_id))
        return refuse(&r, "content_mismatch",
                      "contentId nao confere com o titleId");
    if (in->expected_title_id && in->expected_title_id[0] &&
        strcmp(in->expected_title_id, r.title_id) != 0)
        return refuse(&r, "title_mismatch",
                      "param.json e de outro title, nao do processo aberto");

    KbmV31Classification cls =
        kbm_v31_classify(r.title_id, r.game_version, in->firmware);
    r.cls = cls.cls;
    if (!kbm_v31_fw_listed(in->firmware))
        return refuse(&r, "firmware_unlisted",
                      "firmware fora da lista discreta conhecida");
    if (cls.cls == KBM_V31_CLASS_UNKNOWN)
        return refuse(&r, "unknown_combo",
                      "combo title/versao fora da matriz conhecida");

    r.verdict = "system_identity_proven";
    r.reason_pt = "identidade title/versao/firmware vinda do sistema";
    r.rung1_may_count = 1;
    r.identity_source = KBM_V51_IDENTITY_SYSTEM;
    return r;
}

void kbm_v52_diag(const KbmV52Input *in, KbmV52Diag *out) {
    if (!out) return;
    KbmV52Result r = kbm_v52_evaluate(in);
    memset(out, 0, sizeof *out);
    size_t n = strlen(r.verdict);
    if (n >= sizeof out->verdict) n = sizeof out->verdict - 1;
    memcpy(out->verdict, r.verdict, n);
    const char *cls = kbm_v31_class_name(r.cls);
    n = strlen(cls);
    if (n >= sizeof out->cls) n = sizeof out->cls - 1;
    memcpy(out->cls, cls, n);
    memcpy(out->title_id, r.title_id, sizeof out->title_id);
    memcpy(out->game_version, r.game_version, sizeof out->game_version);
    out->fields_found = r.fields_found;
    out->rung1_may_count = r.rung1_may_count;
    out->identity_system = r.identity_source == KBM_V51_IDENTITY_SYSTEM;
}

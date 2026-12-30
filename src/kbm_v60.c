/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v60 — profile-key collection (see kbm_v60.h).
 */
#include "kbm_v60.h"
#include <stdio.h>
#include <string.h>

static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
static char lower_of(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}
static int is_hex(char c) {
    return is_digit(c) || (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

/* Key parts are single tokens: no spaces, no '|' separator, no
 * control/non-ASCII. Anything else is a format refusal, so a
 * collected string can never break the profile key or JSON. */
static int token_ok(const char *s) {
    if (!s || !s[0]) return 0;
    size_t n = strlen(s);
    if (n > 63) return 0;
    for (size_t i = 0; i < n; ++i) {
        char c = s[i];
        if (!(is_alpha(c) || is_digit(c) || c == '.' || c == '_' ||
              c == '@' || c == '#' || c == '+' || c == '-'))
            return 0;
    }
    return 1;
}

static int title_ok(const char *t) {
    if (!t || strlen(t) != 9 || memcmp(t, "PPSA", 4)) return 0;
    for (int i = 4; i < 9; ++i)
        if (!is_digit(t[i])) return 0;
    return 1;
}

static int version_ok(const char *v) {
    /* NN.NNN.NNN exactly (01.002.001 shape). */
    if (!v || strlen(v) != 10) return 0;
    for (int i = 0; i < 10; ++i) {
        if (i == 2 || i == 6) { if (v[i] != '.') return 0; }
        else if (!is_digit(v[i])) return 0;
    }
    return 1;
}

static int install_ok(const char *s) {
    static const char *const k[] = {
        "internal", "external", "sandbox", "system",
        "internal_noxo", "external_noxo", "sandbox_noxo",
        "system_noxo", "internal_xo", "external_xo",
        "sandbox_xo", "system_xo",
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; ++i)
        if (!strcmp(s, k[i])) return 1;
    return 0;
}

static int model_ok(const char *s) {
    return !strcmp(s, "base") || !strcmp(s, "pro");
}

/* name@version#hash: name [a-z0-9-], version digits/dots with at
 * least one digit, hash >= 8 hex. Presence alone ("kstuff",
 * "elfldr.elf") deliberately does not pass. */
static int stack_ok(const char *s) {
    const char *at = strchr(s, '@');
    const char *hash = at ? strchr(at, '#') : NULL;
    if (!at || at == s || !hash || hash == at + 1) return 0;
    for (const char *p = s; p < at; ++p) {
        char c = *p;
        if (!((c >= 'a' && c <= 'z') || is_digit(c) || c == '-'))
            return 0;
    }
    int digit = 0;
    for (const char *p = at + 1; p < hash; ++p) {
        if (is_digit(*p)) digit = 1;
        else if (*p != '.') return 0;
    }
    if (!digit) return 0;
    size_t hn = strlen(hash + 1);
    if (hn < 8 || hn > 64) return 0;
    for (size_t i = 0; i < hn; ++i)
        if (!is_hex(hash[1 + i])) return 0;
    return 1;
}

static uint64_t fnv_str(uint64_t h, const char *s) {
    while (*s) {
        h ^= (uint8_t)*s++;
        h *= 1099511628211ull;
    }
    h ^= 0xffu;
    h *= 1099511628211ull;
    return h;
}

const char *kbm_v60_provenance_name(int prov) {
    switch (prov) {
    case KBM_V60_PROV_USER: return "user_claim";
    case KBM_V60_PROV_INFERRED: return "inferred";
    case KBM_V60_PROV_OBSERVED: return "observed";
    case KBM_V60_PROV_FROZEN: return "frozen";
    default: return "none";
    }
}

void kbm_v60_diag_default(KbmV60Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    snprintf(out->verdict, sizeof out->verdict, "not_collected");
    out->missing_mask = KBM_V60_BITS_ALL;
    snprintf(out->missing_pt, sizeof out->missing_pt,
             "chave de perfil nao coletada");
}

void kbm_v60_probe_default(KbmV60ProbeDiag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    out->proc_scanned = -1;
}

/* One part: returns 1 proven, 0 present-but-not-proven,
 * -1 present-but-malformed. Proven copies into dst. */
static int eval_part(const KbmV60Part *p, int (*valid)(const char *),
                     char *dst, size_t dn, char *seen, size_t sn) {
    if (!p->value[0]) return 0;
    snprintf(seen, sn, "%s", p->value);
    if (!token_ok(p->value) || !valid(p->value)) {
        /* A stack comm name is honest presence, not malformed:
         * it just lacks version+hash. token_ok already passed
         * for it; the caller distinguishes via valid==stack. */
        return token_ok(p->value) ? 0 : -1;
    }
    if (p->provenance != KBM_V60_PROV_OBSERVED &&
        p->provenance != KBM_V60_PROV_FROZEN)
        return 0;
    snprintf(dst, dn, "%s", p->value);
    return 1;
}

void kbm_v60_evaluate(const KbmV60Input *in, KbmV60Diag *out) {
    if (!out) return;
    kbm_v60_diag_default(out);
    if (!in || !in->collected) return;
    out->collected = 1;

    uint32_t proven = 0, present = 0;
    int malformed = 0;
    if (in->firmware) { proven |= KBM_V60_BIT_FW; present |= KBM_V60_BIT_FW; }
    if (in->title_id[0]) {
        present |= KBM_V60_BIT_TITLE;
        if (title_ok(in->title_id)) proven |= KBM_V60_BIT_TITLE;
        else malformed = 1;
    }
    if (in->game_version[0]) {
        present |= KBM_V60_BIT_VERSION;
        if (version_ok(in->game_version)) proven |= KBM_V60_BIT_VERSION;
        else malformed = 1;
    }
    struct { const KbmV60Part *p; int (*valid)(const char *);
             uint32_t bit; char *dst; char *seen; } parts[4] = {
        { &in->install, install_ok, KBM_V60_BIT_INSTALL,
          out->install, out->install_seen },
        { &in->model, model_ok, KBM_V60_BIT_MODEL,
          out->model, out->model_seen },
        { &in->kstuff, stack_ok, KBM_V60_BIT_KSTUFF,
          out->kstuff, out->kstuff_seen },
        { &in->elfldr, stack_ok, KBM_V60_BIT_ELFLDR,
          out->elfldr, out->elfldr_seen },
    };
    for (int i = 0; i < 4; ++i) {
        if (parts[i].p->value[0]) present |= parts[i].bit;
        int r = eval_part(parts[i].p, parts[i].valid,
                          parts[i].dst, 64, parts[i].seen, 64);
        if (r == 1) proven |= parts[i].bit;
        else if (r == -1) malformed = 1;
        /* A whitelisted install/model with weak provenance is
         * present-not-proven; an unknown install/model token
         * with strong provenance is a format refusal. */
        else if (parts[i].p->value[0] &&
                 (parts[i].bit == KBM_V60_BIT_INSTALL ||
                  parts[i].bit == KBM_V60_BIT_MODEL) &&
                 !parts[i].valid(parts[i].p->value) &&
                 (parts[i].p->provenance == KBM_V60_PROV_OBSERVED ||
                  parts[i].p->provenance == KBM_V60_PROV_FROZEN))
            malformed = 1;
    }

    out->proven_mask = proven;
    out->present_mask = present;
    out->missing_mask = KBM_V60_BITS_ALL & ~proven;
    out->complete_for_ladder =
        (proven == KBM_V60_BITS_ALL && !malformed) ? 1 : 0;
    snprintf(out->verdict, sizeof out->verdict, "%s",
             malformed ? "profile_key_refused_format"
             : out->complete_for_ladder ? "profile_key_complete"
                                        : "profile_key_incomplete");

    static const struct { uint32_t bit; const char *pt; } k_names[] = {
        { KBM_V60_BIT_FW, "firmware" },
        { KBM_V60_BIT_TITLE, "title" },
        { KBM_V60_BIT_VERSION, "versao do GTA" },
        { KBM_V60_BIT_INSTALL, "instalacao" },
        { KBM_V60_BIT_MODEL, "modelo (base/pro)" },
        { KBM_V60_BIT_KSTUFF, "kstuff versao+hash" },
        { KBM_V60_BIT_ELFLDR, "elfldr versao+hash" },
    };
    if (out->complete_for_ladder) {
        snprintf(out->missing_pt, sizeof out->missing_pt, "nada");
    } else {
        size_t off = 0;
        out->missing_pt[0] = 0;
        for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; ++i) {
            if (proven & k_names[i].bit) continue;
            int w = snprintf(out->missing_pt + off,
                             sizeof out->missing_pt - off, "%s%s",
                             off ? " + " : "", k_names[i].pt);
            if (w < 0 || (size_t)w >= sizeof out->missing_pt - off)
                break;
            off += (size_t)w;
        }
    }

    if (proven) {
        uint64_t h = 1469598103934665603ull;
        h = fnv_str(h, "LUNA-V60-PROFILE-KEY");
        char fw[16];
        snprintf(fw, sizeof fw, "%u", in->firmware);
        h = fnv_str(h, (proven & KBM_V60_BIT_FW) ? fw : "");
        h = fnv_str(h, (proven & KBM_V60_BIT_TITLE) ? in->title_id : "");
        h = fnv_str(h, (proven & KBM_V60_BIT_VERSION)
                           ? in->game_version : "");
        h = fnv_str(h, out->install);
        h = fnv_str(h, out->model);
        h = fnv_str(h, out->kstuff);
        h = fnv_str(h, out->elfldr);
        out->digest = h;
    }
}

void kbm_v60_install_from_source(int source_index, int text_state,
                                 char *out, size_t n) {
    if (!out || !n) return;
    out[0] = 0;
    const char *loc = NULL;
    switch (source_index) {
    case 1: loc = "sandbox"; break;
    case 2: loc = "internal"; break;
    case 3: case 4: loc = "external"; break;
    case 5: loc = "system"; break;
    default: return; /* 0 appmeta / unknown: location unproven */
    }
    const char *suffix = text_state == 1 ? "_noxo"
                         : text_state == 2 ? "_xo" : "";
    snprintf(out, n, "%s%s", loc, suffix);
}

static int token_present(const char *raw, const char *tok) {
    size_t tn = strlen(tok);
    for (const char *p = raw; *p; ++p) {
        size_t i = 0;
        while (i < tn && p[i] && lower_of(p[i]) == tok[i]) ++i;
        if (i != tn) continue;
        int before_ok = (p == raw) || !is_alpha(p[-1]);
        int after_ok = !is_alpha(p[tn]);
        if (before_ok && after_ok) return 1;
    }
    return 0;
}

void kbm_v60_classify_model_raw(const char *raw, char *out, size_t n) {
    if (!out || !n) return;
    out[0] = 0;
    if (!raw || !raw[0]) return;
    int pro = token_present(raw, "pro");
    int base = token_present(raw, "base");
    if (pro == base) return; /* neither or both: refuse to guess */
    snprintf(out, n, "%s", pro ? "pro" : "base");
}

static int comm_contains(const char *comm, const char *needle) {
    if (!comm || !comm[0]) return 0;
    size_t nn = strlen(needle);
    for (const char *p = comm; *p; ++p) {
        size_t i = 0;
        while (i < nn && p[i] && lower_of(p[i]) == needle[i]) ++i;
        if (i == nn) return 1;
    }
    return 0;
}

int kbm_v60_comm_is_kstuff(const char *comm) {
    return comm_contains(comm, "kstuff");
}
int kbm_v60_comm_is_elfldr(const char *comm) {
    return comm_contains(comm, "elfldr");
}

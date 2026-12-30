/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v63 — combo-change guard. See kbm_v63.h. */
#include "kbm_v63.h"
#include <stdio.h>
#include <string.h>

static void set_str(char *dst, size_t cap, const char *src) {
    snprintf(dst, cap, "%s", src ? src : "");
}

static void append_pt(char *dst, size_t cap, const char *piece) {
    size_t len = strlen(dst);
    if (len && len + 2 < cap) {
        dst[len++] = ';';
        dst[len++] = ' ';
        dst[len] = '\0';
    }
    snprintf(dst + len, cap - len, "%s", piece);
}

/* Compare one string field: 1 changed, 0 same, -1 unknown. */
static int cmp_str(const char *a, const char *b) {
    if (!a[0] || !b[0]) return -1;
    return strcmp(a, b) ? 1 : 0;
}

/* Parse dotted numeric version into up to 4 parts.
 * Returns part count, or 0 when unparseable. */
static int parse_ver(const char *s, unsigned parts[4]) {
    int n = 0;
    const char *p = s;
    if (!s[0]) return 0;
    while (n < 4) {
        unsigned v = 0;
        int digits = 0;
        while (*p >= '0' && *p <= '9') {
            v = v * 10u + (unsigned)(*p - '0');
            if (v > 999999u) return 0;
            p++;
            digits++;
        }
        if (!digits) return 0;
        parts[n++] = v;
        if (*p == '.') { p++; continue; }
        if (*p == '\0') return n;
        return 0;
    }
    return (*p == '\0') ? n : 0;
}

static void direction_ver(const char *base, const char *cur,
                          char *dst, size_t cap) {
    unsigned a[4] = {0, 0, 0, 0}, b[4] = {0, 0, 0, 0};
    int na = parse_ver(base, a), nb = parse_ver(cur, b);
    if (!na || !nb) { set_str(dst, cap, "unknown"); return; }
    for (int i = 0; i < 4; i++) {
        if (b[i] > a[i]) { set_str(dst, cap, "upgrade"); return; }
        if (b[i] < a[i]) { set_str(dst, cap, "downgrade"); return; }
    }
    set_str(dst, cap, "same");
}

static uint64_t fnv_str(uint64_t h, const char *s) {
    while (*s) {
        h ^= (uint64_t)(unsigned char)*s++;
        h *= 1099511628211ULL;
    }
    h ^= 0xffu;
    h *= 1099511628211ULL;
    return h;
}

static uint64_t combo_digest(const KbmV63Snapshot *s) {
    uint64_t h = 1469598103934665603ULL;
    char buf[32];
    h = fnv_str(h, "luna-v63-combo");
    snprintf(buf, sizeof buf, "%08x", s->firmware);
    h = fnv_str(h, buf);
    h = fnv_str(h, s->title_id);
    h = fnv_str(h, s->game_version);
    h = fnv_str(h, s->install);
    h = fnv_str(h, s->model);
    h = fnv_str(h, s->kstuff);
    h = fnv_str(h, s->elfldr);
    snprintf(buf, sizeof buf, "%016llx",
             (unsigned long long)s->context_hash);
    h = fnv_str(h, buf);
    return h;
}

void kbm_v63_evaluate(const KbmV63Input *in, KbmV63Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    set_str(out->game_direction, sizeof out->game_direction, "unknown");
    set_str(out->firmware_direction,
            sizeof out->firmware_direction, "unknown");
    out->collect_only = 1;

    if (!in || !in->current.collected) {
        set_str(out->verdict, sizeof out->verdict, "not_collected");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "entrar no GTA para a LUNA coletar o combo atual");
        return;
    }
    out->collected = 1;
    out->current_digest = combo_digest(&in->current);

    const KbmV63Snapshot *b = &in->baseline;
    const KbmV63Snapshot *c = &in->current;
    if (!b->collected) {
        set_str(out->verdict, sizeof out->verdict, "no_baseline");
        out->should_adopt_baseline = 1;
        set_str(out->changed_pt, sizeof out->changed_pt,
                "primeiro combo coletado neste boot");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "seguir jogando; este combo vira a referência "
                "deste boot");
        return;
    }

    /* Firmware (BCD numeric order matches version order). */
    if (!b->firmware || !c->firmware) {
        out->unknown_mask |= KBM_V63_BIT_FIRMWARE;
    } else if (b->firmware != c->firmware) {
        out->changed_mask |= KBM_V63_BIT_FIRMWARE;
        set_str(out->firmware_direction,
                sizeof out->firmware_direction,
                c->firmware > b->firmware ? "upgrade" : "downgrade");
        char piece[96];
        snprintf(piece, sizeof piece,
                 "firmware mudou (%02x.%02x -> %02x.%02x)",
                 (b->firmware >> 8) & 0xff, b->firmware & 0xff,
                 (c->firmware >> 8) & 0xff, c->firmware & 0xff);
        append_pt(out->changed_pt, sizeof out->changed_pt, piece);
    } else {
        set_str(out->firmware_direction,
                sizeof out->firmware_direction, "same");
    }

    struct { uint32_t bit; const char *a; const char *cur;
             const char *label; } fields[] = {
        {KBM_V63_BIT_TITLE, b->title_id, c->title_id, "title"},
        {KBM_V63_BIT_GAMEVER, b->game_version, c->game_version,
         "versão do GTA"},
        {KBM_V63_BIT_INSTALL, b->install, c->install, "instalação"},
        {KBM_V63_BIT_MODEL, b->model, c->model, "modelo"},
        {KBM_V63_BIT_KSTUFF, b->kstuff, c->kstuff, "kstuff"},
        {KBM_V63_BIT_ELFLDR, b->elfldr, c->elfldr, "elfldr"},
    };
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) {
        int r = cmp_str(fields[i].a, fields[i].cur);
        if (r < 0) {
            out->unknown_mask |= fields[i].bit;
        } else if (r > 0) {
            out->changed_mask |= fields[i].bit;
            char piece[192];
            snprintf(piece, sizeof piece, "%s mudou (%s -> %s)",
                     fields[i].label, fields[i].a, fields[i].cur);
            append_pt(out->changed_pt, sizeof out->changed_pt, piece);
        }
    }
    direction_ver(b->game_version, c->game_version,
                  out->game_direction, sizeof out->game_direction);

    if (!b->context_hash || !c->context_hash) {
        out->unknown_mask |= KBM_V63_BIT_CONTEXT;
    } else if (b->context_hash != c->context_hash) {
        out->changed_mask |= KBM_V63_BIT_CONTEXT;
        append_pt(out->changed_pt, sizeof out->changed_pt,
                  "contexto do site da câmera mudou");
    }

    if (out->changed_mask) {
        if (in->ack_change) {
            set_str(out->verdict, sizeof out->verdict,
                    "combo_change_acknowledged");
            out->should_adopt_baseline = 1;
            set_str(out->next_action_pt, sizeof out->next_action_pt,
                    "combo novo adotado como referência; as provas "
                    "recomeçam do zero para ele");
        } else {
            set_str(out->verdict, sizeof out->verdict,
                    "combo_changed_collect_only");
            set_str(out->next_action_pt, sizeof out->next_action_pt,
                    "combo mudou: prova antiga não vale para este; "
                    "a LUNA só coleta até provar o combo novo");
        }
        out->proof_carryover_allowed = 0;
        out->collect_only = 1;
        return;
    }

    if (out->unknown_mask & KBM_V63_BITS_CORE) {
        /* No known change, but core identity is not fully known
         * on both sides: same is unproven, carry-over blocked. */
        set_str(out->verdict, sizeof out->verdict,
                "combo_changed_collect_only");
        set_str(out->changed_pt, sizeof out->changed_pt,
                "sem mudança conhecida, mas firmware/title/versão "
                "ainda não coletados dos dois lados");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "aguardar a coleta de identidade terminar; sem ela "
                "a prova antiga não é reaproveitada");
        out->proof_carryover_allowed = 0;
        out->collect_only = 1;
        return;
    }

    set_str(out->verdict, sizeof out->verdict, "combo_same");
    set_str(out->changed_pt, sizeof out->changed_pt,
            "mesmo combo da referência deste boot");
    out->proof_carryover_allowed = 1;
    out->collect_only = 0;
    set_str(out->next_action_pt, sizeof out->next_action_pt,
            "nada a fazer; a prova deste combo continua valendo");
}

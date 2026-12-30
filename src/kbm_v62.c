/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v62 — freeze-readiness check (see kbm_v62.h). */
#include "kbm_v62.h"
#include "kbm_v31.h"
#include <stdio.h>
#include <string.h>

static void copy_str(char *dst, size_t n, const char *src) {
    size_t i = 0;
    if (!dst || !n) return;
    if (!src) src = "";
    while (src[i] && i + 1 < n) { dst[i] = src[i]; i++; }
    dst[i] = 0;
}

static void append_pt(char *dst, size_t n, const char *s) {
    size_t len = strlen(dst);
    if (len && len + 2 < n) {
        dst[len++] = ';';
        dst[len++] = ' ';
        dst[len] = 0;
    }
    size_t i = 0;
    while (s[i] && len + 1 < n) dst[len++] = s[i++];
    dst[len] = 0;
}


/* Independent format checks: kbm_v61_row_validate stops at the
 * first bad field, which would mask later fields here. */
static int title_ok(const char *s) {
    if (!s || strlen(s) != 9 || memcmp(s, "PPSA", 4)) return 0;
    for (int i = 4; i < 9; i++)
        if (s[i] < '0' || s[i] > '9') return 0;
    return 1;
}
static int version_ok(const char *s) {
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
    for (size_t i = 0; i < sizeof ok / sizeof ok[0]; i++)
        if (!strcmp(s, ok[i])) return 1;
    return 0;
}
static int stack_ok(const char *s) {
    if (!s[0]) return 0;
    const char *at = strchr(s, '@');
    const char *hash = at ? strchr(at, '#') : NULL;
    if (!at || at == s || !hash || hash == at + 1) return 0;
    if (strchr(hash + 1, '#') || strchr(at + 1, '@')) return 0;
    size_t hex = strlen(hash + 1);
    if (hex < 8 || hex > 32) return 0;
    for (size_t i = 0; i < hex; i++) {
        char c = hash[1 + i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
              (c >= 'A' && c <= 'F'))) return 0;
    }
    for (const char *q = s; q < hash; q++) {
        unsigned char c = (unsigned char)*q;
        if (c <= ' ' || c == '|' || c >= 0x7f) return 0;
    }
    return 1;
}
static int photo_code_ok(const char *s) {
    if (strlen(s) != 14 || memcmp(s, "LUNA-", 5) || s[9] != '-')
        return 0;
    for (int i = 5; i < 14; i++) {
        if (i == 9) continue;
        char c = s[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
            return 0;
    }
    return 1;
}

void kbm_v62_diag_default(KbmV62Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    copy_str(out->verdict, sizeof out->verdict, "not_collected");
    copy_str(out->missing_pt, sizeof out->missing_pt,
             "nada coletado ainda");
    copy_str(out->next_action_pt, sizeof out->next_action_pt,
             "abrir o GTA e esperar as coletas rodarem");
    copy_str(out->row_refusal, sizeof out->row_refusal,
             "not_collected");
}

/* Build the would-be frozen row and validate it whole with
 * the v61 rules. proof_ref may be a placeholder for the
 * format check; the caller decides what is shown. */
static int build_row(const KbmV62Input *in, const char *proof_ref,
                     KbmV61Row *row, char *why, size_t n) {
    memset(row, 0, sizeof *row);
    row->firmware = in->firmware;
    copy_str(row->title_id, sizeof row->title_id, in->title_id);
    copy_str(row->game_version, sizeof row->game_version,
             in->game_version);
    copy_str(row->install, sizeof row->install, in->install);
    copy_str(row->model, sizeof row->model, in->model);
    row->context_hash = in->context_hash;
    copy_str(row->kstuff, sizeof row->kstuff, in->kstuff);
    copy_str(row->elfldr, sizeof row->elfldr, in->elfldr);
    copy_str(row->photo_code, sizeof row->photo_code,
             in->photo_code);
    row->photo_digest = in->photo_digest;
    copy_str(row->proof_ref, sizeof row->proof_ref, proof_ref);
    return kbm_v61_row_validate(row, why, n);
}

void kbm_v62_evaluate(const KbmV62Input *in, KbmV62Diag *out) {
    kbm_v62_diag_default(out);
    if (!out || !in || !in->collected) return;
    out->collected = 1;
    out->missing_pt[0] = 0;

    /* Already frozen whole: never offer a second row. */
    if ((in->frozen_applies_mask &
         (KBM_V61_BIT_CONTEXT | KBM_V61_BIT_KSTUFF |
          KBM_V61_BIT_ELFLDR | KBM_V61_BIT_PHOTO)) ==
        (KBM_V61_BIT_CONTEXT | KBM_V61_BIT_KSTUFF |
         KBM_V61_BIT_ELFLDR | KBM_V61_BIT_PHOTO)) {
        copy_str(out->verdict, sizeof out->verdict, "already_frozen");
        out->ready_mask = KBM_V62_BITS_ALL;
        copy_str(out->missing_pt, sizeof out->missing_pt, "nada");
        copy_str(out->next_action_pt, sizeof out->next_action_pt,
                 "prova ja congelada para este combo; nada a fazer");
        copy_str(out->row_refusal, sizeof out->row_refusal,
                 "already_frozen");
        return;
    }

    /* Combo: listed firmware + title/version formats, checked
     * through the v61 row rules with the rest filled in. */
    char why[64] = "";
    int combo_ok = kbm_v31_fw_listed(in->firmware) &&
                   title_ok(in->title_id) &&
                   version_ok(in->game_version) &&
                   install_ok(in->install) &&
                   (!strcmp(in->model, "") ||
                    !strcmp(in->model, "base") ||
                    !strcmp(in->model, "pro"));
    if (combo_ok) out->ready_mask |= KBM_V62_BIT_COMBO;

    /* Context: only the original site freezes. context_match
     * (already decided by an earlier frozen hash) also counts
     * as collected context; hooked/truncated/XO never do. */
    int context_ok = in->context_hash != 0 &&
                     in->context_site_kind == 1 &&
                     (!strcmp(in->context_verdict,
                              "context_unknown") ||
                      !strcmp(in->context_verdict,
                              "context_match"));
    if (context_ok) out->ready_mask |= KBM_V62_BIT_CONTEXT;

    /* Rungs: 1,2,4,5,6 proven, and rung 3 either proven or
     * decidable by freezing the collected context. */
    int rungs_ok = in->identity_system == 1 &&
                   in->aob_one_hit == 1 &&
                   (in->expected_bytes == 1 || context_ok) &&
                   in->cave_clean == 1 &&
                   in->writable == 1 &&
                   in->rollback == 1;
    if (rungs_ok) out->ready_mask |= KBM_V62_BIT_RUNGS;

    /* Stack: proven form only, format checked by v61 rules. */
    if (stack_ok(in->kstuff))
        out->ready_mask |= KBM_V62_BIT_KSTUFF;
    if (stack_ok(in->elfldr))
        out->ready_mask |= KBM_V62_BIT_ELFLDR;

    if (in->profile_key_complete)
        out->ready_mask |= KBM_V62_BIT_PROFILE;

    int photo_ok = in->bundle_ready && in->photo_code[0] &&
                   in->photo_digest != 0 && in->bundle_pid > 0 &&
                   photo_code_ok(in->photo_code);
    if (photo_ok) out->ready_mask |= KBM_V62_BIT_PHOTO;

    out->missing_mask = KBM_V62_BITS_ALL & ~out->ready_mask;

    static const struct {
        uint32_t bit;
        const char *missing;
        const char *next;
    } pieces[] = {
        { KBM_V62_BIT_COMBO,
          "combo exato (firmware listado + title + versao)",
          "confirmar firmware/title/versao do GTA aberto" },
        { KBM_V62_BIT_RUNGS,
          "degraus 1-6 provados neste console",
          "esperar as coletas no GTA e fotografar as linhas "
          "v51/v53-v58" },
        { KBM_V62_BIT_CONTEXT,
          "hash do contexto no site original (degrau 3)",
          "coleta do contexto precisa do site original legivel; "
          "com o hook por cima nao congela" },
        { KBM_V62_BIT_KSTUFF,
          "kstuff com versao+hash (nome visto nao basta)",
          "identificar versao+hash do kstuff rodando" },
        { KBM_V62_BIT_ELFLDR,
          "elfldr com versao+hash (nome visto nao basta)",
          "identificar versao+hash do elfldr rodando" },
        { KBM_V62_BIT_PROFILE,
          "chave de perfil completa (instalacao/modelo/stack)",
          "completar instalacao/modelo/stack na linha v60" },
        { KBM_V62_BIT_PHOTO,
          "pacote de prova pronto p/ foto (codigo+digest)",
          "pacote v59 precisa ficar pronto p/ foto" },
    };
    const char *next = NULL;
    for (size_t i = 0; i < sizeof pieces / sizeof pieces[0]; i++) {
        if (out->missing_mask & pieces[i].bit) {
            append_pt(out->missing_pt, sizeof out->missing_pt,
                      pieces[i].missing);
            if (!next) next = pieces[i].next;
        }
    }

    /* A rung proven known-no blocks freezing outright: the
     * combo failed, a frozen row would be a false proof. */
    int known_no = in->identity_system == 0 ||
                   in->aob_one_hit == 0 ||
                   in->expected_bytes == 0 ||
                   in->cave_clean == 0 ||
                   in->writable == 0 ||
                   in->rollback == 0;
    if (known_no) {
        copy_str(out->verdict, sizeof out->verdict,
                 "freeze_blocked_known_no");
        copy_str(out->next_action_pt, sizeof out->next_action_pt,
                 "um degrau provou que nao neste combo; nao "
                 "congelar, investigar o degrau que falhou");
        copy_str(out->row_refusal, sizeof out->row_refusal,
                 "known_no_rung");
        return;
    }

    if (out->missing_mask) {
        copy_str(out->verdict, sizeof out->verdict,
                 "freeze_incomplete");
        copy_str(out->next_action_pt, sizeof out->next_action_pt,
                 next ? next : "esperar as coletas");
        copy_str(out->row_refusal, sizeof out->row_refusal,
                 "freeze_incomplete");
        return;
    }

    /* Everything present. Still not proof: the photo/log must
     * be checked outside the console. The candidate row is
     * only formatted with a real proof_ref naming that check. */
    copy_str(out->verdict, sizeof out->verdict,
             "ready_for_external_check");
    out->ready = 1;
    copy_str(out->missing_pt, sizeof out->missing_pt,
             "so a conferencia externa da foto/JSON");
    if (!in->proof_ref[0]) {
        copy_str(out->next_action_pt, sizeof out->next_action_pt,
                 "mandar foto da tela (codigo v59 legivel) + JSON "
                 "exportado para conferencia fora do console");
        copy_str(out->row_refusal, sizeof out->row_refusal,
                 "proof_ref_external_pending");
        return;
    }
    KbmV61Row row;
    if (!build_row(in, in->proof_ref, &row, why, sizeof why)) {
        copy_str(out->row_refusal, sizeof out->row_refusal,
                 why[0] ? why : "row_invalid");
        copy_str(out->next_action_pt, sizeof out->next_action_pt,
                 "linha candidata recusada na validacao; corrigir "
                 "o campo nomeado");
        return;
    }
    int len = snprintf(out->candidate_row,
                       sizeof out->candidate_row,
        "{ 0x%04x, \"%s\", \"%s\", \"%s\", \"%s\", "
        "0x%016llxULL, \"%s\", \"%s\", \"%s\", "
        "0x%016llxULL, \"%s\" }",
        (unsigned)row.firmware, row.title_id, row.game_version,
        row.install, row.model,
        (unsigned long long)row.context_hash,
        row.kstuff, row.elfldr, row.photo_code,
        (unsigned long long)row.photo_digest, row.proof_ref);
    if (len < 0 || (size_t)len >= sizeof out->candidate_row) {
        out->candidate_row[0] = 0;
        copy_str(out->row_refusal, sizeof out->row_refusal,
                 "candidate_row_too_long");
        return;
    }
    copy_str(out->row_refusal, sizeof out->row_refusal, "ok");
    copy_str(out->next_action_pt, sizeof out->next_action_pt,
             "conferir foto/JSON fora do console e so entao "
             "adicionar a linha candidata numa release");
}

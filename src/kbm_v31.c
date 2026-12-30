/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v31.h"
#include "kbm_v24.h"
#include <stdio.h>
#include <string.h>

/* Matrix from COMPATIBILIDADE-MATRIZ-ROADMAP-V25.md §2 (2026-12-29).
 * KNOWN here is the base class of the single proven title+version;
 * kbm_v31_classify still requires FW 14.23 exactly for KNOWN.
 * PPSA29660 has no public profile: every version UNKNOWN.
 * Adding/upgrading a row requires console evidence for that exact
 * combo (identity -> AOB 1 hit -> expected bytes -> writable ->
 * rollback -> proof). Never copy an RVA from another build. */
#define R(t, v, c, note) { t, v, c, note }
static const KbmV31MatrixRow MATRIX[] = {
    R("PPSA38500", "01.002.000", KBM_V31_CLASS_REFUSED, "recusado: so coleta"),
    R("PPSA38500", "01.002.001", KBM_V31_CLASS_KNOWN,
      "provado no console do Miguel (FW 14.23, build 930.087.019)"),
    R("PPSA38500", "01.002.002", KBM_V31_CLASS_REFUSED, "recusado: so coleta"),
    R("PPSA38500", "01.003.000", KBM_V31_CLASS_REFUSED,
      "recusado: retail nao mapeado em 14.23 (XOM); so coleta"),
    R("PPSA38500", "01.003.001", KBM_V31_CLASS_COMPAT,
      "compatibilidade: so coleta; experimental so com gate estrito"),
    R("PPSA01547", "01.002.000", KBM_V31_CLASS_REFUSED, "recusado: so coleta"),
    R("PPSA01547", "01.002.001", KBM_V31_CLASS_REFUSED, "recusado: so coleta"),
    R("PPSA01547", "01.002.002", KBM_V31_CLASS_REFUSED, "recusado: so coleta"),
    R("PPSA01547", "01.003.000", KBM_V31_CLASS_REFUSED, "recusado: so coleta"),
    R("PPSA01547", "01.003.001", KBM_V31_CLASS_COMPAT,
      "compatibilidade: so coleta; experimental so com gate estrito"),
    R("PPSA29660", "01.002.000", KBM_V31_CLASS_UNKNOWN,
      "desconhecido: sem perfil publico; nunca escreve"),
    R("PPSA29660", "01.002.001", KBM_V31_CLASS_UNKNOWN,
      "desconhecido: sem perfil publico; nunca escreve"),
    R("PPSA29660", "01.002.002", KBM_V31_CLASS_UNKNOWN,
      "desconhecido: sem perfil publico; nunca escreve"),
    R("PPSA29660", "01.003.000", KBM_V31_CLASS_UNKNOWN,
      "desconhecido: sem perfil publico; nunca escreve"),
    R("PPSA29660", "01.003.001", KBM_V31_CLASS_UNKNOWN,
      "desconhecido: sem perfil publico; nunca escreve"),
};
#undef R

const KbmV31MatrixRow *kbm_v31_matrix(size_t *count) {
    if (count) *count = sizeof MATRIX / sizeof MATRIX[0];
    return MATRIX;
}

const char *kbm_v31_class_name(KbmV31Class cls) {
    switch (cls) {
    case KBM_V31_CLASS_KNOWN: return "known";
    case KBM_V31_CLASS_COMPAT: return "compat";
    case KBM_V31_CLASS_REFUSED: return "refused";
    default: return "unknown";
    }
}

/* Discrete 14.xx list: a firmware between listed values (14.30)
 * must refuse, not slip through a range check. */
static const uint32_t FW_LISTED[] = {
    0x1400u, 0x1410u, 0x1420u, 0x1422u, 0x1423u, 0x1440u, 0x1442u
};
#define FW_PROVEN 0x1423u /* Miguel's console: only proven firmware */

int kbm_v31_fw_listed(uint32_t firmware) {
    for (size_t i = 0; i < sizeof FW_LISTED / sizeof FW_LISTED[0]; i++)
        if (firmware == FW_LISTED[i]) return 1;
    return 0;
}

const char *kbm_v31_fw_stack(uint32_t firmware) {
    if (!firmware) return "not_collected";
    if (kbm_v31_fw_listed(firmware)) return "14xx_no_tf";
    if (firmware <= 0x1360u) return "classic_tf_le_13_60";
    return "unlisted";
}

KbmV31Classification kbm_v31_classify(const char *title_id,
                                      const char *game_version,
                                      uint32_t firmware) {
    KbmV31Classification r;
    memset(&r, 0, sizeof r);
    r.cls = KBM_V31_CLASS_UNKNOWN;
    r.collect_only = 1;
    r.reason = "unknown_title";
    r.reason_pt = "title desconhecido: so coleta, nunca escreve";
    if (!title_id || !title_id[0]) {
        r.reason = "title_not_collected";
        r.reason_pt = "title ainda nao coletado: so coleta";
        return r;
    }
    int family = 0;
    size_t n = 0;
    const KbmV31MatrixRow *rows = kbm_v31_matrix(&n);
    for (size_t i = 0; i < n; i++) {
        if (strcmp(title_id, rows[i].title_id)) continue;
        family = 1;
        if (!game_version || !game_version[0]) {
            r.reason = "version_not_collected";
            r.reason_pt = "versao do GTA ainda nao coletada: so coleta";
            return r;
        }
        if (strcmp(game_version, rows[i].game_version)) continue;
        r.row = &rows[i];
        r.cls = rows[i].base_class;
        if (r.cls == KBM_V31_CLASS_KNOWN) {
            /* Proven combo is exact: title+version+FW 14.23. */
            if (firmware == FW_PROVEN) {
                r.reason = "known_profile_exact";
                r.reason_pt = "combo provado no console do Miguel";
                r.collect_only = 0;
                r.write_may_be_gated = 1;
            } else if (!firmware) {
                r.cls = KBM_V31_CLASS_COMPAT;
                r.reason = "firmware_not_collected";
                r.reason_pt = "firmware nao coletado: so coleta";
            } else if (kbm_v31_fw_listed(firmware)) {
                r.cls = KBM_V31_CLASS_COMPAT;
                r.reason = "known_title_version_unproven_firmware";
                r.reason_pt = "title/versao provados, firmware nao: so coleta";
            } else {
                r.cls = KBM_V31_CLASS_REFUSED;
                r.reason = "firmware_unlisted";
                r.reason_pt = "firmware fora da lista discreta: recusado, so coleta";
            }
            return r;
        }
        if (r.cls == KBM_V31_CLASS_COMPAT) {
            if (firmware && !kbm_v31_fw_listed(firmware)) {
                r.cls = KBM_V31_CLASS_REFUSED;
                r.reason = "firmware_unlisted";
                r.reason_pt = "firmware fora da lista discreta: recusado, so coleta";
            } else {
                r.reason = "compat_profile_collect_only";
                r.reason_pt = "compatibilidade: so coleta de evidencia";
            }
            return r;
        }
        r.reason = r.cls == KBM_V31_CLASS_REFUSED ? "version_refused"
                                                  : "unknown_never_writes";
        r.reason_pt = rows[i].note_pt;
        return r;
    }
    if (family) {
        /* Named title, version with no matrix row (future update):
         * refused by default until a row is added with evidence. */
        r.cls = KBM_V31_CLASS_REFUSED;
        r.reason = (game_version && game_version[0])
                       ? "version_not_in_matrix" : "version_not_collected";
        r.reason_pt = "versao fora da matriz: recusada ate ter evidencia";
    }
    return r;
}

static const char *part_or_q(const char *s, int *complete) {
    if (!s || !s[0]) { *complete = 0; return "?"; }
    return s;
}

int kbm_v31_profile_key(char *buf, size_t n, uint32_t firmware,
                        const char *title_id, const char *game_version,
                        const char *install_kind, const char *model,
                        const char *kstuff, const char *elfldr,
                        int *complete) {
    if (!buf || n < 48) return -1;
    int done = firmware != 0;
    char fw[16];
    if (firmware)
        snprintf(fw, sizeof fw, "%u.%02u",
                 (unsigned)(((firmware >> 12) & 0xf) * 10 +
                            ((firmware >> 8) & 0xf)),
                 (unsigned)(((firmware >> 4) & 0xf) * 10 +
                            (firmware & 0xf)));
    else
        snprintf(fw, sizeof fw, "?");
    int len = snprintf(buf, n, "fw=%s|title=%s|ver=%s|install=%s|model=%s"
                                "|kstuff=%s|elfldr=%s",
                       fw, part_or_q(title_id, &done),
                       part_or_q(game_version, &done),
                       part_or_q(install_kind, &done),
                       part_or_q(model, &done),
                       part_or_q(kstuff, &done),
                       part_or_q(elfldr, &done));
    if (complete) *complete = done;
    return (len < 0 || (size_t)len >= n) ? -1 : len;
}

KbmV31Coverage kbm_v31_action_coverage(void) {
    KbmV31Coverage c;
    memset(&c, 0, sizeof c);
    size_t n = 0;
    const KbmV24Action *a = kbm_v24_actions(&n);
    c.total_actions = n;
    size_t per_ctx[KBM_V24_CTX_COUNT];
    memset(per_ctx, 0, sizeof per_ctx);
    for (size_t i = 0; i < n; i++)
        if (a[i].context >= 0 && a[i].context < KBM_V24_CTX_COUNT)
            per_ctx[a[i].context]++;
    for (int ctx = 0; ctx < KBM_V24_CTX_COUNT; ctx++) {
        if (!per_ctx[ctx]) continue;
        c.contexts_present++;
        if (per_ctx[ctx] < KBM_V31_THIN_CONTEXT_MIN) c.thin_contexts++;
    }
    /* Ambiguous prompt = same context+ps_prompt resolving to more
     * than one distinct pc_key (triangle E/F, square R/V). Counted
     * once per (context,prompt) group; resolver refuses these
     * without an action signal, by design. */
    for (size_t i = 0; i < n; i++) {
        int first_of_group = 1, ambiguous = 0;
        for (size_t j = 0; j < n; j++) {
            if (a[j].context != a[i].context ||
                strcmp(a[j].ps_prompt, a[i].ps_prompt))
                continue;
            if (j < i) first_of_group = 0;
            if (strcmp(a[j].pc_key, a[i].pc_key)) ambiguous = 1;
        }
        if (first_of_group && ambiguous) c.ambiguous_prompts++;
    }
    return c;
}

const char *kbm_v31_missing_contexts_pt(void) {
    return "contextos natacao/paraquedas adicionados na v31 (declarados, "
           "nao provados no console); ainda sem prova: empurrar/desvirar "
           "veiculo, minigames individuais, schemes Classic/Left-Handed";
}

KbmV31Decision kbm_v31_decide(const KbmV31Classification *cls,
                              int profile_key_complete,
                              const KbmV31GateInput *in) {
    KbmV31Decision d;
    memset(&d, 0, sizeof d);
    d.state = "collect";
    d.collect_only = 1;
    if (!in || !in->toggle_on) {
        d.state = "off";
        d.reason = "toggle_off_kill_switch";
        d.missing_pt = "ligar o toggle Icones reais (padrao seguro: OFF)";
        return d;
    }
    KbmV31Class c = cls ? cls->cls : KBM_V31_CLASS_UNKNOWN;
    if (c != KBM_V31_CLASS_KNOWN) {
        /* Compat experimental write path is dead by design. */
        d.reason = c == KBM_V31_CLASS_COMPAT ? "compat_collect_only"
                 : c == KBM_V31_CLASS_REFUSED ? "profile_refused_collect_only"
                                              : "unknown_never_writes";
        d.missing_pt = "so o combo provado pode escrever; este e so coleta";
        return d;
    }
    if (!profile_key_complete) {
        d.reason = "profile_key_incomplete";
        d.missing_pt = "identidade completa (instalacao/modelo/kstuff/elfldr coletados)";
        return d;
    }
    struct { int v; const char *reason, *missing; } ev[] = {
        { in->prompt_signal_ok, "no_prompt_signal",
          "sinal do prompt E x F legivel (coleta no console)" },
        { in->signature_unique, "signature_not_unique",
          "assinatura unica do prompt nesta versao" },
        { in->expected_bytes_ok, "expected_bytes_not_proven",
          "AOB unico com bytes esperados no site" },
        { in->writable_ok, "writable_not_proven",
          "memoria alvo gravavel provada (XO retail aborta)" },
        { in->backup_verified, "no_backup", "backup do save confirmado" },
        { in->kill_switch_ready, "no_kill_switch",
          "kill switch/rollback prontos" },
    };
    for (size_t i = 0; i < sizeof ev / sizeof ev[0]; i++)
        if (ev[i].v != 1) {
            d.reason = ev[i].reason;
            d.missing_pt = ev[i].missing;
            return d;
        }
    if (in->renderer_ready != 1) {
        d.state = "armed";
        d.reason = "gate_passed_renderer_pending";
        d.missing_pt = "renderer de icone dentro do jogo provado no console";
        return d;
    }
    d.state = "active";
    d.write_allowed = 1;
    d.collect_only = 0;
    d.reason = "triangle_f_active";
    d.missing_pt = "";
    return d;
}

int kbm_v31_is_family_title(const char *title_id) {
    return title_id && (!strcmp(title_id, "PPSA38500") ||
                        !strcmp(title_id, "PPSA01547") ||
                        !strcmp(title_id, "PPSA29660"));
}

int kbm_v31_select_candidate(const KbmV31Candidate *cands, size_t n,
                             int mode_collect) {
    int found = -1;
    if (!cands) return -1;
    for (size_t i = 0; i < n; i++) {
        if (cands[i].pid <= 0 || !cands[i].title_id) continue;
        if (!mode_collect) {
            if (!strcmp(cands[i].title_id, "PPSA38500"))
                return cands[i].pid; /* hook: proven title only */
            continue;
        }
        if (!kbm_v31_is_family_title(cands[i].title_id)) continue;
        if (found > 0) return -1; /* ambiguous family: refuse */
        found = cands[i].pid;
    }
    return found;
}

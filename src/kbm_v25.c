/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v25.h"
#include <string.h>

/* Profile table. ONLY the first row is proven (Miguel's console: PPSA38500
 * v01.002.001 on firmware 14.23; fw range is the stack range the prompt
 * gate already used, 14.00-14.42 — outside it the same title+version
 * drops to compatibility, it is not promised). The compat row catches
 * other GTA VI editions/versions for collection + strict experimental
 * gating; it is NOT a support promise. Adding a proven row requires
 * console evidence for that exact combo. */
static const KbmV25Profile PROFILES[] = {
    { "gta6-ppsa38500-01002001", "PPSA38500", "01.002.001",
      0x1400u, 0x1442u, KBM_V25_SUPPORT_KNOWN,
      "provado no console do Miguel (FW 14.23); faixa 14.00-14.42" },
    { "gta6-ppsa38500-01003001-compat", "PPSA38500", "01.003.001",
      0x1400u, 0x1442u, KBM_V25_SUPPORT_COMPAT,
      "compatibilidade: so coleta; experimental so com assinatura "
      "unica + bytes esperados + backup + kill switch + stack provado" },
    { "gta6-ppsa01547-01003001-compat", "PPSA01547", "01.003.001",
      0x1400u, 0x1442u, KBM_V25_SUPPORT_COMPAT,
      "compatibilidade: so coleta; experimental so com assinatura "
      "unica + bytes esperados + backup + kill switch + stack provado" },
};

const KbmV25Profile *kbm_v25_profiles(size_t *count) {
    if (count) *count = sizeof PROFILES / sizeof PROFILES[0];
    return PROFILES;
}

const char *kbm_v25_class_name(KbmV25Class cls) {
    switch (cls) {
    case KBM_V25_CLASS_KNOWN: return "known";
    case KBM_V25_CLASS_COMPAT: return "compat";
    case KBM_V25_CLASS_REFUSED: return "refused";
    default: return "unknown";
    }
}

static int fw_in_range(const KbmV25Profile *p, uint32_t fw) {
    if (!fw) return 0; /* not collected: never proves the known row */
    if (p->fw_min && fw < p->fw_min) return 0;
    if (p->fw_max && fw > p->fw_max) return 0;
    return 1;
}

KbmV25Classification kbm_v25_classify(const char *title_id,
                                      const char *game_version,
                                      uint32_t firmware) {
    KbmV25Classification r;
    r.cls = KBM_V25_CLASS_UNKNOWN;
    r.profile = NULL;
    r.reason = "unknown_title";
    if (!title_id || !title_id[0]) { r.reason = "title_not_collected"; return r; }
    size_t n = 0;
    const KbmV25Profile *rows = kbm_v25_profiles(&n);
    int family = 0;
    for (size_t i = 0; i < n; ++i) {
        const KbmV25Profile *p = &rows[i];
        if (strcmp(title_id, p->title_id)) continue;
        family = 1;
        if (!game_version || strcmp(game_version, p->game_version)) continue;
        if (!fw_in_range(p, firmware)) {
            r.cls = KBM_V25_CLASS_REFUSED;
            r.reason = firmware ? "firmware_outside_profile"
                                : "firmware_not_collected";
            return r;
        }
        r.profile = p;
        if (p->support == KBM_V25_SUPPORT_KNOWN) {
            r.cls = KBM_V25_CLASS_KNOWN; r.reason = "known_profile";
        } else {
            r.cls = KBM_V25_CLASS_COMPAT; r.reason = "compat_profile";
        }
        return r;
    }
    if (family) {
        /* Research5: only the named combos exist; every other version of
         * a named title is refused (collect evidence, never experimental). */
        r.cls = KBM_V25_CLASS_REFUSED;
        r.reason = (game_version && game_version[0])
                       ? "version_refused" : "version_not_collected";
        return r;
    }
    return r; /* unlisted title: UNKNOWN, never writes */
}

const char *kbm_v25_state_name(KbmV25State state) {
    switch (state) {
    case KBM_V25_STATE_OFF: return "off";
    case KBM_V25_STATE_COLLECT: return "collect";
    case KBM_V25_STATE_COMPAT_COLLECT: return "compat_collect";
    case KBM_V25_STATE_EXPERIMENTAL_BLOCKED: return "experimental_blocked";
    case KBM_V25_STATE_TRIANGLE_F_ARMED: return "triangle_f_armed";
    case KBM_V25_STATE_TRIANGLE_F_ACTIVE: return "triangle_f_active";
    default: return "off";
    }
}

KbmV25Decision kbm_v25_kill(void) {
    KbmV25Decision d;
    memset(&d, 0, sizeof d);
    d.state = KBM_V25_STATE_OFF;
    d.collect_only = 1; /* read-only evidence collection may continue */
    d.reason = "toggle_off_kill_switch";
    d.missing_pt = "ligar o toggle Icones reais (padrao seguro: OFF)";
    return d;
}

KbmV25Decision kbm_v25_decide(const KbmV25Classification *cls,
                              const KbmV25GateInput *in) {
    /* Kill switch first: OFF wins over every other input, immediately. */
    if (!in || !in->toggle_on) return kbm_v25_kill();
    KbmV25Decision d;
    memset(&d, 0, sizeof d);
    d.collect_only = 1;
    d.triangle_f = 1; /* first prompt, always; others only after proof */
    KbmV25Class c = cls ? cls->cls : KBM_V25_CLASS_UNKNOWN;

    if (c == KBM_V25_CLASS_REFUSED) {
        d.state = KBM_V25_STATE_COMPAT_COLLECT;
        d.reason = "profile_refused";
        d.missing_pt = "combinacao title/versao/firmware recusada: so coleta";
        return d;
    }
    if (c == KBM_V25_CLASS_UNKNOWN) {
        d.state = KBM_V25_STATE_COMPAT_COLLECT;
        d.reason = "unknown_never_writes";
        d.missing_pt = "title/versao desconhecidos: so coleta, nunca escreve";
        return d;
    }
    if (c == KBM_V25_CLASS_COMPAT) {
        d.experimental = 1;
        if (!in->experimental_ack) {
            d.state = KBM_V25_STATE_COMPAT_COLLECT;
            d.reason = "compat_collect_only";
            d.missing_pt = "modo compatibilidade: coleta de assinatura/evidencia; "
                           "experimental exige aceite explicito";
            return d;
        }
        /* Strict experimental gate: unique signature + backup + kill. */
        d.state = KBM_V25_STATE_EXPERIMENTAL_BLOCKED;
        if (in->signature_unique != 1) {
            d.reason = "experimental_no_unique_signature";
            d.missing_pt = "assinatura unica detectada nesta versao";
            return d;
        }
        if (in->backup_verified != 1) {
            d.reason = "experimental_no_backup";
            d.missing_pt = "backup do save confirmado";
            return d;
        }
        if (in->kill_switch_ready != 1) {
            d.reason = "experimental_no_kill_switch";
            d.missing_pt = "kill switch/rollback prontos";
            return d;
        }
        if (in->prompt_signal_ok != 1) {
            d.reason = "experimental_no_prompt_signal";
            d.missing_pt = "sinal do prompt E x F legivel";
            return d;
        }
    } else { /* KNOWN profile */
        d.state = KBM_V25_STATE_COLLECT;
        if (in->prompt_signal_ok != 1) {
            d.reason = "no_prompt_signal";
            d.missing_pt = "sinal do prompt E x F legivel (coleta no console)";
            return d;
        }
        if (in->signature_unique != 1) {
            d.reason = "signature_not_unique";
            d.missing_pt = "assinatura unica do prompt nesta versao";
            return d;
        }
        if (in->backup_verified != 1) {
            d.reason = "no_backup";
            d.missing_pt = "backup do save confirmado";
            return d;
        }
        if (in->kill_switch_ready != 1) {
            d.reason = "no_kill_switch";
            d.missing_pt = "kill switch/rollback prontos";
            return d;
        }
    }
    /* Research5 hard requirements for ANY activation path. */
    if (in->expected_bytes_ok != 1) {
        d.reason = "expected_bytes_not_proven";
        d.missing_pt = "AOB unico com bytes esperados no site";
        return d;
    }
    if (in->stack_ok != 1) {
        d.reason = "stack_not_proven";
        d.missing_pt = "kstuff+elfldr provados neste firmware (versao+hash)";
        return d;
    }
    if (in->writable_ok != 1) {
        d.reason = "writable_not_proven";
        d.missing_pt = "memoria alvo gravavel provada (XO retail aborta; sem ptrace)";
        return d;
    }
    /* Gate passed for triangle->F. Without a proven in-game renderer the
     * state is ARMED, not ACTIVE, and nothing is written — saying
     * otherwise would repeat the v23 mistake. */
    if (in->renderer_ready != 1) {
        d.state = KBM_V25_STATE_TRIANGLE_F_ARMED;
        d.reason = "gate_passed_renderer_pending";
        d.missing_pt = "renderer de icone dentro do jogo provado no console";
        return d;
    }
    d.state = KBM_V25_STATE_TRIANGLE_F_ACTIVE;
    d.write_allowed = 1;
    d.collect_only = 0;
    d.reason = d.experimental ? "experimental_triangle_f_active"
                              : "triangle_f_active";
    d.missing_pt = "";
    return d;
}

void kbm_v25_killswitch_init(KbmV25KillSwitch *k) {
    if (!k) return;
    k->level = KBM_V25_KILL_DRAIN;
    k->journal[0] = k->journal[1] = k->journal[2] = -1;
    k->reason = "drain_pending";
}
KbmV25KillLevel kbm_v25_killswitch_step(KbmV25KillSwitch *k, int ok) {
    if (!k) return KBM_V25_KILL_FAILED;
    if (k->level > KBM_V25_KILL_VERIFY) return k->level;
    k->journal[k->level] = ok ? 1 : 0;
    if (!ok) {
        k->reason = k->level == KBM_V25_KILL_DRAIN ? "drain_failed" :
                    k->level == KBM_V25_KILL_RESTORE ? "restore_failed"
                                                     : "verify_failed";
        k->level = KBM_V25_KILL_FAILED;
        return k->level;
    }
    k->level = (KbmV25KillLevel)(k->level + 1);
    k->reason = k->level == KBM_V25_KILL_DONE ? "rollback_verified"
                                              : "in_progress";
    return k->level;
}
const char *kbm_v25_kill_level_name(KbmV25KillLevel level) {
    switch (level) {
    case KBM_V25_KILL_DRAIN: return "drain";
    case KBM_V25_KILL_RESTORE: return "restore";
    case KBM_V25_KILL_VERIFY: return "verify";
    case KBM_V25_KILL_DONE: return "done";
    default: return "failed";
    }
}
#include <stdio.h>
int kbm_v25_profile_key(char *buf, size_t n, uint32_t firmware,
                        const char *title_id, const char *game_version,
                        const char *kstuff, const char *elfldr) {
    if (!buf || n < 32) return -1;
    char fw[16];
    if (firmware)
        snprintf(fw, sizeof fw, "%u.%02u",
                 (unsigned)(((firmware >> 12) & 0xf) * 10 + ((firmware >> 8) & 0xf)),
                 (unsigned)(((firmware >> 4) & 0xf) * 10 + (firmware & 0xf)));
    else
        snprintf(fw, sizeof fw, "?");
    int len = snprintf(buf, n, "fw=%s|title=%s|version=%s|kstuff=%s|elfldr=%s",
                       fw,
                       title_id && title_id[0] ? title_id : "?",
                       game_version && game_version[0] ? game_version : "?",
                       kstuff && kstuff[0] ? kstuff : "?",
                       elfldr && elfldr[0] ? elfldr : "?");
    return (len < 0 || (size_t)len >= n) ? -1 : len;
}

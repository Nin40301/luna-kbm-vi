/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v65 — see kbm_v65.h. Pure decision module. */
#include "kbm_v65.h"
#include <string.h>
#include <stdio.h>

static void set_str(char *dst, size_t cap, const char *src) {
    if (!dst || !cap) return;
    snprintf(dst, cap, "%s", src ? src : "");
}

static uint64_t fnv_mix(uint64_t h, const void *data, size_t len) {
    const unsigned char *p = (const unsigned char *)data;
    for (size_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

static uint64_t fnv_u64(uint64_t h, uint64_t v) {
    unsigned char b[8];
    for (int i = 0; i < 8; i++) b[i] = (unsigned char)(v >> (8 * i));
    return fnv_mix(h, b, sizeof b);
}

static uint64_t fnv_u32(uint64_t h, uint32_t v) {
    unsigned char b[4];
    for (int i = 0; i < 4; i++) b[i] = (unsigned char)(v >> (8 * i));
    return fnv_mix(h, b, sizeof b);
}

/* Code binding one action to the exact displayed state. Any
 * field moving (new baseline, different change, different
 * current combo, different refused record) changes the code,
 * so a stale confirmation cannot apply to a new situation. */
static void issue_code(const KbmV65Input *in, int action,
                       char *out, size_t cap) {
    uint64_t h = 1469598103934665603ull;
    h = fnv_mix(h, "luna-v65-ack", 12);
    h = fnv_u32(h, (uint32_t)action);
    h = fnv_u32(h, (uint32_t)in->load_status);
    h = fnv_u32(h, in->baseline_seq);
    h = fnv_u64(h, in->baseline_checksum);
    h = fnv_u64(h, in->record_fingerprint);
    h = fnv_u32(h, in->changed_mask);
    h = fnv_u64(h, in->current_digest);
    uint32_t v = (uint32_t)(h ^ (h >> 32));
    snprintf(out, cap, "%04X-%04X", (v >> 16) & 0xffffu, v & 0xffffu);
}

static int code_equal(const char *a, const char *b) {
    if (!a || !b) return 0;
    for (;; a++, b++) {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 'a' + 'A');
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 'a' + 'A');
        if (ca != cb) return 0;
        if (!ca) return 1;
    }
}

static int record_refused(int load_status) {
    return load_status == KBM_V64_LOAD_CORRUPT ||
           load_status == KBM_V64_LOAD_TOO_BIG ||
           load_status == KBM_V64_LOAD_IO_ERROR;
}

void kbm_v65_evaluate(const KbmV65Input *in, KbmV65Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!in) {
        set_str(out->verdict, sizeof out->verdict, "not_collected");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "entrar no GTA para a LUNA coletar o combo atual");
        return;
    }
    out->collected = in->collected ? 1 : 0;
    out->quarantine_ready = record_refused(in->load_status) ? 1 : 0;
    out->ack_ready = (in->collected && in->baseline_present &&
                      in->changed_mask &&
                      in->current_core_complete &&
                      !out->quarantine_ready) ? 1 : 0;

    if (in->pending_action == KBM_V65_ACTION_ACK_CHANGE) {
        char want[16];
        issue_code(in, KBM_V65_ACTION_ACK_CHANGE, want, sizeof want);
        if (!in->changed_mask || !in->baseline_present) {
            set_str(out->verdict, sizeof out->verdict,
                    "ack_refused_no_change");
            set_str(out->next_action_pt, sizeof out->next_action_pt,
                    "não há mudança conhecida para reconhecer; "
                    "a referência não foi tocada");
            return;
        }
        if (!in->current_core_complete) {
            set_str(out->verdict, sizeof out->verdict,
                    "ack_refused_incomplete_core");
            set_str(out->next_action_pt, sizeof out->next_action_pt,
                    "aguardar firmware, title e versão do GTA "
                    "coletados antes de adotar o combo novo");
            return;
        }
        if (!code_equal(in->pending_code, want)) {
            set_str(out->verdict, sizeof out->verdict,
                    "ack_refused_stale_code");
            set_str(out->next_action_pt, sizeof out->next_action_pt,
                    "o combo mudou depois da confirmação; ler a "
                    "mudança atual e confirmar de novo com o "
                    "código novo");
            return;
        }
        out->ack_may_apply = 1;
        set_str(out->verdict, sizeof out->verdict, "ack_applied");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "combo novo adotado como referência; as provas "
                "recomeçam do zero para ele");
        return;
    }

    if (in->pending_action == KBM_V65_ACTION_QUARANTINE) {
        char want[16];
        issue_code(in, KBM_V65_ACTION_QUARANTINE, want, sizeof want);
        if (!out->quarantine_ready) {
            set_str(out->verdict, sizeof out->verdict,
                    "quarantine_refused_not_corrupt");
            set_str(out->next_action_pt, sizeof out->next_action_pt,
                    "a referência salva não está corrompida; "
                    "nada foi movido");
            return;
        }
        if (!code_equal(in->pending_code, want)) {
            set_str(out->verdict, sizeof out->verdict,
                    "quarantine_refused_stale_code");
            set_str(out->next_action_pt, sizeof out->next_action_pt,
                    "o registro mudou depois da confirmação; "
                    "ler o estado atual e confirmar de novo com "
                    "o código novo");
            return;
        }
        out->quarantine_may_apply = 1;
        set_str(out->verdict, sizeof out->verdict,
                "quarantine_applied");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "registro corrompido guardado de lado (não "
                "apagado); o combo atual vira a nova referência");
        return;
    }

    if (out->quarantine_ready) {
        issue_code(in, KBM_V65_ACTION_QUARANTINE,
                   out->code, sizeof out->code);
        set_str(out->verdict, sizeof out->verdict,
                "quarantine_ready");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "referência salva corrompida/ilegível: confirmar "
                "na tela para guardá-la de lado (sem apagar) e "
                "começar uma referência nova");
        return;
    }
    if (out->ack_ready) {
        issue_code(in, KBM_V65_ACTION_ACK_CHANGE,
                   out->code, sizeof out->code);
        set_str(out->verdict, sizeof out->verdict, "ack_ready");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "combo mudou desde a referência salva: confirmar "
                "na tela se a mudança é sua (GTA/firmware/"
                "instalação novos) para adotar o combo novo; "
                "sem confirmar, a LUNA só coleta");
        return;
    }
    if (!in->collected) {
        set_str(out->verdict, sizeof out->verdict, "not_collected");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "entrar no GTA para a LUNA coletar o combo atual");
        return;
    }
    set_str(out->verdict, sizeof out->verdict, "ack_not_needed");
    set_str(out->next_action_pt, sizeof out->next_action_pt,
            in->changed_mask && !in->current_core_complete
                ? "mudança conhecida, mas aguardando firmware, "
                  "title e versão do GTA para poder reconhecer"
                : "nada a reconhecer; mesmo combo da referência");
}

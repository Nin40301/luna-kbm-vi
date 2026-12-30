/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v64 — persistent combo baseline. See kbm_v64.h. */
#include "kbm_v64.h"
#include <stdio.h>
#include <string.h>

static void set_str(char *dst, size_t cap, const char *src) {
    snprintf(dst, cap, "%s", src ? src : "");
}

static int is_digit(char c) { return c >= '0' && c <= '9'; }
static int is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
static int is_alnum(char c) { return is_alpha(c) || is_digit(c); }

static int valid_firmware(uint32_t fw) {
    if (!fw || fw > 0xffffu) return 0;
    for (int i = 0; i < 4; i++)
        if (((fw >> (i * 4)) & 0xfu) > 9u) return 0;
    return (fw >> 8) != 0;
}

static int valid_title(const char *s) {
    size_t n = strlen(s);
    if (n < 4 || n >= 16) return 0;
    for (size_t i = 0; i < n; i++)
        if (!is_alnum(s[i])) return 0;
    return 1;
}

static int valid_game_version(const char *s) {
    size_t n = strlen(s);
    int digits = 0;
    if (!n || n >= 16 || s[0] == '.' || s[n - 1] == '.') return 0;
    for (size_t i = 0; i < n; i++) {
        if (is_digit(s[i])) { digits++; continue; }
        if (s[i] == '.' && i && s[i - 1] != '.') continue;
        return 0;
    }
    return digits > 0;
}

/* Optional proven-part field: empty = unknown, else a bounded
 * token with no spaces, controls, '=' or newline, so the text
 * record stays unambiguous. */
static int valid_token(const char *s, size_t cap) {
    size_t n = strlen(s);
    if (n >= cap) return 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (!is_alnum(c) && c != '.' && c != '_' && c != '@' &&
            c != '#' && c != '+' && c != '-')
            return 0;
    }
    return 1;
}

int kbm_v64_core_complete(const KbmV63Snapshot *s) {
    return s && s->collected && valid_firmware(s->firmware) &&
           valid_title(s->title_id) &&
           valid_game_version(s->game_version);
}

static int snapshot_valid(const KbmV63Snapshot *s) {
    return kbm_v64_core_complete(s) &&
           valid_token(s->install, sizeof s->install) &&
           valid_token(s->model, sizeof s->model) &&
           valid_token(s->kstuff, sizeof s->kstuff) &&
           valid_token(s->elfldr, sizeof s->elfldr);
}

static uint64_t fnv_bytes(const char *p, size_t n) {
    uint64_t h = 1469598103934665603ULL;
    const char *domain = "luna-v64-baseline";
    while (*domain) {
        h ^= (uint64_t)(unsigned char)*domain++;
        h *= 1099511628211ULL;
    }
    for (size_t i = 0; i < n; i++) {
        h ^= (uint64_t)(unsigned char)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static int build_payload(const KbmV63Snapshot *s, uint32_t seq,
                         char *out, size_t cap) {
    if (!snapshot_valid(s) || !seq || !out || !cap) return -1;
    int n = snprintf(out, cap,
        "LUNA-COMBO-BASELINE %d\n"
        "seq=%u\n"
        "firmware=%04x\n"
        "title=%s\n"
        "game_version=%s\n"
        "install=%s\n"
        "model=%s\n"
        "kstuff=%s\n"
        "elfldr=%s\n"
        "context_hash=%016llx\n",
        KBM_V64_FORMAT_VERSION, seq, s->firmware, s->title_id,
        s->game_version, s->install, s->model, s->kstuff,
        s->elfldr, (unsigned long long)s->context_hash);
    if (n < 0 || (size_t)n >= cap) return -1;
    return n;
}

int kbm_v64_encode(const KbmV63Snapshot *s, uint32_t seq,
                   char *out, size_t cap) {
    char payload[KBM_V64_RECORD_MAX];
    int pn = build_payload(s, seq, payload, sizeof payload);
    if (pn < 0 || !out || !cap) return -1;
    uint64_t sum = fnv_bytes(payload, (size_t)pn);
    int n = snprintf(out, cap, "%schecksum=%016llx\n", payload,
                     (unsigned long long)sum);
    if (n < 0 || (size_t)n >= cap) return -1;
    return n;
}

/* Read one exact "key=value\n" line at *pos. Value copied
 * bounded; returns 0 ok, -1 refused. */
static int take_line(const char *text, size_t len, size_t *pos,
                     const char *key, char *value, size_t cap) {
    size_t klen = strlen(key);
    if (*pos + klen + 1 > len) return -1;
    if (memcmp(text + *pos, key, klen) || text[*pos + klen] != '=')
        return -1;
    size_t start = *pos + klen + 1, end = start;
    while (end < len && text[end] != '\n') {
        unsigned char c = (unsigned char)text[end];
        if (c < 0x20 || c == 0x7f) return -1;
        end++;
    }
    if (end >= len) return -1; /* every line ends with \n */
    if (end - start >= cap) return -1;
    memcpy(value, text + start, end - start);
    value[end - start] = '\0';
    *pos = end + 1;
    return 0;
}

static int parse_u32(const char *s, int base, uint32_t *out) {
    if (!s[0]) return -1;
    uint64_t v = 0;
    for (size_t i = 0; s[i]; i++) {
        unsigned d;
        if (is_digit(s[i])) d = (unsigned)(s[i] - '0');
        else if (base == 16 && s[i] >= 'a' && s[i] <= 'f')
            d = (unsigned)(s[i] - 'a' + 10);
        else return -1;
        v = v * (unsigned)base + d;
        if (v > 0xffffffffULL) return -1;
    }
    *out = (uint32_t)v;
    return 0;
}

static int parse_hex64(const char *s, uint64_t *out) {
    if (strlen(s) != 16) return -1;
    uint64_t v = 0;
    for (int i = 0; i < 16; i++) {
        unsigned d;
        if (is_digit(s[i])) d = (unsigned)(s[i] - '0');
        else if (s[i] >= 'a' && s[i] <= 'f')
            d = (unsigned)(s[i] - 'a' + 10);
        else return -1;
        v = (v << 4) | d;
    }
    *out = v;
    return 0;
}

static int refuse(char *reason, size_t cap, const char *why) {
    if (reason && cap) set_str(reason, cap, why);
    return -1;
}

int kbm_v64_decode(const char *text, size_t len,
                   KbmV64Record *out, char *reason, size_t reason_cap) {
    if (reason && reason_cap) reason[0] = '\0';
    if (!text || !out || !len || len >= KBM_V64_RECORD_MAX)
        return refuse(reason, reason_cap, "record_size");
    memset(out, 0, sizeof *out);
    static const char header[] = "LUNA-COMBO-BASELINE 1\n";
    if (len <= sizeof header - 1 ||
        memcmp(text, header, sizeof header - 1))
        return refuse(reason, reason_cap, "bad_header");
    size_t pos = sizeof header - 1;
    char v[64];
    uint32_t seq = 0, fw = 0;
    KbmV63Snapshot *s = &out->snapshot;
    s->collected = 1;
    if (take_line(text, len, &pos, "seq", v, sizeof v) ||
        parse_u32(v, 10, &seq) || !seq)
        return refuse(reason, reason_cap, "bad_seq");
    if (take_line(text, len, &pos, "firmware", v, sizeof v) ||
        strlen(v) != 4 || parse_u32(v, 16, &fw) ||
        !valid_firmware(fw))
        return refuse(reason, reason_cap, "bad_firmware");
    s->firmware = fw;
    if (take_line(text, len, &pos, "title",
                  s->title_id, sizeof s->title_id) ||
        !valid_title(s->title_id))
        return refuse(reason, reason_cap, "bad_title");
    if (take_line(text, len, &pos, "game_version",
                  s->game_version, sizeof s->game_version) ||
        !valid_game_version(s->game_version))
        return refuse(reason, reason_cap, "bad_game_version");
    if (take_line(text, len, &pos, "install",
                  s->install, sizeof s->install) ||
        !valid_token(s->install, sizeof s->install))
        return refuse(reason, reason_cap, "bad_install");
    if (take_line(text, len, &pos, "model",
                  s->model, sizeof s->model) ||
        !valid_token(s->model, sizeof s->model))
        return refuse(reason, reason_cap, "bad_model");
    if (take_line(text, len, &pos, "kstuff",
                  s->kstuff, sizeof s->kstuff) ||
        !valid_token(s->kstuff, sizeof s->kstuff))
        return refuse(reason, reason_cap, "bad_kstuff");
    if (take_line(text, len, &pos, "elfldr",
                  s->elfldr, sizeof s->elfldr) ||
        !valid_token(s->elfldr, sizeof s->elfldr))
        return refuse(reason, reason_cap, "bad_elfldr");
    uint64_t ctx = 0;
    if (take_line(text, len, &pos, "context_hash", v, sizeof v) ||
        parse_hex64(v, &ctx))
        return refuse(reason, reason_cap, "bad_context_hash");
    s->context_hash = ctx;
    size_t payload_len = pos;
    uint64_t sum = 0;
    if (take_line(text, len, &pos, "checksum", v, sizeof v) ||
        parse_hex64(v, &sum))
        return refuse(reason, reason_cap, "bad_checksum");
    if (pos != len)
        return refuse(reason, reason_cap, "trailing_junk");
    if (sum != fnv_bytes(text, payload_len))
        return refuse(reason, reason_cap, "checksum_mismatch");
    /* Canonical form: re-encoding must reproduce the record
     * byte for byte (kills alternate spellings of numbers). */
    char again[KBM_V64_RECORD_MAX];
    int n = kbm_v64_encode(s, seq, again, sizeof again);
    if (n < 0 || (size_t)n != len || memcmp(again, text, len))
        return refuse(reason, reason_cap, "non_canonical");
    out->seq = seq;
    out->checksum = sum;
    return 0;
}

const char *kbm_v64_load_status_name(int status) {
    switch (status) {
    case KBM_V64_LOAD_NO_PROVIDER: return "no_provider";
    case KBM_V64_LOAD_NOT_FOUND: return "not_found";
    case KBM_V64_LOAD_LOADED: return "loaded";
    case KBM_V64_LOAD_CORRUPT: return "corrupt";
    case KBM_V64_LOAD_IO_ERROR: return "io_error";
    case KBM_V64_LOAD_TOO_BIG: return "too_big";
    default: return "not_tried";
    }
}

static uint64_t baseline_checksum(const KbmV63Snapshot *s,
                                  uint32_t seq) {
    char payload[KBM_V64_RECORD_MAX];
    int n = build_payload(s, seq ? seq : 1, payload, sizeof payload);
    return n < 0 ? 0 : fnv_bytes(payload, (size_t)n);
}

void kbm_v64_evaluate(const KbmV64Input *in, KbmV64Diag *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    KbmV63Input gin;
    memset(&gin, 0, sizeof gin);
    if (in) {
        gin.baseline = in->baseline;
        gin.current = in->current;
        gin.ack_change = in->ack_change;
    }
    if (!in || !in->baseline_present)
        memset(&gin.baseline, 0, sizeof gin.baseline);
    kbm_v63_evaluate(&gin, &out->guard);
    if (!in) {
        set_str(out->verdict, sizeof out->verdict, "not_collected");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "entrar no GTA para a LUNA coletar o combo atual");
        return;
    }
    out->collected = in->current.collected ? 1 : 0;
    out->baseline_present = in->baseline_present ? 1 : 0;
    out->baseline_from_disk = in->baseline_from_disk ? 1 : 0;
    out->baseline_seq = in->baseline_seq;
    out->persisted = in->baseline_from_disk ||
                     in->baseline_persisted;
    if (in->baseline_present)
        out->baseline_checksum =
            baseline_checksum(&in->baseline, in->baseline_seq);
    int store_available =
        in->load_status == KBM_V64_LOAD_NOT_FOUND ||
        in->load_status == KBM_V64_LOAD_LOADED ||
        in->baseline_from_disk;

    /* A present-but-refused record blocks everything: never
     * overwritten, never read as "no baseline". */
    if (in->load_status == KBM_V64_LOAD_CORRUPT ||
        in->load_status == KBM_V64_LOAD_TOO_BIG) {
        set_str(out->verdict, sizeof out->verdict,
                "baseline_corrupt_collect_only");
        out->guard.proof_carryover_allowed = 0;
        out->guard.collect_only = 1;
        out->guard.should_adopt_baseline = 0;
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "referência salva está corrompida e não foi "
                "apagada: mandar foto desta linha; a LUNA só "
                "coleta até um humano decidir");
        return;
    }
    if (in->load_status == KBM_V64_LOAD_IO_ERROR) {
        set_str(out->verdict, sizeof out->verdict,
                "baseline_unreadable_collect_only");
        out->guard.proof_carryover_allowed = 0;
        out->guard.collect_only = 1;
        out->guard.should_adopt_baseline = 0;
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "referência salva não pôde ser lida e não foi "
                "apagada: mandar foto desta linha; a LUNA só "
                "coleta até um humano decidir");
        return;
    }

    if (!in->current.collected) {
        set_str(out->verdict, sizeof out->verdict, "not_collected");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                in->baseline_present
                    ? "entrar no GTA; a referência salva será "
                      "comparada com o combo atual"
                    : "entrar no GTA para a LUNA coletar e "
                      "salvar a referência do combo");
        return;
    }

    if (!in->baseline_present) {
        if (!kbm_v64_core_complete(&in->current)) {
            set_str(out->verdict, sizeof out->verdict,
                    "baseline_waiting_core");
            out->guard.should_adopt_baseline = 0;
            out->guard.proof_carryover_allowed = 0;
            out->guard.collect_only = 1;
            set_str(out->next_action_pt,
                    sizeof out->next_action_pt,
                    "aguardar firmware, title e versão do GTA "
                    "coletados; referência incompleta não é "
                    "salva");
            return;
        }
        out->should_adopt_baseline = 1;
        out->baseline_present = 1;
        out->baseline_seq = 1;
        out->baseline_checksum =
            baseline_checksum(&in->current, 1);
        out->guard.should_adopt_baseline = 1;
        if (store_available) {
            set_str(out->verdict, sizeof out->verdict,
                    "baseline_adopted_persist");
            out->should_save_baseline = 1;
            set_str(out->next_action_pt,
                    sizeof out->next_action_pt,
                    "referência do combo salva; no próximo boot "
                    "ela é comparada antes de qualquer troca");
        } else {
            set_str(out->verdict, sizeof out->verdict,
                    "baseline_adopted_memory_only");
            set_str(out->next_action_pt,
                    sizeof out->next_action_pt,
                    "sem armazenamento neste ambiente: "
                    "referência vale só neste boot");
        }
        return;
    }

    /* Baseline present (loaded or adopted earlier this boot). */
    if (out->guard.should_adopt_baseline) {
        /* Explicit ack only (runtime passes ack=0). */
        out->should_adopt_baseline = 1;
        out->baseline_seq = in->baseline_seq + 1;
        out->baseline_from_disk = 0;
        out->persisted = 0;
        out->baseline_checksum = baseline_checksum(
            &in->current, out->baseline_seq);
        set_str(out->verdict, sizeof out->verdict,
                "combo_change_acknowledged");
        if (store_available) out->should_save_baseline = 1;
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "combo novo adotado e salvo como referência; "
                "as provas recomeçam do zero para ele");
        return;
    }
    if (!strcmp(out->guard.verdict, "combo_same")) {
        set_str(out->verdict, sizeof out->verdict,
                in->baseline_from_disk ? "baseline_loaded_same"
                                       : "combo_same");
        if (in->save_failed && store_available &&
            !out->persisted) {
            out->should_save_baseline = 1;
            set_str(out->next_action_pt,
                    sizeof out->next_action_pt,
                    "mesmo combo; salvando a referência de novo "
                    "após falha anterior");
        } else {
            set_str(out->next_action_pt,
                    sizeof out->next_action_pt,
                    "nada a fazer; mesmo combo da referência "
                    "salva");
        }
        return;
    }
    if (!out->guard.changed_mask &&
        (out->guard.unknown_mask & KBM_V63_BITS_CORE)) {
        set_str(out->verdict, sizeof out->verdict,
                "baseline_waiting_current_core");
        set_str(out->next_action_pt, sizeof out->next_action_pt,
                "aguardar a identidade atual terminar; sem ela "
                "a referência salva não é reaproveitada nem "
                "trocada");
        return;
    }
    set_str(out->verdict, sizeof out->verdict,
            in->baseline_from_disk ? "baseline_loaded_changed"
                                   : "combo_changed_collect_only");
    set_str(out->next_action_pt, sizeof out->next_action_pt,
            "combo mudou desde a referência salva: ela não foi "
            "trocada; a LUNA só coleta até provar o combo novo");
}

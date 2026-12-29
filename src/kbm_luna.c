/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_luna.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static long long div_round_ll(long long a, long long b) {
    if (b <= 0) return 0;
    if (a >= 0) return (a + b / 2) / b;
    return -((-a + b / 2) / b);
}

int kbm_luna_calibrate(const KbmLunaCalibrationInput *in, KbmLunaCalibration *out) {
    if (!in || !out) return -1;
    memset(out, 0, sizeof(*out));
    snprintf(out->code, sizeof(out->code), "INVALID_INPUT");
    if (in->current_sens < 1 || in->current_sens > 50 ||
        in->measured_cm_x100 < 100 || in->measured_cm_x100 > 20000 ||
        in->measured_deg < 15 || in->measured_deg > 1440 ||
        in->desired_cm360_x100 < 500 || in->desired_cm360_x100 > 20000 ||
        (in->dpi != 0 && (in->dpi < 100 || in->dpi > 32000)))
        return -1;

    /* current cm/360 = measured_cm * 360 / measured_deg.
     * scale = current_cm360 / desired_cm360. */
    long long current_cm360 = div_round_ll((long long)in->measured_cm_x100 * 360, in->measured_deg);
    long long scale_milli = div_round_ll(current_cm360 * 1000, in->desired_cm360_x100);
    long long rec = div_round_ll((long long)in->current_sens * scale_milli, 1000);
    int clamped_rec = clampi((int)rec, 1, 50);

    out->valid = 1;
    out->clamped = clamped_rec != rec;
    out->current_cm360_x100 = (int)current_cm360;
    out->recommended_sens = clamped_rec;
    out->scale_milli = (int)scale_milli;
    out->recommended_ads_pct = clampi(in->ads_pct ? in->ads_pct : 75, 25, 400);
    out->recommended_yratio = clampi(in->yratio ? in->yratio : 95, 25, 400);
    if (in->dpi > 0) {
        /* counts/360 = DPI * inches per 360; cm -> inch = /2.54. */
        out->counts_per_360 = (int)div_round_ll((long long)in->dpi * in->desired_cm360_x100,
                                                254);
        out->edpi = in->dpi * clamped_rec / 10;
    }
    snprintf(out->code, sizeof(out->code), "%s",
             out->clamped ? "CLAMPED_TO_PROFILE_RANGE" : "OK");
    return 0;
}

void kbm_luna_health_init(KbmLunaHealth *h) {
    if (h) memset(h, 0, sizeof(*h));
}

void kbm_luna_health_report(KbmLunaHealth *h, uint64_t now_ns) {
    if (!h || !now_ns) return;
    if (h->last_ns && now_ns > h->last_ns) {
        uint64_t gap_ms = (now_ns - h->last_ns) / 1000000ull;
        if (gap_ms > 10000) gap_ms = 10000;
        h->ring_ms[h->ring_head] = (uint32_t)gap_ms;
        h->ring_head = (h->ring_head + 1) % KBM_LUNA_HEALTH_RING;
        if (h->ring_n < KBM_LUNA_HEALTH_RING) ++h->ring_n;
        h->total_gap_ms += gap_ms;
        if (gap_ms > h->max_gap_ms) h->max_gap_ms = (uint32_t)gap_ms;
        if (gap_ms > 50) ++h->gaps_over_50ms;
    }
    h->last_ns = now_ns;
    ++h->reports;
}

void kbm_luna_health_snapshot(const KbmLunaHealth *h, uint64_t now_ns,
                              KbmLunaHealthSnapshot *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->age_ms = -1;
    snprintf(out->status, sizeof(out->status), "unknown");
    if (!h) return;
    out->max_gap_ms = h->max_gap_ms;
    out->gaps_over_50ms = h->gaps_over_50ms;
    if (h->last_ns && now_ns >= h->last_ns)
        out->age_ms = (long long)((now_ns - h->last_ns) / 1000000ull);
    if (!h->ring_n) {
        if (out->age_ms > 2000) snprintf(out->status, sizeof(out->status), "silent");
        return;
    }
    uint64_t sum = 0;
    for (unsigned i = 0; i < h->ring_n; ++i) sum += h->ring_ms[i];
    long long avg_x10 = div_round_ll((long long)sum * 10, h->ring_n);
    uint64_t dev = 0;
    for (unsigned i = 0; i < h->ring_n; ++i) {
        long long d = (long long)h->ring_ms[i] * 10 - avg_x10;
        dev += (uint64_t)(d < 0 ? -d : d);
    }
    out->avg_gap_ms_x10 = (int)avg_x10;
    out->jitter_ms_x10 = (int)div_round_ll((long long)dev, h->ring_n);
    if (avg_x10 > 0) out->polling_hz = (int)div_round_ll(10000, avg_x10);
    if (out->age_ms > 2000) snprintf(out->status, sizeof(out->status), "silent");
    else if (h->gaps_over_50ms >= 3) snprintf(out->status, sizeof(out->status), "gappy");
    else if (out->jitter_ms_x10 > 50) snprintf(out->status, sizeof(out->status), "jittery");
    else snprintf(out->status, sizeof(out->status), "ok");
}

KbmLunaStuckAction kbm_luna_stuck_decision(int any_down, uint64_t down_since_ns,
                                           uint64_t last_report_ns, uint64_t now_ns) {
    if (!any_down || !down_since_ns || now_ns <= down_since_ns) return KBM_LUNA_STUCK_NONE;
    uint64_t held_ms = (now_ns - down_since_ns) / 1000000ull;
    if (held_ms < 15000) return KBM_LUNA_STUCK_NONE;
    uint64_t silent_ms = last_report_ns
        ? (now_ns >= last_report_ns ? (now_ns - last_report_ns) / 1000000ull : 0)
        : held_ms;
    if (silent_ms >= 3000) return KBM_LUNA_STUCK_RELEASE;
    return KBM_LUNA_STUCK_WARN;
}

static int starts_ci(const char *s, const char *prefix) {
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) return 0;
        ++s; ++prefix;
    }
    return 1;
}

static int label_value_len(const char *s, size_t *label_len) {
    static const char *labels[] = {"token=", "token:", "authorization:", "api_key=",
                                   "apikey=", "secret=", "password="};
    for (size_t i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i) {
        if (starts_ci(s, labels[i])) {
            *label_len = strlen(labels[i]);
            return 1;
        }
    }
    return 0;
}

static int ipv4_len(const char *s) {
    int parts = 0;
    const char *p = s;
    while (parts < 4) {
        if (!isdigit((unsigned char)*p)) return 0;
        int digits = 0, value = 0;
        while (isdigit((unsigned char)*p) && digits < 3) {
            value = value * 10 + (*p - '0');
            ++p; ++digits;
        }
        if (value > 255 || isdigit((unsigned char)*p)) return 0;
        ++parts;
        if (parts < 4) {
            if (*p != '.') return 0;
            ++p;
        }
    }
    return (int)(p - s);
}

int kbm_luna_redact_diagnostic(const char *in, char *out, size_t out_n) {
    if (!in || !out || out_n == 0) return -1;
    size_t o = 0;
    for (size_t i = 0; in[i];) {
        size_t label_len = 0;
        const char *replacement = NULL;
        size_t skip = 0;
        if (label_value_len(in + i, &label_len)) {
            /* Keep the label, redact the value until whitespace/quote/comma. */
            if (o + label_len + 10 >= out_n) return -1;
            memcpy(out + o, in + i, label_len);
            o += label_len;
            i += label_len;
            while (in[i] == ' ' || in[i] == '\t') {
                if (o + 10 >= out_n) return -1;
                out[o++] = in[i++];
            }
            replacement = "[redacted]";
            while (in[i] && !isspace((unsigned char)in[i]) && in[i] != '"' &&
                   in[i] != '\'' && in[i] != ',' && in[i] != '&')
                ++i;
        } else if ((i == 0 || !(isdigit((unsigned char)in[i - 1]) || in[i - 1] == '.')) &&
                   (skip = (size_t)ipv4_len(in + i)) > 0) {
            replacement = "[ip]";
            i += skip;
        }
        if (replacement) {
            size_t rl = strlen(replacement);
            if (o + rl >= out_n) return -1;
            memcpy(out + o, replacement, rl);
            o += rl;
            continue;
        }
        if (o + 1 >= out_n) return -1;
        out[o++] = in[i++];
    }
    out[o] = 0;
    return (int)o;
}

uint64_t kbm_luna_checksum64(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = 1469598103934665603ull;
    if (!p) return h;
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

int kbm_luna_backup_manifest(const char *version, const char *name,
                             const void *data, size_t len,
                             char *out, size_t out_n) {
    if (!version || !name || !out || out_n == 0) return -1;
    int n = snprintf(out, out_n,
                     "LUNA KBM VI backup manifest\n"
                     "version=%s\n"
                     "name=%s\n"
                     "bytes=%zu\n"
                     "checksum_fnv1a64=%016llx\n"
                     "restore=verify checksum, keep previous folder, never overwrite the only copy\n",
                     version, name, len,
                     (unsigned long long)kbm_luna_checksum64(data, len));
    if (n < 0 || (size_t)n >= out_n) return -1;
    return n;
}

KbmLunaStuckAction kbm_luna_stuck_decision2(int any_down, uint64_t down_since_ns,
                                            uint64_t last_report_ns, uint64_t now_ns,
                                            int stream_healthy) {
    KbmLunaStuckAction a = kbm_luna_stuck_decision(any_down, down_since_ns,
                                                   last_report_ns, now_ns);
    if (a == KBM_LUNA_STUCK_RELEASE && stream_healthy)
        return KBM_LUNA_STUCK_WARN;
    return a;
}


int kbm_luna_language_supported(const char *code) {
    static const char *langs[] = {"pt", "en", "es", "ru", "fr", "de", "it", "ja", "zh"};
    if (!code || !code[0] || !code[1]) return 0;
    char a = (char)tolower((unsigned char)code[0]);
    char b = (char)tolower((unsigned char)code[1]);
    if (code[2] && code[2] != '-' && code[2] != '_') return 0;
    for (size_t i = 0; i < sizeof(langs) / sizeof(langs[0]); ++i)
        if (a == langs[i][0] && b == langs[i][1]) return 1;
    return 0;
}

int kbm_luna_adjust_aim(KbmLunaAimSettings *aim, int sens_delta,
                        int ads_delta, int yratio_delta) {
    if (!aim) return -1;
    aim->sens = clampi(aim->sens + sens_delta, 1, 50);
    aim->ads_pct = clampi(aim->ads_pct + ads_delta, 25, 400);
    aim->yratio = clampi(aim->yratio + yratio_delta, 25, 400);
    return 0;
}

static int valid_ppsa_title(const char *t) {
    if (!t || strlen(t) != 9 || strncmp(t, "PPSA", 4)) return 0;
    for (int i = 4; i < 9; ++i) if (!isdigit((unsigned char)t[i])) return 0;
    return 1;
}

void kbm_luna_classify_compatibility(int firmware_major, int firmware_minor,
                                     const char *title_id,
                                     const char *gta_version,
                                     KbmLunaCompatibility *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (firmware_major <= 0) snprintf(out->firmware_status, sizeof(out->firmware_status), "unknown");
    else if (firmware_major == 14 && firmware_minor >= 0 && firmware_minor <= 42)
        snprintf(out->firmware_status, sizeof(out->firmware_status), "declared_range");
    else snprintf(out->firmware_status, sizeof(out->firmware_status), "outside_declared");

    int valid = valid_ppsa_title(title_id);
    int known_gta6 = valid && (!strcmp(title_id, "PPSA38500") ||
                               !strcmp(title_id, "PPSA01547") ||
                               !strcmp(title_id, "PPSA29660"));
    snprintf(out->title_status, sizeof(out->title_status), "%s",
             known_gta6 ? "known_gta6" : valid ? "valid_unknown" : "invalid");
    out->kbm_fallback_allowed = valid;
    if (valid && !strcmp(title_id, "PPSA38500") && gta_version &&
        !strcmp(gta_version, "01.002.001")) {
        snprintf(out->raw_aim_status, sizeof(out->raw_aim_status), "proven_pair");
        out->raw_aim_hook_allowed = 1;
    } else if (known_gta6 && (!gta_version || !gta_version[0])) {
        snprintf(out->raw_aim_status, sizeof(out->raw_aim_status), "pending_version");
    } else {
        snprintf(out->raw_aim_status, sizeof(out->raw_aim_status), "not_proven");
    }
    out->framegen_allowed = 0;
    /* The PKG is variant-agnostic only inside the kstuff FPKG/FSELF
     * fake-signed contract.  Exporting the contract, readiness message and
     * loader port lets a diagnostic separate "kstuff/FPKG not ready" from
     * USB/virtual/launch failures without guessing the fork name. */
    snprintf(out->pkg_contract, sizeof(out->pkg_contract),
             "kstuff_fpkg_fake_signed");
    snprintf(out->readiness_message, sizeof(out->readiness_message),
             "FPKG patch installed successfully");
    out->loader_port = 9021;
    snprintf(out->technical_fallback, sizeof(out->technical_fallback),
             "folder_elf_technical");
}

const char *kbm_luna_autotest_category(const char *stage, const char *error_code) {
    const char *e = error_code ? error_code : "";
    const char *st = stage ? stage : "";
    if (!strcmp(e, "OK") || !strcmp(st, "launched") || !strcmp(st, "ready")) return "ok";
    if (strstr(e, "KSTUFF") || strstr(e, "FPKG") || strstr(e, "ELFLDR") ||
        strstr(e, "LOADER") || !strcmp(st, "kstuff") || !strcmp(st, "loader"))
        return "kstuff";
    if (!strcmp(st, "hub") || strstr(e, "HUB") || strstr(e, "INSTALL") ||
        strstr(e, "SYMBOL_UNAVAILABLE")) return "install";
    if (!strcmp(st, "connect") || !strcmp(st, "keyboard") || !strcmp(st, "mouse") ||
        strstr(e, "USB") || strstr(e, "KEYBOARD") || strstr(e, "MOUSE") ||
        strstr(e, "INPUT_STATE_STALE")) return "device";
    if (!strcmp(st, "virtual") || !strcmp(st, "physical_off") ||
        strstr(e, "VIRTUAL") || strstr(e, "PHYSICAL_DUALSENSE")) return "virtual";
    if (strstr(e, "TITLE_ID") || strstr(e, "OTHER_TITLE") || strstr(e, "VERSION"))
        return "gta_version";
    if (!strcmp(st, "launching") || !strcmp(st, "confirming") ||
        !strcmp(st, "manual_fallback") || !strcmp(st, "blocked") ||
        strstr(e, "LAUNCH")) return "launch";
    return "unknown";
}


void kbm_luna_triple_tap_init(KbmLunaTripleTap *t) {
    if (t) memset(t, 0, sizeof(*t));
}

int kbm_luna_triple_tap_edge(KbmLunaTripleTap *t, uint64_t now_ns) {
    if (!t || !now_ns) return 0;
    const uint64_t window_ns = 900000000ull;      /* 3 taps within 0.9 s */
    const uint64_t max_gap_ns = 450000000ull;     /* each gap <= 0.45 s */
    if (!t->count || now_ns < t->last_ns ||
        now_ns - t->first_ns > window_ns || now_ns - t->last_ns > max_gap_ns) {
        t->first_ns = now_ns;
        t->last_ns = now_ns;
        t->count = 1;
        return 0;
    }
    t->last_ns = now_ns;
    if (++t->count >= 3) {
        kbm_luna_triple_tap_init(t);
        return 1;
    }
    return 0;
}

KbmLunaOverlayAction kbm_luna_overlay_decision(const KbmLunaOverlayInput *in) {
    if (!in || !in->title_is_game)
        return in && in->overlay_on ? KBM_LUNA_OVERLAY_OFF : KBM_LUNA_OVERLAY_KEEP;
    if (in->focus_known && in->focus_is_game)
        return in->overlay_on ? KBM_LUNA_OVERLAY_OFF : KBM_LUNA_OVERLAY_KEEP;
    if (in->focus_known && !in->focus_is_game && !in->focus_is_settings)
        return in->overlay_on ? KBM_LUNA_OVERLAY_KEEP : KBM_LUNA_OVERLAY_ON;
    /* Focus API stale/failing: a PS press while overlay is on is the user
     * returning to the game, never a reason to stay trapped in ps_menu.
     * This was the v14 failure when focus_ok had latched to 1. */
    if (in->ps_edge)
        return in->overlay_on ? KBM_LUNA_OVERLAY_OFF : KBM_LUNA_OVERLAY_ON;
    /* Returning by selecting the GTA card sends Enter/Cross, not PS.  Give
     * the shell a short grace period, then trust the live gameplay camera. */
    if (in->overlay_on && in->gameplay_alive && in->overlay_since_ns &&
        in->now_ns > in->overlay_since_ns &&
        in->now_ns - in->overlay_since_ns >= 500000000ull)
        return KBM_LUNA_OVERLAY_OFF;
    if (in->overlay_on && in->confirm_edge && in->gameplay_alive)
        return KBM_LUNA_OVERLAY_OFF;
    return KBM_LUNA_OVERLAY_KEEP;
}

KbmLunaSettingsAction kbm_luna_settings_toggle(KbmLunaSettingsToggle *s,
                                               uint64_t now_ns) {
    if (!s || !now_ns) return KBM_LUNA_SETTINGS_NONE;
    if (s->last_toggle_ns && now_ns >= s->last_toggle_ns &&
        now_ns - s->last_toggle_ns < 700000000ull)
        return KBM_LUNA_SETTINGS_NONE; /* debounce: one press, one toggle */
    s->last_toggle_ns = now_ns;
    s->open = !s->open;
    return s->open ? KBM_LUNA_SETTINGS_OPEN : KBM_LUNA_SETTINGS_CLOSE;
}

int kbm_luna_sens_preset(const char *name, KbmLunaSensPreset *out) {
    if (!name || !out) return -1;
    if (!strcmp(name, "suave") || !strcmp(name, "soft")) { out->sens = 10; out->raw_sens = 6; }
    else if (!strcmp(name, "normal")) { out->sens = 16; out->raw_sens = 8; }
    else if (!strcmp(name, "rapida") || !strcmp(name, "fast")) { out->sens = 24; out->raw_sens = 12; }
    else if (!strcmp(name, "extrema") || !strcmp(name, "extreme")) { out->sens = 32; out->raw_sens = 16; }
    else return -1;
    return 0;
}

int kbm_luna_raw_cm360_x100(int dpi, int raw_sens) {
    if (dpi < 100 || dpi > 32000 || raw_sens < 1 || raw_sens > 50) return 0;
    /* Raw aim: 0.00035 rad/count at sens 1. counts/360 =
     * 2pi/(0.00035*sens); cm = counts/dpi*2.54. */
    long long counts = 17951964ll / raw_sens / 1000;
    return (int)div_round_ll(counts * 254, dpi);
}

int kbm_luna_migrate_gta_sens(int sens, int raw_sens, int has_raw_sens,
                              int already_migrated, int *out_sens,
                              int *out_raw_sens) {
    if (!out_sens || !out_raw_sens) return 0;
    *out_sens = sens; *out_raw_sens = raw_sens;
    if (already_migrated || has_raw_sens || sens != 8) return 0;
    *out_sens = 16; *out_raw_sens = 8;
    return 1;
}

const char *kbm_luna_aim_mode(int is_gta6, int raw_active, int gta_state,
                              int overlay, int pointer_mode, int stick_mode,
                              int weapon_wheel, int hooks_allowed) {
    if (raw_active) return "raw_1_1";
    if (!is_gta6) return "analog_not_gta6";
    if (!hooks_allowed) return "analog_hooks_off";
    if (overlay) return "analog_ps_menu_overlay";
    if (pointer_mode) return "analog_settings_pointer";
    if (stick_mode) return "analog_stick_mode_f7";
    if (weapon_wheel) return "analog_weapon_wheel";
    if (gta_state == 2) return "analog_unsupported_version";
    if (gta_state == 3) return "analog_hook_blocked";
    if (gta_state == 4) return "analog_detect_only";
    if (gta_state == 5) return "analog_game_menu_or_camera_idle";
    if (gta_state == 1) return "analog_waiting_attach";
    return "analog_raw_not_active";
}

const char *kbm_luna_aim_reason(const KbmLunaAimInput *in) {
    if (!in) return "aguardando";
    if (in->raw_active) return "ativa";
    if (in->paused) return "paused";
    if (in->overlay) return "overlay";
    if (in->pointer_mode) return "pointer";
    if (in->stick_mode) return "stick";
    if (in->calib_active) return "calib";
    if (in->mouse_dpad) return "dpad";
    if (in->weapon_wheel) return "wheel";
    if (!in->is_gta6) return "sem_gta6";
    if (!in->hooks_allowed) return "hooks_desligados";
    if (in->gta_state == 2) return "unsupported";
    if (in->gta_state == 3) return "blocked";
    if (in->menu_jogo) return "menu_jogo";
    if (in->hook_stale) return "hook_stale";
    if (in->camera_idle) return "camera_idle";
    if (in->gta_state == 5 || in->gta_state == 6) return "camera_idle";
    return "aguardando";
}

const char *kbm_luna_aim_reason_label_pt(const char *reason) {
    if (!reason) return "Mira 1:1 INATIVA — motivo desconhecido";
    if (!strcmp(reason, "ativa")) return "Mira 1:1 ATIVA";
    if (!strcmp(reason, "menu_jogo")) return "Mira 1:1 INATIVA — menu/mapa do jogo";
    if (!strcmp(reason, "camera_idle")) return "Mira 1:1 INATIVA — câmera do jogo parada";
    if (!strcmp(reason, "hook_stale")) return "Mira 1:1 INATIVA — hook sem resposta (jogo rodando)";
    if (!strcmp(reason, "paused")) return "Mira 1:1 INATIVA — pausado (F6, DualSense físico)";
    if (!strcmp(reason, "dpad")) return "Mira 1:1 INATIVA — mouse no D-pad (menu PS)";
    if (!strcmp(reason, "calib")) return "Mira 1:1 INATIVA — calibração da zona morta";
    if (!strcmp(reason, "overlay")) return "Mira 1:1 INATIVA — menu PS aberto";
    if (!strcmp(reason, "pointer")) return "Mira 1:1 INATIVA — ajustes/cursor (F10/F11)";
    if (!strcmp(reason, "stick")) return "Mira 1:1 INATIVA — modo stick F7";
    if (!strcmp(reason, "wheel")) return "Mira 1:1 INATIVA — roda de armas (Tab)";
    if (!strcmp(reason, "unsupported")) return "Mira 1:1 INATIVA — versão do GTA sem suporte";
    if (!strcmp(reason, "blocked")) return "Mira 1:1 INATIVA — outro patch bloqueou o hook";
    if (!strcmp(reason, "hooks_desligados")) return "Mira 1:1 INATIVA — hooks desligados nos ajustes";
    if (!strcmp(reason, "sem_gta6")) return "Mira 1:1 INATIVA — GTA VI não está em foco";
    if (!strcmp(reason, "aguardando")) return "Mira 1:1 INATIVA — aguardando o GTA/hook";
    return "Mira 1:1 INATIVA — motivo desconhecido";
}

int kbm_luna_aim_tracker_feed(KbmLunaAimTracker *t, const char *reason,
                              uint64_t now_ns) {
    if (!t || !reason || !reason[0]) return 0;
    if (!strcmp(reason, t->announced)) { t->candidate[0] = 0; return 0; }
    if (strcmp(reason, t->candidate)) {
        snprintf(t->candidate, sizeof(t->candidate), "%s", reason);
        t->candidate_since_ns = now_ns;
        return 0;
    }
    if (now_ns - t->candidate_since_ns < 1000000000ull) return 0;
    if (t->last_toast_ns && now_ns - t->last_toast_ns < 5000000000ull) return 0;
    snprintf(t->announced, sizeof(t->announced), "%s", reason);
    t->candidate[0] = 0;
    t->last_toast_ns = now_ns;
    return 1;
}

int kbm_luna_menu_hotkey_allows(int mode, int source) {
    /* source: 0 F10, 1 F11, 2 Ctrl+Alt+M, 3 triple */
    switch (mode) {
    case 1: return source == 1;                    /* f11 only */
    case 2: return source == 2;                    /* ctrl_alt_m only */
    case 3: return source == 3;                    /* triple only */
    case 4: return source >= 0 && source <= 3;     /* all */
    default: return source >= 0 && source <= 2;    /* both: F10+F11+CtrlAltM */
    }
}
const char *kbm_luna_menu_hotkey_label_pt(int mode) {
    switch (mode) {
    case 1: return "F11";
    case 2: return "Ctrl+Alt+M";
    case 3: return "M 3x / touchpad 3x";
    case 4: return "F10, F11, Ctrl+Alt+M ou M 3x";
    default: return "F10, F11 ou Ctrl+Alt+M";
    }
}

static int luna_clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static int luna_sign(long v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }
static long luna_abs(long v) { return v < 0 ? -v : v; }

void kbm_luna_jitter_configure(KbmLunaJitter *j, int level, int y_stabilize_pct,
                               int bias_x_milli, int bias_y_milli, int noise_milli) {
    if (!j) return;
    int changed = j->level != level || j->bias_x_milli != bias_x_milli ||
                  j->bias_y_milli != bias_y_milli;
    j->level = luna_clampi(level, 0, 2);
    j->y_stabilize_pct = luna_clampi(y_stabilize_pct, 0, 100);
    j->bias_x_milli = luna_clampi(bias_x_milli, -2000, 2000);
    j->bias_y_milli = luna_clampi(bias_y_milli, -2000, 2000);
    j->noise_milli = luna_clampi(noise_milli, 0, 3000);
    if (changed) {
        j->held_x_milli = j->held_y_milli = j->stab_held_y_milli = 0;
        j->prev_x_milli = j->prev_y_milli = 0;
        j->prev_sign_x = j->prev_sign_y = 0;
        j->last_move_ns = j->last_y_ns = 0;
    }
}
void kbm_luna_jitter_reset(KbmLunaJitter *j) {
    if (!j) return;
    int level = j->level, y = j->y_stabilize_pct, bx = j->bias_x_milli;
    int by = j->bias_y_milli, noise = j->noise_milli;
    memset(j, 0, sizeof(*j));
    kbm_luna_jitter_configure(j, level, y, bx, by, noise);
}
static long luna_isqrt(long v) {
    long r = 0, b = 1L << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}
static int luna_clamp_held(long v) {
    return v > 2000 ? 2000 : v < -2000 ? -2000 : (int)v;
}
void kbm_luna_jitter_feed(KbmLunaJitter *j, int dx, int dy, uint64_t t_ns,
                          int *out_x_milli, int *out_y_milli) {
    if (!out_x_milli || !out_y_milli) return;
    if (!j || j->level <= 0) {
        *out_x_milli = dx * 1000; *out_y_milli = dy * 1000;
        if (j) { j->last_out_x_milli = *out_x_milli; j->last_out_y_milli = *out_y_milli; }
        return;
    }
    uint64_t gap = j->last_move_ns && t_ns > j->last_move_ns ?
                   t_ns - j->last_move_ns : 0;
    if (gap > 250000000ull) {
        j->held_x_milli = j->held_y_milli = j->stab_held_y_milli = 0;
        j->prev_x_milli = j->prev_y_milli = 0;
        j->prev_sign_x = j->prev_sign_y = 0;
        j->last_y_ns = 0;
    }
    j->last_ns = t_ns;
    long x = (long)dx * 1000 - j->bias_x_milli;
    long y = (long)dy * 1000 - j->bias_y_milli;
    int noise = j->noise_milli > j->noise_ema_milli ? j->noise_milli : j->noise_ema_milli;
    j->deadband_milli = luna_clampi((j->level >= 2 ? 800 : 450) + noise / 3, 300, 1600);
    int small_limit = luna_clampi((j->level >= 2 ? 2200 : 1200) + noise / 2, 1000, 3000);

    /* Adaptive Y stabilization (v17): the old form reduced every tiny Y
     * while X dominated, turning a shallow diagonal such as (10,1) or (2,1)
     * toward pure X -- exactly the "no meio-termo" snap Miguel reported.
     * Now it only defers part of a tiny Y in a moderate, X-dominant report
     * when that Y is not yet sustained.  A flick keeps its exact angle, and
     * the next same-sign Y releases the deferred fraction, so a sustained
     * shallow diagonal receives its full Y over time.  An isolated/reversing
     * Y (the oscillation this was built for) stays attenuated. */
    int y_sign = luna_sign(y);
    uint64_t y_gap = j->last_y_ns && t_ns > j->last_y_ns ? t_ns - j->last_y_ns : 0;
    long mag0 = luna_isqrt(x * x + y * y);
    if (y_sign && j->prev_sign_y == y_sign && y_gap <= 250000000ull &&
        j->stab_held_y_milli) {
        y += j->stab_held_y_milli;
        j->stab_held_y_milli = 0;
    } else if (j->y_stabilize_pct && y_sign && luna_abs(y) <= 1200 &&
               luna_abs(x) >= 3 * luna_abs(y) && mag0 <= 6000) {
        long reduced = y * (100 - j->y_stabilize_pct) / 100;
        j->stab_held_y_milli = (int)(y - reduced);
        y = reduced;
    }
    if (y_sign) { j->prev_sign_y = y_sign; j->last_y_ns = t_ns; }
    if (x) j->prev_sign_x = luna_sign(x);

    long mag = luna_isqrt(x * x + y * y);
    long out_x, out_y;
    if (!mag) {
        out_x = out_y = 0;
    } else if (mag > small_limit) {
        /* Flick / real diagonal: whole vector plus any deferred fraction.
         * (1,1), (2,1), (10,1) and (1,10) keep their exact proportions. */
        out_x = x + j->held_x_milli;
        out_y = y + j->held_y_milli;
        j->held_x_milli = j->held_y_milli = 0;
    } else {
        j->noise_ema_milli = (j->noise_ema_milli * 7 + (int)mag) / 8;
        long dot = x * j->prev_x_milli + y * j->prev_y_milli;
        int have_prev = j->prev_x_milli || j->prev_y_milli;
        if (have_prev && dot < 0 && gap <= 120000000ull) {
            ++j->oscillations;
            j->last_osc_ns = t_ns;
            j->held_x_milli = j->held_y_milli = 0;
            int keep_pct = j->level >= 2 ? 10 : 25;
            out_x = x * keep_pct / 100;
            out_y = y * keep_pct / 100;
        } else if (have_prev && dot > 0 && gap <= 250000000ull) {
            /* Sustained fine movement in a compatible direction: release. */
            out_x = x + j->held_x_milli;
            out_y = y + j->held_y_milli;
            j->held_x_milli = j->held_y_milli = 0;
        } else {
            /* Isolated micro-vector: one scalar gain for both components,
             * so the angle is preserved; remainder is vector carry. */
            int keep_pct = j->level >= 2 ? 20 : 35;
            out_x = x * keep_pct / 100;
            out_y = y * keep_pct / 100;
            j->held_x_milli = luna_clamp_held(j->held_x_milli + (x - out_x));
            j->held_y_milli = luna_clamp_held(j->held_y_milli + (y - out_y));
        }
    }
    if (mag) {
        j->prev_x_milli = (int)x;
        j->prev_y_milli = (int)y;
        j->last_move_ns = t_ns;
    }
    *out_x_milli = (int)out_x;
    *out_y_milli = (int)out_y;
    j->last_out_x_milli = *out_x_milli;
    j->last_out_y_milli = *out_y_milli;
}
const char *kbm_luna_jitter_state(const KbmLunaJitter *j, uint64_t now_ns) {
    if (!j || j->level <= 0) return "off";
    if (j->oscillations >= 3 && j->last_osc_ns && now_ns >= j->last_osc_ns &&
        now_ns - j->last_osc_ns <= 10000000000ull) return "oscillating";
    if (j->noise_milli > 700 || j->noise_ema_milli > 700) return "noisy";
    return "stable";
}
void kbm_luna_mouse_calib_start(KbmLunaMouseCalib *c, uint64_t now_ns) {
    if (!c) return;
    memset(c, 0, sizeof(*c));
    c->active = 1; c->start_ns = now_ns;
    snprintf(c->code, sizeof(c->code), "running");
}
void kbm_luna_mouse_calib_feed(KbmLunaMouseCalib *c, int dx, int dy, uint64_t now_ns) {
    if (!c || !c->active) return;
    ++c->reports;
    if (dx || dy) ++c->nonzero;
    c->sum_x += dx; c->sum_y += dy;
    c->abs_x += luna_abs(dx); c->abs_y += luna_abs(dy);
    int m = (int)(luna_abs(dx) > luna_abs(dy) ? luna_abs(dx) : luna_abs(dy));
    if (m > c->max_abs) c->max_abs = m;
    int sx = luna_sign(dx), sy = luna_sign(dy);
    if (sx && c->prev_sign_x && sx != c->prev_sign_x) ++c->flips_x;
    if (sy && c->prev_sign_y && sy != c->prev_sign_y) ++c->flips_y;
    if (sx) c->prev_sign_x = sx;
    if (sy) c->prev_sign_y = sy;
    (void)kbm_luna_mouse_calib_poll(c, now_ns);
}
int kbm_luna_mouse_calib_poll(KbmLunaMouseCalib *c, uint64_t now_ns) {
    if (!c || !c->active) return c && c->done;
    if (!c->start_ns || now_ns < c->start_ns || now_ns - c->start_ns < 3000000000ull) return 0;
    c->active = 0; c->done = 1;
    /* A touched mouse produces large/sustained counts.  Still sensor noise is
     * only isolated +/-1 (rarely +/-2) reports. */
    if (c->max_abs > 3 || c->abs_x + c->abs_y > 90) {
        c->valid = 0;
        snprintf(c->code, sizeof(c->code), "moved");
        return 1;
    }
    c->valid = 1;
    long denom = c->reports ? (long)c->reports : 1;
    c->bias_x_milli = (int)(c->sum_x * 1000 / denom);
    c->bias_y_milli = (int)(c->sum_y * 1000 / denom);
    c->noise_milli = (int)((c->abs_x + c->abs_y) * 1000 / (2 * denom));
    if (!c->reports) { c->bias_x_milli = c->bias_y_milli = c->noise_milli = 0; }
    snprintf(c->code, sizeof(c->code), "ok");
    return 1;
}
void kbm_luna_mouse_calib_cancel(KbmLunaMouseCalib *c) {
    if (!c) return;
    c->active = 0; c->done = 1; c->valid = 0;
    snprintf(c->code, sizeof(c->code), "cancelled");
}

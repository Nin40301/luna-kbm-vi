/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_config.h"
#include "kbm_keys.h"
#include "kbm_builtin_gen.h"
#include "kbm_luna.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ defaults */
_Static_assert(KBM_BUILTIN_COUNT <= KBM_MAX_PROFILES, "raise KBM_MAX_PROFILES");

static void copy_str(char *dst, size_t n, const char *src) {
    if (!n) return;
    size_t i = 0;
    if (src) for (; src[i] && i + 1 < n; ++i) dst[i] = src[i];
    dst[i] = 0;
}

void kbm_profile_snapshot_defaults(KbmProfile *p) {
    KbmProfileDefaults *d = &p->def;
    d->sens = p->sens; d->raw_sens = p->raw_sens; d->raw_cm360_x10 = p->raw_cm360_x10; d->shift_mode = p->shift_mode; d->analog_sat_cps = p->analog_sat_cps; d->mouse_dpi = p->mouse_dpi; d->yratio = p->yratio; d->smooth_ms = p->smooth_ms; d->deadzone = p->deadzone;
    d->invert_y = p->invert_y; d->ads_pct = p->ads_pct; d->scope_pct = p->scope_pct; d->vehicle_pct = p->vehicle_pct; d->curve = p->curve;
    d->anti_jitter = p->anti_jitter; d->y_stabilize = p->y_stabilize;
    d->mouse_bias_x_milli = p->mouse_bias_x_milli; d->mouse_bias_y_milli = p->mouse_bias_y_milli;
    d->mouse_noise_milli = p->mouse_noise_milli;
    d->pedal_accel_ms = p->pedal_accel_ms; d->pedal_brake_ms = p->pedal_brake_ms;
    memset(d->key, 0, sizeof(d->key));
    for (int i = 0; i < p->n; ++i) { d->key[i][0] = p->a[i].key[0]; d->key[i][1] = p->a[i].key[1]; }
}

static void profile_from_builtin(KbmProfile *p, int bi) {
    const KbmBuiltinProfile *d = &KBM_BUILTIN[bi];
    memset(p, 0, sizeof(*p));
    copy_str(p->id, sizeof(p->id), d->id);
    p->name = d->name;
    p->name_en = d->name_en;
    KbmMapping m; kbm_mapping_defaults(&m);
    p->sens = m.sens; p->raw_sens = m.raw_sens; p->raw_cm360_x10 = m.raw_cm360_x10; p->shift_mode = m.shift_mode; p->analog_sat_cps = m.analog_sat_cps; p->mouse_dpi = m.mouse_dpi; p->yratio = m.yratio; p->smooth_ms = m.smooth_ms;
    p->deadzone = m.deadzone; p->invert_y = m.invert_y;
    p->curve = m.curve;
    p->anti_jitter = m.anti_jitter; p->y_stabilize = m.y_stabilize;
    p->mouse_bias_x_milli = m.mouse_bias_x_milli; p->mouse_bias_y_milli = m.mouse_bias_y_milli;
    p->mouse_noise_milli = m.mouse_noise_milli;
    p->pedal_accel_ms = d->pedal_accel_ms; p->pedal_brake_ms = d->pedal_brake_ms;
    p->ads_pct = d->ads_pct;
    p->scope_pct = 100;   /* v27: neutral preference defaults */
    p->vehicle_pct = 100;
    if (d->sens) p->sens = d->sens;
    if (d->raw_sens) p->raw_sens = d->raw_sens;
    if (d->raw_cm360_x10) p->raw_cm360_x10 = d->raw_cm360_x10;
    if (d->shift_mode) p->shift_mode = d->shift_mode;
    if (d->analog_sat_cps) p->analog_sat_cps = d->analog_sat_cps;
    if (d->mouse_dpi) p->mouse_dpi = d->mouse_dpi;
    if (d->smooth_ms) p->smooth_ms = d->smooth_ms;
    if (d->deadzone) p->deadzone = d->deadzone;
    if (d->curve) p->curve = d->curve;
    if (d->anti_jitter) p->anti_jitter = d->anti_jitter;
    if (d->y_stabilize) p->y_stabilize = d->y_stabilize;
    p->builtin = bi;
    p->kind = d->kind; p->conf = d->confidence; p->native = d->native; p->mouse_dpad = d->mouse_dpad;
    p->tmpl = d->tmpl; p->notes = d->notes; p->tips = d->tips; p->tips_en = d->tips_en;
    p->n = d->n < KBM_MAX_ACTIONS ? d->n : KBM_MAX_ACTIONS;
    for (int i = 0; i < p->n; ++i) {
        copy_str(p->a[i].id, sizeof(p->a[i].id), d->a[i].id);
        p->a[i].label = d->a[i].label;
        p->a[i].label_en = d->a[i].label_en;
        p->a[i].out = d->a[i].out;
        p->a[i].layer = d->a[i].layer;
        p->a[i].mod = d->a[i].mod;
        p->a[i].key[0] = kbm_key_reserved(d->a[i].k1) ? 0 : d->a[i].k1;
        p->a[i].key[1] = kbm_key_reserved(d->a[i].k2) ? 0 : d->a[i].k2;
    }
    kbm_profile_snapshot_defaults(p);
}

void kbm_profile_force_gta6_aim_ex(KbmProfile *p, int baseline) {
    if (!p || strcmp(p->id, "gta6")) return;
    /* v27: the sensitivity set (hip cm/360, ADS/scope/vehicle/Y %)
     * is reset to the v26 forced baseline ONLY by the one-shot v27
     * migration (baseline=1 from defaults/parse-before-migration).
     * After that it persists: a UI/API change survives reopening.
     * Filters (anti-jitter/Y/curve/deadzone/smooth/bias/noise) and
     * the analog fallback sens=16/sat=3000 stay forced on load, as
     * before; DPI informed is kept, invalid DPI falls back to 800. */
    if (baseline) {
        p->raw_cm360_x10 = 250;
        p->ads_pct = 100;
        p->scope_pct = 100;
        p->vehicle_pct = 100;
        p->yratio = 100;
        p->sens = 16; p->analog_sat_cps = 3000;
    }
    if (p->mouse_dpi < 100 || p->mouse_dpi > 32000) p->mouse_dpi = 800;
    p->anti_jitter = 0;
    p->y_stabilize = 0;
    p->curve = 0;
    p->deadzone = 0;          /* raw aim has none; fallback stays linear
                               * and the vector carry keeps slow diagonals */
    p->smooth_ms = 8;
    p->mouse_bias_x_milli = 0;
    p->mouse_bias_y_milli = 0;
    p->mouse_noise_milli = 0;
    /* preserved: key.* remaps, shift_mode, invert_y, mouse_dpi
     * (informed), raw_sens, pedal_accel_ms/pedal_brake_ms and, after
     * the v27 migration, the whole sensitivity set */
}
void kbm_profile_force_gta6_aim(KbmProfile *p) {
    kbm_profile_force_gta6_aim_ex(p, 1);
}

void kbm_config_defaults(KbmConfig *c) {
    memset(c, 0, sizeof(*c));
    c->inject_hz = 0;
    c->auto_activate = 1;
    c->game_hooks = 1;
    c->wheel_ffb = 1; c->wheel_spring = 40;
    c->wheel_car = 720; c->wheel_bike = 180; c->wheel_air = 360;   /* GTAVManualTransmission's car / bike / boat defaults */
    c->wheel_adz = 25; c->wheel_pedal_adz = 10; c->wheel_reverse = 1;
    c->release_on_exit = 1;
    c->native_switch = 1;
    c->auto_native = 0;
    c->idle_exit_min = 0;
    c->open_settings_on_launch = 1;
    c->pointer_sens = 10;
    c->lang = KBM_LANG_AUTO;
    c->luna_v15_migrated = 1;
    c->luna_v16_migrated = 1;
    c->luna_v18_migrated = 1;
    c->luna_v20_migrated = 1;
    c->luna_v21_migrated = 1;
    c->luna_v22_migrated = 1;
    c->luna_v27_migrated = 0; /* v27: parse migrates once; fresh install marks it in load_config */
    c->prompt_icons_mode = 1; /* v23 collect-only until evidence gates pass */
    c->prompt_icons_stage = 1; /* triangle -> F first */
    c->prompt_icons_enabled = 0; /* v25 SAFE default: OFF until Miguel turns it ON */
    c->prompt_icons_experimental = 0;
    c->prompt_icons_backup_confirmed = 0;
    c->keyboard_layout = KBM_LAYOUT_US; /* v37: US legend until user picks theirs */
    c->layout_mnemonics = 0; /* v45: positional = v44 behaviour until opt-in */
    c->anti_judder = 0;
    c->tv_readable = 0; /* v86: v85 look until Miguel turns TV-readable on; then remembered */ /* v73: raw 1:1 until Miguel turns anti-judder on; then remembered */
    c->aim_toggle = 0; /* v87: hold-to-aim until Miguel turns toggle aim on; then remembered */
    c->sprint_toggle = 0; /* v88: hold-Shift-to-run until Miguel turns toggle sprint on; then remembered */
    c->walk_toggle = 0; /* v89: hold-W-to-walk until Miguel turns toggle walk on; then remembered */
    c->crouch_toggle = 0; /* v90: hold-Ctrl-to-crouch until Miguel turns toggle crouch on; then remembered */
    c->weapon_wheel_toggle = 0; /* v91: hold-Tab-to-open-wheel until Miguel turns toggle wheel on; then remembered */
    c->cruise_toggle = 0; /* v92: hold-W-to-accelerate until Miguel turns toggle cruise on; then remembered */
    c->brake_toggle = 0; /* v94: hold-S-to-brake until Miguel turns toggle brake on; then remembered */
    c->notify_mode = 1;   /* v16: always say on-foot/vehicle unless user turned it off after v16 */
    c->menu_hotkey = KBM_MENU_HOTKEY_ALL;
    copy_str(c->default_profile, sizeof(c->default_profile), "generic");
    c->n_profiles = KBM_BUILTIN_COUNT;
    for (int i = 0; i < KBM_BUILTIN_COUNT; ++i) profile_from_builtin(&c->p[i], i);
    kbm_profile_force_gta6_aim(kbm_config_profile(c, "gta6"));
    /* v27: factory defaults for gta6 are the baseline sens set, so a
     * user sens change reads as modified and persists to the INI. */
    { KbmProfile *g = kbm_config_profile(c, "gta6");
      if (g) kbm_profile_snapshot_defaults(g); }
}

int kbm_profile_reset(KbmConfig *c, const char *id) {
    KbmProfile *p = kbm_config_profile(c, id);
    if (!p) return -1;
    const KbmProfileDefaults *d = &p->def;
    p->sens = d->sens; p->raw_sens = d->raw_sens; p->raw_cm360_x10 = d->raw_cm360_x10; p->shift_mode = d->shift_mode; p->analog_sat_cps = d->analog_sat_cps; p->mouse_dpi = d->mouse_dpi; p->yratio = d->yratio; p->smooth_ms = d->smooth_ms; p->deadzone = d->deadzone;
    p->invert_y = d->invert_y; p->ads_pct = d->ads_pct; p->scope_pct = d->scope_pct; p->vehicle_pct = d->vehicle_pct; p->curve = d->curve;
    p->anti_jitter = d->anti_jitter; p->y_stabilize = d->y_stabilize;
    p->mouse_bias_x_milli = d->mouse_bias_x_milli; p->mouse_bias_y_milli = d->mouse_bias_y_milli;
    p->mouse_noise_milli = d->mouse_noise_milli;
    p->pedal_accel_ms = d->pedal_accel_ms; p->pedal_brake_ms = d->pedal_brake_ms;
    for (int i = 0; i < p->n; ++i) { p->a[i].key[0] = d->key[i][0]; p->a[i].key[1] = d->key[i][1]; }
    return 0;
}

void kbm_profile_restore_builtin(KbmProfile *p) {
    if (p->builtin >= 0 && p->builtin < KBM_BUILTIN_COUNT) profile_from_builtin(p, p->builtin);
}

int kbm_profile_modified(const KbmProfile *p) {
    const KbmProfileDefaults *d = &p->def;
    if (p->sens != d->sens || p->raw_sens != d->raw_sens || p->raw_cm360_x10 != d->raw_cm360_x10 || p->shift_mode != d->shift_mode || p->analog_sat_cps != d->analog_sat_cps || p->mouse_dpi != d->mouse_dpi || p->yratio != d->yratio || p->smooth_ms != d->smooth_ms || p->deadzone != d->deadzone || p->curve != d->curve ||
        p->anti_jitter != d->anti_jitter || p->y_stabilize != d->y_stabilize ||
        p->mouse_bias_x_milli != d->mouse_bias_x_milli || p->mouse_bias_y_milli != d->mouse_bias_y_milli ||
        p->mouse_noise_milli != d->mouse_noise_milli ||
        p->pedal_accel_ms != d->pedal_accel_ms || p->pedal_brake_ms != d->pedal_brake_ms ||
        p->invert_y != d->invert_y || p->ads_pct != d->ads_pct ||
        p->scope_pct != d->scope_pct || p->vehicle_pct != d->vehicle_pct) return 1;
    for (int i = 0; i < p->n; ++i)
        if (p->a[i].key[0] != d->key[i][0] || p->a[i].key[1] != d->key[i][1]) return 1;
    return 0;
}

/* ------------------------------------------------------------------ language */
static char *trim(char *s);
int kbm_launch_hint_parse(const char *text, KbmLaunchHint *out) {
    memset(out, 0, sizeof(*out));
    out->f12_toggle = -1;
    int n = 0;
    while (text && *text) {
        char line[96];
        size_t len = strcspn(text, "\r\n");
        size_t c = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
        memcpy(line, text, c);
        line[c] = 0;
        text += len;
        while (*text == '\r' || *text == '\n') ++text;
        char *s = line;
        while (*s == ' ' || *s == '\t') ++s;
        if (!*s || *s == '#' || *s == ';') continue;
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = trim(s), *v = trim(eq + 1);
        if (!strcmp(k, "f12_toggle")) { out->f12_toggle = atoi(v) ? 1 : 0; ++n; }
        else if (!strcmp(k, "standby")) { out->standby = atoi(v) ? 1 : 0; ++n; }
        else if (!strcmp(k, "from")) {
            size_t i = 0;
            for (; v[i] && i + 1 < sizeof(out->from); ++i)
                out->from[i] = (v[i] >= 0x20 && v[i] < 0x7f) ? v[i] : '?';
            out->from[i] = 0;
            ++n;
        }
    }
    return n;
}

int kbm_lang_from_code(const char *code) {
    if (!code) return KBM_LANG_AUTO;
    if (!strncmp(code, "pt", 2)) return KBM_LANG_PT;
    if (!strncmp(code, "en", 2)) return KBM_LANG_EN;
    if (!strncmp(code, "es", 2)) return KBM_LANG_ES;
    if (!strncmp(code, "ru", 2)) return KBM_LANG_RU;
    if (!strncmp(code, "fr", 2)) return KBM_LANG_FR;
    if (!strncmp(code, "de", 2)) return KBM_LANG_DE;
    if (!strncmp(code, "it", 2)) return KBM_LANG_IT;
    if (!strncmp(code, "ja", 2)) return KBM_LANG_JA;
    if (!strncmp(code, "zh", 2)) return KBM_LANG_ZH;
    return KBM_LANG_AUTO;
}
int kbm_lang_effective(const KbmConfig *c, int sys) {
    if (c->lang >= KBM_LANG_ES && c->lang <= KBM_LANG_ZH) return c->lang;
    if (sys >= KBM_LANG_ES && sys <= KBM_LANG_ZH) return sys;
    return KBM_LANG_EN;
}
const char *kbm_lang_code(int lang) {
    switch (lang) {
        case KBM_LANG_PT: return "pt"; case KBM_LANG_EN: return "en";
        case KBM_LANG_ES: return "es"; case KBM_LANG_RU: return "ru";
        case KBM_LANG_FR: return "fr"; case KBM_LANG_DE: return "de";
        case KBM_LANG_IT: return "it"; case KBM_LANG_JA: return "ja";
        case KBM_LANG_ZH: return "zh"; default: return "auto";
    }
}
const char *kbm_menu_hotkey_code(int mode) {
    return mode == KBM_MENU_HOTKEY_F11 ? "f11" :
           mode == KBM_MENU_HOTKEY_CTRL_ALT_M ? "ctrl_alt_m" :
           mode == KBM_MENU_HOTKEY_TRIPLE_TOUCHPAD ? "triple_touchpad" :
           mode == KBM_MENU_HOTKEY_ALL ? "all" : "both";
}
int kbm_menu_hotkey_from_code(const char *v) {
    if (!v) return KBM_MENU_HOTKEY_ALL;
    if (!strcmp(v, "f11")) return KBM_MENU_HOTKEY_F11;
    if (!strcmp(v, "ctrl_alt_m")) return KBM_MENU_HOTKEY_CTRL_ALT_M;
    if (!strcmp(v, "triple_touchpad")) return KBM_MENU_HOTKEY_TRIPLE_TOUCHPAD;
    if (!strcmp(v, "all")) return KBM_MENU_HOTKEY_ALL;
    return KBM_MENU_HOTKEY_BOTH;
}
const char *kbm_layout_code(int layout) {
    switch (layout) {
    case KBM_LAYOUT_ABNT2: return "abnt2";
    case KBM_LAYOUT_AZERTY: return "azerty";
    case KBM_LAYOUT_QWERTZ: return "qwertz";
    case KBM_LAYOUT_JIS: return "jis";
    case KBM_LAYOUT_ISO: return "iso";
    default: return "us";
    }
}
int kbm_layout_from_code(const char *v) {
    if (!v) return KBM_LAYOUT_US;
    if (!strcmp(v, "abnt2")) return KBM_LAYOUT_ABNT2;
    if (!strcmp(v, "azerty")) return KBM_LAYOUT_AZERTY;
    if (!strcmp(v, "qwertz")) return KBM_LAYOUT_QWERTZ;
    if (!strcmp(v, "jis")) return KBM_LAYOUT_JIS;
    if (!strcmp(v, "iso")) return KBM_LAYOUT_ISO;
    return KBM_LAYOUT_US;
}
const char *kbm_mnemonics_code(int mode) {
    return mode == 1 ? "letter" : "positional";
}
int kbm_mnemonics_from_code(const char *v) {
    return (v && !strcmp(v, "letter")) ? 1 : 0;
}
int kbm_lang_from_system(int id) {
    /* SCE system language ids: 3 = Spanish (Spain), 20 = Spanish (Latin America). */
    if (id == 3 || id == 20) return KBM_LANG_ES;
    return (id >= 0 && id < 64) ? KBM_LANG_EN : KBM_LANG_AUTO;
}

/* ------------------------------------------------------------------ title database */
int kbm_title_lookup(const char *tid, KbmTitleInfo *out) {
    out->known = 0; out->name = ""; out->builtin = -1; out->native = 0;
    if (!kbm_valid_title_id(tid)) return 0;
    uint32_t prefix;
    if (!strncmp(tid, "PPSA", 4)) prefix = 0;
    else if (!strncmp(tid, "CUSA", 4)) prefix = 1;
    else return 0;
    uint32_t key = prefix * 100000u + (uint32_t)atoi(tid + 4);
    int lo = 0, hi = KBM_TITLE_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        uint32_t k = KBM_TITLES[mid].key;
        if (k == key) {
            const KbmConceptEntry *ce = &KBM_CONCEPTS[KBM_TITLES[mid].concept];
            out->known = 1;
            out->name = KBM_CONCEPT_NAMES + ce->name_off;
            out->builtin = ce->profile;
            out->native = ce->native;
            return 1;
        }
        if (k < key) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ lookups */
KbmProfile *kbm_config_profile(KbmConfig *c, const char *id) {
    if (!id) return NULL;
    for (int i = 0; i < c->n_profiles; ++i) if (!strcmp(c->p[i].id, id)) return &c->p[i];
    return NULL;
}
const KbmProfile *kbm_config_profile_c(const KbmConfig *c, const char *id) {
    return kbm_config_profile((KbmConfig *)c, id);
}
KbmAction *kbm_profile_action(KbmProfile *p, const char *id) {
    if (!p || !id) return NULL;
    for (int i = 0; i < p->n; ++i) if (!strcmp(p->a[i].id, id)) return &p->a[i];
    return NULL;
}

int kbm_valid_title_id(const char *s) {
    if (!s || strlen(s) != 9) return 0;
    for (int i = 0; i < 4; ++i) if (s[i] < 'A' || s[i] > 'Z') return 0;
    for (int i = 4; i < 9; ++i) if (s[i] < '0' || s[i] > '9') return 0;
    return 1;
}
int kbm_valid_profile_id(const KbmConfig *c, const char *s) { return kbm_config_profile_c(c, s) != NULL; }

const char *kbm_config_title_target(const KbmConfig *c, const char *tid) {
    if (!tid || !*tid) return NULL;
    for (int i = 0; i < c->n_titles; ++i) if (!strcmp(c->titles[i].tid, tid)) return c->titles[i].target;
    return NULL;
}

int kbm_config_set_title(KbmConfig *c, const char *tid, const char *target) {
    if (!kbm_valid_title_id(tid)) return -1;
    int remove = !target || !*target || !strcmp(target, "default") || !strcmp(target, "auto");
    if (!remove && strcmp(target, "native") && !kbm_valid_profile_id(c, target)) return -1;
    for (int i = 0; i < c->n_titles; ++i) {
        if (!strcmp(c->titles[i].tid, tid)) {
            if (remove) { c->titles[i] = c->titles[--c->n_titles]; return 0; }
            copy_str(c->titles[i].target, sizeof(c->titles[i].target), target);
            return 0;
        }
    }
    if (remove) return 0;
    if (c->n_titles >= KBM_MAX_TITLES) return -1;
    copy_str(c->titles[c->n_titles].tid, sizeof(c->titles[0].tid), tid);
    copy_str(c->titles[c->n_titles].target, sizeof(c->titles[0].target), target);
    ++c->n_titles;
    return 0;
}

void kbm_config_resolve(const KbmConfig *c, const char *tid, KbmResolved *r) {
    memset(r, 0, sizeof(*r));
    kbm_title_lookup(tid, &r->info);
    const KbmProfile *ap = NULL;
    const char *asrc = "none";
    for (int i = 0; tid && *tid && !ap && i < c->n_profiles; ++i)      /* custom profile made for this Title ID */
        for (int t = 0; t < c->p[i].n_tids; ++t)
            if (!strcmp(c->p[i].tids[t], tid)) { ap = &c->p[i]; asrc = "custom"; break; }
    if (ap) {
    } else if (r->info.builtin >= 0 && r->info.builtin < c->n_profiles) {
        ap = &c->p[r->info.builtin];
        asrc = ap->kind == 0 ? "game" : "template";
    } else if (!tid || !*tid) {
        /* no game running: PS5 home screen, library, store... */
        ap = kbm_config_profile_c(c, "ps_menu");
        asrc = "menu";
        if (!ap) { ap = kbm_config_profile_c(c, c->default_profile); asrc = "none"; }
        if (!ap) ap = &c->p[0];
    } else {
        ap = kbm_config_profile_c(c, c->default_profile);
        if (!ap) ap = &c->p[0];
        asrc = "default";
    }
    r->auto_p = ap;
    r->p = ap;
    r->source = asrc;
    const char *rule = kbm_config_title_target(c, tid);
    if (rule && !strcmp(rule, "native")) { r->native = 1; r->source = "native"; return; }
    const KbmProfile *rp = rule ? kbm_config_profile_c(c, rule) : NULL;
    if (rp) { r->p = rp; r->source = "rule"; return; }
    if (r->info.native) {
        if (c->auto_native) { r->native = 1; r->source = "auto_native"; }
        else r->native_suggested = 1;
    }
}

int kbm_config_title_is_native(const KbmConfig *c, const char *tid) {
    KbmResolved r; kbm_config_resolve(c, tid, &r);
    return r.native;
}

const KbmProfile *kbm_config_profile_for(const KbmConfig *c, const char *tid) {
    KbmResolved r; kbm_config_resolve(c, tid, &r);
    return r.p;
}

int kbm_config_effective_hz(const KbmConfig *c) {
    return (c->inject_hz == 60 || c->inject_hz == 120 || c->inject_hz == 250) ? c->inject_hz : 250;
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
void kbm_profile_clamp(KbmProfile *p) {
    p->sens = clampi(p->sens, 1, 50);
    p->raw_sens = clampi(p->raw_sens, 1, 50);
    p->raw_cm360_x10 = clampi(p->raw_cm360_x10 ? p->raw_cm360_x10 : 250, 10, 1000);
    p->shift_mode = clampi(p->shift_mode, 0, 2);
    p->analog_sat_cps = clampi(p->analog_sat_cps ? p->analog_sat_cps : 3000, 500, 12000);
    p->mouse_dpi = clampi(p->mouse_dpi, 100, 32000);
    p->yratio = clampi(p->yratio, 25, 400);
    p->smooth_ms = clampi(p->smooth_ms, 4, 60);
    p->deadzone = clampi(p->deadzone, 0, 90);
    p->curve = clampi(p->curve, 0, 100);
    p->anti_jitter = clampi(p->anti_jitter, 0, 2);
    p->y_stabilize = clampi(p->y_stabilize, 0, 100);
    p->mouse_bias_x_milli = clampi(p->mouse_bias_x_milli, -2000, 2000);
    p->mouse_bias_y_milli = clampi(p->mouse_bias_y_milli, -2000, 2000);
    p->mouse_noise_milli = clampi(p->mouse_noise_milli, 0, 3000);
    p->invert_y = p->invert_y ? 1 : 0;
    p->ads_pct = clampi(p->ads_pct ? p->ads_pct : 100, 10, 400);
    p->scope_pct = clampi(p->scope_pct ? p->scope_pct : 100, 10, 400);
    p->vehicle_pct = clampi(p->vehicle_pct ? p->vehicle_pct : 100, 10, 400);
    p->pedal_accel_ms = clampi(p->pedal_accel_ms, 0, 400);
    p->pedal_brake_ms = clampi(p->pedal_brake_ms, 0, 400);
}

/* For each layer: a key bound by an action of that layer uses only those
 * actions; otherwise it uses the actions marked BOTH (movement, PS, pause...). */
void kbm_profile_to_mapping(const KbmProfile *p, KbmMapping *m) {
    kbm_mapping_defaults(m);
    m->sens = p->sens; m->raw_sens = p->raw_sens; m->raw_cm360_x10 = p->raw_cm360_x10; m->shift_mode = p->shift_mode; m->analog_sat_cps = p->analog_sat_cps; m->mouse_dpi = p->mouse_dpi; m->yratio = p->yratio; m->smooth_ms = p->smooth_ms;
    m->deadzone = p->deadzone; m->invert_y = p->invert_y;
    m->curve = p->curve;
    m->anti_jitter = p->anti_jitter; m->y_stabilize = p->y_stabilize;
    m->mouse_bias_x_milli = p->mouse_bias_x_milli; m->mouse_bias_y_milli = p->mouse_bias_y_milli;
    m->mouse_noise_milli = p->mouse_noise_milli;
    m->pedal_accel_ms = p->pedal_accel_ms; m->pedal_brake_ms = p->pedal_brake_ms;
    m->ads_pct = p->ads_pct; m->scope_pct = p->scope_pct; m->vehicle_pct = p->vehicle_pct;
    m->mouse_dpad = p->mouse_dpad; m->ads_scroll_zoom = !strcmp(p->id,"gta6") || !strcmp(p->id,"gta5"); m->end_manual_only = !strcmp(p->id,"gta6");
    static uint64_t spec[KBM_LAYER_MAX + 1][256], both[256]; /* index = layer (2 unused: BOTH) */
    static uint8_t bound[KBM_LAYER_MAX + 1][256];
    memset(spec, 0, sizeof(spec)); memset(both, 0, sizeof(both)); memset(bound, 0, sizeof(bound));
    for (int i = 0; i < p->n; ++i) {
        const KbmAction *a = &p->a[i];
        int L = a->layer <= KBM_LAYER_MAX ? a->layer : KBM_LAYER_FOOT;
        if (L != KBM_LAYER_FOOT && L != KBM_LAYER_BOTH) { m->has_layers = 1; m->layers |= KBM_LAYER_BIT(L); }
        for (int s = 0; s < 2; ++s) {
            uint8_t k = a->key[s];
            if (!k || kbm_key_reserved(k)) continue;
            if (a->mod == KBM_MOD_CTRL || a->mod == KBM_MOD_SHIFT) {
                /* v32 chord: never enters the plain layer tables, so
                 * Ctrl+Tab cannot also fire Tab (weapon wheel). */
                uint64_t *tab = a->mod == KBM_MOD_CTRL ? m->chord_ctrl : m->chord_shift;
                uint16_t *lays = a->mod == KBM_MOD_CTRL ? m->chord_ctrl_layers
                                                        : m->chord_shift_layers;
                tab[k] |= a->out;
                lays[k] = (uint16_t)(lays[k] | KBM_LAYER_BIT(L));
                continue;
            }
            if (L == KBM_LAYER_BOTH) both[k] |= a->out;
            else { spec[L][k] |= a->out; bound[L][k] = 1; }
        }
    }
    for (int k = 0; k < 256; ++k) {
        m->out[k]      = bound[KBM_LAYER_FOOT][k]    ? spec[KBM_LAYER_FOOT][k]    : both[k];
        m->out_veh[k]  = bound[KBM_LAYER_VEHICLE][k] ? spec[KBM_LAYER_VEHICLE][k] : both[k];
        m->out_bike[k] = bound[KBM_LAYER_BIKE][k]    ? spec[KBM_LAYER_BIKE][k]    : both[k];
        m->out_air[k]  = bound[KBM_LAYER_AIR][k]     ? spec[KBM_LAYER_AIR][k]     : both[k];
        /* v22 moto = vehicle base overridden by moto actions (lean etc.);
         * passenger = both base only, never the driver table, so W/S can
         * never inherit R2/L2.  A bound NONE action (spec 0) still counts
         * as bound and blocks the fallback. */
        m->out_moto[k] = bound[KBM_LAYER_MOTO][k]    ? spec[KBM_LAYER_MOTO][k]
                       : bound[KBM_LAYER_VEHICLE][k] ? spec[KBM_LAYER_VEHICLE][k] : both[k];
        m->out_passenger[k] = bound[KBM_LAYER_PASSENGER][k] ? spec[KBM_LAYER_PASSENGER][k] : both[k];
        /* v32: swim/parachute/map inherit only BOTH (never foot fire/
         * reload, never driver triggers); boat inherits the vehicle
         * table (radio/trunk/...) overridden by boat actions, and a
         * bound NONE (Space handbrake) blocks the vehicle fallback. */
        m->out_swim[k]      = bound[KBM_LAYER_SWIM][k]      ? spec[KBM_LAYER_SWIM][k]      : both[k];
        m->out_parachute[k] = bound[KBM_LAYER_PARACHUTE][k] ? spec[KBM_LAYER_PARACHUTE][k] : both[k];
        m->out_map[k]       = bound[KBM_LAYER_MAP][k]       ? spec[KBM_LAYER_MAP][k]       : both[k];
        m->out_boat[k] = bound[KBM_LAYER_BOAT][k]    ? spec[KBM_LAYER_BOAT][k]
                       : bound[KBM_LAYER_VEHICLE][k] ? spec[KBM_LAYER_VEHICLE][k] : both[k];
    }
}

int kbm_profile_has_layers(const KbmProfile *p) {   /* KBM_LAYER_BIT() mask of vehicle modes, 0 = none */
    unsigned m = 0;
    for (int i = 0; i < p->n; ++i) {
        int L = p->a[i].layer;
        if (L != KBM_LAYER_FOOT && L != KBM_LAYER_BOTH && L >= 0 && L <= KBM_LAYER_MAX)
            m |= KBM_LAYER_BIT(L);
    }
    return (int)m;
}

/* ------------------------------------------------------------------ out names */
static const struct { uint64_t bit; const char *name; } OUTS[] = {
    {KBM_OUT_LS_UP,"LS_UP"},{KBM_OUT_LS_DOWN,"LS_DOWN"},{KBM_OUT_LS_LEFT,"LS_LEFT"},{KBM_OUT_LS_RIGHT,"LS_RIGHT"},
    {KBM_BTN_CROSS,"CROSS"},{KBM_BTN_CIRCLE,"CIRCLE"},{KBM_BTN_SQUARE,"SQUARE"},{KBM_BTN_TRIANGLE,"TRIANGLE"},
    {KBM_BTN_L1,"L1"},{KBM_BTN_R1,"R1"},{KBM_BTN_L2,"L2"},{KBM_BTN_R2,"R2"},{KBM_BTN_L3,"L3"},{KBM_BTN_R3,"R3"},
    {KBM_BTN_OPTIONS,"OPTIONS"},{KBM_BTN_TOUCH,"TOUCHPAD"},{KBM_BTN_PS,"PS"},{KBM_BTN_CREATE,"CREATE"},
    {KBM_BTN_UP,"DPAD_UP"},{KBM_BTN_DOWN,"DPAD_DOWN"},{KBM_BTN_LEFT,"DPAD_LEFT"},{KBM_BTN_RIGHT,"DPAD_RIGHT"},
    {KBM_OUT_MODE_TOGGLE,"MODE_TOGGLE"},{KBM_OUT_MODE_CYCLE,"MODE_CYCLE"},
    {KBM_OUT_WEAPON_PREV,"WEAPON_PREV"},{KBM_OUT_WEAPON_NEXT,"WEAPON_NEXT"},
    {KBM_OUT_SLOT_1,"SLOT_1"},{KBM_OUT_SLOT_2,"SLOT_2"},{KBM_OUT_SLOT_3,"SLOT_3"},{KBM_OUT_SLOT_4,"SLOT_4"},
    {KBM_OUT_SLOT_5,"SLOT_5"},{KBM_OUT_SLOT_6,"SLOT_6"},{KBM_OUT_SLOT_7,"SLOT_7"},{KBM_OUT_SLOT_8,"SLOT_8"},
    {KBM_OUT_HOLD_TOUCHPAD,"HOLD_TOUCHPAD"},{KBM_OUT_HOLD_DPAD_LEFT,"HOLD_DPAD_LEFT"},{KBM_OUT_HOLD_SOCIAL,"HOLD_SOCIAL"},{KBM_OUT_HOLD_DPAD_DOWN,"HOLD_DPAD_DOWN"},{KBM_OUT_HOLD_L1_R1,"HOLD_L1_R1"},{KBM_OUT_CAMERA_MACRO,"CAMERA_MACRO"},{KBM_OUT_PULSE_L1,"PULSE_L1"},{KBM_OUT_HOLD_DPAD_RIGHT,"HOLD_DPAD_RIGHT"},{KBM_OUT_HOLD_DPAD_UP,"HOLD_DPAD_UP"},{KBM_OUT_RUN_PULSE,"RUN_PULSE"},{KBM_OUT_HOLD_CHAR_SWITCH,"HOLD_CHAR_SWITCH"},{KBM_OUT_HOLD_DPAD_DOWN_TAP,"HOLD_DPAD_DOWN_TAP"},{KBM_OUT_TAP_SCAN_HOLD_SUBOPTIONS,"TAP_SCAN_HOLD_SUBOPTIONS"},{KBM_OUT_TAP_THROW_HOLD_INSPECT,"TAP_THROW_HOLD_INSPECT"},
};
/* "CROSS+L1" -> bits. 0 if any part is unknown (or empty). */
uint64_t kbm_out_parse(const char *s) {
    uint64_t m = 0;
    char part[32];
    while (s && *s) {
        size_t n = strcspn(s, "+");
        if (!n || n >= sizeof(part)) return 0;
        memcpy(part, s, n); part[n] = 0;
        uint64_t bit = 0;
        for (size_t i = 0; i < sizeof(OUTS) / sizeof(OUTS[0]) && !bit; ++i) if (!strcmp(OUTS[i].name, part)) bit = OUTS[i].bit;
        if (!bit && !strcmp(part, "MODE")) bit = KBM_OUT_MODE_TOGGLE;
        if (!bit) return 0;
        m |= bit;
        s += n; if (*s == '+') ++s;
    }
    return m;
}
const char *kbm_out_describe(uint64_t out, char *buf, size_t n) {
    size_t len = 0;
    if (n) buf[0] = 0;
    for (size_t i = 0; i < sizeof(OUTS) / sizeof(OUTS[0]); ++i) {
        if (!(out & OUTS[i].bit)) continue;
        int w = snprintf(buf + len, n > len ? n - len : 0, "%s%s", len ? "+" : "", OUTS[i].name);
        if (w < 0 || (size_t)w >= n - len) break;
        len += (size_t)w;
    }
    return buf;
}


/* ------------------------------------------------------------------ v16 repair */
static void repair_note(char *msg, size_t n, const char *what) {
    if (!msg || !n) return;
    size_t len = strlen(msg);
    if (len) snprintf(msg + len, n - len, "; %s", what);
    else snprintf(msg, n, "%s", what);
}
static int key_taken_layer(const KbmProfile *p, uint8_t key, int layer, const KbmAction *skip) {
    for (int i = 0; i < p->n; ++i) {
        const KbmAction *a = &p->a[i];
        if (a == skip || a->mod) continue; /* v32 chord keys are not plain binds */
        if (a->layer != layer && a->layer != KBM_LAYER_BOTH) continue;
        if (a->key[0] == key || a->key[1] == key) return 1;
    }
    return 0;
}
int kbm_profile_repair_gta6(KbmProfile *p, char *msg, size_t n) {
    return kbm_profile_repair_gta6_mode(p, msg, n, 0, 0);
}
int kbm_profile_repair_gta6_mode(KbmProfile *p, char *msg, size_t n, int one_shot, int v18_one_shot) {
    if (msg && n) msg[0] = 0;
    if (!p || strcmp(p->id, "gta6")) return 0;
    int repairs = 0;
    /* v18 interaction semantics, one-shot for known old defaults only:
     * focus V -> Caps, melee/threaten R -> V (R becomes reload), trunk
     * T -> freed for Talk (Y sub-options already covers trunk).  A
     * deliberate remap to other keys is left alone; after v18 the
     * user's own choices stick.  Runs before the merge so the new
     * reload/talk actions land on R/T instead of entering unbound. */
    if (v18_one_shot) {
        KbmAction *focus = kbm_profile_action(p, "focus");
        KbmAction *melee = kbm_profile_action(p, "melee");
        KbmAction *trunk = kbm_profile_action(p, "veh_trunk");
        if (focus && (focus->key[0] == KBM_KEY_V || focus->key[1] == KBM_KEY_V) &&
            !key_taken_layer(p, KBM_KEY_CAPSLOCK, KBM_LAYER_FOOT, focus)) {
            for (int sl = 0; sl < 2; ++sl) if (focus->key[sl] == KBM_KEY_V) focus->key[sl] = KBM_KEY_CAPSLOCK;
            focus->layer = KBM_LAYER_FOOT; ++repairs;
            repair_note(msg, n, "foco saiu do V para Caps");
        }
        if (melee && (melee->key[0] == KBM_KEY_R || melee->key[1] == KBM_KEY_R) &&
            !key_taken_layer(p, KBM_KEY_V, KBM_LAYER_FOOT, melee)) {
            for (int sl = 0; sl < 2; ++sl) if (melee->key[sl] == KBM_KEY_R) melee->key[sl] = KBM_KEY_V;
            melee->layer = KBM_LAYER_FOOT; ++repairs;
            repair_note(msg, n, "ameacar/golpe saiu do R para V; R virou recarregar");
        }
        if (trunk && trunk->layer == KBM_LAYER_BOTH &&
            (trunk->key[0] == KBM_KEY_T || trunk->key[1] == KBM_KEY_T)) {
            trunk->layer = KBM_LAYER_VEHICLE; ++repairs;
            repair_note(msg, n, "T virou Talk a pe; porta-malas segurar T so no carro");
        }
    }
    /* v22: arrows are D-pad/phone, never movement.  RIGHT in particular
     * was stuck on move_right (LS_RIGHT) after v21 unbound it from
     * partner, breaking D-pad right on foot and steering the car.
     * Strip arrows from move_* and RIGHT from partner actions (G hold
     * is the only HOLD_DPAD_RIGHT) before merging dpad_right, so the
     * new action can take RIGHT.  Deliberate WASD/ESDF remaps stay. */
    {
        static const struct { const char *id; uint8_t arrow; } MVAR[4] = {
            {"move_up", KBM_KEY_UP}, {"move_down", KBM_KEY_DOWN},
            {"move_left", KBM_KEY_LEFT}, {"move_right", KBM_KEY_RIGHT}};
        for (int i = 0; i < 4; ++i) {
            KbmAction *a = kbm_profile_action(p, MVAR[i].id);
            if (!a) continue;
            for (int sl = 0; sl < 2; ++sl)
                if (a->key[sl] == MVAR[i].arrow) {
                    a->key[sl] = 0; ++repairs;
                    repair_note(msg, n, "setas viraram D-pad/celular, nao movimento (v22)");
                }
        }
        static const char *partner_ids[] = {"partner", "veh_partner", "bike_partner",
                                            "moto_partner", "pass_partner"};
        for (size_t i = 0; i < sizeof(partner_ids) / sizeof(partner_ids[0]); ++i) {
            KbmAction *a = kbm_profile_action(p, partner_ids[i]);
            if (!a) continue;
            for (int sl = 0; sl < 2; ++sl)
                if (a->key[sl] == KBM_KEY_RIGHT) {
                    a->key[sl] = 0; ++repairs;
                    repair_note(msg, n, "G segurado exclusivo p/ parceiro; seta direita = D-pad (v22)");
                }
        }
        KbmAction *dr = kbm_profile_action(p, "dpad_right");
        if (dr && (dr->out != KBM_BTN_RIGHT || dr->layer != KBM_LAYER_FOOT)) {
            dr->out = KBM_BTN_RIGHT; dr->layer = KBM_LAYER_FOOT; ++repairs;
            repair_note(msg, n, "seta direita = D-pad direito toque curto (v22)");
        }
    }
    /* Old custom gta6 profile: merge actions it predates (scroll weapon,
     * numbers, radio, sub-options...) from the built-in.  Existing actions
     * keep the user's keys/output/layer exactly. */
    int merged = 0;
    for (int bi = 0; bi < KBM_BUILTIN_COUNT; ++bi) {
        if (strcmp(KBM_BUILTIN[bi].id, "gta6")) continue;
        const KbmBuiltinProfile *d = &KBM_BUILTIN[bi];
        for (int i = 0; i < d->n && p->n < KBM_MAX_ACTIONS; ++i) {
            if (kbm_profile_action(p, d->a[i].id)) continue;
            KbmAction *a = &p->a[p->n++];
            copy_str(a->id, sizeof(a->id), d->a[i].id);
            a->label = d->a[i].label; a->label_en = d->a[i].label_en;
            a->out = d->a[i].out; a->layer = d->a[i].layer; a->mod = d->a[i].mod;
            a->key[0] = kbm_key_reserved(d->a[i].k1) ? 0 : d->a[i].k1;
            a->key[1] = kbm_key_reserved(d->a[i].k2) ? 0 : d->a[i].k2;
            for (int sl = 0; sl < 2; ++sl) {
                if (!a->key[sl] || !a->out || a->mod) continue; /* NONE blockers + v32 chords keep their key */
                /* A vehicle/moto/passenger/bike/air action intentionally
                 * overrides a BOTH action on the same key (W accel over
                 * W move); only an exact-layer clash clears the key. */
                int clash = (a->layer == KBM_LAYER_FOOT || a->layer == KBM_LAYER_BOTH)
                    ? key_taken_layer(p, a->key[sl], a->layer, a) : 0;
                if (!clash && a->layer != KBM_LAYER_FOOT && a->layer != KBM_LAYER_BOTH)
                    for (int q = 0; q < p->n && !clash; ++q) {
                        const KbmAction *o = &p->a[q];
                        if (o != a && !o->mod && o->layer == a->layer &&
                            (o->key[0] == a->key[sl] || o->key[1] == a->key[sl])) clash = 1;
                    }
                if (clash) {
                    a->key[sl] = 0;
                    repair_note(msg, n, "acao nova entrou sem tecla (conflito no perfil antigo)");
                }
            }
            ++merged;
        }
        break;
    }
    if (merged) { repairs += merged; repair_note(msg, n, "acoes novas adicionadas ao perfil antigo (v32: natacao/paraquedas/barco/mapa/chords)"); }
    if (p->n >= KBM_MAX_ACTIONS) repair_note(msg, n, "perfil antigo lotado: nem toda acao nova coube");
    /* v21 semantics: E = Triangle pure (no L1/Triangle/Cross/L2 macro),
     * F = Triangle only and never switches layer, T = Talk, M = map. */
    {
        KbmAction *a = kbm_profile_action(p, "interact");
        if (a && (a->out != KBM_BTN_TRIANGLE || a->layer != KBM_LAYER_FOOT)) {
            a->out = KBM_BTN_TRIANGLE; a->layer = KBM_LAYER_FOOT; ++repairs;
            repair_note(msg, n, "E virou interagir/pegar triangulo puro (v21)");
        }
        KbmAction *v = kbm_profile_action(p, "vehicle");
        if (v && (v->out & KBM_OUT_MODE_TOGGLE)) {
            v->out &= ~KBM_OUT_MODE_TOGGLE; if (!v->out) v->out = KBM_BTN_TRIANGLE;
            ++repairs; repair_note(msg, n, "F nao troca mais de camada (END manual sem deteccao)");
        }
    }
    /* v18 run invariant: Shift must actually run (L3 + Cross pulses). */
    {
        KbmAction *a = kbm_profile_action(p, "run");
        if (a && (a->out != (KBM_BTN_L3 | KBM_OUT_RUN_PULSE) || a->layer != KBM_LAYER_FOOT)) {
            a->out = KBM_BTN_L3 | KBM_OUT_RUN_PULSE; a->layer = KBM_LAYER_FOOT; ++repairs;
            repair_note(msg, n, "Shift virou correr de verdade (segurar Shift + WASD)");
        }
    }
    /* Core movement invariant: move_* always left-stick, layer both. */
    static const struct { const char *id; uint64_t out; uint8_t key; const char *note; } MV[4] = {
        {"move_up", KBM_OUT_LS_UP, KBM_KEY_W, "W restaurado para frente"},
        {"move_down", KBM_OUT_LS_DOWN, KBM_KEY_S, "S restaurado para tras (nunca L2 a pe)"},
        {"move_left", KBM_OUT_LS_LEFT, KBM_KEY_A, "A restaurado para esquerda"},
        {"move_right", KBM_OUT_LS_RIGHT, KBM_KEY_D, "D restaurado para direita"}};
    for (int i = 0; i < 4; ++i) {
        KbmAction *a = kbm_profile_action(p, MV[i].id);
        if (!a) continue;
        if (a->out != MV[i].out || a->layer != KBM_LAYER_BOTH) {
            a->out = MV[i].out; a->layer = KBM_LAYER_BOTH; ++repairs;
            repair_note(msg, n, MV[i].note);
        }
        if (a->key[0] || a->key[1]) {
            /* v34: deliberate remap (ESDF/IJKL preset) is kept on every
             * load/import, not only one-shot migration. Movement wins
             * over a foot/both button action on the same key (E interact
             * would shadow E forward). Vehicle-layer keys stay. */
            for (int sl = 0; sl < 2; ++sl) {
                uint8_t k = a->key[sl];
                if (!k || k == MV[i].key || (k >= KBM_KEY_RIGHT && k <= KBM_KEY_UP)) continue;
                for (int q = 0; q < p->n; ++q) {
                    KbmAction *o = &p->a[q];
                    if (o == a || (o->layer != KBM_LAYER_FOOT && o->layer != KBM_LAYER_BOTH)) continue;
                    if (!strncmp(o->id, "move_", 5)) continue;
                    for (int os = 0; os < 2; ++os)
                        if (o->key[os] == k) {
                            /* swap to a freed WASD key instead of deleting */
                            static const uint8_t WASD[4] = {KBM_KEY_W, KBM_KEY_A, KBM_KEY_S, KBM_KEY_D};
                            o->key[os] = 0;
                            for (int w = 0; w < 4; ++w)
                                if (!key_taken_layer(p, WASD[w], o->layer, o)) { o->key[os] = WASD[w]; break; }
                            ++repairs;
                            repair_note(msg, n, "movimento tem prioridade; botao trocou para tecla WASD livre");
                        }
                }
            }
            continue;
        }
        /* Unbound movement: reclaim the core key only from a foot/both
         * action that stole it for a button (the S=L2 / S=conversa bug). */
        for (int q = 0; q < p->n; ++q) {
            KbmAction *o = &p->a[q];
            if (o == a || (o->layer != KBM_LAYER_FOOT && o->layer != KBM_LAYER_BOTH)) continue;
            for (int sl = 0; sl < 2; ++sl)
                if (o->key[sl] == MV[i].key) o->key[sl] = 0;
        }
        a->key[0] = MV[i].key; ++repairs; repair_note(msg, n, MV[i].note);
    }
    /* Unbound core actions get their PC default back if the key is free. */
    static const struct { const char *id; uint8_t key; const char *note; } CORE[] = {
        {"vehicle", KBM_KEY_F, "F restaurado (entrar/sair)"},
        {"mode", KBM_KEY_B, "B restaurado (modo veiculo)"},
        {"holster", KBM_KEY_TAB, "Tab restaurado (roda de armas)"},
        {"aim", KBM_KEY_MOUSE2, "RMB restaurado (mirar/L2)"},
        {"fire", KBM_KEY_MOUSE1, "LMB restaurado (atirar/R2)"},
        {"interact", KBM_KEY_E, "E restaurado (interagir)"},
        {"talk", KBM_KEY_T, "T restaurado (Talk/conversar)"},
        {"reload", KBM_KEY_R, "R restaurado (recarregar)"},
        {"melee", KBM_KEY_V, "V restaurado (ameacar/golpe)"},
        {"focus", KBM_KEY_CAPSLOCK, "Caps restaurado (foco)"},
        {"run", KBM_KEY_LSHIFT, "Shift restaurado (correr)"},
        {"crouch", KBM_KEY_LCTRL, "Ctrl restaurado (agachar); C olhar atras"},
        {"weapon_prev", KBM_KEY_WHEEL_DOWN, "scroll baixo restaurado (arma anterior)"},
        {"weapon_next", KBM_KEY_WHEEL_UP, "scroll cima restaurado (arma seguinte)"}};
    for (size_t i = 0; (one_shot || v18_one_shot || merged) && i < sizeof(CORE) / sizeof(CORE[0]); ++i) {
        KbmAction *a = kbm_profile_action(p, CORE[i].id);
        if (!a || a->key[0] || a->key[1]) continue;
        if (key_taken_layer(p, CORE[i].key, KBM_LAYER_FOOT, a)) continue;
        a->key[0] = CORE[i].key; ++repairs; repair_note(msg, n, CORE[i].note);
    }
    /* Old default scroll=zoom: only when this profile predated weapon
     * scroll (merged) or weapon scroll is bound to the wheel, zoom moves
     * to [ ] so one notch never does both. */
    KbmAction *wp = kbm_profile_action(p, "weapon_prev");
    KbmAction *wn = kbm_profile_action(p, "weapon_next");
    KbmAction *zi = kbm_profile_action(p, "zoom_in");
    KbmAction *zo = kbm_profile_action(p, "zoom_out");
    if ((one_shot || merged) && zi && wn && (wn->key[0] == KBM_KEY_WHEEL_UP || wn->key[1] == KBM_KEY_WHEEL_UP)) {
        for (int sl = 0; sl < 2; ++sl) if (zi->key[sl] == KBM_KEY_WHEEL_UP) {
            zi->key[sl] = key_taken_layer(p, KBM_KEY_RBRACKET, KBM_LAYER_FOOT, zi) ? 0 : KBM_KEY_RBRACKET;
            ++repairs; repair_note(msg, n, "zoom saiu do scroll para ]");
        }
    }
    if ((one_shot || merged) && zo && wp && (wp->key[0] == KBM_KEY_WHEEL_DOWN || wp->key[1] == KBM_KEY_WHEEL_DOWN)) {
        for (int sl = 0; sl < 2; ++sl) if (zo->key[sl] == KBM_KEY_WHEEL_DOWN) {
            zo->key[sl] = key_taken_layer(p, KBM_KEY_LBRACKET, KBM_LAYER_FOOT, zo) ? 0 : KBM_KEY_LBRACKET;
            ++repairs; repair_note(msg, n, "zoom saiu do scroll para [");
        }
    }
    return repairs;
}

/* ------------------------------------------------------------------ INI parse */
static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) ++s;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

static void parse_keys(KbmAction *a, char *v) {
    char *comma = strchr(v, ',');
    char *k2 = NULL;
    if (comma) { *comma = 0; k2 = trim(comma + 1); }
    int c1 = kbm_key_from_name(trim(v));
    int c2 = k2 ? kbm_key_from_name(k2) : 0;
    a->key[0] = (uint8_t)(c1 > 0 && !kbm_key_reserved((uint8_t)c1) ? c1 : 0);
    a->key[1] = (uint8_t)(c2 > 0 && !kbm_key_reserved((uint8_t)c2) ? c2 : 0);
}

static void parse_key_pair(uint8_t key[2], char *v) {
    char *comma = strchr(v, ',');
    char *k2 = NULL;
    if (comma) { *comma = 0; k2 = trim(comma + 1); }
    int c1 = kbm_key_from_name(trim(v));
    int c2 = k2 ? kbm_key_from_name(k2) : 0;
    key[0] = (uint8_t)(c1 > 0 && !kbm_key_reserved((uint8_t)c1) ? c1 : 0);
    key[1] = (uint8_t)(c2 > 0 && !kbm_key_reserved((uint8_t)c2) ? c2 : 0);
}

int kbm_config_parse(KbmConfig *c, const char *text) {
    char line[256];
    int applied = 0;
    enum { S_NONE, S_GLOBAL, S_TITLES, S_PROFILE } sec = S_NONE;
    KbmProfile *prof = NULL;
    int gta_has_raw = 0, saw_migrated = 0, saw_v16 = 0, saw_v18 = 0, saw_v20 = 0, saw_v21 = 0, saw_v22 = 0, saw_v27 = 0, gta_has_cm360 = 0, gta_has_shift = 0;
    const char *p = text;
    while (p && *p) {
        size_t i = 0;
        while (*p && *p != '\n') { if (i + 1 < sizeof(line)) line[i++] = *p; ++p; }
        if (*p == '\n') ++p;
        line[i] = 0;
        char *s = trim(line);
        if (!*s || *s == '#' || *s == ';') continue;
        if (*s == '[') {
            char *e = strchr(s, ']');
            if (!e) { sec = S_NONE; continue; }
            *e = 0; ++s;
            if (!strcmp(s, "global")) sec = S_GLOBAL;
            else if (!strcmp(s, "titles")) sec = S_TITLES;
            else if (!strncmp(s, "profile.", 8) && (prof = kbm_config_profile(c, s + 8))) sec = S_PROFILE;
            else sec = S_NONE;
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = trim(s), *v = trim(eq + 1);
        int iv = atoi(v);
        if (sec == S_GLOBAL) {
            if (!strcmp(k, "inject_hz")) c->inject_hz = iv;
            else if (!strcmp(k, "auto_activate")) c->auto_activate = iv ? 1 : 0;
            else if (!strcmp(k, "game_hooks")) c->game_hooks = iv ? 1 : 0;
            else if (!strcmp(k, "f12_toggle")) c->f12_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "wheel_ffb")) c->wheel_ffb = iv ? 1 : 0;
            else if (!strcmp(k, "wheel_spring")) c->wheel_spring = clampi(iv, 0, 100);
            else if (!strcmp(k, "wheel_car")) c->wheel_car = clampi(iv, 40, 1080);
            else if (!strcmp(k, "wheel_bike")) c->wheel_bike = clampi(iv, 40, 1080);
            else if (!strcmp(k, "wheel_air")) c->wheel_air = clampi(iv, 40, 1080);
            else if (!strcmp(k, "wheel_adz")) c->wheel_adz = clampi(iv, 0, 50);
            else if (!strcmp(k, "wheel_pedal_adz")) c->wheel_pedal_adz = clampi(iv, 0, 50);
            else if (!strcmp(k, "wheel_reverse")) c->wheel_reverse = iv ? 1 : 0;
            else if (!strcmp(k, "ds_auto_off")) c->ds_auto_off = iv ? 1 : 0;
            else if (!strcmp(k, "lan_input")) c->lan_input = iv ? 1 : 0;
            else if (!strcmp(k, "release_on_exit")) c->release_on_exit = iv ? 1 : 0;
            else if (!strcmp(k, "native_switch")) c->native_switch = iv ? 1 : 0;
            else if (!strcmp(k, "auto_native")) c->auto_native = iv ? 1 : 0;
            else if (!strcmp(k, "notify_mode")) c->notify_mode = iv ? 1 : 0;
            else if (!strcmp(k, "prompt_icons_mode")) c->prompt_icons_mode = clampi(iv, 0, 3);
            else if (!strcmp(k, "prompt_icons_stage")) c->prompt_icons_stage = clampi(iv, 0, 7);
            else if (!strcmp(k, "prompt_icons_enabled")) c->prompt_icons_enabled = iv ? 1 : 0;
            else if (!strcmp(k, "prompt_icons_experimental")) c->prompt_icons_experimental = iv ? 1 : 0;
            else if (!strcmp(k, "prompt_icons_backup_confirmed")) c->prompt_icons_backup_confirmed = iv ? 1 : 0;
            else if (!strcmp(k, "idle_exit_min")) c->idle_exit_min = iv < 0 ? 0 : (iv > 240 ? 240 : iv);
            else if (!strcmp(k, "open_settings_on_launch")) c->open_settings_on_launch = iv ? 1 : 0;
            else if (!strcmp(k, "lang")) c->lang = kbm_lang_from_code(v);
            else if (!strcmp(k, "menu_hotkey")) c->menu_hotkey = kbm_menu_hotkey_from_code(v);
            else if (!strcmp(k, "keyboard_layout")) c->keyboard_layout = kbm_layout_from_code(v);
            else if (!strcmp(k, "layout_mnemonics")) c->layout_mnemonics = kbm_mnemonics_from_code(v);
            else if (!strcmp(k, "anti_judder")) c->anti_judder = iv ? 1 : 0;
            else if (!strcmp(k, "tv_readable")) c->tv_readable = iv ? 1 : 0;
            else if (!strcmp(k, "aim_toggle")) c->aim_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "sprint_toggle")) c->sprint_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "walk_toggle")) c->walk_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "crouch_toggle")) c->crouch_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "weapon_wheel_toggle")) c->weapon_wheel_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "cruise_toggle")) c->cruise_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "brake_toggle")) c->brake_toggle = iv ? 1 : 0;
            else if (!strcmp(k, "luna_v15_migrated")) { c->luna_v15_migrated = iv ? 1 : 0; saw_migrated = 1; }
            else if (!strcmp(k, "luna_v16_migrated")) { c->luna_v16_migrated = iv ? 1 : 0; saw_v16 = 1; }
            else if (!strcmp(k, "luna_v18_migrated")) { c->luna_v18_migrated = iv ? 1 : 0; saw_v18 = 1; }
            else if (!strcmp(k, "luna_v20_migrated")) { c->luna_v20_migrated = iv ? 1 : 0; saw_v20 = 1; }
            else if (!strcmp(k, "luna_v21_migrated")) { c->luna_v21_migrated = iv ? 1 : 0; saw_v21 = 1; }
            else if (!strcmp(k, "luna_v22_migrated")) { c->luna_v22_migrated = iv ? 1 : 0; saw_v22 = 1; }
            else if (!strcmp(k, "luna_v27_migrated")) { c->luna_v27_migrated = iv ? 1 : 0; saw_v27 = 1; }
            else if (!strcmp(k, "pointer_sens")) c->pointer_sens = iv < 1 ? 1 : (iv > 50 ? 50 : iv);
            else if (!strcmp(k, "default_profile") && kbm_valid_profile_id(c, v))
                copy_str(c->default_profile, sizeof(c->default_profile), v);
            else continue;
            ++applied;
        } else if (sec == S_TITLES) {
            if (kbm_config_set_title(c, k, v) == 0) ++applied;
        } else if (sec == S_PROFILE && prof) {
            if (!strcmp(k, "sens")) prof->sens = iv;
            else if (!strcmp(k, "raw_sens")) { prof->raw_sens = iv; if (!strcmp(prof->id, "gta6")) gta_has_raw = 1; }
            else if (!strcmp(k, "raw_cm360_x10")) { prof->raw_cm360_x10 = iv; if (!strcmp(prof->id, "gta6")) gta_has_cm360 = 1; }
            else if (!strcmp(k, "shift_mode")) { prof->shift_mode = iv; if (!strcmp(prof->id, "gta6")) gta_has_shift = 1; }
            else if (!strcmp(k, "analog_sat_cps")) prof->analog_sat_cps = iv;
            else if (!strcmp(k, "mouse_dpi")) prof->mouse_dpi = iv;
            else if (!strcmp(k, "yratio")) prof->yratio = iv;
            else if (!strcmp(k, "smooth_ms")) prof->smooth_ms = iv;
            else if (!strcmp(k, "deadzone")) prof->deadzone = iv;
            else if (!strcmp(k, "curve")) prof->curve = iv;
            else if (!strcmp(k, "anti_jitter")) prof->anti_jitter = iv;
            else if (!strcmp(k, "y_stabilize")) prof->y_stabilize = iv;
            else if (!strcmp(k, "mouse_bias_x_milli")) prof->mouse_bias_x_milli = iv;
            else if (!strcmp(k, "mouse_bias_y_milli")) prof->mouse_bias_y_milli = iv;
            else if (!strcmp(k, "mouse_noise_milli")) prof->mouse_noise_milli = iv;
            else if (!strcmp(k, "invert_y")) prof->invert_y = iv;
            else if (!strcmp(k, "ads_pct")) prof->ads_pct = iv;
            else if (!strcmp(k, "scope_pct")) prof->scope_pct = iv;
            else if (!strcmp(k, "vehicle_pct")) prof->vehicle_pct = iv;
            else if (!strcmp(k, "pedal_accel_ms")) prof->pedal_accel_ms = iv;
            else if (!strcmp(k, "pedal_brake_ms")) prof->pedal_brake_ms = iv;
            else if (!strcmp(k, "binding_preset")) copy_str(prof->binding_preset, sizeof(prof->binding_preset), v);
            else if (!strcmp(k, "binding_backup_valid")) prof->binding_backup_valid = iv ? 1 : 0;
            else if (!strcmp(k, "binding_backup_seq")) prof->binding_backup_seq = iv < 0 ? 0 : iv;
            else if (!strcmp(k, "binding_backup_reason")) copy_str(prof->binding_backup_reason, sizeof(prof->binding_backup_reason), v);
            else if (!strcmp(k, "binding_backup_preset")) copy_str(prof->binding_backup_preset, sizeof(prof->binding_backup_preset), v);
            else if (!strncmp(k, "backup_key.", 11)) {
                KbmAction *a = kbm_profile_action(prof, k + 11);
                if (!a) continue;
                parse_key_pair(prof->binding_backup_key[a - prof->a], v);
            }
            else if (!strncmp(k, "key.", 4)) {
                KbmAction *a = kbm_profile_action(prof, k + 4);
                if (!a) continue;
                parse_keys(a, v);
            } else continue;
            kbm_profile_clamp(prof);
            ++applied;
        }
    }
    {
        KbmProfile *g = kbm_config_profile(c, "gta6");
        int ns, nr;
        if (g && kbm_luna_migrate_gta_sens(g->sens, g->raw_sens, gta_has_raw,
                                           saw_migrated ? c->luna_v15_migrated : 0, &ns, &nr)) {
            g->sens = ns; g->raw_sens = nr; c->sens_migration_applied = 1;
        }
        c->luna_v15_migrated = 1;
        /* v16 one-shot: mode notifications on (old config wrote notify_mode=0
         * even when never chosen), C becomes crouch (was look-back), and
         * known-broken GTA binds are repaired.  After v16 the user's own
         * choices stick. */
        if (!saw_v16) {
            if (!c->notify_mode) {
                c->notify_mode = 1;
                c->input_repair_applied = 1;
                repair_note(c->input_repair_msg, sizeof(c->input_repair_msg),
                            "aviso de modo a pe/veiculo ligado");
            }
            if (g) {
                KbmAction *crouch = kbm_profile_action(g, "crouch");
                KbmAction *look = kbm_profile_action(g, "look_back");
                if (crouch && look && crouch->key[0] != KBM_KEY_C && crouch->key[1] != KBM_KEY_C &&
                    (look->key[0] == KBM_KEY_C || look->key[1] == KBM_KEY_C)) {
                    for (int sl = 0; sl < 2; ++sl) if (look->key[sl] == KBM_KEY_C) look->key[sl] = 0;
                    if (!look->key[0] && !look->key[1] &&
                        !key_taken_layer(g, KBM_KEY_MOUSE4, KBM_LAYER_FOOT, look))
                        look->key[0] = KBM_KEY_MOUSE4;
                    if (!crouch->key[1]) crouch->key[1] = KBM_KEY_C;
                    else if (!crouch->key[0]) crouch->key[0] = KBM_KEY_C;
                    c->input_repair_applied = 1;
                    repair_note(c->input_repair_msg, sizeof(c->input_repair_msg),
                                "C virou agachar (Ctrl tambem); olhar atras no Mouse4");
                }
            }
        }
        if (g && !saw_v20) {
            /* v20 GTA V logical map, known old defaults only. */
            KbmAction *wp=kbm_profile_action(g,"weapon_prev"),*wn=kbm_profile_action(g,"weapon_next");
            if (wp&&wn&&(wp->key[0]==KBM_KEY_WHEEL_UP||wp->key[1]==KBM_KEY_WHEEL_UP)&&
                (wn->key[0]==KBM_KEY_WHEEL_DOWN||wn->key[1]==KBM_KEY_WHEEL_DOWN)) {
                for(int sl=0;sl<2;sl++){if(wp->key[sl]==KBM_KEY_WHEEL_UP)wp->key[sl]=KBM_KEY_WHEEL_DOWN;
                                        if(wn->key[sl]==KBM_KEY_WHEEL_DOWN)wn->key[sl]=KBM_KEY_WHEEL_UP;}
                c->input_repair_applied=1;repair_note(c->input_repair_msg,sizeof(c->input_repair_msg),"scroll direcao GTA V: cima seguinte/zoom, baixo anterior");
            }
            KbmAction *phone=kbm_profile_action(g,"phone"),*pause=kbm_profile_action(g,"pause");
            if(phone&&(phone->key[0]==KBM_KEY_P||phone->key[1]==KBM_KEY_P)){
                for(int sl=0;sl<2;sl++)if(phone->key[sl]==KBM_KEY_P)phone->key[sl]=KBM_KEY_UP;
                if(pause&&!pause->key[1])pause->key[1]=KBM_KEY_P;
                c->input_repair_applied=1;repair_note(c->input_repair_msg,sizeof(c->input_repair_msg),"P virou pausa; celular na seta cima");
            }
            KbmAction *crouch=kbm_profile_action(g,"crouch"),*look=kbm_profile_action(g,"look_back");
            if(crouch&&look&&(crouch->key[0]==KBM_KEY_C||crouch->key[1]==KBM_KEY_C)){
                for(int sl=0;sl<2;sl++)if(crouch->key[sl]==KBM_KEY_C)crouch->key[sl]=0;
                if(!look->key[0])look->key[0]=KBM_KEY_C;else if(!look->key[1])look->key[1]=KBM_KEY_C;
                c->input_repair_applied=1;repair_note(c->input_repair_msg,sizeof(c->input_repair_msg),"C virou olhar atras; Ctrl agacha");
            }
            KbmAction *trunk=kbm_profile_action(g,"veh_trunk");
            if(trunk&&(trunk->key[0]==0x17||trunk->key[1]==0x17)){
                for(int sl=0;sl<2;sl++)if(trunk->key[sl]==0x17)trunk->key[sl]=0x18;
                c->input_repair_applied=1;repair_note(c->input_repair_msg,sizeof(c->input_repair_msg),"porta-malas/menu veiculo no U; T Talk no carro");
            }
            const char *fids[2]={"bike_focus","air_focus"};
            for(int i=0;i<2;i++){KbmAction *f=kbm_profile_action(g,fids[i]);
                if(f&&(f->key[0]==KBM_KEY_V||f->key[1]==KBM_KEY_V)){
                    for(int sl=0;sl<2;sl++)if(f->key[sl]==KBM_KEY_V)f->key[sl]=KBM_KEY_CAPSLOCK;
                    c->input_repair_applied=1;repair_note(c->input_repair_msg,sizeof(c->input_repair_msg),"Caps foco em todas camadas; V ameacar");
                }}
        }
        if (g && !saw_v21) {
            /* v21 one-shot, known old defaults only; Miguel's own DPI,
             * sens, ADS, Y and remaps are preserved. cm/360 is derived
             * from his saved raw_sens+DPI so the raw feel does not jump. */
            if (!gta_has_cm360) {
                int cm100 = kbm_luna_raw_cm360_x100(g->mouse_dpi, g->raw_sens);
                if (cm100 > 0) g->raw_cm360_x10 = (cm100 + 5) / 10;
            }
            if (!gta_has_shift) g->shift_mode = 1;
            if (!g->analog_sat_cps) g->analog_sat_cps = 3000;
            if (g->anti_jitter == 1 && g->y_stabilize == 35) {
                g->anti_jitter = 0; g->y_stabilize = 0;
                c->input_repair_applied = 1;
                repair_note(c->input_repair_msg, sizeof(c->input_repair_msg),
                            "v21 mira direta sem filtro anti-jitter/Y");
            }
            static const char *partner_ids[3] = {"partner","veh_partner","bike_partner"};
            for (int i = 0; i < 3; ++i) {
                KbmAction *a = kbm_profile_action(g, partner_ids[i]);
                if (a) for (int sl = 0; sl < 2; ++sl)
                    if (a->key[sl] == KBM_KEY_RIGHT) a->key[sl] = 0;
            }
            KbmAction *hand = kbm_profile_action(g, "weapon_hand");
            if (hand) for (int sl = 0; sl < 2; ++sl)
                if (hand->key[sl] == 0x26 /* 9 */) hand->key[sl] = 0;
            static const struct { const char *id; uint8_t key; } mods[5] = {
                {"mod_menu",0x3a},{"vip_freecam",0x3b},{"vip_radio_next",0x3c},
                {"vip_radio_prev",0x3d},{"mod_menu_alt",0x3e}};
            for (int i = 0; i < 5; ++i) {
                KbmAction *a = kbm_profile_action(g, mods[i].id);
                if (a) for (int sl = 0; sl < 2; ++sl)
                    if (a->key[sl] == mods[i].key) a->key[sl] = 0;
            }
            kbm_profile_clamp(g);
        }
        if (g) {
            char rmsg[192];
            int nr = kbm_profile_repair_gta6_mode(g, rmsg, sizeof(rmsg), !saw_v16, !saw_v18);
            if (nr > 0) {
                c->input_repair_applied = 1;
                repair_note(c->input_repair_msg, sizeof(c->input_repair_msg), rmsg);
            }
        }
        c->luna_v16_migrated = 1;
        c->luna_v18_migrated = 1;
        /* v27 one-shot migration: configs written before v27 had the
         * sens set forced on every load (cm360=250, ads/yratio=100),
         * so any saved sens value is not a user choice. Reset it to
         * that exact baseline ONCE (feel does not jump), mark the
         * migration, and from then on hip/ADS/scope/vehicle/Y
         * persist. Filters + analog sens16/sat3000 stay forced on
         * every load; remaps/DPI/pedal ramp survive. */
        if (g) {
            int dirty = g->anti_jitter || g->y_stabilize ||
                        g->curve || g->deadzone || g->smooth_ms != 8 ||
                        g->mouse_bias_x_milli || g->mouse_bias_y_milli ||
                        g->mouse_noise_milli;
            if (!c->luna_v27_migrated) { /* pre-v27 INI or explicit 0 */
                kbm_profile_force_gta6_aim(g); /* baseline=1: sens reset */
                c->input_repair_applied = 1;
                repair_note(c->input_repair_msg, sizeof(c->input_repair_msg),
                            "v27: sensibilidades hip/ADS/scope/veiculo/Y separadas e persistidas (baseline 25cm/360, 100%); zoom do jogo e a escala");
            } else {
                kbm_profile_force_gta6_aim_ex(g, 0); /* filters only */
                g->sens = 16; g->analog_sat_cps = 3000;
                if (dirty) {
                    c->input_repair_applied = 1;
                    repair_note(c->input_repair_msg, sizeof(c->input_repair_msg),
                                "filtros da mira GTA zerados (sensibilidades e DPI preservados)");
                }
            }
            kbm_profile_clamp(g);
        }
        c->luna_v27_migrated = 1;
        (void)saw_v27;
        (void)saw_v22;
    c->luna_v20_migrated = 1;
        c->luna_v21_migrated = 1;
        c->luna_v22_migrated = 1;
    }
    return applied;
}

/* ------------------------------------------------------------------ INI write */
typedef struct { char *b; size_t n, len; int over; } Out;
static void outf(Out *o, const char *fmt, ...) {
    if (o->over) return;
    va_list ap; va_start(ap, fmt);
    int w = vsnprintf(o->b + o->len, o->n - o->len, fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= o->n - o->len) { o->over = 1; return; }
    o->len += (size_t)w;
}
static const char *kn(uint8_t k) { const char *s = kbm_key_name(k); return (k && s) ? s : "NONE"; }

int kbm_config_write(const KbmConfig *c, char *buf, size_t n) {
    Out o = { buf, n, 0, 0 };
    if (!n) return -1;
    buf[0] = 0;
    outf(&o, "# PS5 Control Hub config (v2). Editable from http://<PS5-IP>:8099\n"
             "# Only profiles you changed are stored; the rest come built into the bridge.\n");
    outf(&o, "[global]\ninject_hz=%d\nauto_activate=%d\nrelease_on_exit=%d\nnative_switch=%d\nauto_native=%d\nidle_exit_min=%d\nopen_settings_on_launch=%d\nluna_v15_migrated=%d\nluna_v16_migrated=%d\nluna_v18_migrated=%d\nluna_v20_migrated=%d\nluna_v21_migrated=%d\nluna_v22_migrated=%d\nluna_v27_migrated=%d\npointer_sens=%d\nlang=%s\nmenu_hotkey=%s\nnotify_mode=%d\nprompt_icons_mode=%d\nprompt_icons_stage=%d\nprompt_icons_enabled=%d\nprompt_icons_experimental=%d\nprompt_icons_backup_confirmed=%d\nkeyboard_layout=%s\nlayout_mnemonics=%s\nanti_judder=%d\ntv_readable=%d\naim_toggle=%d\nsprint_toggle=%d\nwalk_toggle=%d\ncrouch_toggle=%d\nweapon_wheel_toggle=%d\ncruise_toggle=%d\nbrake_toggle=%d\ngame_hooks=%d\nf12_toggle=%d\nwheel_ffb=%d\nwheel_spring=%d\nwheel_car=%d\nwheel_bike=%d\nwheel_air=%d\nwheel_adz=%d\nwheel_pedal_adz=%d\nwheel_reverse=%d\nds_auto_off=%d\nlan_input=%d\ndefault_profile=%s\n\n",
         c->inject_hz, c->auto_activate, c->release_on_exit, c->native_switch, c->auto_native, c->idle_exit_min, c->open_settings_on_launch, c->luna_v15_migrated, c->luna_v16_migrated, c->luna_v18_migrated, c->luna_v20_migrated, c->luna_v21_migrated, c->luna_v22_migrated, c->luna_v27_migrated, c->pointer_sens, kbm_lang_code(c->lang), kbm_menu_hotkey_code(c->menu_hotkey), c->notify_mode, c->prompt_icons_mode, c->prompt_icons_stage, c->prompt_icons_enabled, c->prompt_icons_experimental, c->prompt_icons_backup_confirmed, kbm_layout_code(c->keyboard_layout), kbm_mnemonics_code(c->layout_mnemonics), c->anti_judder, c->tv_readable, c->aim_toggle, c->sprint_toggle, c->walk_toggle, c->crouch_toggle, c->weapon_wheel_toggle, c->cruise_toggle, c->brake_toggle, c->game_hooks, c->f12_toggle,
         c->wheel_ffb, c->wheel_spring, c->wheel_car, c->wheel_bike, c->wheel_air, c->wheel_adz, c->wheel_pedal_adz, c->wheel_reverse, c->ds_auto_off, c->lan_input, c->default_profile);
    outf(&o, "[titles]\n");
    for (int i = 0; i < c->n_titles; ++i) outf(&o, "%s=%s\n", c->titles[i].tid, c->titles[i].target);
    for (int i = 0; i < c->n_profiles; ++i) {
        const KbmProfile *p = &c->p[i];
        int modified = kbm_profile_modified(p);
        if (!modified && !p->binding_backup_valid && !p->binding_preset[0]) continue;
        outf(&o, "\n[profile.%s]\n", p->id);
        if (modified)
            outf(&o, "sens=%d\nraw_sens=%d\nraw_cm360_x10=%d\nshift_mode=%d\nanalog_sat_cps=%d\nmouse_dpi=%d\nyratio=%d\nsmooth_ms=%d\ndeadzone=%d\ncurve=%d\nanti_jitter=%d\ny_stabilize=%d\nmouse_bias_x_milli=%d\nmouse_bias_y_milli=%d\nmouse_noise_milli=%d\ninvert_y=%d\nads_pct=%d\nscope_pct=%d\nvehicle_pct=%d\npedal_accel_ms=%d\npedal_brake_ms=%d\n",
                 p->sens, p->raw_sens, p->raw_cm360_x10, p->shift_mode, p->analog_sat_cps, p->mouse_dpi, p->yratio, p->smooth_ms, p->deadzone, p->curve, p->anti_jitter, p->y_stabilize, p->mouse_bias_x_milli, p->mouse_bias_y_milli, p->mouse_noise_milli, p->invert_y, p->ads_pct, p->scope_pct, p->vehicle_pct, p->pedal_accel_ms, p->pedal_brake_ms);
        outf(&o, "binding_preset=%s\nbinding_backup_valid=%d\nbinding_backup_seq=%d\nbinding_backup_reason=%s\nbinding_backup_preset=%s\n",
             p->binding_preset, p->binding_backup_valid, p->binding_backup_seq,
             p->binding_backup_reason, p->binding_backup_preset);
        for (int a = 0; a < p->n; ++a) {
            if (modified)
                outf(&o, "key.%s=%s,%s\n", p->a[a].id, kn(p->a[a].key[0]), kn(p->a[a].key[1]));
            if (p->binding_backup_valid)
                outf(&o, "backup_key.%s=%s,%s\n", p->a[a].id,
                     kn(p->binding_backup_key[a][0]), kn(p->binding_backup_key[a][1]));
        }
    }
    return o.over ? -1 : (int)o.len;
}

/* ------------------------------------------------------------------ JSON */
void kbm_json_init(KbmJson *j, char *buf, size_t n) { j->buf = buf; j->n = n; j->len = 0; j->overflow = 0; if (n) buf[0] = 0; }
static void jput(KbmJson *j, char ch) {
    if (j->len + 1 >= j->n) { j->overflow = 1; return; }
    j->buf[j->len++] = ch; j->buf[j->len] = 0;
}
void kbm_json_raw(KbmJson *j, const char *s) { while (*s) jput(j, *s++); }
void kbm_json_str(KbmJson *j, const char *s) {
    jput(j, '"');
    for (; s && *s; ++s) {
        unsigned char ch = (unsigned char)*s;
        if (ch == '"' || ch == '\\') { jput(j, '\\'); jput(j, (char)ch); }
        else if (ch < 0x20) { char t[8]; snprintf(t, sizeof(t), "\\u%04x", ch); kbm_json_raw(j, t); }
        else jput(j, (char)ch);
    }
    jput(j, '"');
}
void kbm_json_int(KbmJson *j, long long v) { char t[32]; snprintf(t, sizeof(t), "%lld", v); kbm_json_raw(j, t); }
void kbm_json_fmt(KbmJson *j, const char *fmt, ...) {
    char t[1024]; /* v25: config header outgrew 512 with toggle fields */
    va_list ap; va_start(ap, fmt); vsnprintf(t, sizeof(t), fmt, ap); va_end(ap);
    kbm_json_raw(j, t);
}

const char *kbm_kind_name(int kind) {
    return kind == 0 ? "game" : kind == 2 ? "menu" : "template";
}

static void profile_detail(KbmJson *j, const KbmProfile *p) {
    kbm_json_raw(j, "{\"id\":"); kbm_json_str(j, p->id);
    kbm_json_raw(j, ",\"name\":"); kbm_json_str(j, p->name);
    kbm_json_raw(j, ",\"name_en\":"); kbm_json_str(j, p->name_en);
    kbm_json_raw(j, ",\"kind\":"); kbm_json_str(j, kbm_kind_name(p->kind));
    kbm_json_raw(j, ",\"tmpl\":"); kbm_json_str(j, p->tmpl);
    kbm_json_raw(j, ",\"notes\":"); kbm_json_str(j, p->notes);
    kbm_json_raw(j, ",\"tips\":"); kbm_json_str(j, p->tips);
    kbm_json_raw(j, ",\"tips_en\":"); kbm_json_str(j, p->tips_en);
    kbm_json_fmt(j, ",\"conf\":%d,\"native\":%d,\"mod\":%d,\"layers\":%d,\"custom\":%d,\"overrides\":%d",
                 p->conf, p->native, kbm_profile_modified(p), kbm_profile_has_layers(p), p->custom, p->custom && p->builtin >= 0);
    kbm_json_raw(j, ",\"binding_editor\":{\"preset\":"); kbm_json_str(j, p->binding_preset);
    kbm_json_fmt(j, ",\"backup_valid\":%d,\"backup_seq\":%d,\"backup_reason\":",
                 p->binding_backup_valid, p->binding_backup_seq);
    kbm_json_str(j, p->binding_backup_reason);
    kbm_json_raw(j, ",\"backup_preset\":"); kbm_json_str(j, p->binding_backup_preset);
    kbm_json_raw(j, ",\"presets\":[\"pc\",\"compact\",\"mouse\",\"left\"]"
                    ",\"contexts\":[\"all\",\"both\",\"foot\",\"vehicle\",\"moto\",\"passenger\",\"bike\",\"air\",\"boat\",\"swim\",\"parachute\",\"map\"]}");
    kbm_json_raw(j, ",\"title_ids\":[");
    for (int t = 0; t < p->n_tids; ++t) { if (t) jput(j, ','); kbm_json_str(j, p->tids[t]); }
    jput(j, ']');
    kbm_json_fmt(j, ",\"sens\":%d,\"raw_sens\":%d,\"raw_cm360_x10\":%d,\"shift_mode\":%d,\"analog_sat_cps\":%d,\"mouse_dpi\":%d,\"yratio\":%d,\"smooth_ms\":%d,\"deadzone\":%d,\"curve\":%d,\"anti_jitter\":%d,\"y_stabilize\":%d,\"mouse_bias_x_milli\":%d,\"mouse_bias_y_milli\":%d,\"mouse_noise_milli\":%d,\"invert_y\":%d,\"ads_pct\":%d,\"scope_pct\":%d,\"vehicle_pct\":%d,\"pedal_accel_ms\":%d,\"pedal_brake_ms\":%d,\"actions\":[",
                 p->sens, p->raw_sens, p->raw_cm360_x10, p->shift_mode, p->analog_sat_cps, p->mouse_dpi, p->yratio, p->smooth_ms, p->deadzone, p->curve, p->anti_jitter, p->y_stabilize, p->mouse_bias_x_milli, p->mouse_bias_y_milli, p->mouse_noise_milli, p->invert_y, p->ads_pct, p->scope_pct, p->vehicle_pct, p->pedal_accel_ms, p->pedal_brake_ms);
    for (int a = 0; a < p->n; ++a) {
        char d[96];
        if (a) jput(j, ',');
        kbm_json_raw(j, "{\"id\":"); kbm_json_str(j, p->a[a].id);
        kbm_json_raw(j, ",\"label\":"); kbm_json_str(j, p->a[a].label);
        kbm_json_raw(j, ",\"label_en\":"); kbm_json_str(j, p->a[a].label_en);
        kbm_json_fmt(j, ",\"layer\":%d,\"mod\":%d", p->a[a].layer, p->a[a].mod);
        kbm_json_raw(j, ",\"layer_name\":");
        kbm_json_str(j, p->a[a].layer == KBM_LAYER_BOTH ? "both"
                        : kbm_layer_name(p->a[a].layer));
        kbm_json_raw(j, ",\"out\":"); kbm_json_str(j, kbm_out_describe(p->a[a].out, d, sizeof(d)));
        kbm_json_raw(j, ",\"keys\":[");
        kbm_json_str(j, p->a[a].key[0] ? kn(p->a[a].key[0]) : "");
        jput(j, ',');
        kbm_json_str(j, p->a[a].key[1] ? kn(p->a[a].key[1]) : "");
        kbm_json_raw(j, "],\"def_keys\":[");
        kbm_json_str(j, p->def.key[a][0] ? kn(p->def.key[a][0]) : "");
        jput(j, ',');
        kbm_json_str(j, p->def.key[a][1] ? kn(p->def.key[a][1]) : "");
        kbm_json_fmt(j, "],\"changed\":%d}",
                     p->a[a].key[0] != p->def.key[a][0] ||
                     p->a[a].key[1] != p->def.key[a][1]);
    }
    kbm_json_raw(j, "]}");
}

int kbm_profile_json(const KbmProfile *p, char *buf, size_t n) {
    if (!p) return -1;
    KbmJson j; kbm_json_init(&j, buf, n);
    profile_detail(&j, p);
    return j.overflow ? -1 : (int)j.len;
}

int kbm_config_json(const KbmConfig *c, const char *edit, char *buf, size_t n) {
    KbmJson j; kbm_json_init(&j, buf, n);
    kbm_json_fmt(&j, "{\"inject_hz\":%d,\"effective_hz\":%d,\"auto_activate\":%d,\"release_on_exit\":%d,"
                 "\"native_switch\":%d,\"auto_native\":%d,\"idle_exit_min\":%d,\"open_settings_on_launch\":%d,\"pointer_sens\":%d,"
                 "\"title_db\":%d,\"lang\":\"%s\",\"menu_hotkey\":\"%s\",\"notify_mode\":%d,\"game_hooks\":%d,\"f12_toggle\":%d,"
                 "\"prompt_icons_enabled\":%d,\"prompt_icons_experimental\":%d,\"prompt_icons_backup_confirmed\":%d,\"keyboard_layout\":\"%s\",\"layout_mnemonics\":\"%s\",\"anti_judder\":%d,\"tv_readable\":%d,\"aim_toggle\":%d,\"sprint_toggle\":%d,\"walk_toggle\":%d,\"crouch_toggle\":%d,\"weapon_wheel_toggle\":%d,\"cruise_toggle\":%d,\"brake_toggle\":%d,\"wheel_ffb\":%d,\"wheel_spring\":%d,\"wheel_car\":%d,\"wheel_bike\":%d,\"wheel_air\":%d,\"wheel_adz\":%d,\"wheel_pedal_adz\":%d,\"wheel_reverse\":%d,\"ds_auto_off\":%d,\"lan_input\":%d,"
                 "\"default_profile\":", c->inject_hz, kbm_config_effective_hz(c),
                 c->auto_activate, c->release_on_exit, c->native_switch, c->auto_native, c->idle_exit_min,
                 c->open_settings_on_launch, c->pointer_sens, KBM_TITLE_COUNT, kbm_lang_code(c->lang), kbm_menu_hotkey_code(c->menu_hotkey), c->notify_mode, c->game_hooks, c->f12_toggle,
                 c->prompt_icons_enabled, c->prompt_icons_experimental, c->prompt_icons_backup_confirmed, kbm_layout_code(c->keyboard_layout), kbm_mnemonics_code(c->layout_mnemonics), c->anti_judder, c->tv_readable, c->aim_toggle, c->sprint_toggle, c->walk_toggle, c->crouch_toggle, c->weapon_wheel_toggle, c->cruise_toggle, c->brake_toggle,
                 c->wheel_ffb, c->wheel_spring, c->wheel_car, c->wheel_bike, c->wheel_air, c->wheel_adz, c->wheel_pedal_adz, c->wheel_reverse, c->ds_auto_off, c->lan_input);
    kbm_json_str(&j, c->default_profile);
    kbm_json_raw(&j, ",\"titles\":[");
    for (int i = 0; i < c->n_titles; ++i) {
        KbmTitleInfo ti; kbm_title_lookup(c->titles[i].tid, &ti);
        if (i) jput(&j, ',');
        kbm_json_raw(&j, "{\"tid\":"); kbm_json_str(&j, c->titles[i].tid);
        kbm_json_raw(&j, ",\"name\":"); kbm_json_str(&j, ti.name);
        kbm_json_raw(&j, ",\"target\":"); kbm_json_str(&j, c->titles[i].target);
        jput(&j, '}');
    }
    kbm_json_raw(&j, "],\"profiles\":[");
    for (int i = 0; i < c->n_profiles; ++i) {
        const KbmProfile *p = &c->p[i];
        if (i) jput(&j, ',');
        kbm_json_raw(&j, "{\"id\":"); kbm_json_str(&j, p->id);
        kbm_json_raw(&j, ",\"name\":"); kbm_json_str(&j, p->name);
        kbm_json_raw(&j, ",\"name_en\":"); kbm_json_str(&j, p->name_en);
        kbm_json_raw(&j, ",\"kind\":"); kbm_json_str(&j, kbm_kind_name(p->kind));
        kbm_json_raw(&j, ",\"tmpl\":"); kbm_json_str(&j, p->tmpl);
        kbm_json_fmt(&j, ",\"conf\":%d,\"native\":%d,\"mod\":%d,\"custom\":%d}", p->conf, p->native, kbm_profile_modified(p), p->custom);
    }
    kbm_json_raw(&j, "],\"edit\":");
    const KbmProfile *e = edit ? kbm_config_profile_c(c, edit) : NULL;
    if (e) profile_detail(&j, e); else kbm_json_raw(&j, "null");
    kbm_json_raw(&j, "}");
    return j.overflow ? -1 : (int)j.len;
}

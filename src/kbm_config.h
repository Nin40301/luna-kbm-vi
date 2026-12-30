/* SPDX-License-Identifier: GPL-3.0-or-later
 * Profiles (actions -> keys), per-title rules and global options.
 * Built-in profiles and the title database come from kbm_builtin_gen.c
 * (generated from data/ by tools/gen_builtin.py). The INI only stores what
 * the user changed. Pure C, host-tested.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_engine.h"

#define KBM_MAX_ACTIONS  192 /* v32: GTA layers swim/parachute/boat/map + chords */
#define KBM_MAX_PROFILES 128
#define KBM_MAX_TITLES   64
#define KBM_ID_LEN       24

#define KBM_LANG_AUTO 0
#define KBM_LANG_ES   1
#define KBM_LANG_EN   2
#define KBM_LANG_PT   3
#define KBM_LANG_RU   4
#define KBM_LANG_FR   5
#define KBM_LANG_DE   6
#define KBM_LANG_IT   7
#define KBM_LANG_JA   8
#define KBM_LANG_ZH   9
#define KBM_MENU_HOTKEY_BOTH 0
#define KBM_MENU_HOTKEY_F11 1
#define KBM_MENU_HOTKEY_CTRL_ALT_M 2
#define KBM_MENU_HOTKEY_TRIPLE_TOUCHPAD 3
#define KBM_MENU_HOTKEY_ALL 4
#define KBM_LAYOUT_US 0
#define KBM_LAYOUT_ABNT2 1
#define KBM_LAYOUT_AZERTY 2
#define KBM_LAYOUT_QWERTZ 3
#define KBM_LAYOUT_JIS 4
#define KBM_LAYOUT_ISO 5


typedef struct {
    char id[KBM_ID_LEN];
    const char *label, *label_en;   /* built-in strings (Spanish / English) */
    uint64_t out;
    uint8_t key[2];
    uint8_t layer;                  /* KBM_LAYER_* (foot..map) */
    uint8_t mod;                    /* v32 chord: KBM_MOD_NONE/CTRL/SHIFT */
} KbmAction;

typedef struct {               /* what "Restore factory keys" goes back to */
    int sens, raw_sens, raw_cm360_x10, shift_mode, analog_sat_cps, mouse_dpi, yratio, smooth_ms, deadzone, invert_y, ads_pct, scope_pct, vehicle_pct, curve;
    int anti_jitter, y_stabilize, mouse_bias_x_milli, mouse_bias_y_milli, mouse_noise_milli;
    int pedal_accel_ms, pedal_brake_ms; /* v22: W/S trigger ramp, 0 = instant */
    uint8_t key[KBM_MAX_ACTIONS][2];
} KbmProfileDefaults;

#define KBM_MAX_PROFILE_TIDS 8

typedef struct {
    char id[KBM_ID_LEN];
    const char *name, *name_en;     /* built-in or custom-pool strings (Spanish / English) */
    int sens, raw_sens, raw_cm360_x10, shift_mode, analog_sat_cps, mouse_dpi, yratio, smooth_ms, deadzone, invert_y;
    int curve;            /* 0..100 small-movement boost (0 = linear) */
    int ads_pct;          /* v27: user preference % while aiming (game zoom is the scale) */
    int scope_pct;        /* v27: user preference % in deep zoom/scope, default 100 */
    int vehicle_pct;      /* v27: user preference % vehicle look-around, default 100 */
    int anti_jitter, y_stabilize, mouse_bias_x_milli, mouse_bias_y_milli, mouse_noise_milli;
    int pedal_accel_ms;   /* v22: accel ramp ms (GTA VI 160; 0 = instant) */
    int pedal_brake_ms;   /* v22: brake ramp ms (GTA VI 110; 0 = instant) */
    int builtin;          /* index into KBM_BUILTIN, -1 = custom profile that adds a new id */
    int custom;           /* loaded from /data/ps5-control-hub/profiles/<id>.json */
    uint8_t kind;         /* 0 game, 1 template, 2 PS5 menu */
    uint8_t conf, native, mouse_dpad;
    const char *tmpl, *notes, *tips, *tips_en;
    int n_tids;           /* custom profiles: Title IDs they apply to automatically */
    char tids[KBM_MAX_PROFILE_TIDS][12];
    KbmProfileDefaults def;
    /* v34 live binding editor: one persistent rollback snapshot/profile. */
    int binding_backup_valid;
    int binding_backup_seq;
    char binding_backup_reason[24];
    char binding_preset[24];       /* last preset applied ("" = custom/manual) */
    char binding_backup_preset[24];
    uint8_t binding_backup_key[KBM_MAX_ACTIONS][2];
    int n;
    KbmAction a[KBM_MAX_ACTIONS];
} KbmProfile;

typedef struct {
    char tid[12];
    char target[KBM_ID_LEN];   /* "native" or a profile id */
} KbmTitleRule;

typedef struct {
    int inject_hz;        /* 0 = auto (250), or 60 / 120 / 250 */
    int auto_activate;    /* create the DualSense as soon as kb+mouse respond */
    int release_on_exit;  /* hand the receiver back to the PS5 on exit */
    int native_switch;    /* release/retake for titles marked "native" */
    int auto_native;      /* also release for games the database lists as native KB+M */
    int idle_exit_min;    /* exit after N min without input; 0 = never (service mode) */
    int open_settings_on_launch; /* home-screen icon opens the settings page in the PS5 browser */
    int pointer_sens;     /* cursor speed in pointer mode (PS5 browser), 1..50 */
    int lang;             /* KBM_LANG_AUTO or a shipped UI language */
    int luna_v15_migrated; /* one-shot GTA sens split migration done */
    int luna_v16_migrated; /* one-shot v16 input repair / notify_mode default done */
    int luna_v18_migrated; /* one-shot v18 interaction semantics migration done */
    int luna_v20_migrated; /* one-shot v20 GTA V logical map migration done */
    int luna_v21_migrated; /* one-shot v21: raw cm/360, shift mode, filters off */
    int luna_v22_migrated; /* v22 seen; GTA aim filters re-forced on load, flag informational */
    int luna_v27_migrated; /* v27 one-shot: sens set (hip cm/360, ADS/scope/vehicle/Y %) reset to the v26 forced baseline once, then persisted */
    int sens_migration_applied; /* runtime only: log/notify once */
    int input_repair_applied;   /* runtime only: v16 repaired a known bad bind */
    char input_repair_msg[192]; /* runtime only: what was repaired (for log/notify) */
    int menu_hotkey;      /* KBM_MENU_HOTKEY_*: F11, Ctrl+Alt+M, triple touchpad/M, or all */
    int prompt_icons_mode; /* v23: 0 off,1 collect,2 overlay,3 native (evidence-gated) */
    int prompt_icons_stage; /* v23: KbmPromptStage, one prompt at a time */
    int prompt_icons_enabled; /* v25 toggle: 1=ON, 0=OFF kill switch. SAFE default OFF, persisted */
    int prompt_icons_experimental; /* v25: explicit experimental ack for compat profiles */
    int prompt_icons_backup_confirmed; /* v25: user attests save backup (not runtime-verified) */
    int keyboard_layout; /* v37 KBM_LAYOUT_*: printed legend for keycap labels, persisted */
    int layout_mnemonics; /* v45: 0 positional (default), 1 mnemonic actions follow printed letter */
    int anti_judder; /* v73: optional anti-judder remembered across boots, 0 = raw 1:1 (default) */
    int tv_readable; /* v86: TV-readable test screen (large font, high contrast), remembered, 0 = v85 look (default) */
    int aim_toggle; /* v87: toggle aim (RMB press latches foot aim), remembered, 0 = hold (default) */
    int sprint_toggle; /* v88: toggle sprint (Shift press latches foot running), remembered, 0 = hold (default) */
    int walk_toggle; /* v89: toggle walk (W press latches foot forward), remembered, 0 = hold (default) */
    int crouch_toggle; /* v90: toggle crouch (Ctrl press latches foot crouch), remembered, 0 = hold (default) */
    int weapon_wheel_toggle; /* v91: toggle weapon wheel (Tab press latches L1), remembered, 0 = hold (default) */
    int cruise_toggle; /* v92: toggle cruise (W press latches R2 in car/moto/boat), remembered, 0 = hold (default) */
    int brake_toggle; /* v94: toggle brake (S press latches L2 in car/moto/boat), remembered, 0 = hold (default) */
    int notify_mode;      /* PS5 notification when switching on foot / vehicle */
    int game_hooks;       /* GTA VI: 1:1 raw mouse aim (patches the camera code) + live vehicle detection */
    int f12_toggle;       /* 1 = F12 switches keyboard & mouse on / off (Shift+F12 quits); 0 = F12 quits */
    /* Logitech G29 / G923 (kbm_wheel.c) */
    int wheel_ffb;        /* 1 = set the wheel's range per vehicle and its centering spring */
    int wheel_spring;     /* centering spring strength, % */
    int wheel_car, wheel_bike, wheel_air;   /* lock-to-lock rotation, degrees (capped by the wheel) */
    int wheel_adz;        /* steering anti-deadzone, % */
    int wheel_pedal_adz;  /* pedal anti-deadzone, % */
    int wheel_reverse;    /* H-shifter in R: gas pedal reverses */
    int lan_input;        /* 1 = accept keyboard and mouse from a PC on the network (port 8100, v0.23) */
    int ds_auto_off;      /* 1 = turn the real DualSense off when a wheel or controller is in use (v0.22, test) */
    char default_profile[KBM_ID_LEN];   /* for games the database doesn't know */
    int n_titles;
    KbmTitleRule titles[KBM_MAX_TITLES];
    int n_profiles;
    KbmProfile p[KBM_MAX_PROFILES];
    size_t pool_len;      /* strings of custom profiles (never compacted; restart frees) */
    char pool[64 * 1024];
} KbmConfig;

/* What the title database knows about a Title ID. */
typedef struct {
    int known;            /* Title ID is in the database */
    const char *name;     /* game name ("" if unknown) */
    int builtin;          /* KBM_BUILTIN index assigned to the game, -1 none */
    int native;           /* PS5 version supports KB+M natively */
} KbmTitleInfo;
int kbm_title_lookup(const char *tid, KbmTitleInfo *out);   /* returns known */

/* Which profile a running title gets, and why. */
typedef struct {
    const KbmProfile *p;  /* never NULL */
    const KbmProfile *auto_p; /* what "Automático" would pick (ignoring the user rule) */
    int native;           /* hand the receiver to the game (before native_switch) */
    int native_suggested; /* database says native KB+M, user hasn't decided */
    const char *source;   /* "rule" | "game" | "template" | "default" | "native" | "auto_native" | "none" */
    KbmTitleInfo info;
} KbmResolved;
void kbm_config_resolve(const KbmConfig *c, const char *tid, KbmResolved *r);

/* Effective language: config choice, else the PS5 system language
 * (sys = KBM_LANG_ES / KBM_LANG_EN, or KBM_LANG_AUTO if unknown -> English). */
int kbm_lang_effective(const KbmConfig *c, int sys);
const char *kbm_lang_code(int lang);      /* auto/pt/en/es/ru/fr/de/it/ja/zh */
int kbm_lang_from_code(const char *code); /* KBM_LANG_*; AUTO if unsupported */
const char *kbm_menu_hotkey_code(int mode);
int kbm_menu_hotkey_from_code(const char *v);
const char *kbm_layout_code(int layout);
int kbm_layout_from_code(const char *v);
const char *kbm_mnemonics_code(int mode);   /* v45 positional|letter */
int kbm_mnemonics_from_code(const char *v); /* unknown -> positional */
/* PS5 system language id (sceSystemServiceParamGetInt, param 1) -> ES / EN. */
int kbm_lang_from_system(int id);

void kbm_config_defaults(KbmConfig *c);

/* One-shot launch hint (/data/ps5-control-hub/launch.ini; /data/ps5-kbm/launch.ini also read) written by a launcher right before it starts the
 * bridge, e.g. the GTAVI 60 FPS Patch bundle: "f12_toggle=1", "standby=1", "from=<name>". It only
 * changes this session (never saved). Unknown keys are ignored. Returns how many keys it understood. */
typedef struct {
    int f12_toggle;       /* -1 = not given, else 0 / 1 */
    int standby;          /* 1 = start without the virtual DualSense; F12 (or F8) creates it */
    char from[32];        /* who wrote it (logged) */
} KbmLaunchHint;
int kbm_launch_hint_parse(const char *text, KbmLaunchHint *out);
int  kbm_profile_reset(KbmConfig *c, const char *id);       /* 0 ok, -1 unknown */
int  kbm_profile_modified(const KbmProfile *p);             /* differs from built-in */
/* Parse INI text over the current contents (call defaults first). Returns
 * number of lines applied. Never fails hard: unknown lines are ignored. */
int  kbm_config_parse(KbmConfig *c, const char *text);
/* Serialize to INI (only modified profiles). Returns length or -1 if buf too small. */
int  kbm_config_write(const KbmConfig *c, char *buf, size_t n);
/* JSON for the web UI: globals, titles (with names), profile summaries and the
 * full detail of profile `edit` (NULL/unknown -> no detail). */
int  kbm_config_json(const KbmConfig *c, const char *edit, char *buf, size_t n);
/* Full detail of one profile as JSON. -1 unknown / too small. */
int  kbm_profile_json(const KbmProfile *p, char *buf, size_t n);

KbmProfile *kbm_config_profile(KbmConfig *c, const char *id);
const KbmProfile *kbm_config_profile_c(const KbmConfig *c, const char *id);
KbmAction  *kbm_profile_action(KbmProfile *p, const char *id);
const char *kbm_config_title_target(const KbmConfig *c, const char *tid);
int  kbm_config_set_title(KbmConfig *c, const char *tid, const char *target); /* "" / "auto" removes */
/* Shorthands over kbm_config_resolve(). */
const KbmProfile *kbm_config_profile_for(const KbmConfig *c, const char *tid);
int  kbm_config_title_is_native(const KbmConfig *c, const char *tid);
int  kbm_config_effective_hz(const KbmConfig *c);
void kbm_profile_to_mapping(const KbmProfile *p, KbmMapping *m);
/* v16: repair known-broken GTA binds (missing core actions from an old custom
 * profile, S/W stolen by L2/Triangle on foot, unbound F/B/Tab/RMB, old
 * scroll=zoom).  Legitimate remaps (e.g. ESDF movement) are preserved.
 * Returns how many repairs were made; msg describes them. */
int kbm_profile_repair_gta6(KbmProfile *p, char *msg, size_t n);
int kbm_profile_repair_gta6_mode(KbmProfile *p, char *msg, size_t n, int one_shot, int v18_one_shot);
void kbm_profile_clamp(KbmProfile *p);
/* v27: baseline=1 resets the GTA sens set (hip raw_cm360_x10=250,
 * ads/scope/vehicle/yratio=100, analog sens=16/sat=3000) -- used by
 * defaults and the one-shot v27 migration only. baseline=0 forces
 * only the aim filters (anti_jitter/y_stabilize/curve/deadzone=0,
 * smooth_ms=8, bias/noise=0) and preserves the persisted sens set.
 * Remaps, shift_mode, invert_y, informed DPI and pedal_*_ms always
 * survive. No-op for other profiles. */
void kbm_profile_force_gta6_aim(KbmProfile *p);
/* baseline=1: sens-set reset (defaults / v27 migration).
 * baseline=0: API save / post-migration load; user sens persists. */
void kbm_profile_force_gta6_aim_ex(KbmProfile *p, int baseline);
int  kbm_profile_has_layers(const KbmProfile *p);   /* has vehicle-layer actions */

/* Custom profiles (kbm_custom.c). JSON format = the export format:
 * {"id","name","name_en","template","title_ids":[...],"sens",...,"mouse":"camera|dpad",
 *  "actions":[{"id","label","label_en","ps5":"CROSS+L1","pc":["F","CTRL+TAB"],"layer":"foot|vehicle|both|bike|air|moto|passenger|swim|parachute|boat|map"}]}
 * Actions are taken literally (include movement and the PS button). An id that
 * matches a built-in profile replaces it. Returns the profile index or -1 + err. */
int  kbm_custom_load(KbmConfig *c, const char *json, size_t len, char *err, size_t errn);
/* Delete a custom profile: a replaced built-in comes back, a new one disappears. */
int  kbm_custom_delete(KbmConfig *c, const char *id);
/* Profile as JSON in the same format (current keys and settings). -1 if too small. */
int  kbm_profile_export(const KbmConfig *c, const KbmProfile *p, char *buf, size_t n);

int  kbm_valid_title_id(const char *s);
int  kbm_valid_profile_id(const KbmConfig *c, const char *s);
uint64_t kbm_out_parse(const char *s);           /* "CROSS+L1" -> bits, 0 = invalid */
const char *kbm_kind_name(int kind);             /* "game" | "template" | "menu" */
void kbm_profile_snapshot_defaults(KbmProfile *p);   /* current settings become "factory" */
void kbm_profile_restore_builtin(KbmProfile *p);     /* back to the built-in it came from */
/* "LS_DOWN+CIRCLE" */
const char *kbm_out_describe(uint64_t out, char *buf, size_t n);

/* tiny JSON helpers shared with the HTTP layer */
typedef struct { char *buf; size_t n, len; int overflow; } KbmJson;
void kbm_json_init(KbmJson *j, char *buf, size_t n);
void kbm_json_raw(KbmJson *j, const char *s);
void kbm_json_str(KbmJson *j, const char *s);   /* quoted + escaped */
void kbm_json_int(KbmJson *j, long long v);
void kbm_json_fmt(KbmJson *j, const char *fmt, ...);

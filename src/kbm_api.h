/* SPDX-License-Identifier: GPL-3.0-or-later
 * Web/companion API: state JSON + commands. Portable (host-tested); the PS5
 * bridge supplies the callbacks and the lock.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_config.h"
#include "kbm_test.h"
#include "kbm_v28.h"
#include "kbm_v53.h"
#include "kbm_v54.h"
#include "kbm_v55.h"
#include "kbm_v56.h"
#include "kbm_v57.h"
#include "kbm_v58.h"
#include "kbm_v60.h"
#include "kbm_v64.h"
#include "kbm_v65.h"
#include "kbm_v66.h"
#include "kbm_v67.h"
#include "kbm_v68.h"
#include "kbm_v69.h"
#include "kbm_v70.h"
#include "kbm_v71.h"
#include "kbm_v72.h"
#include "kbm_v73.h"
#include "kbm_v74.h"
#include "kbm_v75.h"
#include "kbm_v76.h"
#include "kbm_v77.h"
#include "kbm_v78.h"
#include "kbm_v79.h"
#include "kbm_v80.h"
#include "kbm_v81.h"
#include "kbm_v82.h"
#include "kbm_v83.h"
#include "kbm_v84.h"
#include "kbm_v85.h"
#include "kbm_v86.h"
#include "kbm_v87.h"
#include "kbm_v88.h"
#include "kbm_v89.h"
#include "kbm_v90.h"
#include "kbm_v91.h"
#include "kbm_v92.h"
#include "kbm_v93.h"
#include "kbm_v94.h"

typedef struct {
    int n;
    char k[16][24];
    char v[16][128];
} KbmQuery;

void kbm_query_parse(const char *qs, KbmQuery *q);   /* URL-decodes */
const char *kbm_query_get(const KbmQuery *q, const char *k);

typedef struct {
    const char *version;
    int diag;
    char status[24];        /* waiting | standby | active | paused | native | released | stopped */
    int vda;                /* virtual DualSense exists */
    int receiver;           /* receiver currently captured by the bridge */
    char title[12];         /* running game title id, "" = none */
    char title_name[96];    /* from the built-in title database, "" = unknown */
    char title_source[16];  /* why this profile: rule|game|template|default|native|auto_native|none */
    int native_suggested;   /* database: this game supports KB+M on PS5 */
    int has_layers;         /* active profile has on-foot / vehicle layers */
    int layer;              /* current layer: 0 on foot, 1 vehicle */
    int mouse_dpad;         /* active profile: mouse moves the D-pad (PS5 menu) */
    int overlay;            /* PS5 menu on screen during a game: menu profile */
    int focus_auto;         /* game/menu switch follows the PS5 focus (else the PS key) */
    char profile[KBM_ID_LEN];
    char auto_profile[KBM_ID_LEN];  /* what "Automático" picks for this title */
    int hz;                 /* effective inject rate */
    uint32_t kb_reports_5s, mouse_reports_5s;
    uint32_t e2i_p50_us, e2i_p95_us;
    uint32_t uptime_s, idle_s;
    char ip[48];
    int capture_active;
    char cap_profile[KBM_ID_LEN], cap_action[KBM_ID_LEN];
    int cap_slot;
    char cap_result[64];    /* "R", or "timeout"/"cancelled" */
    int autostart_avail;    /* /data/etaHEN/payloads/ps5-control-hub.elf exists */
    int autostart_on;       /* ...and its .auto_start marker exists */
    int etahen;             /* /data/etaHEN exists (autostart only applies to etaHEN) */
    int pointer_mode;       /* mouse drives the PS5 browser cursor */
    int sys_lang;           /* PS5 system language: KBM_LANG_ES / EN, AUTO = unknown */
    int lang;               /* effective language (config, else system) */
    char pad[24];           /* Xbox controller in use ("Xbox One/Series", "Xbox 360"), "" = none */
    int stick_mode;         /* GTA VI F7: raw aim paused, mouse = right stick, WASD = left stick */
    char gta6[16];          /* GTA VI extras: off/waiting/unsupported/blocked/detect/attached/active */
    int gta6_vehicle;       /* -1 unknown, 0 on foot, 1 in a vehicle */
    uint32_t gta6_class;    /* vehicle class (vtable RVA), 0 = none */
    int wheel;              /* 1 = a Logitech wheel is streaming (its name is in pad) */
    int wheel_lock;         /* rotation in use, degrees */
    int wheel_ffb;          /* 1 = range and spring can be set (has a motor and took the commands) */
    int wheel_max;          /* most rotation this wheel can do */
    int wheel_hw;           /* range the wheel itself was set to, 0 = not set */
    int wheel_angle;        /* live: degrees from centre (+ = right) */
    int wheel_gas, wheel_brake, wheel_clutch;   /* live: 0..100 */
    int wheel_gear;         /* 0 = N, 1..6, 7 = R */
    int paused;             /* F6: virtual DualSense deleted, a real DualSense plays */
    int ds_seen;            /* real controllers (with a battery) Control Hub saw connected */
    int ds_off;             /* of those, turned off by Control Hub this session */
    char lan_peer[32];      /* PC sending keyboard/mouse over the network ("" = none) */
    uint32_t lan_reports;   /* reports received from it */
    int f12_toggle;         /* effective F12 mode this session: 1 = on / off, Shift+F12 quits */
    char launched_by[32];   /* launcher that asked for this session's mode ("" = none) */
    int firmware_major;     /* decoded PS5 firmware, 0 = unknown */
    int firmware_minor;
    char aim_mode[40];      /* raw_1_1 or analog_* reason (legacy) */
    char aim_reason[32];    /* gate1 B1 single reason code */
    char aim_label[96];     /* gate1 PT-BR "Mira 1:1 ATIVA/INATIVA - motivo" */
    int raw_active;
    char camera_state[16];  /* v26 hysteresis: raw|hold|fallback */
    char camera_reason[32]; /* v26 last fall/block reason code */
    int zoom_x_milli, zoom_y_milli, zoom_valid; /* v27 measured pair */
    int zoom_age_ms, zoom_usable;
    int zoom_scale_x_milli, zoom_scale_y_milli; /* v27 effective scale */
    int zoom_user_pct;      /* v27 preference applied once */
    char zoom_context[12];  /* hip|ads|scope|vehicle */
    char zoom_source[16];   /* game_zoom|fallback|lock_zero */
    char zoom_reason[24];   /* v27 fallback reason code */
    int settings_open;
    int focus_app, game_app;
    char gta_version[16];   /* exact GTA version if proven/detected, "" = unknown */
    char mouse_jitter_state[24]; /* off|stable|noisy|oscillating|calibrating */
    int mouse_deadband_milli, mouse_noise_ema_milli;
    unsigned mouse_oscillations;
    char mouse_calib_state[24];  /* idle|running|ok|moved|cancelled */
    /* v16 effective input (what the virtual DualSense last got) */
    char layer_name[16];    /* foot|car|moto|bike|air|passenger|swim|parachute|boat|map|ps_menu */
    char layer_reason[40];  /* why layer last changed */
    unsigned layer_seq;
    int auto_layer;         /* vehicle detection driving the layer */
    int manual_layer;       /* v21: END/web manual vehicle layer explicitly on */
    char detection_mode[16];/* automatic|manual|unknown */
    int gta6_in_menu;       /* -1 unknown, 0 gameplay, 1 menu/map */
    int gta6_learned_layer; /* learned layer for class, -1 none */
    int gta6_read_age_ms;   /* age of last detection sample, -1 unknown */
    int ads_active;         /* v22: RMB aim context live (immediate edge) */
    int menu_mode;          /* v22: game map/pause menu (engine menu_mode) */
    int weapon_wheel;       /* v22: physical Tab / slot macro holds the wheel */
    char ctx_context[12];   /* v33 arbiter: foot|vehicle|menu|forced|unknown */
    char ctx_source[12];    /* v33: auto|manual|menu|forced|grace|doubt_foot */
    char ctx_reason[40];    /* v33 decision reason code */
    int ctx_confidence;     /* v33 0..100 */
    int ctx_pin_layer;      /* v33 manual pin layer, -1 none */
    unsigned ctx_transitions, ctx_flicker; /* v33 counters */
    int move_x, move_y;     /* left stick -127..127 (W = move_y<0, S = >0) */
    int lx, ly, rx, ry;     /* raw stick bytes 0..255 */
    unsigned buttons;       /* DualSense button mask */
    char input_repair[192]; /* v16 config repair note, "" = none */
} KbmRuntime;

typedef struct {
    KbmConfig *cfg;
    KbmRuntime *rt;
    void *user;
    void (*lock)(void *user);
    void (*unlock)(void *user);
    void (*config_changed)(void *user);                 /* lock held */
    void (*capture_start)(void *user);                  /* lock held; rt->cap_* already set */
    void (*capture_cancel)(void *user);                 /* lock held */
    void (*stop)(void *user);                           /* lock NOT held */
    /* create/remove the etaHEN .auto_start marker. 0 ok, -1 + msg. lock NOT held */
    int  (*set_autostart)(void *user, int on, char *msg, size_t n);
    void (*set_pointer)(void *user, int on);             /* lock held */
    void (*set_layer)(void *user, int layer);            /* lock held: 0 on foot, 1 vehicle */
    const char *profiles_dir;   /* custom profile files; NULL = import/delete not saved to disk */
    void (*retake)(void *user);                         /* drop and take keyboard/mouse again. lock NOT held */
    /* system part of the diagnostics report (firmware, devices, log tail). lock NOT held; returns length */
    int  (*diag_extra)(void *user, char *buf, size_t n);
    void (*set_stick)(void *user, int on);               /* lock held: GTA VI stick / minigame mode (F7) */
    void (*set_paused)(void *user, int on);              /* lock held: F6, virtual DualSense off */
    void (*activate)(void *user);
    /* v0.27 GTA VI gear finder: action 1 start, 0 stop, -1 status. "on|snaps|KB|state|in_vehicle|class". lock NOT held */
    int  (*gearscan)(void *user, int action, char *msg, size_t n);
    const char *gearscan_file;  /* where the snapshots go (served at /gearscan.bin) */                       /* standby / waiting: create the virtual DualSense now (= F12 / F8). lock NOT held */
    /* Guided test (/test). Snapshot is in-memory only. Commands are token-gated
     * by kbm_api_command when test_token is set. lock NOT held. */
    int  (*mouse_calibrate)(void *user, const char *action, char *msg, size_t n);
    int  (*test_state)(void *user, KbmTestState *state);
    int  (*test_command)(void *user, const char *action, const KbmQuery *q, char *msg, size_t n);
    const char *test_token;
    /* v25 E x F scanner: capture/cancel/reset/status + JSON export.
     * Token-gated by kbm_api_command. lock NOT held. */
    int  (*exf_command)(void *user, const char *action, const char *scene,
                        unsigned boot_id, char *msg, size_t n);
    int  (*exf_json)(void *user, int full_export, char *buf, size_t n);
    /* v28: real collection summary for prompt-icons API. lock NOT held. */
    void (*exf_summary)(void *user, KbmV28Summary *out);
    /* v46: endpoint-health/scanner diagnostics for prompt-icons API.
     * Called with the API lock held; must use its own lock, never the
     * API/test lock (the bridge snapshot takes that one). */
    void (*v46_summary)(void *user, KbmV46Diag *out);
    /* v47: measured-polling/verdict/drain diagnostics, same lock
     * contract as v46_summary. */
    void (*v47_summary)(void *user, KbmV47Diag *out);
    /* v48: extended scan range / sliced cost diagnostics. */
    void (*v48_summary)(void *user, KbmV48Diag *out);
    /* v49: absolute-pointer diagnostics, same lock contract. */
    void (*v49_summary)(void *user, KbmV49Diag *out);
    /* v50: large descriptor/report diagnostics, same lock contract. */
    void (*v50_summary)(void *user, KbmV50Diag *out);
    /* v53: system-identity collector diagnostics (own lock in the
     * bridge; default not_collected when no provider). */
    void (*v53_summary)(void *user, KbmV53Diag *out);
    /* v54: AOB signature collector diagnostics (own lock in the
     * gta6 module; default not_collected when no provider). */
    void (*v54_summary)(void *user, KbmV54Diag *out);
    /* v55: site-context collector diagnostics (own lock in the
     * gta6 module; default not_collected when no provider). */
    void (*v55_summary)(void *user, KbmV55Diag *out);
    /* v56: cave/state cleanliness collector diagnostics (own lock
     * in the gta6 module; default not_collected when no provider). */
    void (*v56_summary)(void *user, KbmV56Diag *out);
    /* v57: writable-proof journal diagnostics (own lock in the
     * gta6 module; default not_collected when no provider). */
    void (*v57_summary)(void *user, KbmV57Diag *out);
    /* v58: rollback-rehearsal journal diagnostics (own lock in the
     * gta6 module; default not_collected when no provider). */
    void (*v58_summary)(void *user, KbmV58Diag *out);
    /* v60: profile-key probe (process stack presence + model
     * sysctl) diagnostics, same lock contract. */
    void (*v60_summary)(void *user, KbmV60ProbeDiag *out);
    /* v64: persistent combo-baseline store. Load returns a
     * KbmV64LoadStatus and, when LOADED, the record text;
     * save stores the encoded record atomically. Called with
     * the API lock held, at most once for load and rarely for
     * save; must not take the API lock. NULL = memory only. */
    int (*v64_baseline_load)(void *user, char *buf, size_t cap,
                             size_t *len_out);
    int (*v64_baseline_save)(void *user, const char *data,
                             size_t len);
    /* v65: quarantine a corrupt/unreadable baseline record by
     * renaming it aside (evidence preserved, never deleted).
     * Same lock contract; 0 ok, msg names the aside file.
     * NULL = quarantine unavailable, record stays collect-only. */
    int (*v65_baseline_quarantine)(void *user, char *msg,
                                   size_t n);
    /* v66: injector deadline-grid / tick-latency diagnostics,
     * same lock contract as v47_summary. NULL = not_collected. */
    void (*v66_summary)(void *user, KbmV66Diag *out);
    /* v67: raw movement age at flush, same lock contract.
     * NULL = not_collected. */
    void (*v67_summary)(void *user, KbmV67Diag *out);
    /* v68: event-driven early wake, same lock contract.
     * NULL = not_collected. */
    void (*v68_summary)(void *user, KbmV68Diag *out);
    /* v69: measured DPI calibration, same lock contract.
     * NULL = not_collected / command unavailable. */
    void (*v69_summary)(void *user, KbmV69Diag *out);
    int (*v69_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v70: mouse acceleration linearity test, same lock contract.
     * NULL = not_collected / command unavailable. Read-only. */
    void (*v70_summary)(void *user, KbmV70Diag *out);
    int (*v70_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v71: optional anti-judder, same lock contract.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v71_summary)(void *user, KbmV71Diag *out);
    int (*v71_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v72: adaptive anti-judder interval, same lock contract.
     * NULL = not_collected. Read-only. */
    void (*v72_summary)(void *user, KbmV72Diag *out);
    /* v73: anti-judder preference remembered across boots.
     * NULL = not_collected. Read-only. */
    void (*v73_summary)(void *user, KbmV73Diag *out);
    /* v74: still-mouse jitter test, same lock contract.
     * NULL = not_collected / command unavailable. Read-only. */
    void (*v74_summary)(void *user, KbmV74Diag *out);
    int (*v74_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v75: click-health test, same lock contract.
     * NULL = not_collected / command unavailable. Read-only. */
    void (*v75_summary)(void *user, KbmV75Diag *out);
    int (*v75_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v76: scroll-wheel encoder-health test, same lock contract.
     * NULL = not_collected / command unavailable. Read-only. */
    void (*v76_summary)(void *user, KbmV76Diag *out);
    int (*v76_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v77: aim-button (right) health test, same lock contract.
     * NULL = not_collected / command unavailable. Read-only. */
    void (*v77_summary)(void *user, KbmV77Diag *out);
    int (*v77_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v78: fast-flick sensor test, same lock contract.
     * NULL = not_collected / command unavailable. Read-only. */
    void (*v78_summary)(void *user, KbmV78Diag *out);
    int (*v78_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v79: keyboard W health test, same lock contract.
     * NULL = not_collected / command unavailable. Read-only. */
    void (*v79_summary)(void *user, KbmV79Diag *out);
    int (*v79_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v81: one-glance startup readiness. Called with the API
     * lock held (the bridge g_lock): the provider reads the
     * guided-test/runtime gates directly and must NEVER
     * re-take that lock. NULL = not_collected. Read-only. */
    void (*v81_summary)(void *user, KbmV81Diag *out);
    /* v86: TV-readable mode remembered across boots.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v86_summary)(void *user, KbmV86Diag *out);
    int (*v86_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v87: toggle aim remembered across boots.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v87_summary)(void *user, KbmV87Diag *out);
    int (*v87_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v88: toggle sprint remembered across boots.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v88_summary)(void *user, KbmV88Diag *out);
    int (*v88_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v89: toggle walk remembered across boots.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v89_summary)(void *user, KbmV89Diag *out);
    int (*v89_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v90: toggle crouch remembered across boots.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v90_summary)(void *user, KbmV90Diag *out);
    int (*v90_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v91: toggle weapon wheel remembered across boots.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v91_summary)(void *user, KbmV91Diag *out);
    int (*v91_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v92: toggle cruise remembered across boots.
     * NULL = not_collected / command unavailable. Default off. */
    void (*v92_summary)(void *user, KbmV92Diag *out);
    int (*v92_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v93: accessibility preset in one button (v86-v92+v94 set).
     * NULL = not_collected / command unavailable. */
    void (*v93_summary)(void *user, KbmV93Diag *out);
    int (*v93_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
    /* v94: toggle brake remembered across boots.
     * NULL = not_collected / command unavailable. Default off.
     * Appended at the end: positional initializers keep working. */
    void (*v94_summary)(void *user, KbmV94Diag *out);
    int (*v94_command)(void *user, const char *action,
                       int distance_cm_x10, char *msg, size_t n);
} KbmApi;

/* Full state: {"runtime":{...},"config":{...},"keys":[...]}. Takes the lock.
 * config.edit holds the full detail of profile `edit` (NULL -> runtime profile). */
int kbm_api_state_json(KbmApi *api, const char *edit, char *buf, size_t n);
/* GET /api/test_state JSON. Read-only; never includes the session token. */
int kbm_api_test_state_json(KbmApi *api, char *buf, size_t n);
/* GET /api/hud_state JSON (v22): current context (foot/car/moto/bike/air/
 * passenger/ps_menu/menu/f7), manual/in-vehicle/aiming/menu/stick/pointer
 * flags, the context's actions with live remapped keys, a remaps alias map
 * for the /hud page and the in-game settings checklist. Read-only, no live
 * keystrokes, so it is not session-token gated (second screen / PiP). */
int kbm_api_hud_state_json(KbmApi *api, char *buf, size_t n);
/* GET /api/prompt_icons_state JSON (v23): real-icon gate state. */
int kbm_api_prompt_icons_json(KbmApi *api, char *buf, size_t n);
/* Fill title/name/source/native_suggested/profile from the resolver. Lock held. */
void kbm_runtime_set_title(KbmRuntime *rt, const KbmConfig *c, const char *tid);
/* path like "/api/bind". Writes a JSON reply into out. Returns HTTP status. */
int kbm_api_command(KbmApi *api, const char *path, const KbmQuery *q, char *out, size_t n);
/* POST /api/import: body = a profile JSON (export format). Saves it to
 * profiles_dir and applies it. Reply {"ok":true,"id":...} or an error. */
int kbm_api_import(KbmApi *api, const char *body, size_t len, char *out, size_t n);

/* GET /api/diag: plain-text report to attach to a bug report (no keystrokes). Returns length. */
int kbm_api_diag(KbmApi *api, char *buf, size_t n);

/* Assign key code to profile/action/slot. Removes the same key from other
 * actions of that profile (writes that action's id into moved_from). 0 ok, -1 err. */
int kbm_config_bind(KbmConfig *c, const char *profile, const char *action, int slot,
                    uint8_t code, char *moved_from, size_t mf_n);
/* 1 if another action of a different mode already uses that key (an "every mode" action
 * and a car/bike/plane one): both keep it, the mode one wins in its mode. */
int kbm_config_shadowed(const KbmConfig *c, const char *profile, const char *action, uint8_t code,
                        char *other, size_t n);

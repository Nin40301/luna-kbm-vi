/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI pure helpers: guided sensitivity calibration, report health,
 * stuck-input watchdog decisions and diagnostic redaction. Host-tested;
 * no PS5, disk or network dependencies.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int current_sens;          /* profile sens, 1..50 */
    int dpi;                   /* mouse DPI, 100..32000; 0 = unknown */
    int measured_cm_x100;      /* physical swipe length, cm * 100 */
    int measured_deg;          /* degrees turned during that swipe */
    int desired_cm360_x100;    /* target cm for a full 360, cm * 100 */
    int ads_pct;               /* current ADS sensitivity percent */
    int yratio;                /* current Y/X percent */
} KbmLunaCalibrationInput;

typedef struct {
    int valid;
    int clamped;
    int current_cm360_x100;
    int recommended_sens;
    int recommended_ads_pct;
    int recommended_yratio;
    int scale_milli;           /* recommended/current sensitivity * 1000 */
    int counts_per_360;        /* from DPI and desired cm/360; 0 if DPI unknown */
    int edpi;                  /* DPI * recommended_sens / 10, rough comparison only */
    char code[32];             /* OK, INVALID_INPUT, CLAMPED_TO_PROFILE_RANGE */
} KbmLunaCalibration;

int kbm_luna_calibrate(const KbmLunaCalibrationInput *in, KbmLunaCalibration *out);

#define KBM_LUNA_HEALTH_RING 64

typedef struct {
    uint64_t last_ns;
    uint32_t reports;
    uint32_t gaps_over_50ms;
    uint32_t max_gap_ms;
    uint32_t ring_ms[KBM_LUNA_HEALTH_RING];
    unsigned ring_n;
    unsigned ring_head;
    uint64_t total_gap_ms;
} KbmLunaHealth;

typedef struct {
    int polling_hz;            /* estimated from recent report intervals; 0 unknown */
    int avg_gap_ms_x10;
    int jitter_ms_x10;         /* mean absolute deviation from avg gap, *10 */
    uint32_t max_gap_ms;
    uint32_t gaps_over_50ms;
    long long age_ms;          /* -1 unknown */
    char status[24];           /* unknown, ok, silent, jittery, gappy */
} KbmLunaHealthSnapshot;

void kbm_luna_health_init(KbmLunaHealth *h);
void kbm_luna_health_report(KbmLunaHealth *h, uint64_t now_ns);
void kbm_luna_health_snapshot(const KbmLunaHealth *h, uint64_t now_ns,
                              KbmLunaHealthSnapshot *out);

/* Stuck-input decision. Holding W while driving can be legitimate, so this
 * only becomes an automatic release when the device also stopped reporting:
 * a held key/button plus a silent report stream is the dangerous case. */
typedef enum {
    KBM_LUNA_STUCK_NONE = 0,
    KBM_LUNA_STUCK_WARN = 1,
    KBM_LUNA_STUCK_RELEASE = 2
} KbmLunaStuckAction;

KbmLunaStuckAction kbm_luna_stuck_decision(int any_down, uint64_t down_since_ns,
                                           uint64_t last_report_ns, uint64_t now_ns);

/* Copy text while redacting IPv4 addresses, token=..., Authorization values
 * and long hex session-like values after token/key/secret labels. Returns
 * bytes written excluding NUL, or -1 if out is too small. */
int kbm_luna_redact_diagnostic(const char *in, char *out, size_t out_n);

/* FNV-1a 64 checksum for config/profile backup manifests. Not a security
 * signature; it detects accidental corruption/truncation before restore. */
uint64_t kbm_luna_checksum64(const void *data, size_t len);
int kbm_luna_backup_manifest(const char *version, const char *name,
                             const void *data, size_t len,
                             char *out, size_t out_n);

/* stream_healthy != 0 means the USB worker/endpoint is alive with no
 * start/complete errors: silence then means "key legitimately held"
 * (change-only HID), never a reason to release. */
KbmLunaStuckAction kbm_luna_stuck_decision2(int any_down, uint64_t down_since_ns,
                                            uint64_t last_report_ns, uint64_t now_ns,
                                            int stream_healthy);

/* Languages shipped by the LUNA UI.  Returns 1 for a supported UI code
 * (pt/en/es/ru/fr/de/it/ja/zh, with optional region such as pt-BR). */
int kbm_luna_language_supported(const char *code);

/* Live in-game adjustment (hotkeys / visual sliders).  All values are
 * clamped to the same ranges as profile settings. */
typedef struct { int sens; int ads_pct; int yratio; } KbmLunaAimSettings;
int kbm_luna_adjust_aim(KbmLunaAimSettings *aim, int sens_delta,
                        int ads_delta, int yratio_delta);

/* Honest compatibility classification.  Keyboard/mouse as a virtual
 * DualSense is the safe fallback for any valid PPSA title; the raw-aim
 * hook is only allowed for the exact title/version pair already proven
 * by the base project.  Unknown version never enables a hook. */
typedef struct {
    char firmware_status[24];   /* declared_range, outside_declared, unknown */
    char title_status[24];      /* known_gta6, valid_unknown, invalid */
    char raw_aim_status[24];    /* proven_pair, pending_version, not_proven */
    int kbm_fallback_allowed;
    int raw_aim_hook_allowed;
    int framegen_allowed;       /* always 0 in this line */
    char pkg_contract[40];      /* kstuff_fpkg_fake_signed */
    char readiness_message[48]; /* FPKG patch installed successfully */
    int loader_port;            /* elfldr port expected by the launcher */
    char technical_fallback[32];/* folder_elf_technical */
} KbmLunaCompatibility;
void kbm_luna_classify_compatibility(int firmware_major, int firmware_minor,
                                     const char *title_id,
                                     const char *gta_version,
                                     KbmLunaCompatibility *out);

/* Autoteste category for a guided stage/error, so the UI and exported
 * diagnostic can separate install, device, virtual, launch and GTA
 * version problems without jargon.  Returns a static string. */
const char *kbm_luna_autotest_category(const char *stage, const char *error_code);

/* Triple-touchpad menu gesture.  In LUNA the touchpad button is the M key
 * (profile map: M -> TOUCHPAD), so three quick M presses are the keyboard
 * equivalent of clicking the DualSense touchpad three times.  The detector
 * is pure/host-tested: feed rising edges only; it returns 1 exactly once on
 * the third tap inside the window and then resets, so holding M or slow
 * map opens never trigger the menu. */
typedef struct {
    uint64_t first_ns;
    uint64_t last_ns;
    int count;
} KbmLunaTripleTap;
void kbm_luna_triple_tap_init(KbmLunaTripleTap *t);
int kbm_luna_triple_tap_edge(KbmLunaTripleTap *t, uint64_t now_ns);

/* v15 menu/settings state machines. Pure so the exact return paths Miguel
 * hit on hardware (PS quick menu -> GTA, F11 reopening settings) are host
 * tested without a console. */
typedef enum {
    KBM_LUNA_OVERLAY_KEEP = 0,
    KBM_LUNA_OVERLAY_ON = 1,
    KBM_LUNA_OVERLAY_OFF = 2
} KbmLunaOverlayAction;
typedef struct {
    int overlay_on;
    int title_is_game;
    int focus_known;       /* focus API returned a value this sample */
    int focus_is_game;     /* focused app == running big app */
    int focus_is_settings; /* focused app == LUNA browser/settings */
    int ps_edge;           /* PS/Windows rising edge since last sample */
    int confirm_edge;      /* Enter/Cross while overlay was on */
    int gameplay_alive;    /* GTA camera hook hits are advancing */
    uint64_t overlay_since_ns;
    uint64_t now_ns;
} KbmLunaOverlayInput;
KbmLunaOverlayAction kbm_luna_overlay_decision(const KbmLunaOverlayInput *in);

typedef enum {
    KBM_LUNA_SETTINGS_NONE = 0,
    KBM_LUNA_SETTINGS_OPEN = 1,
    KBM_LUNA_SETTINGS_CLOSE = 2
} KbmLunaSettingsAction;
typedef struct {
    int open;
    uint64_t last_toggle_ns;
} KbmLunaSettingsToggle;
KbmLunaSettingsAction kbm_luna_settings_toggle(KbmLunaSettingsToggle *s,
                                               uint64_t now_ns);

typedef struct { int sens; int raw_sens; } KbmLunaSensPreset;
int kbm_luna_sens_preset(const char *name, KbmLunaSensPreset *out);
int kbm_luna_raw_cm360_x100(int dpi, int raw_sens);
int kbm_luna_migrate_gta_sens(int sens, int raw_sens, int has_raw_sens,
                              int already_migrated, int *out_sens,
                              int *out_raw_sens);
const char *kbm_luna_aim_mode(int is_gta6, int raw_active, int gta_state,
                              int overlay, int pointer_mode, int stick_mode,
                              int weapon_wheel, int hooks_allowed);

/* Gate1 B1: ONE aim_reason for every surface (/hud, /test, API, toast,
 * log). Priority is deliberate: a user-visible pause the player caused
 * (paused/overlay/pointer/stick/calib/dpad/wheel) beats hook state, and
 * menu_jogo / hook_stale / camera_idle are three different signals:
 * menu = game camera time frozen, hook_stale = game time advancing but
 * cave hits stopped, camera_idle = hook attached but camera not calling
 * it right now. gta_state: 0 off 1 waiting 2 unsupported 3 blocked
 * 4 detect 5 attached 6 active (mirrors GTA6_ST_*). */
typedef struct {
    int raw_active, is_gta6, hooks_allowed, gta_state;
    int paused, overlay, pointer_mode, stick_mode, calib_active;
    int mouse_dpad, weapon_wheel;
    int menu_jogo, hook_stale, camera_idle;
} KbmLunaAimInput;
const char *kbm_luna_aim_reason(const KbmLunaAimInput *in);
/* PT-BR label for /hud + toast: "Mira 1:1 ATIVA" or
 * "Mira 1:1 INATIVA — <motivo>". Unknown reason stays honest. */
const char *kbm_luna_aim_reason_label_pt(const char *reason);

/* Sustained-transition tracker: a reason only becomes a toast/log
 * transition after holding >=1 s, and toasts are at least 5 s apart,
 * so raw flapping at a menu edge never spams. Feed every tick;
 * returns 1 exactly once per confirmed transition. */
typedef struct {
    char announced[32];   /* last confirmed reason, "" = none yet */
    char candidate[32];
    uint64_t candidate_since_ns;
    uint64_t last_toast_ns;
} KbmLunaAimTracker;
int kbm_luna_aim_tracker_feed(KbmLunaAimTracker *t, const char *reason,
                              uint64_t now_ns);

/* Gate2 F10/F11: one semantics table for menu_hotkey modes
 * (0 both=F10+F11+CtrlAltM, 1 f11, 2 ctrl_alt_m, 3 triple, 4 all).
 * source: 0 F10, 1 F11, 2 Ctrl+Alt+M, 3 triple touchpad/M.
 * Shift+F10 (dead-zone finder) is NOT a menu source in any mode. */
int kbm_luna_menu_hotkey_allows(int mode, int source);
const char *kbm_luna_menu_hotkey_label_pt(int mode);

/* Anti-jitter / axis stabilization (v15, vector form in v17).  This is
 * deliberately not a heavy smoothing filter and never decides X and Y
 * separately: one scalar gain is applied to the whole (dx,dy) vector, so a
 * diagonal keeps its angle instead of snapping to a cardinal axis.  Flicks
 * and sustained movement pass immediately.  Only an isolated micro-vector is
 * partly held; if movement continues in a compatible direction the held
 * fraction is released, and if it reverses quickly (sensor/combat
 * oscillation) the held fraction is cancelled and the reversal is attenuated
 * as a vector.  Y stabilization is adaptive/deferred for the same reason:
 * a sustained shallow diagonal eventually receives its full Y.  Outputs are
 * milli-counts so fine movement is preserved instead of being truncated. */
typedef struct {
    int level;                 /* 0 off, 1 light, 2 strong */
    int y_stabilize_pct;       /* 0..100: reduce tiny Y while X dominates */
    int bias_x_milli;          /* calibrated centre bias, milli-counts/report */
    int bias_y_milli;
    int noise_milli;           /* calibrated still-mouse noise */
    int held_x_milli, held_y_milli;
    int stab_held_y_milli;     /* deferred Y from adaptive stabilization */
    int prev_x_milli, prev_y_milli;
    int prev_sign_x, prev_sign_y;
    uint64_t last_ns, last_move_ns, last_y_ns, last_osc_ns;
    uint32_t oscillations;
    int noise_ema_milli;
    int deadband_milli;        /* adaptive diagnostic deadband */
    int last_out_x_milli, last_out_y_milli;
} KbmLunaJitter;
void kbm_luna_jitter_configure(KbmLunaJitter *j, int level, int y_stabilize_pct,
                               int bias_x_milli, int bias_y_milli, int noise_milli);
void kbm_luna_jitter_reset(KbmLunaJitter *j);
void kbm_luna_jitter_feed(KbmLunaJitter *j, int dx, int dy, uint64_t t_ns,
                          int *out_x_milli, int *out_y_milli);
const char *kbm_luna_jitter_state(const KbmLunaJitter *j, uint64_t now_ns);

/* Still-mouse centre/noise calibration.  Feed every accepted mouse report
 * (including zero reports) for three seconds while the mouse is untouched. */
typedef struct {
    int active, done, valid;
    uint64_t start_ns;
    uint32_t reports, nonzero, flips_x, flips_y;
    long sum_x, sum_y, abs_x, abs_y;
    int max_abs, prev_sign_x, prev_sign_y;
    int bias_x_milli, bias_y_milli, noise_milli;
    char code[32];             /* running, ok, moved, cancelled */
} KbmLunaMouseCalib;
void kbm_luna_mouse_calib_start(KbmLunaMouseCalib *c, uint64_t now_ns);
void kbm_luna_mouse_calib_feed(KbmLunaMouseCalib *c, int dx, int dy, uint64_t now_ns);
int kbm_luna_mouse_calib_poll(KbmLunaMouseCalib *c, uint64_t now_ns); /* 1 when finished */
void kbm_luna_mouse_calib_cancel(KbmLunaMouseCalib *c);

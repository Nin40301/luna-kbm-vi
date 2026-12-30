/* SPDX-License-Identifier: GPL-3.0-or-later
 * In-memory guided-test and automatic-launch state for LUNA KBM VI.
 * Nothing in this module writes keystrokes to disk or to a log.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include "kbm_luna.h"
#include "kbm_v46.h"
#include "kbm_v47.h"
#include "kbm_v48.h"
#include "kbm_v49.h"
#include "kbm_v50.h"

#define KBM_TEST_MAX_DEVICES 4
#define KBM_TEST_RECOVERY_MAX 3
#define KBM_TEST_LAUNCH_MAX_ATTEMPTS 4
#define KBM_TEST_MOUSE_VEC_BUCKETS 12
#define KBM_TEST_MOUSE_VEC_WINDOW_MS 120

/* Parameter forms for sceSystemServiceLaunchApp.  The bridge owns the actual
 * system call; this pure state machine only chooses/records the bounded form.
 * NULL is the documented-defaults form in SharpProspero.  CTX32 is the
 * 0x20-byte context form reported by other PS5 launchers, with structsize=32;
 * no undocumented field offset is invented here. */
#define KBM_LAUNCH_PARAM_NONE 0
#define KBM_LAUNCH_PARAM_NULL 1
#define KBM_LAUNCH_PARAM_CTX32 2

typedef enum {
    KBM_LAUNCH_ACTION_NONE = 0,
    KBM_LAUNCH_ACTION_CALL = 1,
    KBM_LAUNCH_ACTION_CONFIRMED = 2,
    KBM_LAUNCH_ACTION_FALLBACK = 3,
    KBM_LAUNCH_ACTION_BLOCKED = 4,
    KBM_LAUNCH_ACTION_ALREADY = 5
} KbmLaunchAction;

typedef struct {
    int active;
    char path[32];
    uint16_t vid;
    uint16_t pid;
    int keyboard_iface;
    int keyboard_ep;
    int mouse_iface;
    int mouse_ep;
    int candidate_count;
    int useful_count;
    int ignored_count;
    int inventory_flags;
    int best_keyboard_score;
    int best_mouse_score;
} KbmTestDevice;

/* v22 HID mouse diagnostics snapshot (filled by the bridge from the live
 * USB worker; host tests fill it directly). All fields are plain values so
 * /api/test_state can serialize them without touching USB state. */
typedef struct {
    int present;              /* a mouse worker published diagnostics */
    uint16_t vid, pid;
    int protocol;             /* 0 boot, 1 report, -1 unknown */
    char protocol_name[12];   /* "boot" | "report" | "unknown" */
    int bits_x, bits_y;       /* descriptor axis widths, 0 = unknown */
    int xy_bits;              /* min(bits_x, bits_y) when known */
    int b_interval;           /* raw bInterval from the endpoint descriptor */
    int b_interval_ms;        /* v30: interval_us/1000, 0 when speed unknown */
    int usb_speed;            /* v30: 0 unknown, 3 high (inferred max_packet>64) */
    int interval_us;          /* v30: true interrupt interval, 0 unknown */
    int nominal_hz;           /* v30: 1e6/interval_us, 0 unknown */
    int max_packet;
    int req_len;
    int32_t max_abs_dx, max_abs_dy;  /* largest |delta| seen this take */
    uint32_t clip_127_hits;   /* boot reports saturated at +-127 */
    int polling_hz;           /* reports/s over the last stats window */
    uint32_t gap_us_p50, gap_us_p95, gap_us_p99, gap_us_max; /* p99: v47 */
    uint32_t max_batch;       /* largest completion batch in the window */
    uint32_t reports;         /* mouse reports this take (window total) */
    char fallback_reason[40]; /* "" | set_protocol_failed | no_decodable_reports | no_descriptor */
    int kb_keys_max;          /* v41: most simultaneous keys decoded (NKRO) */
    int kb_last_count;        /* v41: keys in the last keyboard report */
    uint32_t kb_over6_reports;     /* v41: reports with >6 keys (were cut) */
    uint32_t kb_truncated_reports; /* v41: reports past the 32-key cap */
    int consumer_present;     /* v42: consumer/media interface captured */
    int consumer_iface;       /* v42: its interface number, -1 none */
    uint32_t consumer_reports;/* v42: consumer reports decoded */
    int consumer_last_count;  /* v42: media keys down in last report */
    uint32_t consumer_unknown;/* v42: unmapped consumer usages seen */
    int set_idle_ok;          /* v42: SET_IDLE(0) accepted ifaces */
    int set_idle_fail;        /* v42: SET_IDLE(0) refused (non-fatal) */
    int led_present;          /* v43: LED output proven (desc or boot) */
    int led_iface;            /* v43: keyboard iface LEDs go to, -1 none */
    int led_caps, led_num, led_scroll; /* v43 lock state owned here */
    uint32_t led_reports_ok;  /* v43: SET_REPORT LED accepted */
    uint32_t led_reports_fail;/* v43: SET_REPORT LED refused (non-fatal) */
    uint32_t resync_attempts; /* v44: GET_REPORT resync attempts */
    uint32_t resync_ok;       /* v44: answers decoded and applied */
    uint32_t resync_fail;     /* v44: stall/error/undecodable (non-fatal) */
    char resync_last_reason[24]; /* v44: none|kb_released|kb_held|kb_error|mouse_*|*_escalated */
    int resync_kb_age_ms;     /* v44: age of last kb report, -1 unknown */
    int resync_mouse_age_ms;  /* v44: age of last mouse report, -1 unknown */
    KbmV46Diag v46;           /* v46: endpoint-health escalations + scanner cache */
    KbmV47Diag v47;           /* v47: measured polling + verdict + adaptive drain */
    KbmV48Diag v48;           /* v48: extended scan range + cost verdict */
    KbmV49Diag v49;           /* v49: absolute pointer -> relative delta */
    KbmV50Diag v50;           /* v50: large descriptor/report verdict */
} KbmHidDiag;

/* v22 cave telemetry (read-only): frame_hits is the cave counter,
 * camtime_ms the game's g_camtime_ms sampled by gta6_poll. camtime_valid
 * is 0 when the hook is not attached / the read is unavailable, so the UI
 * never presents an invented value. */
typedef struct {
    uint32_t frame_hits;
    int frame_hits_rate_hz_x10;
    uint32_t camtime_ms;
    int camtime_valid;
    uint32_t cave_last_time_ms;
    int hook_live;
    int zoom_x_milli, zoom_y_milli, zoom_valid; /* v24 pair, v27 scale */
    int zoom_age_ms, zoom_usable;
    int zoom_scale_x_milli, zoom_scale_y_milli, zoom_user_pct;
    char zoom_context[12];  /* hip|ads|scope|vehicle */
    char zoom_source[16];   /* game_zoom|fallback|lock_zero */
    char zoom_reason[24];   /* fallback reason code */
} KbmCaveDiag;

typedef struct {
    char stage[24];
    char error_code[48];
    char message[224];
    char selected_title[12];
    char current_title[12];
    char launch_state[24];
    char launch_message[224];
    char launch_block_code[48];

    int hub_ok;
    int receiver;
    int virtual_ok;
    int paused;
    int physical_seen;          /* a real controller was seen this session */
    int physical_known;         /* tracker count is meaningful */
    int physical_on_count;      /* known real controllers connected now */
    int physical_off_confirmed;
    uint64_t physical_off_confirmed_ns;
    int launch_auto_enabled;    /* v7 automatic build: 1; safe/manual build: 0 */
    int framegen_enabled;       /* always 0: no framegen module is integrated */
    int framegen_supported;     /* always 0 until a title/version profile is proven */

    uint8_t keys_down[32];
    uint8_t keys_validated[32];
    uint8_t modifiers;
    int enter_armed;            /* Enter was released after physical_off stage */
    int enter_confirm_pending;  /* one rising Enter edge for the bridge */

    uint32_t kb_accepted;
    uint32_t kb_rejected;
    uint32_t mouse_accepted;
    uint32_t mouse_rejected;
    uint64_t now_ns;
    uint64_t kb_last_ns;
    uint64_t mouse_last_ns;

    int mouse_buttons;
    int mouse_last_dx;
    int mouse_last_dy;
    int mouse_last_wheel;
    uint32_t mouse_total_abs_dx;
    uint32_t mouse_total_abs_dy;
    int mouse_move_x;
    int mouse_move_y;
    int mouse_lmb;
    int mouse_rmb;
    int mouse_wheel_validated;
    /* v17 continuous mouse vector for the test screen: signed raw counts
     * summed over a 120 ms sliding window (12 x 10 ms buckets).  This is
     * what lets the UI draw an arrow at any angle; last_dx/last_dy alone
     * only ever showed cardinal signs and never decayed. */
    int32_t mouse_vec_bucket_x[KBM_TEST_MOUSE_VEC_BUCKETS];
    int32_t mouse_vec_bucket_y[KBM_TEST_MOUSE_VEC_BUCKETS];
    uint64_t mouse_vec_bucket_epoch[KBM_TEST_MOUSE_VEC_BUCKETS];
    int32_t mouse_vec_x_milli, mouse_vec_y_milli;
    uint32_t mouse_vec_seq;

    KbmLunaHealth kb_health;
    KbmLunaHealth mouse_health;
    uint64_t keys_down_since_ns;
    uint64_t mouse_buttons_since_ns;
    int stuck_warning;
    int stuck_releases;

    int recovery_attempts;
    int recovery_max;
    int recovery_cooldown_s;
    char recovery_state[24];
    uint64_t recovery_last_ns;
    uint64_t recovery_window_start_ns;

    KbmTestDevice devices[KBM_TEST_MAX_DEVICES];

    int keyboard_ok;
    int mouse_ok;
    int keyboard_fresh;
    int mouse_fresh;
    int input_fresh_ok;
    int prephysical_ok;
    int launch_ok;

    /* Automatic launch bookkeeping.  All times are monotonic ns; the API
     * exposes only ages/deadlines, never a token or keystroke log. */
    uint32_t launch_generation;
    int launch_attempts;
    int launch_param_mode;
    int launch_next_param_mode;
    int32_t launch_rc;
    int launch_rc_valid;
    int launch_app_id;
    int launch_current_app_id;
    uint64_t launch_requested_ns;
    uint64_t launch_deadline_ns;
    uint64_t launch_next_attempt_ns;
    uint64_t launch_confirmed_ns;

    KbmHidDiag hid;           /* v22 mouse HID diagnostics */
    KbmCaveDiag cave;         /* v22 raw-aim cave telemetry (read-only) */
} KbmTestState;

typedef enum {
    KBM_F8_NOOP = 0,
    KBM_F8_ACTIVATE = 1,
    KBM_F8_RETAKE = 2,
    KBM_F8_COOLDOWN = 3
} KbmF8Action;

void kbm_test_init(KbmTestState *s);
void kbm_test_reset(KbmTestState *s);
void kbm_test_keyboard_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns);
void kbm_test_mouse_report(KbmTestState *s, const uint8_t *buf, uint32_t len, uint64_t now_ns);
void kbm_test_rejected(KbmTestState *s, int kind, uint64_t now_ns);
int kbm_test_key_down(const KbmTestState *s, uint8_t code);
int kbm_test_key_validated(const KbmTestState *s, uint8_t code);
int kbm_test_title_valid(const char *title_id);
void kbm_test_evaluate(KbmTestState *s);

/* Guided flow.  Confirm returns 1 when newly accepted, 0 when it was already
 * confirmed, and -1 when blocked (gates incomplete or a known physical
 * DualSense is still on). */
int kbm_test_confirm_physical_off(KbmTestState *s, uint64_t now_ns);
int kbm_test_take_enter_confirm(KbmTestState *s);
int kbm_test_select_title(KbmTestState *s, const char *title_id, uint64_t now_ns);

/* Exactly-once launch reservation.  CALL means the caller must perform one
 * sceSystemServiceLaunchApp attempt with *param_mode and then report the
 * result.  Duplicate calls while launching/confirming/launched return ALREADY
 * and never reserve another attempt.  After manual fallback, only an explicit
 * retry (button/API command, not the watcher) may start a new cycle. */
KbmLaunchAction kbm_test_launch_begin(KbmTestState *s, uint64_t now_ns,
                                      int explicit_retry,
                                      uint32_t *generation_out,
                                      int *param_mode_out);
int kbm_test_launch_result(KbmTestState *s, uint32_t generation, int32_t rc,
                           int symbol_available, uint64_t now_ns);
KbmLaunchAction kbm_test_launch_observe(KbmTestState *s, const char *current_title,
                                        int current_app_id, uint64_t now_ns,
                                        uint32_t *generation_out,
                                        int *param_mode_out);
int kbm_test_launch_fail(KbmTestState *s, uint32_t generation,
                         const char *block_code, const char *message,
                         uint64_t now_ns);
int kbm_test_launch_in_progress(const KbmTestState *s);

/* Recovery is deliberately bounded: at most KBM_TEST_RECOVERY_MAX retakes in
 * a five-minute window, with 2 s / 5 s / 10 s spacing. Returns 1 and records
 * the attempt when allowed; returns 0 and sets cooldown seconds otherwise. */
int kbm_test_recovery_request(KbmTestState *s, uint64_t now_ns);
void kbm_test_recovery_success(KbmTestState *s);

/* Pure decision used by the bridge and host tests. The important regression
 * case is normal mode + no activation yet + no mouse activity: F8 must retake,
 * never silently do nothing. */
KbmF8Action kbm_test_f8_decision(int diag_only, int activation_requested,
                                 int mouse_green_fresh, int retake_pending);

/* Length-checked token comparison without early exit on the first mismatch. */
int kbm_test_token_equal(const char *expected, const char *given);

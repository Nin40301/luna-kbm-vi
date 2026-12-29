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

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v27 P1: measured zoom/ADS scale, ONE source of zoom scaling.
 *
 * Problem (PESQUISA-CAMERA-RAW-V26.md P1): the cave adds the raw mouse
 * delta AFTER the game's own look multiplier ([rbx] *= [rbx+0x30]),
 * so ADS/scope turned at hip rad/count -- faster on screen the more
 * the game zooms. The [rbx+0x30]/[rbx+0x34] pair has been sampled as
 * telemetry since v24 (zoom_x/zoom_y, hypothesis: zoom/FOV scale).
 *
 * v27 semantics (declared, one source only):
 *   effective_scale = game_zoom * user_pct(context) / 100
 * - game_zoom is the ONLY zoom/FOV source. There is no second zoom
 *   compensation anywhere: ads_pct/scope_pct/vehicle_pct are user
 *   PREFERENCE multipliers (default 100 = neutral), applied exactly
 *   once. Setting ads_pct=50 means "half of whatever the game zoom
 *   gives", never "zoom compensation stacked on zoom compensation".
 * - The measured pair is used only when it is plausible AND fresh:
 *   each axis in [KBM_V27_ZOOM_MIN_MILLI, KBM_V27_ZOOM_MAX_MILLI]
 *   (0.010..2.000, hip expected ~1.000), axes within 4x of each
 *   other, sample age and hook age <= KBM_V27_ZOOM_FRESH_MS.
 *   Anything else is a DECLARED fallback (reason named): the mouse
 *   keeps the v26 behaviour for that context (hip 1.0, ADS ads_pct,
 *   scope scope_pct, vehicle vehicle_pct) and the log/API say why.
 *   In particular, if the pair turns out NOT to be a normalized zoom
 *   (e.g. hip reads 0.020 or 35.0), the range gate rejects it and
 *   v27 behaves exactly like v26 -- it cannot crush or explode aim.
 * - Look lock: both axes exactly zero, fresh, for
 *   KBM_V27_LOCK_SAMPLES consecutive samples => scale 0, the mouse
 *   sums nothing (minigame/cutscene lock, larp fix). Dropped counts
 *   are counted, never accumulated for a later jump. A single zero
 *   sample, a partial zero, or a stale zero is NOT a lock.
 * - Context: vehicle > scope > ADS > hip. Scope is ADS with a valid
 *   measured zoom <= KBM_V27_SCOPE_MAX_MILLI (deep zoom); without a
 *   valid zoom there is no scope detection and ADS pct applies.
 * - Y: yratio stays a separate user ratio applied by the caller on
 *   top of scale_y; zoom_y already carries the game's own Y scale.
 *
 * Pure integer module (milli units), host-tested. No new libc imports
 * beyond snprintf/memset (already used by kbm_v26): the v25 coleta
 * boot failure (calloc/qsort) must not repeat.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define KBM_V27_ZOOM_MIN_MILLI   10    /* 0.010: below this is not zoom */
#define KBM_V27_ZOOM_MAX_MILLI   2000  /* 2.000: wider-than-hip FOV cap */
#define KBM_V27_ZOOM_FRESH_MS    250   /* sample + hook age limit */
#define KBM_V27_LOCK_SAMPLES     3     /* consecutive fresh zero pairs */
#define KBM_V27_SCOPE_MAX_MILLI  350   /* ADS zoom <= 0.350 = scope */
#define KBM_V27_PCT_MIN          10
#define KBM_V27_PCT_MAX          400

typedef enum {
    KBM_V27_CTX_HIP = 0,
    KBM_V27_CTX_ADS,
    KBM_V27_CTX_SCOPE,
    KBM_V27_CTX_VEHICLE
} KbmV27Context;

typedef enum {
    KBM_V27_SRC_GAME_ZOOM = 0, /* measured zoom * user pct (once) */
    KBM_V27_SRC_FALLBACK,      /* v26 behaviour, reason named */
    KBM_V27_SRC_LOCK_ZERO      /* game look lock: scale 0 */
} KbmV27Source;

typedef enum {
    KBM_V27_REASON_NONE = 0,
    KBM_V27_REASON_NO_SAMPLE,     /* zoom never read / read failed */
    KBM_V27_REASON_STALE_SAMPLE,  /* sample older than fresh window */
    KBM_V27_REASON_STALE_HOOK,    /* hook silent: zoom not current */
    KBM_V27_REASON_OUT_OF_RANGE,  /* axis outside plausible zoom range */
    KBM_V27_REASON_AXIS_MISMATCH, /* x/y ratio implausible (>4x) */
    KBM_V27_REASON_PARTIAL_ZERO,  /* one axis zero, other not */
    KBM_V27_REASON_ZERO_UNCONFIRMED, /* zero pair, lock not yet proven */
    KBM_V27_REASON_COUNT
} KbmV27Reason;

const char *kbm_v27_context_name(KbmV27Context c);
const char *kbm_v27_source_name(KbmV27Source s);
const char *kbm_v27_reason_name(KbmV27Reason r);

/* Consecutive-fresh-zero tracker for the look lock. Feed every zoom
 * sample (valid read or not); a non-zero, stale or missing sample
 * resets the streak. Returns the current streak. */
typedef struct { int zero_streak; } KbmV27Lock;
void kbm_v27_lock_init(KbmV27Lock *l);
int kbm_v27_lock_feed(KbmV27Lock *l, int zoom_valid, int zoom_x_milli,
                      int zoom_y_milli, int sample_age_ms, int hook_age_ms);

typedef struct {
    int zoom_valid;       /* state read succeeded at least once */
    int zoom_x_milli;     /* measured pair x1000 (1000 = hip 1.0) */
    int zoom_y_milli;
    int sample_age_ms;    /* ms since the pair was sampled, -1 unknown */
    int hook_age_ms;      /* ms since frame_hits advanced, -1 unknown */
    int zero_streak;      /* from KbmV27Lock */
    int ads_active;       /* physical RMB aim context (foot) */
    int in_vehicle;       /* game says vehicle (look-around) */
    int ads_pct;          /* user preference %, default 100 */
    int scope_pct;        /* user preference %, default 100 */
    int vehicle_pct;      /* user preference %, default 100 */
} KbmV27Input;

typedef struct {
    KbmV27Context context;
    KbmV27Source source;
    KbmV27Reason reason;  /* fallback reason, NONE for game_zoom/lock */
    int zoom_usable;      /* measured pair passed every gate */
    int user_pct;         /* preference applied (exactly once) */
    int scale_x_milli;    /* effective yaw scale x1000 */
    int scale_y_milli;    /* effective pitch scale x1000 (before yratio) */
} KbmV27Decision;

KbmV27Decision kbm_v27_decide(const KbmV27Input *in);

/* Apply a decision to a milli-count pair, conserving the pair: the
 * same scale decision shapes both axes, lock zeroes both. Output is
 * milli-counts x1000 (micro-counts) so small scales lose nothing to
 * truncation; callers divide by 1000.0. */
void kbm_v27_apply(const KbmV27Decision *d, int64_t dx_milli, int64_t dy_milli,
                   int64_t *out_dx_micro, int64_t *out_dy_micro);

/* 5 s CAMERA-ZOOM log window. Caller serializes (bridge g_lock). */
typedef struct {
    uint64_t flushes_zoom, flushes_fallback, flushes_lock;
    uint64_t fallback_by_reason[KBM_V27_REASON_COUNT];
    int64_t lock_dropped_abs_milli; /* counts eaten by the look lock */
    int last_zoom_x_milli, last_zoom_y_milli;
    int last_scale_x_milli, last_scale_y_milli;
    int last_user_pct;
    KbmV27Context last_context;
    KbmV27Source last_source;
    KbmV27Reason last_reason;
    int have_last;
} KbmV27Stats;

void kbm_v27_stats_init(KbmV27Stats *s);
void kbm_v27_stats_flush(KbmV27Stats *s, const KbmV27Input *in,
                         const KbmV27Decision *d,
                         int64_t dx_milli, int64_t dy_milli);
void kbm_v27_stats_window_take(KbmV27Stats *s, KbmV27Stats *out);
int kbm_v27_stats_window_active(const KbmV27Stats *s);
/* Format the CAMERA-ZOOM log line (no trailing newline). */
int kbm_v27_format_log(char *buf, size_t n, const KbmV27Stats *window);

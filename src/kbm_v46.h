/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v46 — HID amplo/reconnect: endpoint-health escalation
 * and scanner negative-cache + replug debounce (roadmap v41-50;
 * PESQUISA-HID-GENERICO-PS5-LUNA.md P2 items 12/13).
 *
 * Gap closed: until v45 only a silent mouse had automatic recovery.
 * A captured endpoint that stalled repeatedly, kept completing with
 * another error status, or kept failing USB_FS_START only grew the
 * RATE log counters — clear-stall + re-arm looped silently forever.
 * And the scanner re-probed every non-HID / no-match ugen path on
 * every 1 s pass, with no cache and no replug debounce, so a fast
 * replug could collide with the previous worker on the same path.
 *
 * v46 adds two pure, host-tested, allocation-free pieces:
 *  1. Per-endpoint health: consecutive stall / other-status / START
 *     failure counters (success zeroes them). Reaching a threshold
 *     inside a time window escalates ONCE per episode (latched until
 *     a success or a reset) with a named reason; the bridge feeds it
 *     from the existing endpoint window stats and escalates through
 *     the existing bounded request_recovery (budget/cooldown kept,
 *     never a loop).
 *  2. Scanner cache: a known non-HID / no-match path is skipped for
 *     a short TTL. A present device is identity-checked cheaply
 *     (VID/PID): a different VID/PID on the same path, or TTL
 *     expiry, re-probes immediately. A replug of the same VID/PID
 *     on the same path < 2 s after release is debounced instead of
 *     recapturing in a loop.
 * Pure C, no allocation, injected clock (now_ns parameters).
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* ---- 1. endpoint health ------------------------------------------- */

/* Failures only count toward escalation inside this window; a streak
 * older than the window restarts instead of accumulating forever. */
#define KBM_V46_WINDOW_NS        10000000000ull /* 10 s */
#define KBM_V46_STALL_THRESHOLD  5u
#define KBM_V46_OTHER_THRESHOLD  5u
#define KBM_V46_START_THRESHOLD  8u

typedef enum {
    KBM_V46_REASON_NONE = 0,
    KBM_V46_REASON_STALL = 1, /* repeated USB_ERR_STALLED completions */
    KBM_V46_REASON_OTHER = 2, /* repeated other error status (incl. timeout) */
    KBM_V46_REASON_START = 3  /* repeated USB_FS_START failures */
} KbmV46Reason;

/* "none" | "stall" | "other_status" | "start_fail" */
const char *kbm_v46_reason_name(KbmV46Reason reason);

typedef struct {
    unsigned consec_stall;
    unsigned consec_other;
    unsigned consec_start;
    uint64_t stall_since_ns;
    uint64_t other_since_ns;
    uint64_t start_since_ns;
    int escalated;              /* latch: one escalation per episode */
    KbmV46Reason last_reason;   /* preserved across success (diagnostic) */
    uint32_t escalations;       /* lifetime count for this endpoint */
    uint64_t last_escalation_ns;
} KbmV46EpHealth;

void kbm_v46_health_init(KbmV46EpHealth *h);

/* Episode reset (new capture / explicit reset): streaks and the
 * escalation latch clear; lifetime escalations/last_reason stay. */
void kbm_v46_health_reset_episode(KbmV46EpHealth *h);

/* A successful completion (status ok): the endpoint works again, so
 * every streak and the latch clear. */
void kbm_v46_health_success(KbmV46EpHealth *h);

/* A successful USB_FS_START: only the START streak clears (a stall
 * streak must survive the clear-stall re-arm that follows it, or a
 * stalling endpoint would never escalate). Clears the latch only
 * when the episode was a START episode. */
void kbm_v46_health_start_ok(KbmV46EpHealth *h);

/* Feed `count` failures of one kind at now_ns. Returns the reason
 * when this call crosses the threshold inside the window and the
 * episode has not escalated yet; KBM_V46_REASON_NONE otherwise
 * (below threshold, stale window restarted, or already latched). */
KbmV46Reason kbm_v46_health_note(KbmV46EpHealth *h, KbmV46Reason kind,
                                 unsigned count, uint64_t now_ns);

/* Feed one stats-interval batch (deltas of the existing endpoint
 * window counters). Ordering rule inside an interval: a success is
 * applied first (it ends any earlier streak), then the interval's
 * failures count as the new streak — so an endpoint that stalls a
 * little while reports keep flowing never accumulates, and one
 * that only stalls escalates. START failures in an interval that
 * also had a START success are not counted (a success happened;
 * further failures accumulate from the next interval). Cancelled
 * completions are teardown, never fed here. Returns the escalation
 * reason or NONE. */
KbmV46Reason kbm_v46_health_note_batch(KbmV46EpHealth *h,
                                       unsigned ok_delta,
                                       unsigned stall_delta,
                                       unsigned other_delta,
                                       unsigned start_ok_delta,
                                       unsigned start_err_delta,
                                       uint64_t now_ns);

/* ---- 2. scanner negative cache + replug debounce ------------------ */

/* Scanner range: v46/v47 bus 0-2 x dev 2-31 = 90 paths; v48
 * extended it to 248 paths (kbm_v48), so the cache covers all. */
#define KBM_V46_CACHE_MAX     256
#define KBM_V46_PATH_LEN      32
/* Present non-HID/no-match device: identity (VID/PID) is checked
 * cheaply each pass, so a swap re-probes at once and only the full
 * descriptor probe is skipped for this TTL. */
#define KBM_V46_PRESENT_TTL_NS 10000000000ull /* 10 s */
/* Absent path (open failed / nothing there): skipped without even
 * opening, so the TTL is shorter — a fresh plug is seen within it. */
#define KBM_V46_ABSENT_TTL_NS   2000000000ull /* 2 s */
/* Same VID/PID + path reappearing faster than this after release is
 * a flapping replug: wait instead of recapturing in a loop. */
#define KBM_V46_REPLUG_DEBOUNCE_NS 2000000000ull /* 2 s */

typedef struct {
    char path[KBM_V46_PATH_LEN];
    uint16_t vid, pid;          /* 0/0 = absent when recorded */
    int negative;               /* non-HID / no match at record time */
    uint64_t expires_ns;        /* negative entries only */
    uint64_t last_match_ns;     /* last probe that matched */
    uint64_t last_released_ns;  /* last capture release (debounce) */
    uint16_t released_vid, released_pid;
    uint32_t skips;             /* passes skipped thanks to this entry */
} KbmV46CacheEntry;

typedef struct {
    KbmV46CacheEntry entries[KBM_V46_CACHE_MAX];
    size_t n;
    uint32_t skipped_total;     /* scanner passes skipped (diagnostic) */
    uint32_t reprobes;          /* negative entries re-probed after
                                   expiry or VID/PID change */
    uint32_t debounce_hits;     /* recaptures held by the debounce */
    uint32_t evictions;         /* oldest entry dropped when full */
} KbmV46ScanCache;

void kbm_v46_cache_init(KbmV46ScanCache *c);

/* Entry for path or NULL. Returned pointer is invalidated by the
 * next record/eviction; copy what you need. */
const KbmV46CacheEntry *kbm_v46_cache_lookup(const KbmV46ScanCache *c,
                                             const char *path);

/* 1 when the full probe of `path` can be skipped this pass: a
 * negative entry, still inside its TTL, whose recorded VID/PID
 * equals the identity just read (vid/pid 0/0 matches an absent
 * entry). A different VID/PID or an expired entry returns 0
 * (re-probe). Counting: a skip increments the entry/total counters,
 * so this mutates the cache. */
int kbm_v46_cache_should_skip(KbmV46ScanCache *c, const char *path,
                              uint16_t vid, uint16_t pid, uint64_t now_ns);

/* Record a full-probe result. found != 0 = matched (keyboard/mouse/
 * pad): entry becomes positive, never skipped. found == 0 =
 * negative with the TTL for present (vid != 0) or absent paths.
 * Re-recording a negative entry that had expired or changed
 * identity counts a reprobe. When full, the stalest entry
 * (earliest expiry/last match) is evicted. */
void kbm_v46_cache_record(KbmV46ScanCache *c, const char *path,
                          uint16_t vid, uint16_t pid, int found,
                          uint64_t now_ns);

/* A capture on path was released (worker ended). Arms the replug
 * debounce for the same VID/PID on the same path. */
void kbm_v46_cache_note_released(KbmV46ScanCache *c, const char *path,
                                 uint16_t vid, uint16_t pid,
                                 uint64_t now_ns);

/* 1 when recapturing vid/pid on path now would be a < 2 s replug
 * of the device just released there: hold this pass (counted).
 * A different VID/PID, a different path, or >= 2 s is not held. */
int kbm_v46_cache_debounce(KbmV46ScanCache *c, const char *path,
                           uint16_t vid, uint16_t pid, uint64_t now_ns);

/* Negative entries still inside their TTL at now_ns (diagnostic:
 * paths currently being skipped). */
size_t kbm_v46_cache_active_paths(const KbmV46ScanCache *c, uint64_t now_ns);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    uint32_t escalations;       /* endpoint-health escalations, session */
    char last_reason[24];       /* e.g. "stall_ep81", "none" */
    unsigned consec_stall;      /* worst current streaks observed */
    unsigned consec_other;
    unsigned consec_start;
    size_t cache_paths;         /* negative paths inside TTL */
    uint32_t cache_skipped;     /* scanner passes skipped, session */
    uint32_t cache_reprobes;
    uint32_t debounce_hits;
} KbmV46Diag;

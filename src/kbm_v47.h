/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v47 — HID amplo: measured mouse polling, bottleneck
 * verdict and adaptive drain (roadmap v41-50;
 * PESQUISA-HID-GENERICO-PS5-LUNA.md P2 item 11, 2k/4k/8k).
 *
 * Gap closed: until v46 the only polling numbers were a coarse
 * reports/window integer (diluted by idle time over a 5 s/60 s
 * window), gap p50/p95/max (p99 computed but never published) and a
 * nominal Hz that stays unknown unless high-speed could be inferred
 * from max_packet > 64. Nothing classified the measured rate, nothing
 * said whether the ceiling was the device, the poll timeout or
 * completion batching, and the drain poll timeout was a fixed 2 ms:
 * if poll() does not wake on completion, that alone caps draining at
 * ~500 drains/s no matter what the mouse sends.
 *
 * v47 adds one pure, host-tested, allocation-free module:
 *  1. Measurement per short window (bridge feeds 250 ms sub-windows):
 *     window rate (reports/s, a lower bound diluted by idle) and gap
 *     rate (1e6 / gap p50, the active inter-report interval). Gap
 *     stamps are drain/reap stamps, so a p50 below the 125 us
 *     high-speed microframe is physically impossible on the wire and
 *     is treated as batching artefact, never as >8k evidence.
 *  2. Measured classification 125/250/500/1000/2000/4000/8000 Hz,
 *     claimed only with evidence: enough reports/samples and a
 *     measured rate of at least 80% of the bucket. Peak class is
 *     kept for the session; the effective class expires 10 s after
 *     the last evidence window so a swapped/reconfigured mouse does
 *     not keep a stale claim.
 *  3. Bottleneck verdict comparing nominal (when known) vs measured,
 *     poll-late completions (found only after the poll timeout) and
 *     completion batch size. Unknown nominal stays unknown: no
 *     verdict invents a device rate the descriptor did not prove.
 *  4. Adaptive drain: poll timeout drops 2 ms -> 1 ms only while a
 *     high-speed endpoint or a measured >=1k class is proven AND the
 *     mouse reported recently; 0 ms only to drain a proven backlog
 *     (last service handled >= 2 completions), which ends by itself
 *     on the first empty service. Idle or generic devices keep the
 *     exact v46 behaviour (2 ms) — no busy-loop.
 * Pure C, no allocation, injected clock (now_ns parameters).
 */
#pragma once
#include <stdint.h>

/* Evidence thresholds: a class/verdict is claimed only from a window
 * with at least this many mouse reports (and gap samples for the gap
 * rate), so a couple of clicks never become a polling claim. */
#define KBM_V47_MIN_REPORTS     32u
#define KBM_V47_MIN_GAP_SAMPLES 32u
/* Effective measured class expires this long after the last evidence
 * window (peak class is kept separately for the session). */
#define KBM_V47_EVIDENCE_TTL_NS 10000000000ull /* 10 s */
/* Drain: 1 ms only while the mouse reported within this age. */
#define KBM_V47_ACTIVE_AGE_MS   250u
#define KBM_V47_POLL_DEFAULT_MS 2 /* == KBM_POLL_MS until v46 */
#define KBM_V47_POLL_FAST_MS    1
#define KBM_V47_POLL_BACKLOG_MS 0
/* A completion batch at least this large is coalescing evidence. */
#define KBM_V47_BATCH_THRESHOLD 8u
/* Poll-late completions at least this share of reports (percent)
 * mean poll() is not waking and the timeout is the drain ceiling. */
#define KBM_V47_LATE_PCT        10u

typedef enum {
    KBM_V47_VERDICT_UNKNOWN = 0,   /* no evidence window yet */
    KBM_V47_VERDICT_IDLE = 1,      /* reports too few / rate too low */
    KBM_V47_VERDICT_DEVICE = 2,    /* measured ~= low nominal: device */
    KBM_V47_VERDICT_OK = 3,        /* drain keeping up at measured */
    KBM_V47_VERDICT_DRAIN = 4,     /* poll timeout is the ceiling */
    KBM_V47_VERDICT_BATCH = 5,     /* completions arrive coalesced */
    KBM_V47_VERDICT_BELOW = 6      /* below nominal, cause unproven */
} KbmV47Verdict;

/* "unknown_no_evidence" | "idle_low_activity" |
 * "device_nominal_limit" | "measured_ok" | "drain_poll_timeout" |
 * "batch_coalescing" | "below_nominal_unexplained" */
const char *kbm_v47_verdict_name(KbmV47Verdict verdict);

/* One measurement window fed by the bridge (250 ms sub-windows).
 * nominal_hz / usb_speed come from the v30 descriptor inference and
 * are 0 when unknown; poll_* are this window's drain counters. */
typedef struct {
    uint32_t reports;        /* mouse reports in the window */
    uint32_t window_ms;      /* window length */
    uint32_t gap_p50_us, gap_p95_us, gap_p99_us, gap_max_us;
    uint32_t gap_samples;    /* samples behind the percentiles */
    uint32_t max_batch;      /* largest service batch in window */
    uint32_t poll_ready;     /* poll() returned ready */
    uint32_t poll_idle;      /* poll() timed out, nothing found */
    uint32_t poll_late;      /* completions found after a timeout */
    uint32_t poll_err;
    int nominal_hz;          /* 0 = unknown (never guessed) */
    int usb_speed;           /* v30: 0 unknown, 3 high (inferred) */
    int poll_timeout_ms;     /* timeout in force during the window */
    int sleep_mode;          /* spurious-wakeup 1 ms sleep fallback */
} KbmV47Window;

typedef struct {
    /* last window (published diagnostics) */
    KbmV47Window last;
    int window_hz;           /* reports/s over the window */
    int gap_hz;              /* 1e6/gap p50, 0 when not evidence */
    int gap_suspect;         /* p50 < 100 us: batching artefact */
    int measured_hz;         /* best evidence rate of the window */
    int class_hz;            /* bucket claimed by the last evidence */
    int peak_class_hz;       /* best bucket this capture */
    uint64_t last_evidence_ns;
    KbmV47Verdict verdict;
    uint32_t windows;        /* windows fed */
    uint32_t evidence_windows;
    /* adaptive drain */
    int poll_timeout_ms;     /* timeout decided for the next poll */
    uint32_t drain_transitions;
    uint32_t backlog_drains; /* decisions that returned 0 ms */
    uint32_t fast_polls;     /* decisions that returned 1 ms */
} KbmV47State;

void kbm_v47_init(KbmV47State *s);

/* Largest standard bucket (125..8000) whose 80% the measured rate
 * reaches; 0 below 100 Hz (no claim). Rates above 8k still classify
 * as 8000 — USB interrupt polling has no higher standard bucket. */
int kbm_v47_classify_hz(int measured_hz);

/* reports/s over the window; 0 for an empty/invalid window. This is
 * a lower bound on the active rate (idle time dilutes it). */
int kbm_v47_window_hz(uint32_t reports, uint32_t window_ms);

/* Active rate from the median gap. Returns 0 (no evidence) when
 * there are too few samples, no p50, or p50 < 100 us — below the
 * 125 us high-speed microframe, which can only be drain-stamp
 * compression from batching (*suspect set to 1 in that case). */
int kbm_v47_gap_hz(uint32_t gap_p50_us, uint32_t gap_samples,
                   int *suspect);

/* Feed one window; updates measured/class/peak/verdict and returns
 * the verdict. Idle/empty windows never erase the peak class and do
 * not refresh the evidence timestamp. */
KbmV47Verdict kbm_v47_note_window(KbmV47State *s,
                                  const KbmV47Window *w,
                                  uint64_t now_ns);

/* Class still backed by fresh evidence at now_ns (0 when expired). */
int kbm_v47_effective_class_hz(const KbmV47State *s, uint64_t now_ns);

/* High-speed proven by descriptor inference (speed/nominal) or by a
 * measured >= 2k class. A measured 1k class alone is high-rate, not
 * proof of a high-speed endpoint (full-speed also does 1k). */
int kbm_v47_hs_proven(int nominal_hz, int usb_speed,
                      int effective_class_hz);

/* Decide the next poll timeout (0/1/2 ms) and record it in the
 * state. 0 ms only to drain a proven backlog: high-rate evidence
 * (HS, nominal >= 1k or effective class >= 1k) and the last service
 * handled >= 2 completions — the next empty service ends it, so it
 * cannot busy-loop. 1 ms only with the same evidence and a mouse
 * report within KBM_V47_ACTIVE_AGE_MS. Everything else (idle,
 * generic, sleep-mode fallback) keeps the v46 default of 2 ms.
 * active_age_ms is UINT32_MAX when no mouse report was seen yet. */
int kbm_v47_drain_timeout_ms(KbmV47State *s, int nominal_hz,
                             int usb_speed, uint32_t active_age_ms,
                             int last_service_rc, int sleep_mode,
                             uint64_t now_ns);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    int measured_hz;         /* best evidence rate, last window */
    int window_hz;
    int gap_hz;
    int class_hz;            /* effective (fresh-evidence) class */
    int peak_class_hz;
    int nominal_hz;          /* 0 = unknown */
    char verdict[32];        /* kbm_v47_verdict_name */
    int poll_timeout_ms;     /* timeout currently decided */
    int hs_proven;
    int sleep_mode;
    uint32_t max_batch;      /* last window */
    uint32_t poll_late;      /* last window */
    uint32_t reports_window; /* last window */
    uint32_t gap_p50_us, gap_p95_us, gap_p99_us, gap_max_us;
    int evidence_age_ms;     /* -1 = no evidence window yet */
    uint32_t drain_transitions;
    uint32_t backlog_drains;
} KbmV47Diag;

/* Fill a snapshot from the state at now_ns (evidence age and the
 * effective class are computed here, never stored stale). */
void kbm_v47_diag(const KbmV47State *s, uint64_t now_ns,
                  KbmV47Diag *out);

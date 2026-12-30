/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v44 — HID amplo: resync de receiver que dorme via
 * GET_REPORT (roadmap v41–50; pesquisa HID P1 item 9).
 *
 * Until v43 the anti-stuck watchdog comment promised "resync via
 * GET_REPORT instead" for a held key/button on a healthy captured
 * stream, but the code only warned after 10 s and never issued the
 * request. A wireless receiver that fell asleep (or dropped the
 * release report) therefore left the character walking on its own,
 * or the input dead, with no state reconciliation. v44 closes the
 * gap: held input + >2 s of report silence on a captured stream
 * makes the worker that owns the fd issue HID GET_REPORT(Input);
 * the answer is decoded through the normal report path and applied
 * to the engine/test state. An empty/zeroed answer means everything
 * was released; an answer with keys/buttons is the real state; a
 * stall/error is counted, never fatal, and never invents state.
 *
 * Pure helpers, host-testable, no allocation.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_hidcompat.h"

/* Held + silence longer than this on a healthy stream => resync. */
#define KBM_V44_SILENCE_NS    2000000000ull /* 2 s */
/* Minimum spacing between GET_REPORT attempts per device stream. */
#define KBM_V44_RATE_LIMIT_NS 1000000000ull /* 1 s */
/* Consecutive unanswered attempts before escalating to a warning
 * and stopping until a real report (or a release) resets the streak. */
#define KBM_V44_MAX_CONSEC_FAIL 5

typedef enum {
    KBM_V44_NONE = 0,       /* do nothing this tick */
    KBM_V44_GET_REPORT = 1, /* issue GET_REPORT(Input) now */
    KBM_V44_ESCALATE = 2    /* attempt cap hit: warn once, then stop */
} KbmV44Action;

typedef enum {
    KBM_V44_RESP_ERROR = 0, /* ioctl failed / stall: non-fatal, counted */
    KBM_V44_RESP_EMPTY = 1, /* empty/zeroed report: everything released */
    KBM_V44_RESP_STATE = 2  /* report carries real key/button state */
} KbmV44Resp;

/* Per-stream resync bookkeeping (one for keyboard, one for mouse).
 * attempts/ok/fail are lifetime counters for diagnostics; the
 * streak fields reset when a real report arrives. */
typedef struct {
    uint64_t last_attempt_ns;
    unsigned consec_fail;
    int escalated;          /* warning already sent for this episode */
    uint32_t attempts;
    uint32_t ok;
    uint32_t fail;
} KbmV44Resync;

void kbm_v44_init(KbmV44Resync *st);

/* Decide whether to resync now. held = a key/button is currently
 * down in the engine for this stream; last_report_ns = last real
 * report time for the stream (0 = none ever, never resync blind);
 * stream_healthy = receiver still captured (an unhealthy stream is
 * the anti-stuck release path's job, not resync's). Mutates only
 * the episode latch: a released input or an escalated cap. */
KbmV44Action kbm_v44_decide(KbmV44Resync *st, int held,
                            uint64_t last_report_ns, uint64_t now_ns,
                            int stream_healthy);

/* Record one issued GET_REPORT and whether a decodable answer was
 * applied. Failure grows the consecutive streak toward the cap;
 * success clears it. */
void kbm_v44_note_attempt(KbmV44Resync *st, uint64_t now_ns, int ok);

/* A real interrupt report arrived: the stream is alive again, so
 * the fail streak, escalation latch and rate limit all reset.
 * Lifetime counters are preserved. */
void kbm_v44_note_real_report(KbmV44Resync *st);

/* HID GET_REPORT: bRequest 0x01, wValue = (report_type<<8)|id,
 * report_type 1 = Input. Returns wValue; *b_request = 0x01. */
uint16_t kbm_v44_get_report_wvalue(uint8_t report_id, uint8_t *b_request);

/* Classify a GET_REPORT answer. ioctl_rc != 0 (stall/error) is
 * RESP_ERROR; an empty or all-zero payload (ignoring the report-ID
 * byte when has_report_id) is RESP_EMPTY = everything released;
 * anything else is RESP_STATE = the device's real current state. */
KbmV44Resp kbm_v44_classify(int ioctl_rc, const uint8_t *buf, int len,
                            int has_report_id);
const char *kbm_v44_resp_name(KbmV44Resp resp);

/* Input report ID carrying keyboard (kind=1) or mouse (kind=2)
 * state in a descriptor map; 0 when the device uses no report IDs
 * (boot protocol) or the map proves no such fields. */
uint8_t kbm_v44_report_id(const KbmHidReportMap *map, int kind);

/* Zero the relative-motion fields (X/Y/wheel) of a mouse report
 * obtained via GET_REPORT before applying it: the answer describes
 * current button state, and replaying its axis bytes as fresh
 * deltas would duplicate camera motion. Descriptor path zeroes the
 * proven X/Y/wheel bit ranges; without a proven mouse map the boot
 * layout is assumed (buttons byte kept, the rest zeroed). Returns
 * how many fields/bytes were zeroed. */
int kbm_v44_zero_mouse_motion(const KbmHidReportMap *map,
                              uint8_t *buf, size_t len);

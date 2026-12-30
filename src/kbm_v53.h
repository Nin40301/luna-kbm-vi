/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v53 — system-identity collector in the bridge.
 *
 * v52 built the strict validator for ladder rung 1 but nothing on
 * the console ever fed it: the API honestly reported not_collected
 * forever. v53 is the missing collector. When a game title is
 * running, the bridge probes a bounded list of candidate system
 * locations for that title's param.json, reads the first files it
 * can, and only attests SYSTEM_PARAM_JSON provenance for bytes that
 * (a) came from one of those system paths for the running title and
 * (b) pass the full v52 validation (format, contentId/title
 * cross-checks, discrete firmware list, v31 matrix).
 *
 * Honesty rules, same as v51/v52:
 *   - candidate paths are hypotheses to probe on Miguel's stack,
 *     not proven locations; every attempt and its failure class is
 *     recorded in the diag so the console test shows which path (if
 *     any) is readable there;
 *   - a readable but wrong/malformed file never attests and never
 *     stops the probe: the next candidate is tried, and the final
 *     verdict is the refusal, not a guess;
 *   - no readable candidate = not_collected, rung 1 unproven, the
 *     v51 ladder keeps stopping at rung 1. Nothing is invented;
 *   - probing is bounded: one round per title change, at most
 *     KBM_V53_MAX_ROUNDS failed rounds per title with a cooldown,
 *     and a proven identity is cached for that title. File IO runs
 *     on the watcher thread, never on the input hot path.
 *
 * Pure C, no allocation: the reader is injected (bridge supplies
 * open/read/close; host tests supply a fake filesystem).
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v52.h"

#define KBM_V53_CANDIDATES 6
#define KBM_V53_MAX_ROUNDS 5
#define KBM_V53_COOLDOWN_NS 10000000000ull /* 10 s between failed rounds */
#define KBM_V53_PATH_MAX 160

typedef enum {
    KBM_V53_READ_OK = 0,
    KBM_V53_READ_NOT_FOUND,
    KBM_V53_READ_DENIED,
    KBM_V53_READ_TOO_BIG,
    KBM_V53_READ_EMPTY,
    KBM_V53_READ_IO_ERROR
} KbmV53ReadResult;

/* Read up to cap bytes of path into buf. On OK, *len_out is the
 * byte count (<= cap). TOO_BIG means the file exceeds cap. */
typedef KbmV53ReadResult (*KbmV53Reader)(void *ctx, const char *path,
                                        char *buf, size_t cap,
                                        size_t *len_out);

typedef struct {
    char verdict[28];        /* v52 verdict, or not_collected */
    char cls[12];            /* v31 class of the proven combo */
    char title_id[16];
    char game_version[16];
    uint32_t fields_found;
    int rung1_may_count;
    int identity_system;
    int proven;              /* cached proof for the current title */
    int rounds;              /* collect rounds run for this title */
    int candidates_tried;    /* paths probed in the last round */
    int source_index;        /* candidate that proved, -1 = none */
    char source_path[KBM_V53_PATH_MAX]; /* "" until proven */
    char last_error[24];     /* none|not_found|denied|too_big|empty|io_error|refused */
} KbmV53Diag;

typedef struct {
    char title[16];          /* title the state belongs to */
    int rounds;
    uint64_t last_round_ns;
    KbmV53Diag diag;
} KbmV53Collector;

void kbm_v53_diag_default(KbmV53Diag *out);
void kbm_v53_collector_init(KbmV53Collector *c);

/* Candidate path i for title_id. 0 ok, -1 bad index/title/buffer. */
int kbm_v53_candidate_path(int index, const char *title_id,
                           char *out, size_t n);

/* 1 when a collect round should run now for this title. A title
 * change resets the collector state (proof never carries across
 * titles). Empty/invalid title, cached proof, exhausted rounds or
 * active cooldown all return 0. */
int kbm_v53_should_collect(KbmV53Collector *c, const char *title_id,
                           uint64_t now_ns);

/* Run one bounded probe round. firmware is BCD (0x1423 = 14.23).
 * Returns 1 when identity is proven after the round. */
int kbm_v53_collect(KbmV53Collector *c, const char *title_id,
                    uint32_t firmware, uint64_t now_ns,
                    KbmV53Reader reader, void *ctx,
                    char *buf, size_t cap);

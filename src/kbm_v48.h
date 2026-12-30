/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v48 — HID amplo: extended ugen scan range with sliced,
 * cost-measured passes (roadmap v41-50;
 * PESQUISA-HID-GENERICO-PS5-LUNA.md P2 item 12, scanner range).
 *
 * Gap closed: until v47 the scanner only ever probed
 * /dev/ugen<bus 0-2>.<dev 2-31> (90 paths). A keyboard/mouse behind
 * a large hub or KVM that enumerates outside that box (bus 3, or
 * dev 32+) was never seen at all — no log, no diagnostic, just a
 * dead device. Widening the box naively would probe ~2.8x paths on
 * every 1 s pass on a console where probe cost is unproven.
 *
 * v48 adds one pure, host-tested, allocation-free module:
 *  1. Canonical coordinate space: primary box (bus 0-2 x dev 2-31,
 *     90 paths, exactly the v47 range/order) + extended box
 *     (bus 3 x dev 2-63 and bus 0-2 x dev 32-63, 158 paths) =
 *     248 paths total.
 *  2. Sliced passes: every pass scans the whole primary box (plug
 *     latency for the common case is unchanged) plus ONE slice of
 *     the extended box (extended_index % slices == slice). With the
 *     default 8 slices an extended device is seen within 8 passes
 *     (~8 s at the 1 s cadence) while a pass grows by only ~20
 *     paths. The v46 negative cache still skips known paths.
 *  3. Measured cost + adaptive backoff: the bridge feeds each
 *     pass's duration and probe/skip/find counts. A pass slower
 *     than KBM_V48_COST_HIGH_MS doubles the slice count (up to 16,
 *     ~10 extended paths/pass); sustained fast passes halve it
 *     back (down to 4) with hysteresis, so a slow console protects
 *     itself and a fast one finds hub devices sooner. Verdict is
 *     named, never guessed: no pass yet = unknown_no_pass.
 * Pure C, no allocation, injected measurements (duration_ms).
 */
#pragma once
#include <stdint.h>

#define KBM_V48_BUS_PRIMARY_MAX 2
#define KBM_V48_BUS_MAX         3
#define KBM_V48_DEV_MIN         2
#define KBM_V48_DEV_PRIMARY_MAX 31
#define KBM_V48_DEV_MAX         63
/* 3 buses x 30 devs; extended: 1x62 + 3x32. */
#define KBM_V48_PRIMARY_PATHS   90u
#define KBM_V48_EXTENDED_PATHS  158u
#define KBM_V48_TOTAL_PATHS     248u

#define KBM_V48_SLICES_DEFAULT  8u
#define KBM_V48_SLICES_MIN      4u
#define KBM_V48_SLICES_MAX      16u
/* A scan pass slower than this doubles the slices (backoff). The
 * scanner cadence is 1 s; 250 ms of probing is already a quarter
 * of it spent opening ugen paths. */
#define KBM_V48_COST_HIGH_MS    250u
/* Passes faster than this, this many in a row, halve the slices. */
#define KBM_V48_COST_LOW_MS     50u
#define KBM_V48_FAST_STREAK     8u

typedef struct {
    int bus;
    int dev;
    int extended; /* 0 = v47 primary box, 1 = v48 extended box */
} KbmV48Coord;

/* Canonical coordinate by index: 0..89 primary (bus-major, then
 * dev, same order the v47 nested loops visited), 90..247 extended
 * (bus 3 dev 2-63 first, then bus 0-2 dev 32-63). Returns 1 and
 * fills *out, or 0 when index is out of range / out is NULL. */
int kbm_v48_coord_at(unsigned index, KbmV48Coord *out);

/* 1 when bus/dev is inside the extended box, 0 when primary or
 * outside the whole v48 space. */
int kbm_v48_is_extended(int bus, int dev);

typedef enum {
    KBM_V48_VERDICT_UNKNOWN = 0, /* no completed pass yet */
    KBM_V48_VERDICT_OK = 1,      /* last pass within cost budget */
    KBM_V48_VERDICT_COST = 2     /* last pass slow: backoff active */
} KbmV48Verdict;

/* "unknown_no_pass" | "scan_cost_ok" | "scan_cost_high_backoff" */
const char *kbm_v48_verdict_name(KbmV48Verdict verdict);

typedef struct {
    uint32_t passes;          /* completed scan passes */
    unsigned slices;          /* current extended slice count */
    unsigned slice;           /* slice scanned by current/last pass */
    uint32_t backoffs;        /* slice doublings from slow passes */
    uint32_t speedups;        /* slice halvings from fast streaks */
    unsigned fast_streak;     /* consecutive fast passes */
    /* last completed pass */
    uint32_t last_paths;      /* coordinates visited */
    uint32_t last_probes;     /* full probes actually run */
    uint32_t last_skips;      /* cache/in-use skips */
    uint32_t last_finds;      /* probes that matched a device */
    uint32_t last_extended_finds;
    uint32_t last_duration_ms;
    uint32_t max_duration_ms; /* slowest pass this session */
    /* session totals */
    uint32_t total_probes;
    uint32_t total_skips;
    uint32_t total_finds;
    uint32_t total_extended_finds;
    KbmV48Verdict verdict;
    /* current pass accumulators (bridge feeds via note_*) */
    uint32_t cur_paths, cur_probes, cur_skips, cur_finds;
    uint32_t cur_extended_finds;
    int in_pass;
} KbmV48State;

void kbm_v48_init(KbmV48State *s);

/* Begin a pass: picks the extended slice for this pass
 * (passes % slices) and zeroes the accumulators. Returns the
 * slice index. Safe to call again mid-pass (restarts the pass). */
unsigned kbm_v48_begin_pass(KbmV48State *s);

/* Iterator over this pass's coordinates: all primary paths, then
 * the extended paths of the current slice. *cursor is caller-owned
 * and must start at 0; returns 1 with *out filled, 0 when done.
 * Without begin_pass, behaves as slice 0 of the default slicing. */
int kbm_v48_next(const KbmV48State *s, unsigned *cursor,
                 KbmV48Coord *out);

/* Feed one visited coordinate: skipped != 0 = cache/in-use skip
 * (no probe ran); otherwise a full probe ran and found != 0 means
 * it matched a keyboard/mouse/pad. */
void kbm_v48_note(KbmV48State *s, int extended, int skipped, int found);

/* End the pass with its measured duration. Applies the adaptive
 * slicing rule and returns the verdict. */
KbmV48Verdict kbm_v48_end_pass(KbmV48State *s, uint32_t duration_ms);

/* Extended paths one pass visits at the current slice count
 * (ceil division: slices differ by at most one path). */
unsigned kbm_v48_extended_per_pass(const KbmV48State *s);

/* ---- diagnostics snapshot (API/UI) -------------------------------- */

typedef struct {
    char verdict[28]; /* kbm_v48_verdict_name */
    uint32_t passes;
    unsigned slices;
    unsigned slice;
    unsigned primary_paths;   /* 90 */
    unsigned extended_paths;  /* 158 */
    unsigned extended_per_pass;
    uint32_t last_paths, last_probes, last_skips, last_finds;
    uint32_t last_extended_finds, last_duration_ms, max_duration_ms;
    uint32_t total_probes, total_skips, total_finds;
    uint32_t total_extended_finds, backoffs, speedups;
} KbmV48Diag;

void kbm_v48_diag(const KbmV48State *s, KbmV48Diag *out);

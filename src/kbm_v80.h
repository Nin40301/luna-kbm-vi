/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v80 — PC quality band (v66-80) closer: one
 * consolidated quality verdict over the whole band.
 *
 * Gap closed: v66-v79 each measure one thing (tick cadence,
 * raw movement age, measured DPI, acceleration linearity,
 * still-mouse jitter, click / wheel / aim-button switches,
 * fast-flick sensor, keyboard W) and each prints its own
 * line. Fourteen lines is a lab report, not an answer: the
 * player still has to know which line matters, whether a
 * missing test means "fine" or "never ran", and what to do
 * first. A fault hiding under nine clean lines reads as
 * "everything is fine" at a glance.
 *
 * v80 folds the ten judged checks into one honest verdict:
 *  - every check is classified clean / warn / fault /
 *    inconclusive / pending from its own module's verdict
 *    string (pending = never ran, refused session, warming
 *    up or unknown verdict — never silently counted clean);
 *  - measured DPI only counts clean when it agrees with the
 *    informed DPI the camera actually uses (|deviation|
 *    <= 10%); a big deviation is a warn naming "apply the
 *    measured DPI", because the promised cm/360 is fiction
 *    until then;
 *  - overall: pc_quality_fault (any fault, worst named by
 *    player impact: aim/click/key switches first),
 *    pc_quality_warn, pc_quality_incomplete (something
 *    pending/inconclusive, nothing bad found yet),
 *    pc_quality_ok (all ten judged clean), not_collected
 *    when no provider exists at all (host).
 *  - next_action_pt names exactly ONE next step in plain
 *    Portuguese: fix the worst fault, apply the measured
 *    DPI, repeat the inconclusive test, run the next guided
 *    test, or just play.
 * Read-only: nothing is applied, no filter is added, raw
 * 1:1 aim is untouched. Pure C, no allocation.
 */
#pragma once
#include <stdint.h>

#define KBM_V80_CHECKS 10
#define KBM_V80_DPI_CLEAN_MAX_DEV_PCT 10

typedef enum {
    KBM_V80_CHECK_TICK = 0,   /* v66 injector cadence */
    KBM_V80_CHECK_RAW_AGE = 1,/* v67 movement age at flush */
    KBM_V80_CHECK_DPI = 2,    /* v69 measured DPI */
    KBM_V80_CHECK_ACCEL = 3,  /* v70 linearity slow vs fast */
    KBM_V80_CHECK_JITTER = 4, /* v74 still-mouse tremor */
    KBM_V80_CHECK_CLICK = 5,  /* v75 left switch */
    KBM_V80_CHECK_SCROLL = 6, /* v76 wheel encoder */
    KBM_V80_CHECK_AIM = 7,    /* v77 right (aim) switch */
    KBM_V80_CHECK_FLICK = 8,  /* v78 fast-flick sensor */
    KBM_V80_CHECK_KEY = 9     /* v79 keyboard W */
} KbmV80Check;

typedef enum {
    KBM_V80_PENDING = 0,      /* never judged: not clean */
    KBM_V80_CLEAN = 1,
    KBM_V80_WARN = 2,
    KBM_V80_INCONCLUSIVE = 3, /* judged, needs a repeat */
    KBM_V80_FAULT = 4
} KbmV80State;

typedef struct {
    /* Verdict string of each check's own module, indexed by
     * KbmV80Check. NULL / "not_collected" = no provider. */
    const char *verdict[KBM_V80_CHECKS];
    int dpi_deviation_pct;    /* v69 measured vs informed */
} KbmV80Input;

typedef struct {
    int collected;            /* 1 = at least one provider */
    int total;                /* always KBM_V80_CHECKS */
    int judged;               /* clean+warn+fault+inconclusive */
    int clean;
    int warn;
    int fault;
    int inconclusive;
    int pending;
    int state[KBM_V80_CHECKS];/* KbmV80State per check */
    int worst_check;          /* KbmV80Check, -1 when ok/none */
    int worst_state;          /* KbmV80State of worst_check */
    char verdict[32];
    char worst_id[16];        /* "aim", "dpi", ... or "" */
    char next_action_pt[224];
} KbmV80Diag;

/* Stable id / state names for API + UI. */
const char *kbm_v80_check_id(int check);
const char *kbm_v80_state_name(int state);

/* Classify one module verdict. Unknown / refused / idle /
 * warming verdicts are PENDING, never clean. */
int kbm_v80_classify(int check, const char *verdict,
                     int dpi_deviation_pct);

/* Fold all ten checks into the consolidated verdict. */
void kbm_v80_evaluate(const KbmV80Input *in, KbmV80Diag *out);

/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v47 tests: measured polling classification (only with
 * evidence), bottleneck verdict (device nominal vs measured vs
 * drain/poll timeout vs batch) and adaptive drain (2 ms default,
 * 1 ms proven high-rate + active, 0 ms only for a proven backlog,
 * never busy-loop when idle/generic). Injected clock throughout. */
#include "../src/kbm_v47.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

#define S 1000000000ull /* 1 s in ns */

/* A clean evidence window at a given rate: reports over 250 ms and a
 * matching median gap, no late/batch evidence. */
static KbmV47Window win_rate(int hz, int nominal, int speed) {
    KbmV47Window w;
    memset(&w, 0, sizeof(w));
    w.reports = (uint32_t)(hz / 4); /* 250 ms window */
    w.window_ms = 250;
    w.gap_p50_us = hz ? (uint32_t)(1000000 / hz) : 0;
    w.gap_p95_us = w.gap_p50_us + w.gap_p50_us / 10;
    w.gap_p99_us = w.gap_p50_us + w.gap_p50_us / 5;
    w.gap_max_us = w.gap_p50_us * 2;
    w.gap_samples = w.reports;
    w.max_batch = 2;
    w.poll_ready = w.reports;
    w.nominal_hz = nominal;
    w.usb_speed = speed;
    w.poll_timeout_ms = 2;
    return w;
}

int main(void) {
    /* ---- verdict names ---- */
    CHECK(!strcmp(kbm_v47_verdict_name(KBM_V47_VERDICT_UNKNOWN),
                  "unknown_no_evidence"));
    CHECK(!strcmp(kbm_v47_verdict_name(KBM_V47_VERDICT_IDLE),
                  "idle_low_activity"));
    CHECK(!strcmp(kbm_v47_verdict_name(KBM_V47_VERDICT_DEVICE),
                  "device_nominal_limit"));
    CHECK(!strcmp(kbm_v47_verdict_name(KBM_V47_VERDICT_OK),
                  "measured_ok"));
    CHECK(!strcmp(kbm_v47_verdict_name(KBM_V47_VERDICT_DRAIN),
                  "drain_poll_timeout"));
    CHECK(!strcmp(kbm_v47_verdict_name(KBM_V47_VERDICT_BATCH),
                  "batch_coalescing"));
    CHECK(!strcmp(kbm_v47_verdict_name(KBM_V47_VERDICT_BELOW),
                  "below_nominal_unexplained"));
    CHECK(!strcmp(kbm_v47_verdict_name((KbmV47Verdict)99),
                  "unknown_no_evidence"));

    /* ---- classification: 80% evidence rule, no claim below ---- */
    CHECK(kbm_v47_classify_hz(0) == 0);
    CHECK(kbm_v47_classify_hz(-5) == 0);
    CHECK(kbm_v47_classify_hz(99) == 0);
    CHECK(kbm_v47_classify_hz(100) == 125);
    CHECK(kbm_v47_classify_hz(124) == 125);
    CHECK(kbm_v47_classify_hz(199) == 125);
    CHECK(kbm_v47_classify_hz(200) == 250);
    CHECK(kbm_v47_classify_hz(399) == 250);
    CHECK(kbm_v47_classify_hz(400) == 500);
    CHECK(kbm_v47_classify_hz(799) == 500);
    CHECK(kbm_v47_classify_hz(800) == 1000);
    CHECK(kbm_v47_classify_hz(1000) == 1000);
    CHECK(kbm_v47_classify_hz(1599) == 1000);
    CHECK(kbm_v47_classify_hz(1600) == 2000);
    CHECK(kbm_v47_classify_hz(3200) == 4000);
    CHECK(kbm_v47_classify_hz(6399) == 4000);
    CHECK(kbm_v47_classify_hz(6400) == 8000);
    CHECK(kbm_v47_classify_hz(8000) == 8000);
    CHECK(kbm_v47_classify_hz(20000) == 8000); /* no bucket above 8k */

    /* ---- window / gap rates ---- */
    CHECK(kbm_v47_window_hz(250, 250) == 1000);
    CHECK(kbm_v47_window_hz(0, 250) == 0);
    CHECK(kbm_v47_window_hz(250, 0) == 0);
    int suspect = -1;
    CHECK(kbm_v47_gap_hz(1000, 64, &suspect) == 1000 && suspect == 0);
    CHECK(kbm_v47_gap_hz(125, 64, &suspect) == 8000 && suspect == 0);
    CHECK(kbm_v47_gap_hz(8000, 64, NULL) == 125);
    /* too few samples: no evidence, not suspect */
    CHECK(kbm_v47_gap_hz(125, 31, &suspect) == 0 && suspect == 0);
    CHECK(kbm_v47_gap_hz(0, 64, &suspect) == 0 && suspect == 0);
    /* below the 125 us microframe: batching artefact, never >8k */
    CHECK(kbm_v47_gap_hz(99, 64, &suspect) == 0 && suspect == 1);
    CHECK(kbm_v47_gap_hz(10, 64, &suspect) == 0 && suspect == 1);
    CHECK(kbm_v47_gap_hz(100, 64, &suspect) == 10000 && suspect == 0);

    /* ---- no evidence / idle never claims a class ---- */
    KbmV47State s;
    kbm_v47_init(&s);
    CHECK(s.poll_timeout_ms == 2 && s.verdict == KBM_V47_VERDICT_UNKNOWN);
    uint64_t t = 100 * S;
    KbmV47Window w = win_rate(0, 0, 0);
    w.reports = 0; w.gap_samples = 0; w.gap_p50_us = 0;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_UNKNOWN);
    CHECK(s.class_hz == 0 && s.peak_class_hz == 0);
    w = win_rate(1000, 0, 0);
    w.reports = 10; w.gap_samples = 10; /* a few clicks, not evidence */
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_IDLE);
    CHECK(s.class_hz == 0 && s.evidence_windows == 0);
    /* plenty of reports but diluted to a low rate: still idle */
    w = win_rate(1000, 0, 0);
    w.reports = 40; w.window_ms = 5000; w.gap_samples = 0;
    w.gap_p50_us = 0;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_IDLE);
    CHECK(s.window_hz == 8);

    /* ---- measured classes with evidence (nominal unknown) ---- */
    const int rates[] = {125, 250, 500, 1000, 2000, 4000, 8000};
    for (size_t i = 0; i < sizeof(rates) / sizeof(rates[0]); ++i) {
        kbm_v47_init(&s);
        w = win_rate(rates[i], 0, 0);
        if (w.reports < KBM_V47_MIN_REPORTS) {
            /* 125 Hz needs a longer window for 32 reports */
            w.window_ms = 1000;
            w.reports = (uint32_t)rates[i];
            w.gap_samples = w.reports;
        }
        CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
        CHECK(s.class_hz == rates[i]);
        CHECK(s.peak_class_hz == rates[i]);
        CHECK(kbm_v47_effective_class_hz(&s, t) == rates[i]);
    }
    /* gap rate rescues an idle-diluted window (active interval) */
    kbm_v47_init(&s);
    w = win_rate(1000, 0, 0);
    w.window_ms = 5000; /* moved for 250 ms of a 5 s window */
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(s.window_hz == 50 && s.gap_hz == 1000);
    CHECK(s.measured_hz == 1000 && s.class_hz == 1000);
    /* window rate wins when it is the better evidence */
    kbm_v47_init(&s);
    w = win_rate(2000, 0, 0);
    w.gap_samples = 0; w.gap_p50_us = 0;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(s.gap_hz == 0 && s.measured_hz == 2000 && s.class_hz == 2000);

    /* ---- peak kept, effective class expires after 10 s ---- */
    kbm_v47_init(&s);
    w = win_rate(4000, 4000, 3);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(s.peak_class_hz == 4000);
    w = win_rate(500, 4000, 3);
    CHECK(kbm_v47_note_window(&s, &w, t + S) == KBM_V47_VERDICT_BELOW);
    CHECK(s.class_hz == 500 && s.peak_class_hz == 4000);
    CHECK(kbm_v47_effective_class_hz(&s, t + S + 9 * S) == 500);
    CHECK(kbm_v47_effective_class_hz(&s, t + S + 11 * S) == 0);
    CHECK(s.peak_class_hz == 4000); /* session peak survives expiry */
    /* idle windows do not refresh evidence or erase the peak */
    w = win_rate(0, 4000, 3);
    w.reports = 0; w.gap_samples = 0; w.gap_p50_us = 0;
    CHECK(kbm_v47_note_window(&s, &w, t + 2 * S) ==
          KBM_V47_VERDICT_IDLE);
    CHECK(s.last_evidence_ns == t + S && s.peak_class_hz == 4000);

    /* ---- verdict: device nominal limit (low-rate device) ---- */
    kbm_v47_init(&s);
    w = win_rate(125, 125, 0);
    w.window_ms = 1000; w.reports = 125; w.gap_samples = 125;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_DEVICE);
    kbm_v47_init(&s);
    w = win_rate(1000, 1000, 3);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_DEVICE);
    /* high-rate device reaching nominal: drain keeping up, not a
     * "device limit" complaint */
    kbm_v47_init(&s);
    w = win_rate(8000, 8000, 3);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(s.class_hz == 8000);

    /* ---- verdict: drain / poll timeout ---- */
    kbm_v47_init(&s);
    w = win_rate(500, 8000, 3); /* capped far below an 8k nominal */
    w.poll_late = w.reports / 2; /* half found only after timeout */
    w.poll_ready = 0;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_DRAIN);
    /* same with unknown nominal at a low class */
    kbm_v47_init(&s);
    w = win_rate(500, 0, 0);
    w.poll_late = w.reports / 4;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_DRAIN);
    /* a little late noise is not a drain verdict */
    kbm_v47_init(&s);
    w = win_rate(1000, 0, 0);
    w.poll_late = w.reports / 20; /* 5% < 10% */
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    /* late but nominal reached: rate is not drain-capped */
    kbm_v47_init(&s);
    w = win_rate(1000, 1000, 3);
    w.poll_late = w.reports / 2;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_DEVICE);

    /* ---- verdict: batch coalescing ---- */
    kbm_v47_init(&s);
    w = win_rate(2000, 8000, 3);
    w.max_batch = 16;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_BATCH);
    /* compressed gap stamps are batch evidence on their own */
    kbm_v47_init(&s);
    w = win_rate(1000, 0, 0);
    w.gap_p50_us = 20; /* impossible on the wire */
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_BATCH);
    CHECK(s.gap_suspect == 1 && s.gap_hz == 0);
    CHECK(s.measured_hz == 1000); /* window rate still honest */
    /* batch threshold boundary */
    kbm_v47_init(&s);
    w = win_rate(2000, 0, 0);
    w.max_batch = KBM_V47_BATCH_THRESHOLD - 1;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    w.max_batch = KBM_V47_BATCH_THRESHOLD;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_BATCH);
    /* small windows never get a batch/drain verdict */
    kbm_v47_init(&s);
    w = win_rate(1000, 0, 0);
    w.reports = 40; w.window_ms = 40; w.gap_samples = 40;
    w.max_batch = 40; w.poll_late = 40;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);

    /* ---- verdict: below nominal, cause unproven ---- */
    kbm_v47_init(&s);
    w = win_rate(500, 4000, 3);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_BELOW);
    /* half of nominal is not "below" by this rule */
    kbm_v47_init(&s);
    w = win_rate(2000, 4000, 3);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);

    /* ---- HS proof ---- */
    CHECK(kbm_v47_hs_proven(0, 3, 0) == 1);
    CHECK(kbm_v47_hs_proven(2000, 0, 0) == 1);
    CHECK(kbm_v47_hs_proven(0, 0, 2000) == 1);
    CHECK(kbm_v47_hs_proven(1000, 0, 1000) == 0); /* FS does 1k too */
    CHECK(kbm_v47_hs_proven(0, 0, 0) == 0);
    CHECK(kbm_v47_hs_proven(125, 2, 125) == 0);

    /* ---- adaptive drain: generic/idle keeps v46 2 ms ---- */
    kbm_v47_init(&s);
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, 0, 0, 0, t) == 2);
    CHECK(kbm_v47_drain_timeout_ms(&s, 125, 0, 0, 5, 0, t) == 2);
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, UINT32_MAX, 5, 0, t) == 2);
    CHECK(s.drain_transitions == 0 && s.backlog_drains == 0);
    /* measured 500 class alone does not speed the drain up */
    w = win_rate(500, 0, 0);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, 0, 5, 0, t) == 2);

    /* ---- adaptive drain: proven high-rate + active -> 1 ms ---- */
    kbm_v47_init(&s);
    w = win_rate(1000, 0, 0); /* FS 1k measured, nominal unknown */
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, 0, 1, 0, t) == 1);
    CHECK(s.drain_transitions == 1 && s.fast_polls == 1);
    /* still active at the age boundary, idle past it -> back to 2 */
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, KBM_V47_ACTIVE_AGE_MS,
                                   1, 0, t) == 1);
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, KBM_V47_ACTIVE_AGE_MS + 1,
                                   0, 0, t) == 2);
    CHECK(s.drain_transitions == 2);
    /* HS nominal proves it before any measurement window */
    kbm_v47_init(&s);
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 10, 1, 0, t) == 1);
    /* ...but never when idle / never reported */
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, UINT32_MAX, 0, 0, t)
          == 2);
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 1000, 0, 0, t) == 2);
    /* expired measured evidence no longer speeds the drain */
    kbm_v47_init(&s);
    w = win_rate(4000, 0, 0);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, 0, 1, 0, t + S) == 1);
    CHECK(kbm_v47_drain_timeout_ms(&s, 0, 0, 0, 1, 0, t + 11 * S) == 2);

    /* ---- adaptive drain: 0 ms only for a proven backlog ---- */
    kbm_v47_init(&s);
    w = win_rate(8000, 8000, 3);
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 0, 16, 0, t) == 0);
    CHECK(s.backlog_drains == 1);
    /* backlog continues while real completions keep arriving... */
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 0, 8, 0, t) == 0);
    /* ...and ends on the first empty/single service: no busy-loop */
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 0, 0, 0, t) == 1);
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 0, 1, 0, t) == 1);
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 1000, 0, 0, t) == 2);
    /* sleep-mode fallback never gets a fast/backlog timeout */
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 0, 16, 1, t) == 2);
    CHECK(kbm_v47_drain_timeout_ms(&s, 8000, 3, 0, 1, 1, t) == 2);

    /* ---- diag snapshot ---- */
    KbmV47Diag d;
    kbm_v47_init(&s);
    kbm_v47_diag(&s, t, &d);
    CHECK(d.measured_hz == 0 && d.class_hz == 0 && d.peak_class_hz == 0);
    CHECK(!strcmp(d.verdict, "unknown_no_evidence"));
    CHECK(d.poll_timeout_ms == 2 && d.evidence_age_ms == -1);
    CHECK(d.hs_proven == 0 && d.nominal_hz == 0);
    w = win_rate(4000, 4000, 3);
    w.gap_p99_us = 300;
    CHECK(kbm_v47_note_window(&s, &w, t) == KBM_V47_VERDICT_OK);
    CHECK(kbm_v47_drain_timeout_ms(&s, 4000, 3, 0, 1, 0, t) == 1);
    kbm_v47_diag(&s, t + S / 2, &d);
    CHECK(d.measured_hz == 4000 && d.window_hz == 4000);
    CHECK(d.gap_hz == 4000 && d.class_hz == 4000);
    CHECK(d.peak_class_hz == 4000 && d.nominal_hz == 4000);
    CHECK(!strcmp(d.verdict, "measured_ok"));
    CHECK(d.poll_timeout_ms == 1 && d.hs_proven == 1);
    CHECK(d.gap_p99_us == 300 && d.reports_window == 1000);
    CHECK(d.evidence_age_ms == 500);
    CHECK(d.drain_transitions == 1 && d.backlog_drains == 0);
    /* after expiry the snapshot class drops, peak/age stay honest */
    kbm_v47_diag(&s, t + 20 * S, &d);
    CHECK(d.class_hz == 0 && d.peak_class_hz == 4000);
    CHECK(d.evidence_age_ms == 20000);

    printf("PASS test_v47: %d checks\n", checks);
    return 0;
}

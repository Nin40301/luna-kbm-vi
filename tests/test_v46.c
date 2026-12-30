/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v46 tests: endpoint-health escalation (consecutive
 * stall/other/START counters, window, one escalation per episode,
 * success zeroes) and scanner negative cache + replug debounce
 * (TTL, VID/PID swap re-probe, <2 s same-identity hold).
 * Injected clock throughout; no allocation in the module. */
#include "../src/kbm_v46.h"
#include <stdio.h>
#include <string.h>

static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

#define S 1000000000ull /* 1 s in ns */

int main(void) {
    /* ---- reason names ---- */
    CHECK(!strcmp(kbm_v46_reason_name(KBM_V46_REASON_NONE), "none"));
    CHECK(!strcmp(kbm_v46_reason_name(KBM_V46_REASON_STALL), "stall"));
    CHECK(!strcmp(kbm_v46_reason_name(KBM_V46_REASON_OTHER), "other_status"));
    CHECK(!strcmp(kbm_v46_reason_name(KBM_V46_REASON_START), "start_fail"));
    CHECK(!strcmp(kbm_v46_reason_name((KbmV46Reason)99), "none"));

    /* ---- stall: threshold, latch, success resets ---- */
    KbmV46EpHealth h;
    kbm_v46_health_init(&h);
    uint64_t t = 100 * S;
    for (unsigned i = 1; i < KBM_V46_STALL_THRESHOLD; ++i) {
        CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 1, t) ==
              KBM_V46_REASON_NONE);
        t += S / 4;
    }
    CHECK(h.consec_stall == KBM_V46_STALL_THRESHOLD - 1);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 1, t) ==
          KBM_V46_REASON_STALL);
    CHECK(h.escalated == 1 && h.escalations == 1);
    CHECK(h.last_reason == KBM_V46_REASON_STALL);
    CHECK(h.last_escalation_ns == t);
    /* latched: more stalls in the same episode never re-escalate */
    for (int i = 0; i < 20; ++i)
        CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 1, t + S) ==
              KBM_V46_REASON_NONE);
    CHECK(h.escalations == 1);
    /* other/start crossing while latched also stays silent */
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_OTHER, 99, t + S) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_START, 99, t + S) ==
          KBM_V46_REASON_NONE);
    /* success ends the episode: streaks + latch clear, history kept */
    kbm_v46_health_success(&h);
    CHECK(h.consec_stall == 0 && h.consec_other == 0 && h.consec_start == 0);
    CHECK(h.escalated == 0 && h.escalations == 1);
    CHECK(h.last_reason == KBM_V46_REASON_STALL);
    /* a fresh episode can escalate again */
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL,
                              KBM_V46_STALL_THRESHOLD, t + 2 * S) ==
          KBM_V46_REASON_STALL);
    CHECK(h.escalations == 2);
    /* explicit reset also unlatches */
    kbm_v46_health_reset_episode(&h);
    CHECK(h.escalated == 0 && h.consec_stall == 0 && h.escalations == 2);

    /* ---- other-status and START thresholds ---- */
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_OTHER,
                              KBM_V46_OTHER_THRESHOLD - 1, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_OTHER, 1, t) ==
          KBM_V46_REASON_OTHER);
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_START,
                              KBM_V46_START_THRESHOLD - 1, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_START, 1, t) ==
          KBM_V46_REASON_START);

    /* ---- start_ok clears only the START streak/latch ---- */
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 3, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_START, 4, t) ==
          KBM_V46_REASON_NONE);
    kbm_v46_health_start_ok(&h); /* clear-stall re-arm succeeded */
    CHECK(h.consec_start == 0);
    CHECK(h.consec_stall == 3); /* stall streak survives the re-arm */
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 2, t + S) ==
          KBM_V46_REASON_STALL);
    kbm_v46_health_start_ok(&h); /* not a START episode: latch stays */
    CHECK(h.escalated == 1);
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_START,
                              KBM_V46_START_THRESHOLD, t) ==
          KBM_V46_REASON_START);
    kbm_v46_health_start_ok(&h); /* START episode resolved */
    CHECK(h.escalated == 0 && h.consec_start == 0);

    /* ---- window: scattered failures never accumulate ---- */
    kbm_v46_health_init(&h);
    for (int i = 0; i < 30; ++i) {
        CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 1,
                                  t + (uint64_t)i * 11 * S) ==
              KBM_V46_REASON_NONE);
        CHECK(h.consec_stall == 1); /* each one restarted the streak */
    }
    /* exactly at the window edge still accumulates; past it restarts */
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 4, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 1,
                              t + KBM_V46_WINDOW_NS) ==
          KBM_V46_REASON_STALL);
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 4, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 1,
                              t + KBM_V46_WINDOW_NS + 1) ==
          KBM_V46_REASON_NONE);
    CHECK(h.consec_stall == 1);
    /* clock step backwards restarts instead of exploding */
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 1, t) ==
          KBM_V46_REASON_NONE);
    CHECK(h.consec_stall == 1);
    /* zero count / bogus kind / NULL are inert */
    CHECK(kbm_v46_health_note(&h, KBM_V46_REASON_STALL, 0, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(&h, (KbmV46Reason)99, 99, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note(NULL, KBM_V46_REASON_STALL, 99, t) ==
          KBM_V46_REASON_NONE);
    kbm_v46_health_success(NULL);
    kbm_v46_health_start_ok(NULL);
    kbm_v46_health_reset_episode(NULL);
    kbm_v46_health_init(NULL);

    /* ---- batch feeding (stats-interval deltas) ---- */
    kbm_v46_health_init(&h);
    /* healthy mouse: reports flowing, an occasional stall each
     * interval never accumulates (success applied first) */
    for (int i = 0; i < 40; ++i)
        CHECK(kbm_v46_health_note_batch(&h, 250, 1, 0, 250, 0,
                                        t + (uint64_t)i * S / 4) ==
              KBM_V46_REASON_NONE);
    CHECK(h.consec_stall == 1 && h.escalations == 0);
    /* silent endpoint that only stalls: accumulates to escalation */
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note_batch(&h, 0, 2, 0, 2, 0, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note_batch(&h, 0, 2, 0, 2, 0, t + S / 4) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note_batch(&h, 0, 1, 0, 1, 0, t + S / 2) ==
          KBM_V46_REASON_STALL);
    /* start_ok in the same interval suppresses start_err counting */
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note_batch(&h, 0, 0, 0, 1, 99, t) ==
          KBM_V46_REASON_NONE);
    CHECK(h.consec_start == 0);
    /* pure START failures accumulate */
    CHECK(kbm_v46_health_note_batch(&h, 0, 0, 0, 0, 4, t) ==
          KBM_V46_REASON_NONE);
    CHECK(kbm_v46_health_note_batch(&h, 0, 0, 0, 0, 4, t + S / 4) ==
          KBM_V46_REASON_START);
    /* other-status batch, and ok clearing a latched episode */
    kbm_v46_health_note_batch(&h, 1, 0, 0, 1, 0, t + S / 2);
    CHECK(h.escalated == 0 && h.consec_start == 0);
    CHECK(kbm_v46_health_note_batch(&h, 0, 0, KBM_V46_OTHER_THRESHOLD,
                                    0, 0, t + S) ==
          KBM_V46_REASON_OTHER);
    CHECK(kbm_v46_health_note_batch(NULL, 0, 99, 0, 0, 0, t) ==
          KBM_V46_REASON_NONE);
    /* stall wins over other/start in the same batch (named reason) */
    kbm_v46_health_init(&h);
    CHECK(kbm_v46_health_note_batch(&h, 0, 99, 99, 0, 99, t) ==
          KBM_V46_REASON_STALL);

    /* ---- scanner cache: present non-HID ---- */
    KbmV46ScanCache c;
    kbm_v46_cache_init(&c);
    const char *p1 = "/dev/ugen0.2";
    CHECK(kbm_v46_cache_lookup(&c, p1) == NULL);
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x1234, 0x5678, t) == 0);
    kbm_v46_cache_record(&c, p1, 0x1234, 0x5678, 0, t); /* non-HID */
    const KbmV46CacheEntry *e = kbm_v46_cache_lookup(&c, p1);
    CHECK(e && e->negative && e->vid == 0x1234 && e->pid == 0x5678);
    CHECK(e->expires_ns == t + KBM_V46_PRESENT_TTL_NS);
    CHECK(kbm_v46_cache_active_paths(&c, t) == 1);
    /* same identity inside TTL: skip, counted */
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x1234, 0x5678, t + S) == 1);
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x1234, 0x5678,
                                    t + KBM_V46_PRESENT_TTL_NS - 1) == 1);
    CHECK(c.skipped_total == 2);
    /* VID/PID swap on the same path: re-probe at once */
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x046d, 0xc534, t + S) == 0);
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x1234, 0x9999, t + S) == 0);
    /* expiry: re-probe even with the same identity */
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x1234, 0x5678,
                                    t + KBM_V46_PRESENT_TTL_NS) == 0);
    CHECK(kbm_v46_cache_active_paths(&c, t + KBM_V46_PRESENT_TTL_NS) == 0);
    /* re-recording after expiry counts a reprobe and re-arms TTL */
    kbm_v46_cache_record(&c, p1, 0x1234, 0x5678, 0,
                         t + KBM_V46_PRESENT_TTL_NS);
    CHECK(c.reprobes == 1);
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x1234, 0x5678,
                                    t + KBM_V46_PRESENT_TTL_NS + S) == 1);
    /* identity change on record also counts a reprobe */
    kbm_v46_cache_record(&c, p1, 0x046d, 0xc534, 1, t + 2 * S); /* matched */
    e = kbm_v46_cache_lookup(&c, p1);
    CHECK(e && !e->negative && e->vid == 0x046d);
    CHECK(e->last_match_ns == t + 2 * S);
    CHECK(kbm_v46_cache_should_skip(&c, p1, 0x046d, 0xc534, t + 2 * S) == 0);
    CHECK(kbm_v46_cache_active_paths(&c, t + 2 * S) == 0);

    /* ---- scanner cache: absent path, shorter TTL ---- */
    const char *p2 = "/dev/ugen1.7";
    kbm_v46_cache_record(&c, p2, 0, 0, 0, t);
    e = kbm_v46_cache_lookup(&c, p2);
    CHECK(e && e->negative && e->vid == 0);
    CHECK(e->expires_ns == t + KBM_V46_ABSENT_TTL_NS);
    CHECK(KBM_V46_ABSENT_TTL_NS < KBM_V46_PRESENT_TTL_NS);
    CHECK(kbm_v46_cache_should_skip(&c, p2, 0, 0, t + S) == 1);
    /* something appeared (identity read): no skip */
    CHECK(kbm_v46_cache_should_skip(&c, p2, 0x046d, 0xc534, t + S) == 0);
    CHECK(kbm_v46_cache_should_skip(&c, p2, 0, 0,
                                    t + KBM_V46_ABSENT_TTL_NS) == 0);

    /* ---- replug debounce ---- */
    const char *p3 = "/dev/ugen0.3";
    CHECK(kbm_v46_cache_debounce(&c, p3, 0x046d, 0xc534, t) == 0);
    kbm_v46_cache_record(&c, p3, 0x046d, 0xc534, 1, t);
    kbm_v46_cache_note_released(&c, p3, 0x046d, 0xc534, t + 10 * S);
    /* same identity + path < 2 s after release: held, counted */
    CHECK(kbm_v46_cache_debounce(&c, p3, 0x046d, 0xc534,
                                 t + 10 * S + S / 2) == 1);
    CHECK(kbm_v46_cache_debounce(&c, p3, 0x046d, 0xc534,
                                 t + 12 * S - 1) == 1);
    CHECK(c.debounce_hits == 2);
    /* at/after 2 s: recapture allowed */
    CHECK(kbm_v46_cache_debounce(&c, p3, 0x046d, 0xc534,
                                 t + 12 * S) == 0);
    /* different device on the same path: never held */
    CHECK(kbm_v46_cache_debounce(&c, p3, 0x1234, 0x5678,
                                 t + 10 * S + S / 2) == 0);
    /* same device, different path: never held */
    CHECK(kbm_v46_cache_debounce(&c, "/dev/ugen0.4", 0x046d, 0xc534,
                                 t + 10 * S + S / 2) == 0);
    /* release of an unknown path still arms the debounce */
    kbm_v46_cache_note_released(&c, "/dev/ugen2.9", 0x1111, 0x2222, t);
    CHECK(kbm_v46_cache_debounce(&c, "/dev/ugen2.9", 0x1111, 0x2222,
                                 t + S) == 1);
    /* inert inputs */
    kbm_v46_cache_note_released(&c, p3, 0, 0, t);
    kbm_v46_cache_record(&c, "", 1, 2, 0, t);
    kbm_v46_cache_record(NULL, p3, 1, 2, 0, t);
    CHECK(kbm_v46_cache_debounce(NULL, p3, 1, 2, t) == 0);
    CHECK(kbm_v46_cache_should_skip(NULL, p3, 1, 2, t) == 0);
    CHECK(kbm_v46_cache_active_paths(NULL, t) == 0);
    kbm_v46_cache_init(NULL);

    /* ---- capacity: v48 scanner space (248 paths) fits, eviction
     * is stalest ---- */
    kbm_v46_cache_init(&c);
    char path[64];
    for (int bus = 0; bus <= 3; ++bus)
        for (int dev = 2; dev <= 63; ++dev) {
            if (bus == 3 && dev > 63) continue;
            snprintf(path, sizeof(path), "/dev/ugen%d.%d", bus, dev);
            kbm_v46_cache_record(&c, path, 0, 0, 0, t);
        }
    /* bus 0-3 x dev 2-63 = 248 coords (the v48 space) */
    CHECK(c.n == 248);
    CHECK(c.evictions == 0);
    CHECK(kbm_v46_cache_active_paths(&c, t + S) == 248);
    /* fill past capacity: oldest-expiry entries are evicted */
    for (int i = 0; i < 20; ++i) {
        snprintf(path, sizeof(path), "/dev/extra%d", i);
        kbm_v46_cache_record(&c, path, 0x3333, 0x4444, 0, t + 5 * S);
    }
    CHECK(c.n == KBM_V46_CACHE_MAX);
    CHECK(c.evictions == 12); /* 248 + 20 - 256 */
    CHECK(kbm_v46_cache_lookup(&c, "/dev/extra19") != NULL);
    /* long path is truncated, never overflows */
    char longpath[128];
    memset(longpath, 'a', sizeof(longpath) - 1);
    longpath[sizeof(longpath) - 1] = 0;
    kbm_v46_cache_record(&c, longpath, 1, 2, 0, t);
    CHECK(c.n == KBM_V46_CACHE_MAX);

    printf("PASS test_v46: %d checks\n", checks);
    return 0;
}

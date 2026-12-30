/* SPDX-License-Identifier: GPL-3.0-or-later
 * v85 time to play: first playable / first ready_raw timed
 * from the first observed sample, dwell per startup gate,
 * gaps and already-ready starts stay unobserved. */
#include "../src/kbm_v85.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV85Diag feed(KbmV85State *st, uint32_t up, int raw,
                       int play, const char *blocker)
{
    KbmV85Sample in;
    memset(&in, 0, sizeof(in));
    in.collected = 1;
    in.uptime_s = up;
    in.ready_raw = raw;
    in.ready_to_play = play;
    in.blocker_id = blocker;
    in.startup_verdict = raw ? "ready_raw" : "waiting_gta";
    KbmV85Diag d;
    kbm_v85_sample(st, &in, &d);
    return d;
}

int main(void)
{
    KbmV85State st;
    KbmV85Diag d;

    /* not_collected never touches state */
    kbm_v85_reset(&st);
    kbm_v85_sample(&st, NULL, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    CHECK(d.collected == 0 && st.samples == 0);
    CHECK(d.time_to_ready_s == -1 && d.time_to_playable_s == -1);
    CHECK(d.uptime_at_ready_s == -1);
    {
        KbmV85Sample in;
        memset(&in, 0, sizeof(in)); /* collected = 0 */
        kbm_v85_sample(&st, &in, &d);
        CHECK(strcmp(d.verdict, "not_collected") == 0);
        CHECK(st.samples == 0);
    }

    /* zero-initialised static state: no invented times */
    memset(&st, 0, sizeof(st));
    kbm_v85_sample(&st, NULL, &d);
    CHECK(d.time_to_ready_s == -1 && d.samples == 0);
    CHECK(d.slowest_blocker_s == 0);

    /* fast startup: dwell credited to the previous gate */
    d = feed(&st, 100, 0, 0, "keyboard");
    CHECK(strcmp(d.verdict, "waiting_startup") == 0);
    CHECK(d.waiting_observed_s == 0);
    CHECK(strcmp(d.current_blocker_id, "keyboard") == 0);
    d = feed(&st, 130, 0, 0, "mouse");   /* keyboard held 30 s */
    CHECK(d.slowest_blocker_s == 30);
    CHECK(strcmp(d.slowest_blocker_id, "keyboard") == 0);
    d = feed(&st, 150, 0, 1, "raw");     /* mouse held 20 s, playable */
    CHECK(d.time_to_playable_s == 50);
    CHECK(d.time_to_ready_s == -1);
    CHECK(strcmp(d.verdict, "waiting_startup") == 0);
    d = feed(&st, 190, 1, 1, "");        /* raw held 40 s */
    CHECK(strcmp(d.verdict, "startup_fast") == 0);
    CHECK(d.time_to_ready_s == 90);
    CHECK(d.uptime_at_ready_s == 190);
    CHECK(d.waiting_observed_s == 90);
    CHECK(strcmp(d.slowest_blocker_id, "raw") == 0);
    CHECK(d.slowest_blocker_s == 40);
    CHECK(d.ready_raw_now == 1 && d.current_blocker_id[0] == '\0');

    /* frozen after ready: later drop does not rewrite startup */
    d = feed(&st, 400, 0, 0, "usb");
    CHECK(strcmp(d.verdict, "startup_fast") == 0);
    CHECK(d.time_to_ready_s == 90 && d.ready_raw_now == 0);
    CHECK(d.slowest_blocker_s == 40); /* no post-ready dwell */

    /* already ready at first sample: start unobserved */
    kbm_v85_reset(&st);
    d = feed(&st, 5000, 1, 1, "");
    CHECK(strcmp(d.verdict, "ready_start_unobserved") == 0);
    CHECK(d.time_to_ready_s == -1 && d.time_to_playable_s == -1);
    CHECK(d.uptime_at_ready_s == 5000);

    /* gap before ready voids the milestone, dwell not credited */
    kbm_v85_reset(&st);
    d = feed(&st, 0, 0, 0, "keyboard");
    d = feed(&st, 60, 0, 0, "keyboard");
    CHECK(d.slowest_blocker_s == 60);
    d = feed(&st, 60 + 121, 1, 1, "");   /* gap 121 s */
    CHECK(strcmp(d.verdict, "ready_start_unobserved") == 0);
    CHECK(d.time_to_ready_s == -1 && d.gaps == 1);
    CHECK(d.slowest_blocker_s == 60);    /* gap not credited */

    /* gap of exactly 120 s keeps the clock */
    kbm_v85_reset(&st);
    d = feed(&st, 0, 0, 0, "gta");
    d = feed(&st, 120, 1, 1, "");
    CHECK(strcmp(d.verdict, "startup_fast") == 0);
    CHECK(d.time_to_ready_s == 120 && d.gaps == 0);
    CHECK(d.slowest_blocker_s == 120);

    /* boundaries: 180 fast, 181 ok, 600 ok, 601 slow */
    kbm_v85_reset(&st);
    feed(&st, 0, 0, 0, "gta");
    feed(&st, 90, 0, 0, "gta");
    d = feed(&st, 180, 1, 1, "");
    CHECK(strcmp(d.verdict, "startup_fast") == 0);
    kbm_v85_reset(&st);
    feed(&st, 0, 0, 0, "gta");
    feed(&st, 100, 0, 0, "gta");
    d = feed(&st, 181, 1, 1, "");
    CHECK(strcmp(d.verdict, "startup_ok") == 0);
    CHECK(d.time_to_ready_s == 181);
    kbm_v85_reset(&st);
    for (uint32_t t = 0; t < 600; t += 100)
        feed(&st, t, 0, 0, "physical");
    d = feed(&st, 600, 1, 1, "");
    CHECK(strcmp(d.verdict, "startup_ok") == 0);
    kbm_v85_reset(&st);
    for (uint32_t t = 0; t < 600; t += 100)
        feed(&st, t, 0, 0, "physical");
    d = feed(&st, 601, 1, 1, "");
    CHECK(strcmp(d.verdict, "startup_slow") == 0);
    CHECK(strcmp(d.slowest_blocker_id, "physical") == 0);
    CHECK(d.slowest_blocker_s == 601);

    /* waiting_long names the current gate */
    kbm_v85_reset(&st);
    for (uint32_t t = 0; t <= 600; t += 100)
        d = feed(&st, t, 0, 0, "virtual");
    CHECK(strcmp(d.verdict, "waiting_startup") == 0);
    d = feed(&st, 601, 0, 0, "virtual");
    CHECK(strcmp(d.verdict, "waiting_long") == 0);
    CHECK(d.waiting_observed_s == 601);
    CHECK(strcmp(d.current_blocker_id, "virtual") == 0);

    /* fallback playable first, raw later: separate milestones */
    kbm_v85_reset(&st);
    feed(&st, 10, 0, 0, "usb");
    d = feed(&st, 40, 0, 1, "raw");
    CHECK(d.time_to_playable_s == 30 && d.time_to_ready_s == -1);
    d = feed(&st, 70, 1, 1, "");
    CHECK(d.time_to_playable_s == 30 && d.time_to_ready_s == 60);

    /* bridge restart resets and counts, never merges */
    d = feed(&st, 5, 0, 0, "keyboard"); /* uptime went backwards */
    CHECK(d.restarts == 1 && d.samples == 1);
    CHECK(d.time_to_ready_s == -1 && d.slowest_blocker_s == 0);
    CHECK(strcmp(d.verdict, "waiting_startup") == 0);
    d = feed(&st, 65, 1, 1, "");
    CHECK(strcmp(d.verdict, "startup_fast") == 0);
    CHECK(d.time_to_ready_s == 60 && d.restarts == 1);

    /* blocker falls back to the startup verdict when empty */
    kbm_v85_reset(&st);
    d = feed(&st, 0, 0, 0, "");
    CHECK(strcmp(d.current_blocker_id, "waiting_gta") == 0);
    d = feed(&st, 30, 0, 0, "");
    CHECK(strcmp(d.slowest_blocker_id, "waiting_gta") == 0);
    CHECK(d.slowest_blocker_s == 30);

    printf("test_v85: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

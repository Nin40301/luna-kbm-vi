/* SPDX-License-Identifier: GPL-3.0-or-later
 * v83 session stability: continuous ready_raw streak, gaps
 * break proof, interruptions named, restart resets. */
#include "../src/kbm_v83.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV83Diag feed(KbmV83State *st, uint32_t up, int raw,
                       int play, const char *blocker)
{
    KbmV83Sample in;
    memset(&in, 0, sizeof(in));
    in.collected = 1;
    in.uptime_s = up;
    in.ready_raw = raw;
    in.ready_to_play = play;
    in.blocker_id = blocker;
    in.startup_verdict = raw ? "ready_raw" : "waiting_gta";
    KbmV83Diag d;
    kbm_v83_sample(st, &in, &d);
    return d;
}

int main(void)
{
    KbmV83State st;
    KbmV83Diag d;

    /* not_collected never touches state */
    kbm_v83_reset(&st);
    kbm_v83_sample(&st, NULL, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    CHECK(d.collected == 0 && st.samples == 0);
    {
        KbmV83Sample in;
        memset(&in, 0, sizeof(in)); /* collected = 0 */
        in.uptime_s = 5000; in.ready_raw = 1;
        kbm_v83_sample(&st, &in, &d);
        CHECK(strcmp(d.verdict, "not_collected") == 0);
        CHECK(st.samples == 0 && st.longest_streak_s == 0);
    }

    /* waiting, then fallback is never "stable" */
    d = feed(&st, 100, 0, 0, "keyboard");
    CHECK(strcmp(d.verdict, "waiting_ready") == 0);
    d = feed(&st, 110, 0, 1, "raw");
    CHECK(strcmp(d.verdict, "fallback_session") == 0);
    CHECK(d.streak_s == 0 && d.longest_streak_s == 0);

    /* warming -> stable_so_far -> 10min -> 30min goal */
    d = feed(&st, 120, 1, 1, "");
    CHECK(strcmp(d.verdict, "warming_up") == 0);
    d = feed(&st, 180, 1, 1, "");
    CHECK(strcmp(d.verdict, "stable_so_far") == 0);
    CHECK(d.streak_s == 60 && d.total_ready_s == 60);
    for (uint32_t t = 240; t <= 720; t += 60)
        d = feed(&st, t, 1, 1, "");
    CHECK(strcmp(d.verdict, "stable_10min") == 0);
    CHECK(d.streak_s == 600 && d.goal_pct == 33);
    for (uint32_t t = 780; t <= 1920; t += 60)
        d = feed(&st, t, 1, 1, "");
    CHECK(strcmp(d.verdict, "stable_30min") == 0);
    CHECK(d.streak_s == 1800 && d.goal_pct == 100);
    CHECK(d.interruptions == 0 && d.gaps == 0);

    /* observed loss names the blocker, streak finalized */
    d = feed(&st, 1980, 0, 1, "raw");
    CHECK(strcmp(d.verdict, "interrupted") == 0);
    CHECK(d.interruptions == 1);
    CHECK(strcmp(d.last_interrupt_id, "raw") == 0);
    CHECK(d.longest_streak_s == 1860);
    CHECK(strstr(d.next_action_pt, "raw") != NULL);
    /* staying down does not recount */
    d = feed(&st, 2040, 0, 0, "gta");
    CHECK(d.interruptions == 1);

    /* recovery starts a fresh streak; longest kept */
    d = feed(&st, 2100, 1, 1, "");
    CHECK(strcmp(d.verdict, "warming_up") == 0);
    d = feed(&st, 2160, 1, 1, "");
    CHECK(d.streak_s == 60 && d.longest_streak_s == 1860);

    /* gap > 120 s breaks proven continuity, no fake stable */
    d = feed(&st, 2160 + 121, 1, 1, "");
    CHECK(d.gaps == 1 && d.unobserved_s == 121);
    CHECK(d.streak_s == 0);
    CHECK(strcmp(d.verdict, "warming_up") == 0);
    CHECK(d.interruptions == 1); /* gap is not an interruption */
    d = feed(&st, 2160 + 121 + 60, 1, 1, "");
    CHECK(d.streak_s == 60);

    /* exactly 120 s is still observed continuity */
    kbm_v83_reset(&st);
    feed(&st, 0, 1, 1, "");
    d = feed(&st, 120, 1, 1, "");
    CHECK(d.gaps == 0 && d.streak_s == 120);
    CHECK(strcmp(d.verdict, "stable_so_far") == 0);

    /* uptime backwards = bridge restart, counters restart */
    d = feed(&st, 10, 1, 1, "");
    CHECK(d.restarts == 1);
    CHECK(d.streak_s == 0 && d.longest_streak_s == 0);
    CHECK(d.samples == 1 && d.session_s == 0);
    d = feed(&st, 70, 1, 1, "");
    CHECK(d.streak_s == 60 && d.restarts == 1);

    /* interruption without blocker falls back to verdict id */
    d = feed(&st, 130, 0, 0, "");
    CHECK(strcmp(d.last_interrupt_id, "waiting_gta") == 0);

    printf("test_v83: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

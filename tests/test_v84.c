/* SPDX-License-Identifier: GPL-3.0-or-later
 * v84 recovery time: observed ready_raw loss timed until
 * raw aim returns, gaps void timing, restart resets. */
#include "../src/kbm_v84.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV84Diag feed(KbmV84State *st, uint32_t up, int raw,
                       int play, const char *blocker)
{
    KbmV84Sample in;
    memset(&in, 0, sizeof(in));
    in.collected = 1;
    in.uptime_s = up;
    in.ready_raw = raw;
    in.ready_to_play = play;
    in.blocker_id = blocker;
    in.startup_verdict = raw ? "ready_raw" : "waiting_gta";
    KbmV84Diag d;
    kbm_v84_sample(st, &in, &d);
    return d;
}

int main(void)
{
    KbmV84State st;
    KbmV84Diag d;

    /* not_collected never touches state */
    kbm_v84_reset(&st);
    kbm_v84_sample(&st, NULL, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    CHECK(d.collected == 0 && st.samples == 0);
    CHECK(d.last_recovery_s == -1);
    {
        KbmV84Sample in;
        memset(&in, 0, sizeof(in)); /* collected = 0 */
        kbm_v84_sample(&st, &in, &d);
        CHECK(strcmp(d.verdict, "not_collected") == 0);
        CHECK(st.samples == 0);
    }

    /* zero-initialised static state: no invented recovery */
    memset(&st, 0, sizeof(st));
    kbm_v84_sample(&st, NULL, &d);
    CHECK(d.last_recovery_s == -1 && d.samples == 0);

    /* startup is not a recovery episode */
    d = feed(&st, 100, 0, 0, "keyboard");
    CHECK(strcmp(d.verdict, "waiting_ready") == 0);
    CHECK(d.episodes == 0 && d.down_now == 0);
    d = feed(&st, 160, 0, 1, "raw");
    CHECK(strcmp(d.verdict, "fallback_session") == 0);
    CHECK(d.episodes == 0);

    /* ready, no interruption yet */
    d = feed(&st, 200, 1, 1, "");
    CHECK(strcmp(d.verdict, "ready_no_interruption") == 0);
    CHECK(d.recoveries == 0 && d.last_recovery_s == -1);

    /* fast recovery: down 5 s, blocker named */
    d = feed(&st, 300, 0, 0, "usb");
    CHECK(strcmp(d.verdict, "down_now") == 0);
    CHECK(d.down_now == 1 && d.current_down_s == 0);
    CHECK(d.episodes == 1);
    CHECK(strcmp(d.blocker_id, "usb") == 0);
    d = feed(&st, 303, 0, 1, "raw"); /* fallback still down */
    CHECK(strcmp(d.verdict, "down_now") == 0);
    CHECK(d.current_down_s == 3);
    CHECK(strcmp(d.blocker_id, "usb") == 0); /* first cause */
    d = feed(&st, 305, 1, 1, "");
    CHECK(strcmp(d.verdict, "recovered_fast") == 0);
    CHECK(d.recoveries == 1 && d.last_recovery_s == 5);
    CHECK(d.worst_recovery_s == 5 && d.total_down_s == 5);
    CHECK(d.down_now == 0 && d.current_down_s == 0);

    /* boundary: exactly 10 s is still fast */
    d = feed(&st, 400, 0, 0, "gta");
    d = feed(&st, 410, 1, 1, "");
    CHECK(strcmp(d.verdict, "recovered_fast") == 0);
    CHECK(d.last_recovery_s == 10 && d.worst_recovery_s == 10);

    /* mid recovery: 30 s */
    d = feed(&st, 500, 0, 0, "raw");
    d = feed(&st, 530, 1, 1, "");
    CHECK(strcmp(d.verdict, "recovered") == 0);
    CHECK(d.last_recovery_s == 30 && d.worst_recovery_s == 30);
    CHECK(d.total_down_s == 45 && d.recoveries == 3);

    /* slow recovery + down_long while waiting */
    d = feed(&st, 600, 0, 0, "usb");
    d = feed(&st, 661, 0, 0, "usb");
    CHECK(strcmp(d.verdict, "down_long") == 0);
    CHECK(d.current_down_s == 61);
    d = feed(&st, 690, 1, 1, "");
    CHECK(strcmp(d.verdict, "recovered_slow") == 0);
    CHECK(d.last_recovery_s == 90 && d.worst_recovery_s == 90);
    CHECK(d.episodes == 4 && d.recoveries == 4);

    /* gap during episode voids timing, never credits it */
    d = feed(&st, 800, 0, 0, "raw");
    CHECK(d.episodes == 5 && d.down_now == 1);
    d = feed(&st, 800 + 121, 1, 1, "");
    CHECK(strcmp(d.verdict, "recovery_unobserved") == 0);
    CHECK(d.recoveries == 4); /* unchanged */
    CHECK(d.unobserved_episodes == 1 && d.gaps == 1);
    CHECK(d.last_recovery_s == 90); /* old proof kept */

    /* gap while still down: named, not waiting_ready */
    d = feed(&st, 1000, 0, 0, "gta");
    CHECK(d.episodes == 6);
    d = feed(&st, 1000 + 200, 0, 0, "gta");
    CHECK(strcmp(d.verdict, "down_unobserved") == 0);
    CHECK(d.unobserved_episodes == 2 && d.gaps == 2);
    d = feed(&st, 1210, 1, 1, "");
    CHECK(strcmp(d.verdict, "recovery_unobserved") == 0);
    CHECK(d.recoveries == 4);

    /* gap of exactly 120 s keeps timing */
    d = feed(&st, 1300, 0, 0, "usb");
    d = feed(&st, 1420, 1, 1, "");
    CHECK(strcmp(d.verdict, "recovered_slow") == 0);
    CHECK(d.last_recovery_s == 120 && d.gaps == 2);

    /* restart: uptime backwards resets, counted */
    d = feed(&st, 50, 0, 0, "keyboard");
    CHECK(strcmp(d.verdict, "waiting_ready") == 0);
    CHECK(d.restarts == 1 && d.episodes == 0);
    CHECK(d.recoveries == 0 && d.last_recovery_s == -1);
    d = feed(&st, 60, 1, 1, "");
    CHECK(strcmp(d.verdict, "ready_no_interruption") == 0);

    printf("test_v84: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

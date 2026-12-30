/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v86 — TV-readable preference tests.
 */
#include "../src/kbm_v86.h"
#include "../src/kbm_config.h"
#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main(void) {
    KbmV86State s;
    KbmV86Diag d;

    /* not_collected shape */
    kbm_v86_diag(NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(strcmp(d.verdict, "not_collected") == 0);
    CHECK(d.font_pct == 100 && d.high_contrast == 0);
    kbm_v86_diag(&s, 0, &d);
    CHECK(strcmp(d.verdict, "not_collected") == 0);

    /* default boot: off, restored, v85 look */
    kbm_v86_init(&s, 0);
    kbm_v86_diag(&s, 1, &d);
    CHECK(d.collected == 1 && d.saved == 0 && d.live == 0);
    CHECK(d.restored == 1 && d.restored_on == 0);
    CHECK(d.font_pct == 100 && d.high_contrast == 0);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.next_action_pt[0] != 0);

    /* saved on at boot: restored_on */
    kbm_v86_init(&s, 1);
    kbm_v86_diag(&s, 1, &d);
    CHECK(d.saved == 1 && d.live == 1 && d.restored_on == 1);
    CHECK(d.font_pct == 140 && d.high_contrast == 1);
    CHECK(strcmp(d.verdict, "on_restored") == 0);

    /* any nonzero saved value normalizes to 1 */
    kbm_v86_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);
    kbm_v86_init(&s, -3);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on: save owed until recorded */
    kbm_v86_init(&s, 0);
    CHECK(kbm_v86_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.save_pending == 1 && s.toggles == 1);
    CHECK(s.restored == 0);
    kbm_v86_diag(&s, 1, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    CHECK(d.font_pct == 140);
    /* same value again: no change, no extra toggle */
    CHECK(kbm_v86_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1);
    /* failed save never claims saved */
    kbm_v86_record_save(&s, 0);
    CHECK(s.saved == 0 && s.save_pending == 1 && s.saves_failed == 1);
    kbm_v86_diag(&s, 1, &d);
    CHECK(strcmp(d.verdict, "save_pending") == 0);
    /* retry succeeds */
    kbm_v86_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v86_diag(&s, 1, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);

    /* toggle back off and save */
    CHECK(kbm_v86_set_live(&s, 0) == 1);
    CHECK(s.save_pending == 1 && s.toggles == 2);
    kbm_v86_record_save(&s, 1);
    kbm_v86_diag(&s, 1, &d);
    CHECK(strcmp(d.verdict, "off_saved") == 0);
    CHECK(d.font_pct == 100 && d.high_contrast == 0);

    /* toggling back to the saved value clears the debt */
    kbm_v86_init(&s, 1);
    CHECK(kbm_v86_set_live(&s, 0) == 1);
    CHECK(s.save_pending == 1);
    CHECK(kbm_v86_set_live(&s, 1) == 1);
    CHECK(s.save_pending == 0);
    kbm_v86_diag(&s, 1, &d);
    CHECK(strcmp(d.verdict, "on_saved") == 0);

    /* NULL safety */
    kbm_v86_init(NULL, 1);
    CHECK(kbm_v86_set_live(NULL, 1) == 0);
    kbm_v86_record_save(NULL, 1);
    kbm_v86_diag(&s, 1, NULL);

    /* config round-trip: tv_readable persists, default off */
    {
        KbmConfig c;
        kbm_config_defaults(&c);
        CHECK(c.tv_readable == 0);
        c.tv_readable = 1;
        static char buf[131072];
        int n = kbm_config_write(&c, buf, sizeof(buf));
        CHECK(n > 0);
        CHECK(strstr(buf, "tv_readable=1") != NULL);
        KbmConfig c2;
        kbm_config_defaults(&c2);
        kbm_config_parse(&c2, buf);
        CHECK(c2.tv_readable == 1);
        /* old config without the key stays off */
        KbmConfig c3;
        kbm_config_defaults(&c3);
        kbm_config_parse(&c3, "[global]\nanti_judder=1\n");
        CHECK(c3.tv_readable == 0 && c3.anti_judder == 1);
    }

    printf("test_v86: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

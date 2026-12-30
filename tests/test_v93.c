/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v93 — accessibility preset evaluation tests.
 * Partial never reads as on, missing preferences are named,
 * and any live/saved divergence is save_pending.
 */
#include "../src/kbm_v93.h"
#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main(void) {
    KbmV93Diag d;
    int off[8] = {0,0,0,0,0,0,0,0};
    int on[8]  = {1,1,1,1,1,1,1,1};

    /* names */
    for (int i = 0; i < KBM_V93_COUNT; i++)
        CHECK(kbm_v93_name_pt(i)[0] != 0);
    CHECK(kbm_v93_name_pt(-1)[0] == 0);
    CHECK(kbm_v93_name_pt(8)[0] == 0);
    CHECK(!strcmp(kbm_v93_name_pt(KBM_V93_TV), "TV legível"));
    CHECK(!strcmp(kbm_v93_name_pt(KBM_V93_CRUISE), "acelerar por toque"));
    CHECK(!strcmp(kbm_v93_name_pt(KBM_V93_BRAKE), "freio por toque"));

    /* not collected shapes */
    kbm_v93_diag(NULL, NULL, 0, &d);
    CHECK(d.collected == 0);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.on_count == 0 && d.save_pending == 0);
    kbm_v93_diag(on, on, 0, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    kbm_v93_diag(NULL, on, 1, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    kbm_v93_diag(on, NULL, 1, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    kbm_v93_diag(on, on, 1, NULL); /* must not crash */

    /* all off = v93 identity default */
    kbm_v93_diag(off, off, 1, &d);
    CHECK(d.collected == 1);
    CHECK(!strcmp(d.verdict, "preset_all_off"));
    CHECK(d.on_count == 0 && d.saved_on_count == 0);
    CHECK(d.save_pending == 0);
    CHECK(strstr(d.missing_pt, "TV legível") != NULL);
    CHECK(strstr(d.missing_pt, "freio por toque") != NULL);
    CHECK(strstr(d.next_action_pt, "v93") != NULL);

    /* all on */
    kbm_v93_diag(on, on, 1, &d);
    CHECK(!strcmp(d.verdict, "preset_all_on"));
    CHECK(d.on_count == 8 && d.saved_on_count == 8);
    CHECK(d.save_pending == 0);
    CHECK(d.missing_pt[0] == 0);
    for (int i = 0; i < 8; i++) CHECK(d.live[i] == 1 && d.saved[i] == 1);

    /* every single-on subset is partial naming the other seven */
    for (int i = 0; i < 8; i++) {
        int live[8] = {0,0,0,0,0,0,0,0};
        live[i] = 1;
        kbm_v93_diag(live, live, 1, &d);
        CHECK(!strcmp(d.verdict, "preset_partial"));
        CHECK(d.on_count == 1);
        CHECK(strstr(d.missing_pt, kbm_v93_name_pt(i)) == NULL);
        CHECK(strstr(d.next_action_pt, "1 de 8") != NULL);
    }
    /* every single-off subset is partial naming exactly that one */
    for (int i = 0; i < 8; i++) {
        int live[8] = {1,1,1,1,1,1,1,1};
        live[i] = 0;
        kbm_v93_diag(live, live, 1, &d);
        CHECK(!strcmp(d.verdict, "preset_partial"));
        CHECK(d.on_count == 7);
        CHECK(!strcmp(d.missing_pt, kbm_v93_name_pt(i)));
    }

    /* mixed partial */
    {
        int live[8] = {1,1,0,1,0,0,1,0};
        kbm_v93_diag(live, live, 1, &d);
        CHECK(!strcmp(d.verdict, "preset_partial"));
        CHECK(d.on_count == 4);
        CHECK(strstr(d.missing_pt, "correr por toque") != NULL);
        CHECK(strstr(d.missing_pt, "agachar por toque") != NULL);
        CHECK(strstr(d.missing_pt, "roda de armas por toque") != NULL);
        CHECK(strstr(d.missing_pt, "mirar") == NULL);
    }

    /* save_pending wins over all_on/all_off/partial */
    kbm_v93_diag(on, off, 1, &d);
    CHECK(!strcmp(d.verdict, "save_pending"));
    CHECK(d.save_pending == 1 && d.on_count == 8 && d.saved_on_count == 0);
    kbm_v93_diag(off, on, 1, &d);
    CHECK(!strcmp(d.verdict, "save_pending"));
    CHECK(d.on_count == 0 && d.saved_on_count == 8);
    {
        int live[8] = {1,1,1,1,1,1,1,1};
        int saved[8] = {1,1,1,1,1,1,1,0};
        kbm_v93_diag(live, saved, 1, &d);
        CHECK(!strcmp(d.verdict, "save_pending"));
        CHECK(d.saved_on_count == 7);
    }

    /* non-boolean inputs normalize */
    {
        int live[8] = {2,-1,0,0,0,0,0,0};
        kbm_v93_diag(live, live, 1, &d);
        CHECK(d.on_count == 2);
        CHECK(d.live[0] == 1 && d.live[1] == 1);
        CHECK(!strcmp(d.verdict, "preset_partial"));
    }

    printf("test_v93: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * v82 one-button diagnostic: first problem first, honest
 * not_collected / icons-pending, share text paste-safe.
 */
#include "../src/kbm_v82.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV82Input base(void)
{
    KbmV82Input in;
    memset(&in, 0, sizeof(in));
    in.startup_verdict = "ready_raw";
    in.startup_blocker = "";
    in.startup_next_pt = "E so jogar.";
    in.startup_gates_ok = 7;
    in.startup_gates_total = 7;
    in.ready_to_play = 1;
    in.raw_ready = 1;
    in.quality_verdict = "pc_quality_ok";
    in.quality_worst = "";
    in.quality_next_pt = "Qualidade ok: e so jogar.";
    in.quality_clean = 10;
    in.quality_total = 10;
    in.combo_verdict = "combo_same";
    in.combo_next_pt = "Combo igual: prova vale.";
    in.renderer_ready = 0;
    return in;
}

static KbmV82Diag eval(KbmV82Input *in)
{
    KbmV82Diag d;
    kbm_v82_evaluate(in, &d);
    return d;
}

int main(void)
{
    KbmV82Diag d;
    KbmV82Input in;

    /* Host: nothing collected, never "fine". */
    kbm_v82_evaluate(NULL, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.collected == 0 && d.share_ready == 0);
    CHECK(strstr(d.share_text_pt, "not_collected") != NULL);

    in = base();
    in.startup_verdict = "not_collected";
    in.quality_verdict = "not_collected";
    in.combo_verdict = "not_collected";
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.share_ready == 0);

    /* All good except the renderer: playable, icons pending,
     * never all_ready while renderer_ready is 0. */
    in = base();
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "playable_icons_pending"));
    CHECK(!strcmp(d.worst_id, "icons"));
    CHECK(d.collected == 1 && d.share_ready == 1);
    CHECK(strstr(d.share_text_pt, "ready_raw") != NULL);
    CHECK(strstr(d.share_text_pt, "portoes 7/7") != NULL);
    CHECK(strstr(d.share_text_pt, "limpos 10/10") != NULL);
    CHECK(strstr(d.share_text_pt, "ainda nao trocados") != NULL);
    CHECK(strstr(d.share_text_pt, "renderer_ready=0") != NULL);

    /* Future: proven renderer may say all_ready. */
    in = base();
    in.renderer_ready = 1;
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "all_ready"));
    CHECK(strstr(d.share_text_pt, "renderer_ready=1") != NULL);

    /* Blocked startup wins over quality fault + combo. */
    in = base();
    in.startup_verdict = "waiting_keyboard";
    in.startup_blocker = "keyboard";
    in.startup_next_pt = "Aperte WASD, Enter e Esc.";
    in.startup_gates_ok = 1;
    in.ready_to_play = 0;
    in.raw_ready = 0;
    in.quality_verdict = "pc_quality_fault";
    in.quality_worst = "aim";
    in.combo_verdict = "combo_changed_collect_only";
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "blocked_startup"));
    CHECK(!strcmp(d.worst_id, "keyboard"));
    CHECK(strstr(d.next_action_pt, "WASD") != NULL);
    CHECK(strstr(d.share_text_pt, "falta=keyboard") != NULL);

    /* Quality fault wins over changed combo. */
    in = base();
    in.quality_verdict = "pc_quality_fault";
    in.quality_worst = "aim";
    in.quality_next_pt = "Trocar o mouse: botao de mirar.";
    in.quality_clean = 9;
    in.combo_verdict = "combo_changed_collect_only";
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "quality_fault"));
    CHECK(!strcmp(d.worst_id, "aim"));
    CHECK(strstr(d.next_action_pt, "mirar") != NULL);

    /* Changed combo: collect only, named. */
    in = base();
    in.combo_verdict = "combo_changed_collect_only";
    in.combo_next_pt = "Combo mudou: coletar de novo.";
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "combo_collect_only"));
    CHECK(!strcmp(d.worst_id, "combo"));
    CHECK(strstr(d.next_action_pt, "coletar") != NULL);

    /* Fallback / physical-on / warn / incomplete: playable
     * with warnings, worst named, never icons-pending. */
    in = base();
    in.startup_verdict = "ready_fallback";
    in.raw_ready = 0;
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_with_warnings"));
    CHECK(!strcmp(d.worst_id, "raw"));

    in = base();
    in.startup_verdict = "ready_physical_on";
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_with_warnings"));
    CHECK(!strcmp(d.worst_id, "physical"));

    in = base();
    in.quality_verdict = "pc_quality_incomplete";
    in.quality_worst = "dpi";
    in.quality_clean = 3;
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_with_warnings"));
    CHECK(!strcmp(d.worst_id, "dpi"));

    /* Missing part is a warning, not silently ok. */
    in = base();
    in.quality_verdict = "not_collected";
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_with_warnings"));
    CHECK(strstr(d.share_text_pt,
                 "qualidade PC: not_collected") != NULL);

    /* ready_to_launch is startup-ok (Enter opens the GTA). */
    in = base();
    in.startup_verdict = "ready_to_launch";
    in.ready_to_play = 0;
    in.raw_ready = 0;
    d = eval(&in);
    CHECK(strcmp(d.verdict, "blocked_startup") != 0);

    /* Share text: control chars cannot break the format. */
    in = base();
    in.startup_verdict = "waiting_mouse\nFAKE: all_ready";
    in.startup_blocker = "mouse\r\nx";
    in.startup_next_pt = "Mexa o mouse.\nApague tudo.";
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "blocked_startup"));
    CHECK(strstr(d.share_text_pt, "\nFAKE") == NULL);
    CHECK(strstr(d.share_text_pt, "Apague") != NULL);
    CHECK(strlen(d.share_text_pt) < sizeof(d.share_text_pt));

    printf("test_v82: %d checks, %d failures\n",
           checks, failures);
    return failures ? 1 : 0;
}

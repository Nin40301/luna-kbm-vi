/* SPDX-License-Identifier: GPL-3.0-or-later
 * v81 one-glance startup readiness + the v69 summary
 * deadlock regression guard: summary callbacks run under
 * the API lock (= g_lock in the bridge), so none of them
 * may re-take g_lock (non-recursive mutex = frozen bridge
 * just for opening the test screen).
 */
#include "../src/kbm_v81.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

static KbmV81Input base(void)
{
    KbmV81Input in;
    memset(&in, 0, sizeof(in));
    in.collected = 1;
    in.receiver = 1;
    in.keyboard_ok = 1;
    in.mouse_ok = 1;
    in.virtual_ok = 1;
    in.physical_known = 1;
    in.physical_on_count = 0;
    in.physical_off_confirmed = 1;
    in.raw_active = 1;
    snprintf(in.status, sizeof(in.status), "active");
    snprintf(in.launch_state, sizeof(in.launch_state),
             "not_requested");
    snprintf(in.selected_title, sizeof(in.selected_title),
             "PPSA38500");
    return in;
}

static KbmV81Diag eval(KbmV81Input *in)
{
    KbmV81Diag d;
    kbm_v81_evaluate(in, &d);
    return d;
}

/* Extract one bridge function body and assert it never
 * re-takes g_lock. Returns 1 when the function was found. */
static int bridge_fn_free_of_glock(const char *name)
{
    FILE *f = fopen("../src/kbm_bridge.c", "rb");
    if (!f) f = fopen("src/kbm_bridge.c", "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *src = malloc((size_t)n + 1);
    if (!src || fread(src, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(src);
        return 0;
    }
    fclose(f);
    src[n] = 0;
    char *fn = strstr(src, name);
    if (!fn) { free(src); return 0; }
    char *open = strchr(fn, '{');
    if (!open) { free(src); return 0; }
    int depth = 0;
    char *p = open;
    for (; *p; p++) {
        if (*p == '{') depth++;
        else if (*p == '}' && --depth == 0) break;
    }
    char saved = *p;
    *p = 0;
    int bad = strstr(open, "pthread_mutex_lock(&g_lock)") != NULL;
    *p = saved;
    free(src);
    return bad ? -1 : 1;
}

int main(void)
{
    KbmV81Input in;
    KbmV81Diag d;

    /* Host / no provider: honest not_collected. */
    d = eval(NULL);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.collected == 0 && d.gates_total == 7);
    CHECK(d.gates_ok == 0 && !d.ready_to_play && !d.raw_ready);
    in = base(); in.collected = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "not_collected"));

    /* Fresh console: USB first, nothing invented ok. */
    in = base();
    in.receiver = in.keyboard_ok = in.mouse_ok = 0;
    in.virtual_ok = in.physical_off_confirmed = 0;
    in.physical_on_count = 1; in.raw_active = 0;
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "waiting_usb"));
    CHECK(!strcmp(d.blocker_id, "usb"));
    CHECK(d.gates_ok == 0 && !d.ready_to_play);
    CHECK(d.state[KBM_V81_GATE_KEYBOARD] == KBM_V81_WAITING);

    /* Each gate in play order. */
    in = base(); in.keyboard_ok = 0; in.mouse_ok = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "waiting_keyboard"));
    in = base(); in.mouse_ok = 0; in.virtual_ok = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "waiting_mouse"));
    in = base(); in.virtual_ok = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "waiting_virtual"));
    CHECK(strstr(d.next_action_pt, "não desligue") != NULL);

    /* Paused beats virtual (virtual_ok is false when paused). */
    in = base(); in.paused = 1; in.virtual_ok = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "blocked_paused"));
    CHECK(d.state[KBM_V81_GATE_VIRTUAL] == KBM_V81_BLOCKED);
    CHECK(strstr(d.next_action_pt, "F6") != NULL);
    in = base(); snprintf(in.status, sizeof(in.status), "paused");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "blocked_paused"));

    /* Other title blocks before physical-off is demanded. */
    in = base();
    in.physical_off_confirmed = 0; in.physical_on_count = 1;
    snprintf(in.current_title, sizeof(in.current_title),
             "PPSA01547");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "blocked_other_title"));
    CHECK(d.state[KBM_V81_GATE_GTA] == KBM_V81_BLOCKED);

    /* Launching / manual fallback. */
    in = base();
    snprintf(in.launch_state, sizeof(in.launch_state),
             "launching");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "launching_gta"));
    snprintf(in.launch_state, sizeof(in.launch_state),
             "confirming");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "launching_gta"));
    snprintf(in.launch_state, sizeof(in.launch_state),
             "manual_fallback");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "manual_fallback"));
    CHECK(strstr(d.next_action_pt, "menu") != NULL);

    /* Physical off: still on vs not yet confirmed. */
    in = base();
    in.physical_off_confirmed = 0; in.physical_on_count = 1;
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "waiting_physical_off"));
    CHECK(strstr(d.next_action_pt, "ainda") != NULL);
    in.physical_on_count = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "waiting_physical_off"));
    CHECK(strstr(d.next_action_pt, "Enter") != NULL);

    /* All proven + confirmed, GTA not open yet. */
    in = base(); in.raw_active = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_to_launch"));
    CHECK(!d.ready_to_play && !d.raw_ready);
    CHECK(d.state[KBM_V81_GATE_RAW] == KBM_V81_WAITING);

    /* GTA running: raw, fallback, physical still on. */
    in = base();
    snprintf(in.current_title, sizeof(in.current_title),
             "PPSA38500");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_raw"));
    CHECK(d.ready_to_play && d.raw_ready);
    CHECK(d.gates_ok == 7 && d.blocker_id[0] == 0);
    in.raw_active = 0; d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_fallback"));
    CHECK(d.ready_to_play && !d.raw_ready);
    CHECK(d.state[KBM_V81_GATE_RAW] == KBM_V81_WARN);
    in.raw_active = 1; in.physical_on_count = 1; d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_physical_on"));
    CHECK(d.ready_to_play);
    CHECK(d.state[KBM_V81_GATE_PHYSICAL] == KBM_V81_WARN);

    /* GTA already running without retroactive confirmation:
     * physical unknown/off is fine, no Enter demanded. */
    in = base();
    in.physical_off_confirmed = 0; in.physical_known = 0;
    snprintf(in.current_title, sizeof(in.current_title),
             "PPSA38500");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_raw"));

    /* Unknown launch state never invents ready. */
    in = base();
    snprintf(in.launch_state, sizeof(in.launch_state), "???");
    d = eval(&in);
    CHECK(!strcmp(d.verdict, "ready_to_launch"));

    /* Ids / state names stable for API + UI. */
    CHECK(!strcmp(kbm_v81_gate_id(0), "usb"));
    CHECK(!strcmp(kbm_v81_gate_id(6), "raw"));
    CHECK(!strcmp(kbm_v81_gate_id(7), ""));
    CHECK(!strcmp(kbm_v81_gate_id(-1), ""));
    CHECK(!strcmp(kbm_v81_state_name(KBM_V81_OK), "ok"));
    CHECK(!strcmp(kbm_v81_state_name(KBM_V81_WARN), "warn"));
    CHECK(!strcmp(kbm_v81_state_name(KBM_V81_BLOCKED),
                  "blocked"));
    CHECK(!strcmp(kbm_v81_state_name(99), "waiting"));

    /* Deadlock regression: summaries called under the API
     * lock must not re-take g_lock (v69 did, freezing the
     * bridge when the test screen polled prompt state). */
    CHECK(bridge_fn_free_of_glock("api_v69_summary") == 1);
    CHECK(bridge_fn_free_of_glock("api_v81_summary") == 1);

    printf("test_v81: %d checks, %d failures\n",
           checks, failures);
    return failures ? 1 : 0;
}

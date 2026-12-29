/* SPDX-License-Identifier: GPL-3.0-or-later
 * v25: toggle/kill switch + extensible profiles + compat/experimental gate. */
#include "../src/kbm_v25.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); ++fails; } } while (0)

static KbmV25GateInput gate(int on) {
    KbmV25GateInput in = { on, 0, -1, -1, 0, 1, 0, -1, -1, -1 };
    return in;
}

int main(void) {
    size_t n = 0;
    const KbmV25Profile *rows = kbm_v25_profiles(&n);
    CHECK(n >= 3 && rows[0].support == KBM_V25_SUPPORT_KNOWN);
    CHECK(!strcmp(rows[0].title_id, "PPSA38500"));
    CHECK(!strcmp(rows[0].game_version, "01.002.001"));

    /* classification */
    KbmV25Classification known = kbm_v25_classify("PPSA38500", "01.002.001", 0x1423);
    CHECK(known.cls == KBM_V25_CLASS_KNOWN && known.profile);
    /* research5: only named combos; rest refused */
    CHECK(kbm_v25_classify("PPSA38500", "01.003.001", 0x1423).cls == KBM_V25_CLASS_COMPAT);
    CHECK(kbm_v25_classify("PPSA01547", "01.003.001", 0x1423).cls == KBM_V25_CLASS_COMPAT);
    CHECK(kbm_v25_classify("PPSA38500", "", 0x1423).cls == KBM_V25_CLASS_REFUSED);
    CHECK(kbm_v25_classify("PPSA38500", "01.004.001", 0x1423).cls == KBM_V25_CLASS_REFUSED);
    CHECK(kbm_v25_classify("PPSA38500", "01.002.001", 0x1500).cls == KBM_V25_CLASS_REFUSED);
    CHECK(kbm_v25_classify("PPSA38500", "01.002.001", 0).cls == KBM_V25_CLASS_REFUSED);
    CHECK(kbm_v25_classify("PPSA01547", "01.002.001", 0x1423).cls == KBM_V25_CLASS_REFUSED);
    CHECK(kbm_v25_classify("PPSA29660", "01.003.001", 0x1423).cls == KBM_V25_CLASS_UNKNOWN);
    CHECK(kbm_v25_classify("PPSA99999", "01.002.001", 0x1423).cls == KBM_V25_CLASS_UNKNOWN);
    CHECK(kbm_v25_classify("", "", 0).cls == KBM_V25_CLASS_UNKNOWN);
    CHECK(kbm_v25_classify(NULL, NULL, 0).cls == KBM_V25_CLASS_UNKNOWN);

    /* safe default: OFF wins over perfect evidence (kill switch) */
    KbmV25GateInput perfect = { 0, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    KbmV25Decision d = kbm_v25_decide(&known, &perfect);
    CHECK(d.state == KBM_V25_STATE_OFF && !d.write_allowed && d.collect_only);
    CHECK(kbm_v25_kill().state == KBM_V25_STATE_OFF);
    CHECK(kbm_v25_decide(&known, NULL).state == KBM_V25_STATE_OFF);

    /* ON + known, evidence missing in order: signal, signature, backup */
    KbmV25GateInput in = gate(1);
    d = kbm_v25_decide(&known, &in);
    CHECK(d.state == KBM_V25_STATE_COLLECT && !d.write_allowed && d.triangle_f);
    CHECK(!strcmp(d.reason, "no_prompt_signal"));
    in.prompt_signal_ok = 1;
    CHECK(!strcmp(kbm_v25_decide(&known, &in).reason, "signature_not_unique"));
    in.signature_unique = 1;
    CHECK(!strcmp(kbm_v25_decide(&known, &in).reason, "no_backup"));
    in.backup_verified = 1;
    in.kill_switch_ready = 0;
    CHECK(!strcmp(kbm_v25_decide(&known, &in).reason, "no_kill_switch"));
    in.kill_switch_ready = 1;
    CHECK(!strcmp(kbm_v25_decide(&known, &in).reason, "expected_bytes_not_proven"));
    in.expected_bytes_ok = 1;
    CHECK(!strcmp(kbm_v25_decide(&known, &in).reason, "stack_not_proven"));
    in.stack_ok = 1;
    CHECK(!strcmp(kbm_v25_decide(&known, &in).reason, "writable_not_proven"));
    in.writable_ok = 1;
    /* gate passed but no proven renderer: ARMED, never writes, honest */
    d = kbm_v25_decide(&known, &in);
    CHECK(d.state == KBM_V25_STATE_TRIANGLE_F_ARMED && !d.write_allowed);
    in.renderer_ready = 1;
    d = kbm_v25_decide(&known, &in);
    CHECK(d.state == KBM_V25_STATE_TRIANGLE_F_ACTIVE && d.write_allowed && !d.experimental);
    /* kill switch from ACTIVE: immediate rollback */
    in.toggle_on = 0;
    d = kbm_v25_decide(&known, &in);
    CHECK(d.state == KBM_V25_STATE_OFF && !d.write_allowed);

    /* compat: collect only without ack, even with perfect evidence */
    KbmV25Classification compat = kbm_v25_classify("PPSA01547", "01.003.001", 0x1423);
    KbmV25GateInput ex = { 1, 0, 1, 1, 1, 1, 1, 1, 1, 1 };
    d = kbm_v25_decide(&compat, &ex);
    CHECK(d.state == KBM_V25_STATE_COMPAT_COLLECT && !d.write_allowed && d.experimental);
    /* experimental strict gate: signature + backup + kill + signal */
    ex.experimental_ack = 1; ex.signature_unique = -1;
    d = kbm_v25_decide(&compat, &ex);
    CHECK(d.state == KBM_V25_STATE_EXPERIMENTAL_BLOCKED && !d.write_allowed);
    ex.signature_unique = 1; ex.backup_verified = 0;
    CHECK(!strcmp(kbm_v25_decide(&compat, &ex).reason, "experimental_no_backup"));
    ex.backup_verified = 1; ex.kill_switch_ready = 0;
    CHECK(!strcmp(kbm_v25_decide(&compat, &ex).reason, "experimental_no_kill_switch"));
    ex.kill_switch_ready = 1; ex.prompt_signal_ok = -1;
    CHECK(!strcmp(kbm_v25_decide(&compat, &ex).reason, "experimental_no_prompt_signal"));
    ex.prompt_signal_ok = 1; ex.renderer_ready = 0;
    d = kbm_v25_decide(&compat, &ex);
    CHECK(d.state == KBM_V25_STATE_TRIANGLE_F_ARMED && d.experimental && !d.write_allowed);
    ex.renderer_ready = 1;
    d = kbm_v25_decide(&compat, &ex);
    CHECK(d.state == KBM_V25_STATE_TRIANGLE_F_ACTIVE && d.write_allowed && d.experimental);

    /* unknown never writes, even experimental + perfect evidence */
    KbmV25Classification unk = kbm_v25_classify("PPSA99999", "01.002.001", 0x1423);
    KbmV25GateInput all = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
    d = kbm_v25_decide(&unk, &all);
    CHECK(!d.write_allowed && d.collect_only);
    CHECK(!strcmp(d.reason, "unknown_never_writes"));

    /* refused combo: no experimental path even with perfect evidence */
    KbmV25Classification ref = kbm_v25_classify("PPSA38500", "01.004.001", 0x1423);
    d = kbm_v25_decide(&ref, &all);
    CHECK(!d.write_allowed && !strcmp(d.reason, "profile_refused"));
    /* kill switch 3 levels drain->restore->verify with journal */
    KbmV25KillSwitch ks; kbm_v25_killswitch_init(&ks);
    CHECK(ks.level == KBM_V25_KILL_DRAIN && ks.journal[0] == -1);
    CHECK(kbm_v25_killswitch_step(&ks, 1) == KBM_V25_KILL_RESTORE);
    CHECK(kbm_v25_killswitch_step(&ks, 1) == KBM_V25_KILL_VERIFY);
    CHECK(kbm_v25_killswitch_step(&ks, 1) == KBM_V25_KILL_DONE);
    CHECK(ks.journal[0] == 1 && ks.journal[1] == 1 && ks.journal[2] == 1);
    kbm_v25_killswitch_init(&ks);
    kbm_v25_killswitch_step(&ks, 1);
    CHECK(kbm_v25_killswitch_step(&ks, 0) == KBM_V25_KILL_FAILED);
    CHECK(!strcmp(ks.reason, "restore_failed") && ks.journal[1] == 0);
    /* profile key fw x title x version x kstuff x elfldr */
    char key[160];
    CHECK(kbm_v25_profile_key(key, sizeof key, 0x1423, "PPSA38500",
                              "01.002.001", "", "") > 0);
    CHECK(strstr(key, "fw=14.23|title=PPSA38500|version=01.002.001|kstuff=?|elfldr=?"));
    if (fails) { printf("v25: %d FAILURES\n", fails); return 1; }
    printf("v25: PASS (toggle OFF default/kill, known/compat/unknown profiles, experimental strict gate, triangle->F armed/active)\n");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host test server: the real kbm_http + kbm_api + config code with a fake
 * bridge (simulated running game, capture answered by a fake key press).
 * Usage: ./host_server PORT [CONFIG_OUT_PATH|-] [TITLE_ID]
 */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "../src/kbm_http.h"
#include "../src/kbm_netin.h"
#include "../src/kbm_keys.h"
#include "../src/kbm_profiles_io.h"
#include "../src/kbm_gta6.h"

static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static KbmConfig cfg;
static KbmRuntime rt;
static volatile int stop_flag = 0;
static const char *cfg_path = NULL;
static int changes = 0;

static void lk(void *u) { (void)u; pthread_mutex_lock(&mu); }
static void ul(void *u) { (void)u; pthread_mutex_unlock(&mu); }
static void save(void) {
    static char buf[131072];
    int n = kbm_config_write(&cfg, buf, sizeof(buf));
    if (cfg_path && n > 0) { FILE *f = fopen(cfg_path, "w"); if (f) { fwrite(buf, 1, (size_t)n, f); fclose(f); } }
}
static void changed(void *u) {
    (void)u; ++changes;
    char tid[12]; snprintf(tid, sizeof(tid), "%s", rt.title);
    kbm_runtime_set_title(&rt, &cfg, tid);
    rt.hz = kbm_config_effective_hz(&cfg);
    save();
}
static void *fake_press(void *arg) {
    (void)arg;
    usleep(400000);
    pthread_mutex_lock(&mu);
    if (rt.capture_active) {
        uint8_t code = (uint8_t)kbm_key_from_name("H");
        char moved[64];
        kbm_config_bind(&cfg, rt.cap_profile, rt.cap_action, rt.cap_slot, code, moved, sizeof(moved));
        snprintf(rt.cap_result, sizeof(rt.cap_result), "H");
        rt.capture_active = 0;
        changed(NULL);
    }
    pthread_mutex_unlock(&mu);
    return NULL;
}
static void cap_start(void *u) { (void)u; pthread_t t; pthread_create(&t, NULL, fake_press, NULL); pthread_detach(t); }
static void cap_cancel(void *u) { (void)u; }
static void do_stop(void *u) { (void)u; stop_flag = 1; }
static int fake_autostart(void *u, int on, char *msg, size_t n) {
    (void)u;
    if (!rt.autostart_avail) { snprintf(msg, n, "Primero copia ps5-control-hub.elf a /data/etaHEN/payloads/ por FTP"); return -1; }
    pthread_mutex_lock(&mu); rt.autostart_on = on; pthread_mutex_unlock(&mu);
    return 0;
}

static void fake_pointer(void *u, int on) { (void)u; rt.pointer_mode = on; }
static void fake_layer(void *u, int l) {
    (void)u; rt.layer = l;
    snprintf(rt.layer_name, sizeof(rt.layer_name), "%s", kbm_layer_name(l));
    rt.manual_layer = l != 0;
    rt.gta6_vehicle = l != 0 ? 1 : 0;
}
static void fake_stick(void *u, int on) { (void)u; rt.stick_mode = on; }
static void fake_pause(void *u, int on) { (void)u; rt.paused = on; }
static int retakes = 0;
static void fake_retake(void *u) { (void)u; ++retakes; }
static int scan_on = 0;
static int fake_gearscan(void *u, int a, char *m, size_t n) {
    (void)u;
    if (a == 1) { FILE *f = fopen("gearscan_host.bin", "wb"); if (f) { fwrite("GSC1test", 1, 8, f); fclose(f); } }
    if (a >= 0) scan_on = a;
    snprintf(m, n, "%s|%d|1|detect|1|0a2df1d8", scan_on ? "on" : "off", scan_on ? 7 : 0);
    return scan_on;
}
static int activations = 0;
static void fake_activate(void *u) {
    (void)u; pthread_mutex_lock(&mu); ++activations;
    snprintf(rt.status, sizeof(rt.status), "active"); rt.vda = 1;
    pthread_mutex_unlock(&mu);
}
static int fake_diag(void *u, char *buf, size_t n) { (void)u; return snprintf(buf, n, "--- system ---\nfirmware: host test\n"); }
static KbmTestState fake_test;
static uint64_t fake_now_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
static void fake_sync_locked(void) {
    fake_test.now_ns = fake_now_ns();
    fake_test.hub_ok = 1; fake_test.receiver = rt.receiver;
    fake_test.virtual_ok = rt.vda && rt.receiver && !rt.paused;
    fake_test.paused = rt.paused;
    fake_test.physical_known = 1; fake_test.physical_seen = 1;
    fake_test.launch_auto_enabled = 1;
    /* v22 deterministic HID/cave diagnostics for /api/test_state tests */
    fake_test.hid.present = 1;
    fake_test.hid.vid = 0x046d; fake_test.hid.pid = 0xc534;
    fake_test.hid.protocol = 1;
    snprintf(fake_test.hid.protocol_name, sizeof(fake_test.hid.protocol_name), "report");
    fake_test.hid.bits_x = fake_test.hid.bits_y = fake_test.hid.xy_bits = 16;
    fake_test.hid.b_interval = fake_test.hid.b_interval_ms = 1;
    fake_test.hid.max_packet = 8; fake_test.hid.req_len = 8;
    fake_test.hid.max_abs_dx = 500; fake_test.hid.max_abs_dy = 320;
    fake_test.hid.clip_127_hits = 0;
    fake_test.hid.polling_hz = 1000;
    fake_test.hid.gap_us_p50 = 1000; fake_test.hid.gap_us_p95 = 1100;
    fake_test.hid.gap_us_p99 = 1500;
    fake_test.hid.gap_us_max = 2000; fake_test.hid.max_batch = 2;
    fake_test.hid.reports = 12345;
    fake_test.hid.fallback_reason[0] = 0;
    fake_test.hid.resync_attempts = 3;
    fake_test.hid.resync_ok = 2;
    fake_test.hid.resync_fail = 1;
    snprintf(fake_test.hid.resync_last_reason,
             sizeof(fake_test.hid.resync_last_reason), "kb_released");
    fake_test.hid.resync_kb_age_ms = 2500;
    fake_test.hid.resync_mouse_age_ms = 300;
    fake_test.hid.v46.escalations = 2;
    snprintf(fake_test.hid.v46.last_reason,
             sizeof(fake_test.hid.v46.last_reason), "stall_ep81");
    fake_test.hid.v46.consec_stall = 5;
    fake_test.hid.v46.consec_other = 1;
    fake_test.hid.v46.consec_start = 0;
    fake_test.hid.v46.cache_paths = 42;
    fake_test.hid.v46.cache_skipped = 1234;
    fake_test.hid.v46.cache_reprobes = 7;
    fake_test.hid.v46.debounce_hits = 3;
    fake_test.hid.v47.measured_hz = 1000;
    fake_test.hid.v47.window_hz = 980;
    fake_test.hid.v47.gap_hz = 1000;
    fake_test.hid.v47.class_hz = 1000;
    fake_test.hid.v47.peak_class_hz = 1000;
    fake_test.hid.v47.nominal_hz = 0;
    snprintf(fake_test.hid.v47.verdict,
             sizeof(fake_test.hid.v47.verdict), "measured_ok");
    fake_test.hid.v47.poll_timeout_ms = 1;
    fake_test.hid.v47.hs_proven = 0;
    fake_test.hid.v47.sleep_mode = 0;
    fake_test.hid.v47.max_batch = 2;
    fake_test.hid.v47.poll_late = 0;
    fake_test.hid.v47.reports_window = 245;
    fake_test.hid.v47.gap_p50_us = 1000;
    fake_test.hid.v47.gap_p95_us = 1100;
    fake_test.hid.v47.gap_p99_us = 1500;
    fake_test.hid.v47.gap_max_us = 2000;
    fake_test.hid.v47.evidence_age_ms = 120;
    fake_test.hid.v47.drain_transitions = 3;
    fake_test.hid.v47.backlog_drains = 0;
    snprintf(fake_test.hid.v48.verdict,
             sizeof(fake_test.hid.v48.verdict), "scan_cost_ok");
    fake_test.hid.v48.passes = 12;
    fake_test.hid.v48.slices = 8;
    fake_test.hid.v48.slice = 3;
    fake_test.hid.v48.primary_paths = 90;
    fake_test.hid.v48.extended_paths = 158;
    fake_test.hid.v48.extended_per_pass = 20;
    fake_test.hid.v48.last_paths = 110;
    fake_test.hid.v48.last_probes = 25;
    fake_test.hid.v48.last_skips = 85;
    fake_test.hid.v48.last_finds = 2;
    fake_test.hid.v48.last_extended_finds = 1;
    fake_test.hid.v48.last_duration_ms = 42;
    fake_test.hid.v48.max_duration_ms = 97;
    fake_test.hid.v48.total_probes = 300;
    fake_test.hid.v48.total_skips = 1020;
    fake_test.hid.v48.total_finds = 4;
    fake_test.hid.v48.total_extended_finds = 1;
    fake_test.hid.v48.backoffs = 0;
    fake_test.hid.v48.speedups = 1;
    snprintf(fake_test.hid.v49.reason,
             sizeof(fake_test.hid.v49.reason), "absolute_active");
    fake_test.hid.v49.reports = 900;
    fake_test.hid.v49.emitted = 880;
    fake_test.hid.v49.rebases = 20;
    fake_test.hid.v49.jumps = 3;
    fake_test.hid.v49.stale = 2;
    fake_test.hid.v49.tip_releases = 15;
    fake_test.hid.v49.clamped = 1;
    fake_test.hid.v49.relative_seen = 0;
    fake_test.hid.v49.last_dx = 64;
    fake_test.hid.v49.last_dy = -32;
    fake_test.hid.v49.range_x = 32767;
    fake_test.hid.v49.range_y = 32767;
    fake_test.hid.v49.active = 1;
    snprintf(fake_test.hid.v50.verdict, sizeof(fake_test.hid.v50.verdict),
             "large_accepted_v50");
    fake_test.hid.v50.parsed = 3; fake_test.hid.v50.large_ok = 1;
    fake_test.hid.v50.max_desc_len = 5000; fake_test.hid.v50.max_fields = 520;
    fake_test.hid.v50.max_report = 65; fake_test.hid.v50.last_desc_len = 5000;
    fake_test.hid.v50.last_fields = 520; fake_test.hid.v50.last_report = 65;
    fake_test.hid.v50.cap_desc = 8192; fake_test.hid.v50.cap_fields = 768;
    fake_test.hid.v50.cap_report = 128; fake_test.hid.v50.large_active = 1;
    fake_test.cave.frame_hits = 424242;
    fake_test.cave.frame_hits_rate_hz_x10 = 600;
    fake_test.cave.camtime_ms = 987654;
    fake_test.cave.camtime_valid = 1;
    fake_test.cave.cave_last_time_ms = 987600;
    fake_test.cave.hook_live = 1;
    kbm_test_evaluate(&fake_test);
}
static int fake_launch_locked(int explicit_retry, char *msg, size_t n) {
    fake_sync_locked();
    uint32_t generation = 0; int param = 0;
    KbmLaunchAction action = kbm_test_launch_begin(&fake_test, fake_now_ns(), explicit_retry, &generation, &param);
    if (action == KBM_LAUNCH_ACTION_CALL) {
        const char *mode = getenv("KBM_FAKE_LAUNCH");
        if (mode && !strcmp(mode, "error")) {
            kbm_test_launch_result(&fake_test, generation, (int32_t)0x816b000fu, 1, fake_now_ns());
            kbm_test_launch_observe(&fake_test, "", 0, fake_now_ns() + 7000000000ull, &generation, &param);
            fake_test.now_ns = fake_now_ns();
        } else if (mode && !strcmp(mode, "timeout")) {
            kbm_test_launch_result(&fake_test, generation, 0, 1, fake_now_ns());
            kbm_test_launch_observe(&fake_test, "", 0, fake_now_ns() + 46000000000ull, &generation, &param);
            fake_test.now_ns = fake_now_ns();
        } else {
            kbm_test_launch_result(&fake_test, generation, 0x4016, 1, fake_now_ns());
            snprintf(fake_test.current_title, sizeof(fake_test.current_title), "%s", fake_test.selected_title);
            snprintf(rt.title, sizeof(rt.title), "%s", fake_test.selected_title);
            kbm_test_launch_observe(&fake_test, fake_test.current_title, 0x4016, fake_now_ns(), &generation, &param);
        }
    }
    fake_sync_locked();
    snprintf(msg, n, "%s", fake_test.launch_message[0] ? fake_test.launch_message : fake_test.message);
    return action == KBM_LAUNCH_ACTION_CALL || action == KBM_LAUNCH_ACTION_ALREADY ||
           action == KBM_LAUNCH_ACTION_CONFIRMED ? 0 : -1;
}
static int fake_mouse_calibrate(void *u, const char *action, char *msg, size_t n) {
    (void)u; snprintf(msg, n, "mouse calibration %s", action); return 0;
}
static int fake_test_state(void *u, KbmTestState *state) {
    (void)u; pthread_mutex_lock(&mu); fake_sync_locked(); *state = fake_test;
    pthread_mutex_unlock(&mu); return 0;
}
static int fake_exf_command(void *u, const char *a, const char *sc,
                            unsigned boot, char *m, size_t n) {
    (void)u; return gta6_exf_command(a, sc, boot, m, n);
}
static int fake_exf_json(void *u, int full, char *b, size_t n) {
    (void)u; return gta6_exf_json(full, b, n);
}
static void fake_exf_summary(void *u, KbmV28Summary *out) {
    (void)u; gta6_exf_summary(out);
}
static void fake_v46_summary(void *u, KbmV46Diag *out) {
    (void)u;
    memset(out, 0, sizeof(*out));
    out->escalations = 2;
    snprintf(out->last_reason, sizeof(out->last_reason), "stall_ep81");
    out->consec_stall = 5; out->consec_other = 1; out->consec_start = 0;
    out->cache_paths = 42; out->cache_skipped = 1234;
    out->cache_reprobes = 7; out->debounce_hits = 3;
}
static void fake_v47_summary(void *u, KbmV47Diag *out) {
    (void)u;
    memset(out, 0, sizeof(*out));
    out->measured_hz = 1000; out->window_hz = 980; out->gap_hz = 1000;
    out->class_hz = 1000; out->peak_class_hz = 1000; out->nominal_hz = 0;
    snprintf(out->verdict, sizeof(out->verdict), "measured_ok");
    out->poll_timeout_ms = 1; out->hs_proven = 0; out->sleep_mode = 0;
    out->max_batch = 2; out->poll_late = 0; out->reports_window = 245;
    out->gap_p50_us = 1000; out->gap_p95_us = 1100;
    out->gap_p99_us = 1500; out->gap_max_us = 2000;
    out->evidence_age_ms = 120; out->drain_transitions = 3;
    out->backlog_drains = 0;
}
static void fake_v48_summary(void *u, KbmV48Diag *out) {
    (void)u;
    memset(out, 0, sizeof(*out));
    snprintf(out->verdict, sizeof(out->verdict), "scan_cost_ok");
    out->passes = 12; out->slices = 8; out->slice = 3;
    out->primary_paths = 90; out->extended_paths = 158;
    out->extended_per_pass = 20;
    out->last_paths = 110; out->last_probes = 25; out->last_skips = 85;
    out->last_finds = 2; out->last_extended_finds = 1;
    out->last_duration_ms = 42; out->max_duration_ms = 97;
    out->total_probes = 300; out->total_skips = 1020;
    out->total_finds = 4; out->total_extended_finds = 1;
    out->backoffs = 0; out->speedups = 1;
}
static void fake_v49_summary(void *u, KbmV49Diag *out) {
    (void)u;
    memset(out, 0, sizeof(*out));
    snprintf(out->reason, sizeof(out->reason), "absolute_active");
    out->reports = 900; out->emitted = 880; out->rebases = 20;
    out->jumps = 3; out->stale = 2; out->tip_releases = 15;
    out->clamped = 1; out->relative_seen = 0;
    out->last_dx = 64; out->last_dy = -32;
    out->range_x = 32767; out->range_y = 32767; out->active = 1;
}
static void fake_v50_summary(void *u, KbmV50Diag *out) {
    (void)u; *out = fake_test.hid.v50;
}
static int fake_test_command(void *u, const char *action, const KbmQuery *q, char *msg, size_t n) {
    (void)u; pthread_mutex_lock(&mu);
    int rc = -1;
    if (!strcmp(action, "recover")) { ++retakes; snprintf(msg, n, "Recuperando USB (host)."); rc = 0; }
    else if (!strcmp(action, "activate")) { rt.vda = 1; snprintf(rt.status, sizeof(rt.status), "active"); snprintf(msg, n, "Virtual ativo (host)."); rc = 0; }
    else if (!strcmp(action, "reset")) {
        fake_sync_locked();
        if (kbm_test_launch_in_progress(&fake_test)) snprintf(msg, n, "Aguarde a abertura terminar (host).");
        else { kbm_test_reset(&fake_test); fake_test.current_title[0] = 0; fake_sync_locked(); snprintf(msg, n, "Teste reiniciado (host)."); rc = 0; }
    }
    else if (!strcmp(action, "select_title")) {
        const char *title = kbm_query_get(q, "title");
        fake_sync_locked();
        if (kbm_test_select_title(&fake_test, title, fake_now_ns()) == 0) { snprintf(msg, n, "Title ID selecionado: %s", title); rc = 0; }
        else snprintf(msg, n, "Title ID inválido.");
    } else if (!strcmp(action, "confirm_physical_off")) {
        fake_sync_locked();
        if (kbm_test_confirm_physical_off(&fake_test, fake_now_ns()) >= 0) rc = fake_launch_locked(0, msg, n) == 0 ? 0 : 0;
        else snprintf(msg, n, "Ainda não prove teclado, mouse e virtual, ou o físico ainda está ligado.");
    } else if (!strcmp(action, "launch")) {
        rc = fake_launch_locked(1, msg, n);
    } else if (!strcmp(action, "framegen_on") || !strcmp(action, "framegen_off")) {
        snprintf(msg, n, "Frame generation desligado (host)."); rc = strcmp(action, "framegen_off") == 0 ? 0 : -1;
    } else snprintf(msg, n, "Ação desconhecida.");
    pthread_mutex_unlock(&mu); return rc;
}

/* issue #8: the real network keyboard/mouse server; reports only counted here */
static int net_on(void *u) { (void)u; pthread_mutex_lock(&mu); int on = cfg.lan_input; pthread_mutex_unlock(&mu); return on; }
static void net_rep(void *u, int kind, const uint8_t *r, size_t n) {
    (void)u; (void)n;
    pthread_mutex_lock(&mu); ++rt.lan_reports; pthread_mutex_unlock(&mu);
    printf("LAN %s %02x %02x %02x %02x %02x %02x %02x %02x\n", kind == KBM_NET_KEYS ? "keys" : "mouse", r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]);
    fflush(stdout);
}
static void net_conn(void *u, int on, const char *peer) {
    (void)u; pthread_mutex_lock(&mu); snprintf(rt.lan_peer, sizeof(rt.lan_peer), "%s", on ? peer : ""); pthread_mutex_unlock(&mu);
}

int main(int argc, char **argv) {
    signal(SIGPIPE, SIG_IGN);
    int port = argc > 1 ? atoi(argv[1]) : 18099;
    cfg_path = (argc > 2 && strcmp(argv[2], "-")) ? argv[2] : NULL;
    kbm_config_defaults(&cfg);
    const char *pdir = getenv("KBM_PROFILES_DIR");   /* custom profile files (tests use a temp dir) */
    if (pdir) printf("custom profiles loaded: %d\n", kbm_profiles_load_dir(&cfg, pdir, NULL, NULL));
    memset(&rt, 0, sizeof(rt));
    rt.version = getenv("KBM_FAKE_VERSION") ? getenv("KBM_FAKE_VERSION") : "0.9-host";   /* README screenshots */
    {   /* simulated PS5 system language: KBM_SYS_LANG=en|es (default es) */
        const char *sl = getenv("KBM_SYS_LANG");
        rt.sys_lang = (sl && !strcmp(sl, "en")) ? KBM_LANG_EN : (sl && !strcmp(sl, "none")) ? KBM_LANG_AUTO : KBM_LANG_ES;
    }
    snprintf(rt.status, sizeof(rt.status), "active");
    rt.vda = 1; rt.receiver = 1;
    snprintf(rt.title, sizeof(rt.title), "%s", argc > 3 ? argv[3] : "PPSA04289");   /* RE2 (2019), EU */
    snprintf(rt.ip, sizeof(rt.ip), "127.0.0.1");
    if (getenv("KBM_FAKE_PAD")) snprintf(rt.pad, sizeof(rt.pad), "Xbox One/Series");
    rt.kb_reports_5s = 12; rt.mouse_reports_5s = 480; rt.e2i_p50_us = 2100; rt.e2i_p95_us = 3900;
    changed(NULL); changes = 0;
    rt.autostart_avail = 1; rt.etahen = 1;
    snprintf(rt.gta6, sizeof(rt.gta6), "off"); rt.gta6_vehicle = -1;
    snprintf(rt.layer_name, sizeof(rt.layer_name), "foot");
    rt.firmware_major = 14; rt.firmware_minor = 23;
    if (getenv("KBM_FAKE_GTA_VERSION"))
        snprintf(rt.gta_version, sizeof(rt.gta_version), "%s", getenv("KBM_FAKE_GTA_VERSION"));
    if (getenv("KBM_FAKE_WHEEL")) {  /* G29 in PS mode, turned 90 degrees right, half gas, 2nd gear */
        snprintf(rt.pad, sizeof(rt.pad), "Logitech G29 (PS mode)");
        rt.wheel = 1; rt.wheel_ffb = 1; rt.wheel_max = 900; rt.wheel_lock = 720;
        if (!strcmp(getenv("KBM_FAKE_WHEEL"), "hori")) {   /* no motor, 270 degrees */
            snprintf(rt.pad, sizeof(rt.pad), "Hori Racing Wheel Apex"); rt.wheel_ffb = 0; rt.wheel_max = 270; rt.wheel_lock = 270;
        } rt.wheel_hw = 720; rt.wheel_angle = 90; rt.wheel_gas = 50; rt.wheel_gear = 2;
    }
    if (getenv("KBM_FAKE_GTA6")) {   /* GTA VI in a car with 1:1 aim (run with title PPSA38500) */
        snprintf(rt.gta6, sizeof(rt.gta6), "active"); rt.gta6_vehicle = 1; rt.gta6_class = 0x0a2df1d8; rt.layer = 1;
        snprintf(rt.layer_name, sizeof(rt.layer_name), "car"); rt.raw_active = 1;
    }
    if (getenv("KBM_FAKE_STANDBY")) {   /* started by the GTAVI 60 FPS Patch bundle: F12 toggle, no virtual pad yet */
        snprintf(rt.status, sizeof(rt.status), "standby"); rt.vda = 0; rt.f12_toggle = 1;
        snprintf(rt.launched_by, sizeof(rt.launched_by), "GTAVI 60 FPS Patch");
    }
    kbm_test_init(&fake_test);
    fake_test.hub_ok = 1; fake_test.receiver = rt.receiver; fake_test.virtual_ok = rt.vda && rt.receiver;
    fake_test.launch_auto_enabled = 1; fake_test.physical_known = 1; fake_test.physical_seen = 1;
    fake_test.devices[0].active = 1; snprintf(fake_test.devices[0].path, sizeof(fake_test.devices[0].path), "/dev/ugen0.2");
    fake_test.devices[0].vid = 0x1234; fake_test.devices[0].pid = 0x0001;
    fake_test.devices[0].keyboard_iface = 0; fake_test.devices[0].keyboard_ep = 0x81;
    fake_test.devices[0].mouse_iface = -1; fake_test.devices[0].mouse_ep = -1;
    fake_test.devices[1].active = 1; snprintf(fake_test.devices[1].path, sizeof(fake_test.devices[1].path), "/dev/ugen0.3");
    fake_test.devices[1].vid = 0x1234; fake_test.devices[1].pid = 0x0002;
    fake_test.devices[1].keyboard_iface = -1; fake_test.devices[1].keyboard_ep = -1;
    fake_test.devices[1].mouse_iface = 0; fake_test.devices[1].mouse_ep = 0x81;
    if (getenv("KBM_FAKE_TEST_OK")) {
        const uint8_t keys[] = {0x1a,0x04,0x16,0x07,0x28,0x29};
        uint64_t base = fake_now_ns();
        for (size_t i = 0; i < sizeof(keys); ++i) { uint8_t r[8] = {0,0,keys[i],0,0,0,0,0}; kbm_test_keyboard_report(&fake_test, r, sizeof(r), base + i); }
        uint8_t release[8] = {0,0,0,0,0,0,0,0};
        kbm_test_keyboard_report(&fake_test, release, sizeof(release), base + 10);
        uint8_t move[4] = {0,10,10,1}, lmb[4] = {1,0,0,0}, rmb[4] = {2,0,0,0};
        kbm_test_mouse_report(&fake_test, move, sizeof(move), base + 11);
        kbm_test_mouse_report(&fake_test, lmb, sizeof(lmb), base + 12);
        kbm_test_mouse_report(&fake_test, rmb, sizeof(rmb), base + 13);
    }
    KbmApi api = { &cfg, &rt, NULL, lk, ul, changed, cap_start, cap_cancel, do_stop, fake_autostart, fake_pointer, fake_layer, pdir, fake_retake, fake_diag, fake_stick, fake_pause, fake_activate, fake_gearscan, "gearscan_host.bin", fake_mouse_calibrate, fake_test_state, fake_test_command, getenv("KBM_TEST_TOKEN") ? getenv("KBM_TEST_TOKEN") : "host-test-token", fake_exf_command, fake_exf_json, fake_exf_summary, fake_v46_summary, fake_v47_summary, fake_v48_summary, fake_v49_summary, fake_v50_summary, NULL /* v53: no collector on host */, NULL /* v54: no AOB collector on host */, NULL /* v55: no context collector on host */, NULL /* v56: no cave/state collector on host */, NULL /* v57: no installer journal on host */, NULL /* v58: no rehearsal on host */, NULL /* v60: no profile-key probe on host */, NULL /* v64: no baseline store on host */, NULL /* v64 save */, NULL /* v65: no quarantine on host */, NULL /* v66: no injector on host */, NULL /* v67: no raw flush on host */, NULL /* v68: no injector on host */, NULL /* v69: no mouse session on host */, NULL /* v69 command */, NULL /* v70: no mouse session on host */, NULL /* v70 command */, NULL /* v71: no injector on host */, NULL /* v71 command */, NULL /* v72: no injector on host */, NULL /* v73: no injector on host */, NULL /* v74: no mouse session on host */, NULL /* v74 command */, NULL /* v75: no mouse session on host */, NULL /* v75 command */, NULL /* v76: no mouse session on host */, NULL /* v76 command */, NULL /* v77: no mouse session on host */, NULL /* v77 command */, NULL /* v78: no mouse session on host */, NULL /* v78 command */, NULL /* v79: no keyboard session on host */, NULL /* v79 command */, NULL /* v81: no bridge gates on host */, NULL /* v86: no bridge on host */, NULL /* v86 command */, NULL /* v87: no bridge on host */, NULL /* v87 command */, NULL /* v88: no bridge on host */, NULL /* v88 command */, NULL /* v89: no bridge on host */, NULL /* v89 command */, NULL /* v90: no bridge on host */, NULL /* v90 command */, NULL /* v91: no bridge on host */, NULL /* v91 command */, NULL /* v92: no bridge on host */, NULL /* v92 command */, NULL /* v93: no bridge on host */, NULL /* v93 command */, NULL /* v94: no bridge on host */, NULL /* v94 command */ };
    if (kbm_http_start(port, &api) != 0) { perror("kbm_http_start"); return 1; }
    {
        KbmNetInCb cb = { NULL, net_on, net_rep, net_conn };
        const char *np = getenv("KBM_NETIN_PORT");
        if (kbm_netin_start(np ? atoi(np) : port + 1000, &cb) != 0) perror("kbm_netin_start (LAN test only)");
    }
    printf("host_server listening on %d\n", port); fflush(stdout);
    while (!stop_flag) usleep(100000);
    printf("stop requested via API (changes=%d retakes=%d activations=%d)\n", changes, retakes, activations);
    kbm_http_stop();
    usleep(700000);
    return 0;
}

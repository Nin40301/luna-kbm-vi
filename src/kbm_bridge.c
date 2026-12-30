/* SPDX-License-Identifier: GPL-3.0-or-later
 * PS5 Control Hub (PS5 KBM Bridge up to v0.20) — USB keyboards and mice, Xbox controllers and
 * racing wheels -> configurable mapping -> Ghostcontrol virtual DualSense.
 *
 * EXPERIMENTAL. Built as part of Ghostcontrol, not standalone.
 *
 *  - USB: kbm_usbfs (drains the single USB_FS completion queue; v0.6 fix)
 *  - Auto activation: no F8 needed once keyboard AND mouse produced input
 *  - Settings: http://<PS5>:8099, /data/ps5-control-hub/config.ini (copied once from /data/ps5-kbm)
 *  - Running game: sceSystemServiceGetAppIdOfRunningBigApp + GetAppTitleId
 *  - Native titles: receiver handed back with USB_DEVICEENUMERATE, retaken later
 *
 * Build flags:  -DKBM_DIAG_ONLY=1  read + measure only, never creates a pad.
 */
#include "kbm_bridge.h"
#include "kbm_api.h"
#include "kbm_profiles_io.h"
#include "kbm_config.h"
#include "kbm_engine.h"
#include "kbm_http.h"
#include "kbm_keys.h"
#include "kbm_usbfs.h"
#include "hid_boot.h"
#include "kbm_pad.h"
#include "kbm_gta6.h"
#include "kbm_wheel.h"
#include "kbm_migrate.h"
#include "kbm_hidfix.h"
#include "kbm_dsoff.h"
#include "kbm_netin.h"
#include "kbm_test.h"
#include "kbm_hidcompat.h"
#include "kbm_luna.h"
#include "kbm_prompt_icons.h"
#include "kbm_v24.h"
#include "kbm_v25.h"
#include "kbm_v26.h"
#include "kbm_v27.h"
#include "kbm_v30.h"
#include "kbm_v33.h"
#include "kbm_v41.h"
#include "kbm_v42.h"
#include "kbm_v43.h"
#include "kbm_v44.h"
#include "kbm_v45.h"
#include "kbm_v46.h"
#include "kbm_v47.h"
#include "kbm_v48.h"
#include "kbm_v49.h"
#include "kbm_v50.h"
#include "kbm_v53.h"
#include "kbm_v60.h"
#include "kbm_v64.h"
#include "kbm_v66.h"
#include "kbm_v67.h"
#include "kbm_v68.h"
#include "kbm_v69.h"
#include "kbm_v70.h"
#include "kbm_v71.h"
#include "kbm_v72.h"
#include "kbm_v73.h"
#include "kbm_v86.h"
#include "kbm_v87.h"
#include "kbm_v88.h"
#include "kbm_v89.h"
#include "kbm_v90.h"
#include "kbm_v91.h"
#include "kbm_v92.h"
#include "kbm_v93.h"
#include "kbm_v94.h"
#include "kbm_v74.h"
#include "kbm_v75.h"
#include "kbm_v76.h"
#include "kbm_v77.h"
#include "kbm_v78.h"
#include "kbm_v79.h"
#include "kbm_v81.h"
#include "controller_xbox.h"   /* Ghostcontrol: GIP handshake + Xbox One input parsing */
#ifndef KBM_LAYER_MOTO
#define KBM_LAYER_MOTO 5      /* v22 (engine header is the source of truth) */
#endif
#ifndef KBM_LAYER_PASSENGER
#define KBM_LAYER_PASSENGER 6 /* v22 */
#endif

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/user.h> /* kinfo_proc: v60 stack presence probe */
#include <time.h>
#include <unistd.h>
#include <dev/usb/usb.h>
#include <dev/usb/usb_endian.h>
#include <dev/usb/usb_ioctl.h>
#include <ps5/kernel.h>

#ifndef KBM_DIAG_ONLY
#define KBM_DIAG_ONLY 0
#endif
#define KBM_VERSION "0.112.0"
static KbmV33 g_v33;            /* v33 context/layer arbiter */
static int g_v33_init_done = 0;
static unsigned g_v33_seen_seq = 0;
static int g_v33_was_live = 0;
#ifndef KBM_ENABLE_LAUNCH_APP
#define KBM_ENABLE_LAUNCH_APP 1
#endif

extern void ghostpad_status_log(const char *fmt, ...);
#define KLOG(...) ghostpad_status_log("[KBM] " __VA_ARGS__)

/* libSceSystemService (signatures as used by ps5-payload-dev/websrv). */
extern int sceSystemServiceGetAppIdOfRunningBigApp(void);
extern int sceSystemServiceGetAppTitleId(int app_id, char *title_id);
extern int sceSystemServiceKillApp(int app_id, int how, int reason, int core_dump);
/* as in ps5-payload-sdk samples/browser (UserService is initialised by gc_main) */
extern int sceSystemServiceLaunchWebBrowser(const char *uri, void *reserved);
/* PS4/PS5 system parameter 1 = system language. Present in the SDK stubs;
 * the result is logged at startup (not assumed to work on every firmware). */
extern int sceSystemServiceParamGetInt(int param_id, int *value);
/* LUNA v7 automatic launch.  Still unproven on Miguel's firmware 14.23, so
 * the symbol is weak, every attempt is bounded/logged, success is only
 * declared after the running title matches, and failure falls back to manual
 * opening without dropping keyboard/mouse.  Signature form follows
 * SharpProspero/AnyPS5: title ID, NULL-terminated argv, launch parameters.
 * Primary param=NULL (documented defaults); one bounded alternative is a
 * zeroed 0x20-byte context with structsize=32, as reported by PS5 launchers.
 * No undocumented context field offset is invented. */
extern int sceSystemServiceLaunchApp(const char *title_id, const char *const *argv, void *param)
    __attribute__((weak));
#define KBM_SYS_PARAM_LANG 1

/* Which app has focus. Verified with the diagnostics ELF on FW 11.60: the
 * output buffer is the 1st argument and its first int32 is the focused app id
 * (the game's id while playing, the system UI's id on the PS5 menu). The 2nd
 * argument gets a spare zeroed buffer in case another firmware uses it. */
extern int sceSystemServiceGetAppFocusedAppStatus(void *a, void *b);
static int focused_app_id(int *out) {
    static unsigned char b1[1024] __attribute__((aligned(16))), b2[1024] __attribute__((aligned(16)));
    memset(b1, 0, sizeof(b1)); memset(b2, 0, sizeof(b2));
    int rc = sceSystemServiceGetAppFocusedAppStatus(b1, b2);
    int32_t id; memcpy(&id, b1, sizeof(id));
    *out = id;
    return rc;
}

#if KBM_DIAG_ONLY
/* Diagnostics only: which app has focus (game vs. PS5 menu)? The signatures
 * are not documented, so both get two zeroed 1 KiB buffers (works whether the
 * output pointer is the 1st or 2nd argument) and the raw bytes are logged.
 * Not linked into the bridge ELF. */
extern int sceLncUtilGetAppFocusedAppStatus(void *a, void *b);
static void focus_probe(int big_app) {
    static unsigned char last[2][96];
    static int last_rc[2] = {0x7fffffff, 0x7fffffff};
    static unsigned char b1[1024] __attribute__((aligned(16))), b2[1024] __attribute__((aligned(16)));
    for (int k = 0; k < 2; ++k) {
        memset(b1, 0, sizeof(b1)); memset(b2, 0, sizeof(b2));
        int rc = k == 0 ? sceSystemServiceGetAppFocusedAppStatus(b1, b2) : sceLncUtilGetAppFocusedAppStatus(b1, b2);
        unsigned char cur[96];
        memcpy(cur, b1, 48); memcpy(cur + 48, b2, 48);
        if (rc == last_rc[k] && !memcmp(cur, last[k], sizeof(cur))) continue;
        last_rc[k] = rc; memcpy(last[k], cur, sizeof(cur));
        char hex[2][100];
        for (int h = 0; h < 2; ++h) {
            for (int i = 0; i < 48; ++i) snprintf(hex[h] + i * 2, 3, "%02x", cur[h * 48 + i]);
        }
        KLOG("FOCUS %s rc=0x%x big_app=0x%x a=%s b=%s\n", k == 0 ? "SystemService" : "LncUtil", (unsigned)rc, (unsigned)big_app, hex[0], hex[1]);
    }
}
#endif
#define KBM_SETTINGS_URL "http://127.0.0.1:8099/"
#define KBM_TEST_URL "http://127.0.0.1:8099/test"

/* Home-screen launcher app (launcher/, ShadowMountPlus title). The bridge closes
 * it as soon as it has done its job (it only hands this ELF to elfldr). */
#define KBM_LAUNCHER_TID "PPSA51258"

/* Primary scan box (v47 range). v48 adds an extended box
 * (bus 3 / dev 32-63) scanned in slices: see kbm_v48.h. */
#define KBM_BUS_MIN 0
#define KBM_BUS_MAX 2
#define KBM_DEV_MIN 2
#define KBM_DEV_MAX 31
/* Any USB keyboard / mouse that offers the HID boot protocol: a combo
 * receiver (one device, both interfaces) or a keyboard and a mouse on two
 * devices. Tested receiver: Logitech 046d:c534. */
#define KBM_LOGITECH_VID 0x046d
#define KBM_LOGITECH_PID 0xc534
#define KBM_SONY_VID     0x054c   /* never touch PlayStation controllers */
#define MAX_WORKERS 4      /* up to 3 keyboard/mouse devices + one Xbox controller */
#define KBM_MAX_KBM_WORKERS 3
#define KBM_POLL_MS 2 /* v47: default; adaptive drain may use 1/0 ms (kbm_v47) */
#define KBM_CFG_DIR  "/data/ps5-control-hub"   /* v0.21; was /data/ps5-kbm (PS5 KBM Bridge) */
#define KBM_CFG_PATH KBM_CFG_DIR "/config.ini"
#define KBM_PROFILES_DIR KBM_CFG_DIR "/profiles"
#define KBM_COMBO_BASELINE KBM_CFG_DIR "/combo-baseline-v64.txt" /* v64 persistent combo reference */
#define KBM_OLD_CFG_DIR "/data/ps5-kbm"           /* copied to KBM_CFG_DIR on the first v0.21 start */
/* One-shot hint from a launcher (GTAVI 60 FPS Patch): read at start, then deleted. */
#define KBM_LAUNCH_HINT KBM_CFG_DIR "/launch.ini"
#define KBM_OLD_LAUNCH_HINT KBM_OLD_CFG_DIR "/launch.ini"   /* launchers written for v0.20 */
#define KBM_LAUNCH_HINT_MAX_AGE_S 180
#define KBM_CAPTURE_TIMEOUT_S 10
/* etaHEN starts <dir>/<name>.elf at load when <name>.elf.auto_start exists. */
#define KBM_AUTOSTART_ELF    "/data/etaHEN/payloads/ps5-control-hub.elf"
#define KBM_AUTOSTART_MARKER KBM_AUTOSTART_ELF ".auto_start"
#define KBM_OLD_AUTOSTART_ELF "/data/etaHEN/payloads/ps5-kbm-bridge.elf"   /* PS5 KBM Bridge: to be replaced */

typedef struct {
    int active;
    int idx;                 /* engine owner id */
    char path[32];
    uint16_t vid, pid;
    HidBootLayout layout;    /* primary interfaces this worker took (-1 = not used) */
    KbmHidInventory inventory;
    int inventory_valid;
    int kb_protocol, mouse_protocol; /* v22 chosen HID protocol per interface (-1 unknown) */
    KbmPadLayout pad;        /* pad.type != KBM_PAD_NONE: this worker drives an Xbox controller */
    KbmWheelId wid;          /* pad.type == KBM_PAD_WHEEL: which wheel */
} KbmWorker;

/* ---- shared state: everything below is guarded by g_lock unless noted ---- */
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static KbmConfig g_cfg;
static KbmRuntime g_rt;
static KbmEngine g_engine;
static KbmApi g_api;
static KbmTestState g_test;                 /* guided test, memory only */
static char g_test_token[65];               /* per-session token for test commands */
static KbmDsTracker g_ds;                   /* real DualSense tracker, g_lock */
static int g_ds_msgbuf_ok = 0;              /* kern.msgbuf scan succeeded */
static int g_ds_tracked_event = 0;          /* tracker list changed at least once */
static int g_ds_ever_seen = 0;              /* a real controller was seen */
static int g_cfg_dirty = 0;
static uint64_t g_capture_started_ns = 0;
static uint64_t g_pending_evt_ns = 0;

static KbmWorker g_workers[MAX_WORKERS];  /* guarded by g_lock */
static int workers_busy_locked(void) {
    int n = 0;
    for (int i = 0; i < MAX_WORKERS; ++i) n += g_workers[i].active;
    return n;
}
static int kbm_workers_busy_locked(void) {     /* keyboard/mouse workers only */
    int n = 0;
    for (int i = 0; i < MAX_WORKERS; ++i) n += g_workers[i].active && g_workers[i].pad.type == KBM_PAD_NONE;
    return n;
}
static KbmPadState g_pad;                 /* latest Xbox controller / wheel state, guarded by g_lock */
static uint64_t g_wheel_switch_block_until = 0;
static KbmWheelId *g_probe_wid = NULL;       /* scanner thread only: where probe_device puts the wheel id */
static uint32_t g_wheel_captured[8];          /* wheels already recorded this session (vid:pid) */
static int wheel_captured(uint32_t key) {
    for (int i = 0; i < 8; ++i) if (g_wheel_captured[i] == key) return 1;
    return 0;
}   /* compat wheel that didn't switch: leave it alone until then */
static int g_wheel_switch_tries = 0;
static uint32_t g_pad_reports = 0;
/* Wheel diagnostics (v0.20.1), one log window at a time: what the wheel sent, and what the virtual
 * DualSense got while a wheel was connected. Printed as a WHEEL line next to INJECT. g_lock. */
typedef struct {
    uint32_t reports, dropped, frames;
    int steer_min, steer_max;          /* degrees from centre */
    int gas_max, brake_max, clutch_max;   /* % */
    uint32_t buttons;                  /* every button seen in the window */
    int lx_min, lx_max, l2_max, r2_max;   /* sent to the game */
} KbmWheelDiag;
static KbmWheelDiag g_wdiag;   /* min/max fields are valid once reports (steer) / frames (LX) > 0 */
/* v0.20.2: a real DualSense that is on keeps the game's attention, so the virtual one (and the wheel or
 * Xbox controller behind it) is ignored. The first wheel / controller of a run says so. g_lock. */
static int g_ds_hint_shown = 0;
static kbm_inject_cb g_inject;
static kbm_notify_cb g_notify;
static volatile int g_injection_enabled = 0;
/* GTA VI raw aim: the inject thread decides, the USB threads feed mouse deltas */
static volatile int g_raw_active = 0, g_raw_ads_active = 0, g_raw_cm360_x10 = 71, g_raw_dpi = 800, g_raw_yratio = 100, g_raw_ads = 100, g_raw_invy = 0;
/* v26 P0 camera delivery: hysteresis + one-owner accumulator + stats.
 * All guarded by g_lock (the accumulator also has its own lock, always
 * taken after g_lock). The owner snapshot for a mouse report is taken
 * under the same g_lock that transitions it in the injector, so a
 * report goes to exactly one owner: cave accumulator XOR analog ring. */
static KbmV26Hyst g_cam_hyst;
static KbmV26Accum g_cam_accum;
static KbmV26Stats g_cam_stats;
static int g_cam_init = 0;
static uint64_t g_cam_last_move_ns = 0;
static uint32_t g_cam_prev_hits = 0;
static int g_cam_hits_valid = 0;
static int64_t g_cam_delivered_since_frame = 0; /* abs milli, for holes */
static int g_cam_moved_since_frame = 0;
static int g_overlay;      /* defined with the overlay state below */
static int g_stick_mode;   /* defined with the F7 state below */
static void cam_ensure_init_locked(void) {
    if (g_cam_init) return;
    kbm_v26_hyst_init(&g_cam_hyst);
    kbm_v26_accum_init(&g_cam_accum);
    kbm_v26_stats_init(&g_cam_stats);
    g_cam_init = 1;
}
/* Explicit raw blockers, in priority order. menu_mode is deliberately
 * NOT here: it is inferred from hook silence, which the hysteresis
 * owns (hold <=250 ms guaranteed, menu declared after 500 ms). */
static KbmV26Reason cam_explicit_reason_locked(int is_gta6, int hooks,
                                               int weapon_wheel) {
    if (!is_gta6) return KBM_V26_REASON_NOT_GTA;
    if (!hooks) return KBM_V26_REASON_HOOKS_OFF;
    if (g_rt.paused) return KBM_V26_REASON_PAUSED;
    if (g_overlay) return KBM_V26_REASON_OVERLAY;
    if (g_engine.pointer_mode) return KBM_V26_REASON_POINTER;
    if (weapon_wheel) return KBM_V26_REASON_WEAPON_WHEEL;
    if (g_stick_mode) return KBM_V26_REASON_STICK_MODE;
    if (g_engine.calib_active) return KBM_V26_REASON_CALIB;
    if (g_engine.map.mouse_dpad) return KBM_V26_REASON_MOUSE_DPAD;
    return KBM_V26_REASON_NONE;
}
/* Transition side effects, g_lock held: pending raw motion is dropped
 * and counted on fall AND acquire (never replayed into the stick,
 * never jumped into the camera), and the analog ring is cleared so
 * the next owner starts clean. */
static void cam_transition_locked(const KbmV26Step *step, int hook_age_ms) {
    kbm_v26_stats_transition(&g_cam_stats, step);
    if (!step->fell && !step->acquired) return;
    int64_t dx = 0, dy = 0;
    kbm_v26_accum_drop_all(&g_cam_accum, &dx, &dy);
    kbm_v26_stats_dropped_transition(&g_cam_stats, dx, dy);
    kbm_clear_mouse_ring(&g_engine);
    if (step->fell)
        KLOG("CAMERA-RAW fall reason=%s hook_age_ms=%d dropped_milli=%lld,%lld\n",
             kbm_v26_reason_name(step->reason), hook_age_ms,
             (long long)dx, (long long)dy);
    else
        KLOG("CAMERA-RAW acquire hook_age_ms=%d dropped_milli=%lld,%lld\n",
             hook_age_ms, (long long)dx, (long long)dy);
}
static KbmLunaMouseCalib g_mouse_calib;
static int g_mouse_calib_applied = 0;
static volatile uint32_t g_gta6_class = 0;     /* vehicle class the player sits in (0 = none) */
static int g_auto_layer_was = 0;               /* v16: detect auto->manual fall */
/* v22 HID diagnostics published by the mouse worker (plain scalars; the
 * snapshot copies them under g_lock, the worker updates them lock-free). */
static KbmHidDiag g_hid_diag;
/* v46: endpoint-health escalations + scanner negative cache/debounce.
 * Own lock (never nested inside g_v46_lock -> g_lock; snapshots take
 * g_lock -> g_v46_lock, in that order only). */
static KbmV46ScanCache g_v46_cache;
static KbmV46Diag g_v46_diag;
static pthread_mutex_t g_v46_lock = PTHREAD_MUTEX_INITIALIZER;
/* v47: measured-polling state published by the mouse worker every
 * 250 ms sub-window. Own lock, same ordering rule as g_v46_lock
 * (snapshots take g_lock -> g_v47_lock, never the reverse). */
static KbmV47State g_v47_state;
static int g_v47_state_init = 0;
static pthread_mutex_t g_v47_lock = PTHREAD_MUTEX_INITIALIZER;
/* v66: injector deadline grid / tick latency. Written only by the
 * inject thread, read by API snapshots; own lock, taken briefly
 * once per tick and never nested inside g_lock. */
static KbmV66State g_v66_state;
static int g_v66_state_init = 0;
static pthread_mutex_t g_v66_lock = PTHREAD_MUTEX_INITIALIZER;
/* v67: raw movement age at flush. Written only by the inject
 * thread at drain time, read by API snapshots; own lock, taken
 * briefly once per raw flush and never nested inside g_lock
 * (the drain info is copied out under g_lock first). */
static KbmV67State g_v67_state;
static int g_v67_state_init = 0;
static pthread_mutex_t g_v67_lock = PTHREAD_MUTEX_INITIALIZER;
/* v68: event-driven early wake of the injector. Written only by
 * the inject thread (decide during its sleep), read by API
 * snapshots; own lock, never nested inside g_lock. */
static KbmV68State g_v68_state;
static int g_v68_state_init = 0;
static pthread_mutex_t g_v68_lock = PTHREAD_MUTEX_INITIALIZER;
/* v69: measured DPI calibration session. Fed raw counts by the
 * mouse worker, driven by the token-gated API command; own lock,
 * taken briefly per report only while a session is armed and
 * never held while taking g_lock (apply takes g_lock first,
 * same order as the feed path). */
static KbmV69State g_v69_state;
static int g_v69_state_init = 0;
static pthread_mutex_t g_v69_lock = PTHREAD_MUTEX_INITIALIZER;
/* v70: mouse acceleration linearity session (slow vs fast drag).
 * Same lock contract as v69; read-only, applies nothing. */
static KbmV70State g_v70_state;
static int g_v70_state_init = 0;
static pthread_mutex_t g_v70_lock = PTHREAD_MUTEX_INITIALIZER;
/* v71: optional anti-judder, default OFF (raw 1:1 identity).
 * Own lock, taken briefly once per raw flush, never nested
 * inside g_lock. v73: the on/off preference is remembered in
 * the config across boots (g_v73_state, same lock). */
static KbmV71State g_v71_state;
static int g_v71_state_init = 0;
static pthread_mutex_t g_v71_lock = PTHREAD_MUTEX_INITIALIZER;
/* v72: adaptive anti-judder interval from measured polling (v47).
 * Own lock, taken briefly once per raw flush, never nested. */
static KbmV72State g_v72_state;
static int g_v72_state_init = 0;
static pthread_mutex_t g_v72_lock = PTHREAD_MUTEX_INITIALIZER;
/* v73: anti-judder preference (saved vs live), guarded by
 * g_v71_lock together with the toggle it describes. */
static KbmV73State g_v73_state;
static int g_v73_state_init = 0;
/* v86: TV-readable preference (saved vs live). Own lock, taken
 * briefly, never nested inside g_lock. Display only. */
static KbmV86State g_v86_state;
static int g_v86_state_init = 0;
static pthread_mutex_t g_v86_lock = PTHREAD_MUTEX_INITIALIZER;
/* v87: toggle-aim preference (saved vs live). Own lock, taken
 * briefly, never nested inside g_lock except the summary,
 * which runs under the API lock like v86. The latch itself
 * lives in the engine (g_lock). */
static KbmV87State g_v87_state;
static int g_v87_state_init = 0;
static pthread_mutex_t g_v87_lock = PTHREAD_MUTEX_INITIALIZER;
/* v88: toggle-sprint preference (saved vs live). Same lock
 * contract as v87; the latch itself lives in the engine. */
static KbmV88State g_v88_state;
static int g_v88_state_init = 0;
static pthread_mutex_t g_v88_lock = PTHREAD_MUTEX_INITIALIZER;
/* v89: toggle-walk preference (saved vs live). Same lock
 * contract as v88; the latch itself lives in the engine. */
static KbmV89State g_v89_state;
static int g_v89_state_init = 0;
static pthread_mutex_t g_v89_lock = PTHREAD_MUTEX_INITIALIZER;
/* v90: toggle-crouch preference (saved vs live). Same lock
 * contract as v89; the latch itself lives in the engine. */
static KbmV90State g_v90_state;
static int g_v90_state_init = 0;
static pthread_mutex_t g_v90_lock = PTHREAD_MUTEX_INITIALIZER;
/* v91: toggle-weapon-wheel preference (saved vs live). Same lock
 * contract as v90; the latch itself lives in the engine. */
static KbmV91State g_v91_state;
static int g_v91_state_init = 0;
static pthread_mutex_t g_v91_lock = PTHREAD_MUTEX_INITIALIZER;
/* v92: toggle-cruise preference (saved vs live). Same lock
 * contract as v91; the latch itself lives in the engine. */
static KbmV92State g_v92_state;
static int g_v92_state_init = 0;
static pthread_mutex_t g_v92_lock = PTHREAD_MUTEX_INITIALIZER;
/* v94: toggle-brake preference (saved vs live). Same lock
 * contract as v92; the latch itself lives in the engine. */
static KbmV94State g_v94_state;
static int g_v94_state_init = 0;
static pthread_mutex_t g_v94_lock = PTHREAD_MUTEX_INITIALIZER;
/* v74: still-mouse jitter session. Same lock contract as v69/v70;
 * fed the same raw counts, read-only, applies nothing. */
static KbmV74State g_v74_state;
static int g_v74_state_init = 0;
static pthread_mutex_t g_v74_lock = PTHREAD_MUTEX_INITIALIZER;
/* v75: click-health session. Same lock contract as v69/v70/v74;
 * fed the raw button byte, read-only, applies no debounce. */
static KbmV75State g_v75_state;
static int g_v75_state_init = 0;
static pthread_mutex_t g_v75_lock = PTHREAD_MUTEX_INITIALIZER;
/* v76: scroll-wheel encoder-health session. Same lock contract
 * as v69/v70/v74/v75; fed the raw wheel delta + button byte,
 * read-only, applies no scroll filter. */
static KbmV76State g_v76_state;
static int g_v76_state_init = 0;
static pthread_mutex_t g_v76_lock = PTHREAD_MUTEX_INITIALIZER;
/* v77: aim-button (right) health session. Same lock contract as
 * v69/v70/v74/v75/v76; fed the raw button byte, read-only,
 * applies no debounce. */
static KbmV77State g_v77_state;
static int g_v77_state_init = 0;
static pthread_mutex_t g_v77_lock = PTHREAD_MUTEX_INITIALIZER;
/* v78: fast-flick sensor session. Same lock contract as
 * v69/v70/v74; fed the raw deltas, read-only, applies no
 * compensation filter. */
static KbmV78State g_v78_state;
static int g_v78_state_init = 0;
static pthread_mutex_t g_v78_lock = PTHREAD_MUTEX_INITIALIZER;
/* v79: keyboard W health session. Same lock contract as
 * v69/v70/v74/v75; fed the real key set reduced to W/other,
 * read-only, applies no keyboard debounce. */
static KbmV79State g_v79_state;
static int g_v79_state_init = 0;
static pthread_mutex_t g_v79_lock = PTHREAD_MUTEX_INITIALIZER;
/* v48: extended scan-range state, owned by the scanner thread and
 * published under its own lock (same ordering rule as g_v46_lock). */
static KbmV48State g_v48_state;
static int g_v48_state_init = 0;
static pthread_mutex_t g_v48_lock = PTHREAD_MUTEX_INITIALIZER;
/* v49: absolute-pointer state published by the mouse worker that
 * owns the absolute endpoint (latest publisher wins for diag; the
 * per-endpoint conversion state lives in the sink ctx). Own lock,
 * same ordering rule as g_v46_lock. */
static KbmV49State g_v49_state;
static int g_v49_state_init = 0;
static pthread_mutex_t g_v49_lock = PTHREAD_MUTEX_INITIALIZER;
/* v50: large descriptor/report verdicts, published by whichever
 * worker fetched a report map. Own lock, same ordering rule. */
static KbmV50State g_v50_state;
static int g_v50_state_init = 0;
static pthread_mutex_t g_v50_lock = PTHREAD_MUTEX_INITIALIZER;
/* v53: system-identity collector. Owned by the watcher thread
 * (file IO there, never on the input hot path); API snapshots copy
 * the diag under its own lock, same ordering rule as g_v46_lock. */
static KbmV53Collector g_v53_collector;
static int g_v53_init = 0;
static pthread_mutex_t g_v53_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_v53_buf[KBM_V52_PARAM_JSON_MAX];
/* v60: profile-key probe (stack presence by process comm + model
 * sysctl hypotheses). Watcher-owned, cached, bounded rounds;
 * API snapshots copy under its own lock. Presence is recorded,
 * never upgraded to version+hash proof. */
static KbmV60ProbeDiag g_v60_probe;
static int g_v60_init = 0;
static uint64_t g_v60_last_ns = 0;
static pthread_mutex_t g_v60_lock = PTHREAD_MUTEX_INITIALIZER;
/* v43 LED lock state (g_lock): bridge owns Caps/Num/Scroll truth and
 * pushes it to the keyboard; defaults Num on, Caps/Scroll off. */
static KbmV43LockState g_led_state;
static int g_led_state_init = 0;
static volatile uint64_t g_test_query_ns = 0;  /* last /api/test_state poll */
static volatile int g_manual_notify = 0;       /* v21: detection lost, END manual layer */
static volatile int g_manual_layer_notify = -1; /* v21: END pressed, layer to announce */
static KbmLunaAimTracker g_aim_tracker;
static KbmV24RawHistory g_raw_history; /* v24 Etapa 1, g_lock */         /* gate1 B1 sustained transitions, g_lock */
static char g_aim_toast[96];                    /* confirmed transition label for watcher, g_lock */
static volatile int g_aim_toast_pending = 0;
static char g_evidence_toast[512];              /* v24 prompt-icon evidence summary, g_lock */
static volatile int g_evidence_toast_pending = 0;
static int g_evidence_announced = 0;            /* once per GTA entry, g_lock */
static volatile uint64_t g_gta6_read_ns = 0;    /* last detection sample (diagnostic age) */
#define KBM_GTA6_LEARNED KBM_CFG_DIR "/gta6_vehicles.txt"
static volatile int g_activation_requested = 0;
/* F12 toggle mode (v0.20): F12 = virtual DualSense on / off, Shift+F12 = quit.
 * g_hint_f12: this session only, from the launch hint (-1 = follow the setting).
 * g_standby: started without the virtual DualSense; F12 (or F8) creates it. */
static int g_hint_f12 = -1;
static volatile int g_standby = 0;
static char g_launch_from[32];
static volatile int g_stop_requested = 0;
static volatile int g_running = 0;
static volatile int g_want_capture = 1;  /* 0 while a native title runs */
static volatile uint64_t g_diag_release_until = 0;
static volatile uint64_t g_keyboard_activity = 0;
static volatile uint64_t g_mouse_activity = 0;
static volatile int g_f8_latched = 0; /* v13: held F8 fires once until released */
static volatile uint64_t g_last_input_ns = 0;
static volatile uint32_t g_win_kb = 0, g_win_mouse = 0;
static uint64_t g_start_ns = 0;
/* Retake hardening (v0.13). After handing the devices to the PS5 its drivers
 * need a few seconds to re-enumerate and attach; taking them back in the
 * middle of that can leave an interface half-owned (keyboard OK, mouse dead). */
#define KBM_RETAKE_SETTLE_NS 5000000000ull
static volatile uint64_t g_released_ns = 0;     /* last USB_DEVICEENUMERATE */
static volatile int g_retake_req = 0;           /* F8 / web UI: drop and take the devices again (no release) */
static volatile uint32_t g_kb_since_take = 0, g_mouse_since_take = 0;
static volatile uint64_t g_take_ns = 0;
static int g_mouse_hint_done = 0;
static volatile uint32_t g_take_generation = 1, g_take_init_generation = 0;
static volatile int g_gameplay_alive = 0;
static volatile int g_ps_edge_pending = 0, g_confirm_edge_pending = 0;
static int g_take_count = 0;

static uint64_t mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
static void sleep_ns(uint64_t ns) {
    struct timespec ts = { (time_t)(ns / 1000000000ull), (long)(ns % 1000000000ull) };
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {}
}
static void config_changed(void *u); /* v69 fwd: apply path */
static void lock(void *u) { (void)u; pthread_mutex_lock(&g_lock); }
static void unlock(void *u) { (void)u; pthread_mutex_unlock(&g_lock); }
#define NOTIFY(...) do { if (g_notify) g_notify(__VA_ARGS__); } while (0)
static int g_sys_lang = KBM_LANG_AUTO;          /* detected PS5 system language */
static int lang_en(void) { return kbm_lang_effective(&g_cfg, g_sys_lang) == KBM_LANG_EN; }
const char *kbm_tr(const char *es, const char *en) { return lang_en() ? en : es; }
static int f12_toggle_on(void) { return g_hint_f12 >= 0 ? g_hint_f12 : g_cfg.f12_toggle; }
/* Same arguments for both formats. */
#define NOTIFY2(es, en, ...) do { if (g_notify) g_notify(lang_en() ? (en) : (es), __VA_ARGS__); } while (0)

static void set_status(const char *s) { snprintf(g_rt.status, sizeof(g_rt.status), "%s", s); }
static void refresh_status_locked(void) {
    if (g_stop_requested) set_status("stopped");
    else if (!g_want_capture) set_status("native");
    else if (g_diag_release_until) set_status("released");
    else if (KBM_DIAG_ONLY) set_status("diag");
    else if (g_rt.paused) set_status("paused");
    else if (g_rt.vda && (g_rt.receiver || g_pad.connected)) set_status("active");
    else if (g_standby && !g_activation_requested) set_status("standby");
    else set_status("waiting");
    g_rt.f12_toggle = f12_toggle_on();
}

/* v46 diagnostics snapshot: escalations/last reason/worst streaks are
 * published by workers; cache counters are read live from the cache. */
static void v46_diag_snapshot(KbmV46Diag *out, uint64_t now) {
    pthread_mutex_lock(&g_v46_lock);
    *out = g_v46_diag;
    out->cache_paths = kbm_v46_cache_active_paths(&g_v46_cache, now);
    out->cache_skipped = g_v46_cache.skipped_total;
    out->cache_reprobes = g_v46_cache.reprobes;
    out->debounce_hits = g_v46_cache.debounce_hits;
    pthread_mutex_unlock(&g_v46_lock);
    if (!out->last_reason[0])
        snprintf(out->last_reason, sizeof(out->last_reason), "none");
}
static void api_v46_summary(void *u, KbmV46Diag *out) {
    (void)u;
    v46_diag_snapshot(out, mono_ns());
}

/* v47 diagnostics snapshot: derived fresh from the published state
 * so evidence age / effective class are never stored stale. */
static void v47_diag_snapshot(KbmV47Diag *out, uint64_t now) {
    pthread_mutex_lock(&g_v47_lock);
    if (g_v47_state_init) {
        KbmV47State copy = g_v47_state;
        pthread_mutex_unlock(&g_v47_lock);
        kbm_v47_diag(&copy, now, out);
        return;
    }
    pthread_mutex_unlock(&g_v47_lock);
    KbmV47State empty;
    kbm_v47_init(&empty);
    kbm_v47_diag(&empty, now, out);
}
static void api_v47_summary(void *u, KbmV47Diag *out) {
    (void)u;
    v47_diag_snapshot(out, mono_ns());
}
static void api_v66_summary(void *u, KbmV66Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v66_lock);
    if (g_v66_state_init) {
        KbmV66State copy = g_v66_state;
        pthread_mutex_unlock(&g_v66_lock);
        kbm_v66_diag(&copy, 1, out);
        return;
    }
    pthread_mutex_unlock(&g_v66_lock);
    /* Bridge present but injector never armed: waiting, honest. */
    KbmV66State empty;
    kbm_v66_init(&empty);
    kbm_v66_diag(&empty, 1, out);
}
static void api_v67_summary(void *u, KbmV67Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v67_lock);
    if (g_v67_state_init) {
        KbmV67State copy = g_v67_state;
        pthread_mutex_unlock(&g_v67_lock);
        kbm_v67_diag(&copy, 1, out);
        return;
    }
    pthread_mutex_unlock(&g_v67_lock);
    /* Bridge present but raw never flushed: waiting, honest. */
    KbmV67State empty;
    kbm_v67_init(&empty);
    kbm_v67_diag(&empty, 1, out);
}
static void api_v68_summary(void *u, KbmV68Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v68_lock);
    if (g_v68_state_init) {
        KbmV68State copy = g_v68_state;
        pthread_mutex_unlock(&g_v68_lock);
        kbm_v68_diag(&copy, 1, out);
        return;
    }
    pthread_mutex_unlock(&g_v68_lock);
    /* Bridge present but no event seen yet: waiting, honest. */
    KbmV68State empty;
    kbm_v68_init(&empty);
    kbm_v68_diag(&empty, 1, out);
}
static int v69_informed_dpi_locked(void) { /* g_lock held */
    const KbmProfile *p = kbm_config_profile_c(&g_cfg, "gta6");
    return p ? p->mouse_dpi : 0;
}
static void api_v69_summary(void *u, KbmV69Diag *out) {
    (void)u;
    /* v81 deadlock fix: summaries run under the API lock,
     * which IS g_lock in the bridge. Re-taking it here froze
     * the whole bridge the first time the test screen polled
     * prompt state. The caller holds g_lock, so the informed
     * DPI is read directly. */
    int informed = v69_informed_dpi_locked();
    pthread_mutex_lock(&g_v69_lock);
    if (!g_v69_state_init) {
        kbm_v69_init(&g_v69_state);
        g_v69_state_init = 1;
    }
    kbm_v69_tick(&g_v69_state, mono_ns());
    KbmV69State copy = g_v69_state;
    pthread_mutex_unlock(&g_v69_lock);
    kbm_v69_diag(&copy, 1, informed, out);
}
/* v69 command: start/stop/cancel/apply/status. Apply is the only
 * write and only from a DONE (quality-gated) swipe; it writes
 * mouse_dpi on the gta6 profile and persists via config_changed,
 * exactly like typing the DPI in the UI. */
static int api_v69_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u;
    uint64_t now = mono_ns();
    if (!strcmp(action, "apply")) {
        pthread_mutex_lock(&g_lock);
        pthread_mutex_lock(&g_v69_lock);
        if (!g_v69_state_init) {
            kbm_v69_init(&g_v69_state);
            g_v69_state_init = 1;
        }
        kbm_v69_tick(&g_v69_state, now);
        int dpi = g_v69_state.phase == KBM_V69_DONE
                      ? g_v69_state.measured_dpi : 0;
        if (dpi >= KBM_V69_MIN_DPI && dpi <= KBM_V69_MAX_DPI) {
            KbmProfile *p = kbm_config_profile(&g_cfg, "gta6");
            if (p) {
                p->mouse_dpi = dpi;
                kbm_v69_mark_applied(&g_v69_state);
                pthread_mutex_unlock(&g_v69_lock);
                config_changed(NULL); /* g_lock held */
                pthread_mutex_unlock(&g_lock);
                snprintf(msg, n, "DPI medido aplicado: %d DPI no perfil GTA VI", dpi);
                KLOG("v69 dpi calibrate applied dpi=%d\n", dpi);
                return 0;
            }
        }
        pthread_mutex_unlock(&g_v69_lock);
        pthread_mutex_unlock(&g_lock);
        snprintf(msg, n, "nada para aplicar: conclua um arraste válido primeiro");
        return -1;
    }
    pthread_mutex_lock(&g_lock);
    int informed = v69_informed_dpi_locked();
    pthread_mutex_unlock(&g_lock);
    pthread_mutex_lock(&g_v69_lock);
    if (!g_v69_state_init) {
        kbm_v69_init(&g_v69_state);
        g_v69_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v69_start(&g_v69_state, distance_cm_x10,
                           informed, now);
        if (rc == 0)
            snprintf(msg, n, "calibração de DPI armada: arraste o mouse na horizontal por %d,%d cm, sem voltar, e aperte parar",
                     distance_cm_x10 / 10, distance_cm_x10 % 10);
        else
            snprintf(msg, n, "distância inválida: use entre 5 e 50 cm");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v69_stop(&g_v69_state, now);
        KbmV69Diag d;
        kbm_v69_diag(&g_v69_state, 1, informed, &d);
        if (ok)
            snprintf(msg, n, "DPI medido: %d (informado %d, desvio %+d%%); aplicar só se fizer sentido",
                     d.measured_dpi, informed, d.deviation_pct);
        else {
            snprintf(msg, n, "arraste recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v69 dpi calibrate stop verdict=%s measured=%d informed=%d counts=%lld straight=%d drift=%d duration_ms=%u\n",
             d.verdict, d.measured_dpi, informed,
             (long long)d.counts_x, d.straight_pct, d.drift_pct,
             d.duration_ms);
    } else if (!strcmp(action, "cancel")) {
        kbm_v69_cancel(&g_v69_state);
        snprintf(msg, n, "calibração de DPI cancelada");
    } else if (!strcmp(action, "status")) {
        kbm_v69_tick(&g_v69_state, now);
        KbmV69Diag d;
        kbm_v69_diag(&g_v69_state, 1, informed, &d);
        snprintf(msg, n, "calibração de DPI: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel, apply ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v69_lock);
    return rc;
}

/* v70 summary/command: start/stop/cancel/status. Read-only: the
 * verdict never changes sensitivity or adds a filter. */
static void api_v70_summary(void *u, KbmV70Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v70_lock);
    if (!g_v70_state_init) {
        kbm_v70_init(&g_v70_state);
        g_v70_state_init = 1;
    }
    kbm_v70_tick(&g_v70_state, mono_ns());
    KbmV70State copy = g_v70_state;
    pthread_mutex_unlock(&g_v70_lock);
    kbm_v70_diag(&copy, 1, out);
}
static int api_v70_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u;
    uint64_t now = mono_ns();
    pthread_mutex_lock(&g_v70_lock);
    if (!g_v70_state_init) {
        kbm_v70_init(&g_v70_state);
        g_v70_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v70_start(&g_v70_state, distance_cm_x10, now);
        if (rc == 0)
            snprintf(msg, n, "teste de aceleração armado: arraste DEVAGAR (mais de 1 s) por %d,%d cm, sem voltar, e aperte parar",
                     distance_cm_x10 / 10, distance_cm_x10 % 10);
        else
            snprintf(msg, n, "distância inválida: use entre 5 e 50 cm");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v70_stop(&g_v70_state, now);
        KbmV70Diag d;
        kbm_v70_diag(&g_v70_state, 1, &d);
        if (ok && g_v70_state.phase == KBM_V70_ARMED_FAST)
            snprintf(msg, n, "arraste lento ok: %d counts em %u ms; volte ao início e arraste RÁPIDO, mesma distância e sentido, e pare",
                     d.slow_counts, d.slow_ms);
        else if (ok)
            snprintf(msg, n, "aceleração: %s (lento %d counts/%u ms, rápido %d counts/%u ms, desvio %+d%%)",
                     d.verdict, d.slow_counts, d.slow_ms,
                     d.fast_counts, d.fast_ms, d.deviation_pct);
        else {
            snprintf(msg, n, "arraste recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v70 accel stop verdict=%s slow=%d/%ums fast=%d/%ums ratio_x100=%d deviation=%d\n",
             d.verdict, d.slow_counts, d.slow_ms, d.fast_counts,
             d.fast_ms, d.speed_ratio_x100, d.deviation_pct);
    } else if (!strcmp(action, "cancel")) {
        kbm_v70_cancel(&g_v70_state);
        snprintf(msg, n, "teste de aceleração cancelado");
    } else if (!strcmp(action, "status")) {
        kbm_v70_tick(&g_v70_state, now);
        KbmV70Diag d;
        kbm_v70_diag(&g_v70_state, 1, &d);
        snprintf(msg, n, "aceleração: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v70_lock);
    return rc;
}
/* v74 summary/command: start/stop/cancel/status. Read-only: the
 * verdict never adds a filter/deadzone to raw aim. Auto-conclude
 * is driven by tick on summary/status/feed, and logged once. */
static void v74_ensure_locked(void) {
    if (!g_v74_state_init) {
        kbm_v74_init(&g_v74_state);
        g_v74_state_init = 1;
    }
}
static void v74_tick_logged_locked(uint64_t now) {
    KbmV74Phase before = g_v74_state.phase;
    kbm_v74_tick(&g_v74_state, now);
    if (before != g_v74_state.phase &&
        (g_v74_state.phase == KBM_V74_DONE ||
         g_v74_state.phase == KBM_V74_REFUSED)) {
        KbmV74Diag d;
        kbm_v74_diag(&g_v74_state, 1, &d);
        KLOG("v74 jitter auto verdict=%s total=%lld net=%lld ratio=%d cps_x10=%d duration=%ums reports=%u noisy=%u max_single=%d reversals=%d\n",
             d.verdict, (long long)d.total_counts,
             (long long)d.net_counts, d.net_ratio_pct,
             d.counts_per_sec_x10, d.duration_ms, d.reports,
             d.noisy_reports, d.max_single, d.reversals);
    }
}
static void api_v74_summary(void *u, KbmV74Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v74_lock);
    v74_ensure_locked();
    v74_tick_logged_locked(mono_ns());
    KbmV74State copy = g_v74_state;
    pthread_mutex_unlock(&g_v74_lock);
    kbm_v74_diag(&copy, 1, out);
}
static int api_v74_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    uint64_t now = mono_ns();
    pthread_mutex_lock(&g_v74_lock);
    v74_ensure_locked();
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v74_start(&g_v74_state, now);
        snprintf(msg, n, "teste de tremor iniciado: tire a mão do mouse e não encoste por uns 3 segundos; conclui sozinho");
        KLOG("v74 jitter start\n");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v74_stop(&g_v74_state, now);
        KbmV74Diag d;
        kbm_v74_diag(&g_v74_state, 1, &d);
        if (ok)
            snprintf(msg, n, "tremor do mouse parado: %s (%lld counts em %u ms, %d,%d counts/s, líquido %lld)",
                     d.verdict, (long long)d.total_counts,
                     d.duration_ms, d.counts_per_sec_x10 / 10,
                     d.counts_per_sec_x10 % 10,
                     (long long)d.net_counts);
        else {
            snprintf(msg, n, "teste de tremor recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v74 jitter stop verdict=%s total=%lld net=%lld ratio=%d cps_x10=%d duration=%ums reports=%u noisy=%u max_single=%d reversals=%d\n",
             d.verdict, (long long)d.total_counts,
             (long long)d.net_counts, d.net_ratio_pct,
             d.counts_per_sec_x10, d.duration_ms, d.reports,
             d.noisy_reports, d.max_single, d.reversals);
    } else if (!strcmp(action, "cancel")) {
        kbm_v74_cancel(&g_v74_state);
        snprintf(msg, n, "teste de tremor cancelado");
    } else if (!strcmp(action, "status")) {
        v74_tick_logged_locked(now);
        KbmV74Diag d;
        kbm_v74_diag(&g_v74_state, 1, &d);
        snprintf(msg, n, "tremor do mouse parado: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v74_lock);
    return rc;
}
/* v75 summary/command: start/stop/cancel/status. Read-only: the
 * verdict never adds a debounce filter. Auto-conclude is driven
 * by tick on summary/status/feed, and logged once. */
static void v75_ensure_locked(void) {
    if (!g_v75_state_init) {
        kbm_v75_init(&g_v75_state);
        g_v75_state_init = 1;
    }
}
static void v75_tick_logged_locked(uint64_t now) {
    KbmV75Phase before = g_v75_state.phase;
    kbm_v75_tick(&g_v75_state, now);
    if (before != g_v75_state.phase &&
        (g_v75_state.phase == KBM_V75_DONE ||
         g_v75_state.phase == KBM_V75_REFUSED)) {
        KbmV75Diag d;
        kbm_v75_diag(&g_v75_state, 1, &d);
        KLOG("v75 click auto verdict=%s clicks=%d/%d bounce=%d dropouts=%d max_gap=%ums min_gap=%ums press=%u..%ums duration=%ums\n",
             d.verdict, d.clicks, d.clicks_target, d.bounce_events,
             d.dropouts, d.dropout_max_gap_ms, d.min_gap_ms,
             d.press_min_ms, d.press_max_ms, d.duration_ms);
    }
}
static void api_v75_summary(void *u, KbmV75Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v75_lock);
    v75_ensure_locked();
    v75_tick_logged_locked(mono_ns());
    KbmV75State copy = g_v75_state;
    pthread_mutex_unlock(&g_v75_lock);
    kbm_v75_diag(&copy, 1, out);
}
static int api_v75_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    uint64_t now = mono_ns();
    pthread_mutex_lock(&g_v75_lock);
    v75_ensure_locked();
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v75_start(&g_v75_state, now);
        snprintf(msg, n, "teste de clique iniciado: segure o botão esquerdo por uns 3 segundos, solte e clique 10 vezes devagar (1 por segundo)");
        KLOG("v75 click start\n");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v75_stop(&g_v75_state, now);
        KbmV75Diag d;
        kbm_v75_diag(&g_v75_state, 1, &d);
        if (ok)
            snprintf(msg, n, "saúde do clique: %s (%d/%d cliques, extras=%d, soltando segurando=%d)",
                     d.verdict, d.clicks, d.clicks_target,
                     d.bounce_events, d.dropouts);
        else {
            snprintf(msg, n, "teste de clique recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v75 click stop verdict=%s clicks=%d/%d bounce=%d dropouts=%d duration=%ums\n",
             d.verdict, d.clicks, d.clicks_target, d.bounce_events,
             d.dropouts, d.duration_ms);
    } else if (!strcmp(action, "cancel")) {
        kbm_v75_cancel(&g_v75_state);
        snprintf(msg, n, "teste de clique cancelado");
    } else if (!strcmp(action, "status")) {
        v75_tick_logged_locked(now);
        KbmV75Diag d;
        kbm_v75_diag(&g_v75_state, 1, &d);
        snprintf(msg, n, "saúde do clique: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v75_lock);
    return rc;
}
/* v76 summary/command: start/stop/cancel/status. Read-only: the
 * verdict never adds a scroll filter. Auto-conclude is driven
 * by tick on summary/status/feed, and logged once. */
static void v76_ensure_locked(void) {
    if (!g_v76_state_init) {
        kbm_v76_init(&g_v76_state);
        g_v76_state_init = 1;
    }
}
static void v76_tick_logged_locked(uint64_t now) {
    KbmV76Phase before = g_v76_state.phase;
    kbm_v76_tick(&g_v76_state, now);
    if (before != g_v76_state.phase &&
        (g_v76_state.phase == KBM_V76_DONE ||
         g_v76_state.phase == KBM_V76_REFUSED)) {
        KbmV76Diag d;
        kbm_v76_diag(&g_v76_state, 1, &d);
        KLOG("v76 scroll auto verdict=%s steps=%d+%d/%d reverse=%d burst=%d multi=%d max_step=%d min_gap=%ums duration=%ums\n",
             d.verdict, d.steps_leg1, d.steps_leg2, d.steps_target,
             d.reverse_events, d.burst_events, d.multi_reports,
             d.max_step, d.min_gap_ms, d.duration_ms);
    }
}
static void api_v76_summary(void *u, KbmV76Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v76_lock);
    v76_ensure_locked();
    v76_tick_logged_locked(mono_ns());
    KbmV76State copy = g_v76_state;
    pthread_mutex_unlock(&g_v76_lock);
    kbm_v76_diag(&copy, 1, out);
}
static int api_v76_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    uint64_t now = mono_ns();
    pthread_mutex_lock(&g_v76_lock);
    v76_ensure_locked();
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v76_start(&g_v76_state, now);
        snprintf(msg, n, "teste da roda iniciado: gire devagar (1 estalo por segundo), 10 estalos num sentido e depois 10 de volta no sentido contrário, sem apertar botão");
        KLOG("v76 scroll start\n");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v76_stop(&g_v76_state, now);
        KbmV76Diag d;
        kbm_v76_diag(&g_v76_state, 1, &d);
        if (ok)
            snprintf(msg, n, "saúde da roda: %s (%d+%d/%d estalos, para trás=%d, extras=%d)",
                     d.verdict, d.steps_leg1, d.steps_leg2,
                     d.steps_target, d.reverse_events,
                     d.burst_events + d.multi_reports);
        else {
            snprintf(msg, n, "teste da roda recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v76 scroll stop verdict=%s steps=%d+%d/%d reverse=%d burst=%d multi=%d duration=%ums\n",
             d.verdict, d.steps_leg1, d.steps_leg2, d.steps_target,
             d.reverse_events, d.burst_events, d.multi_reports,
             d.duration_ms);
    } else if (!strcmp(action, "cancel")) {
        kbm_v76_cancel(&g_v76_state);
        snprintf(msg, n, "teste da roda cancelado");
    } else if (!strcmp(action, "status")) {
        v76_tick_logged_locked(now);
        KbmV76Diag d;
        kbm_v76_diag(&g_v76_state, 1, &d);
        snprintf(msg, n, "saúde da roda: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v76_lock);
    return rc;
}

/* v77 summary/command: start/stop/cancel/status. Read-only: the
 * verdict never adds a debounce filter. Auto-conclude is driven
 * by tick on summary/status/feed, and logged once. */
static void v77_ensure_locked(void) {
    if (!g_v77_state_init) {
        kbm_v77_init(&g_v77_state);
        g_v77_state_init = 1;
    }
}
static void v77_tick_logged_locked(uint64_t now) {
    KbmV77Phase before = g_v77_state.phase;
    kbm_v77_tick(&g_v77_state, now);
    if (before != g_v77_state.phase &&
        (g_v77_state.phase == KBM_V77_DONE ||
         g_v77_state.phase == KBM_V77_REFUSED)) {
        KbmV77Diag d;
        kbm_v77_diag(&g_v77_state, 1, &d);
        KLOG("v77 aim auto verdict=%s clicks=%d/%d bounce=%d dropouts=%d max_gap=%ums min_gap=%ums press=%u..%ums duration=%ums\n",
             d.verdict, d.clicks, d.clicks_target, d.bounce_events,
             d.dropouts, d.dropout_max_gap_ms, d.min_gap_ms,
             d.press_min_ms, d.press_max_ms, d.duration_ms);
    }
}
static void api_v77_summary(void *u, KbmV77Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v77_lock);
    v77_ensure_locked();
    v77_tick_logged_locked(mono_ns());
    KbmV77State copy = g_v77_state;
    pthread_mutex_unlock(&g_v77_lock);
    kbm_v77_diag(&copy, 1, out);
}
static int api_v77_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    uint64_t now = mono_ns();
    pthread_mutex_lock(&g_v77_lock);
    v77_ensure_locked();
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v77_start(&g_v77_state, now);
        snprintf(msg, n, "teste do botão de mirar iniciado: segure o botão direito por uns 3 segundos (como mirando), solte e clique com o direito 10 vezes devagar (1 por segundo)");
        KLOG("v77 aim start\n");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v77_stop(&g_v77_state, now);
        KbmV77Diag d;
        kbm_v77_diag(&g_v77_state, 1, &d);
        if (ok)
            snprintf(msg, n, "saúde do botão de mirar: %s (%d/%d cliques, extras=%d, soltando segurando=%d)",
                     d.verdict, d.clicks, d.clicks_target,
                     d.bounce_events, d.dropouts);
        else {
            snprintf(msg, n, "teste do botão de mirar recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v77 aim stop verdict=%s clicks=%d/%d bounce=%d dropouts=%d duration=%ums\n",
             d.verdict, d.clicks, d.clicks_target, d.bounce_events,
             d.dropouts, d.duration_ms);
    } else if (!strcmp(action, "cancel")) {
        kbm_v77_cancel(&g_v77_state);
        snprintf(msg, n, "teste do botão de mirar cancelado");
    } else if (!strcmp(action, "status")) {
        v77_tick_logged_locked(now);
        KbmV77Diag d;
        kbm_v77_diag(&g_v77_state, 1, &d);
        snprintf(msg, n, "saúde do botão de mirar: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v77_lock);
    return rc;
}

/* v78 summary/command: start/stop/cancel/status. Read-only: the
 * verdict never adds a compensation filter. Auto-conclude is
 * driven by tick on summary/status/feed, and logged once. */
static void v78_ensure_locked(void) {
    if (!g_v78_state_init) {
        kbm_v78_init(&g_v78_state);
        g_v78_state_init = 1;
    }
}
static void v78_tick_logged_locked(uint64_t now) {
    KbmV78Phase before = g_v78_state.phase;
    kbm_v78_tick(&g_v78_state, now);
    if (before != g_v78_state.phase &&
        (g_v78_state.phase == KBM_V78_DONE ||
         g_v78_state.phase == KBM_V78_REFUSED)) {
        KbmV78Diag d;
        kbm_v78_diag(&g_v78_state, 1, &d);
        KLOG("v78 flick auto verdict=%s flicks=%d/%d clip=%d/%d reversals=%d slow=%d peak=%d best_cps=%d duration=%ums\n",
             d.verdict, d.flicks, d.flicks_target, d.clip_reports,
             d.clip_flicks, d.reversal_events, d.slow_flicks,
             d.peak_report, d.best_cps, d.duration_ms);
    }
}
static void api_v78_summary(void *u, KbmV78Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v78_lock);
    v78_ensure_locked();
    v78_tick_logged_locked(mono_ns());
    KbmV78State copy = g_v78_state;
    pthread_mutex_unlock(&g_v78_lock);
    kbm_v78_diag(&copy, 1, out);
}
static int api_v78_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    uint64_t now = mono_ns();
    pthread_mutex_lock(&g_v78_lock);
    v78_ensure_locked();
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v78_start(&g_v78_state, now);
        snprintf(msg, n, "teste de flick rápido iniciado: faça 5 flicks horizontais rápidos (pode ir e voltar), com uma pausa curta entre eles");
        KLOG("v78 flick start\n");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v78_stop(&g_v78_state, now);
        KbmV78Diag d;
        kbm_v78_diag(&g_v78_state, 1, &d);
        if (ok)
            snprintf(msg, n, "flick rápido: %s (%d/%d flicks, teto=%d reports em %d flicks, inversões=%d)",
                     d.verdict, d.flicks, d.flicks_target,
                     d.clip_reports, d.clip_flicks,
                     d.reversal_events);
        else {
            snprintf(msg, n, "teste de flick rápido recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v78 flick stop verdict=%s flicks=%d/%d clip=%d/%d reversals=%d duration=%ums\n",
             d.verdict, d.flicks, d.flicks_target, d.clip_reports,
             d.clip_flicks, d.reversal_events, d.duration_ms);
    } else if (!strcmp(action, "cancel")) {
        kbm_v78_cancel(&g_v78_state);
        snprintf(msg, n, "teste de flick rápido cancelado");
    } else if (!strcmp(action, "status")) {
        v78_tick_logged_locked(now);
        KbmV78Diag d;
        kbm_v78_diag(&g_v78_state, 1, &d);
        snprintf(msg, n, "flick rápido: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v78_lock);
    return rc;
}

/* v79 summary/command: start/stop/cancel/status. Read-only: the
 * verdict never adds a keyboard debounce. Auto-conclude is
 * driven by tick on summary/status/feed, and logged once. */
static void v79_ensure_locked(void) {
    if (!g_v79_state_init) {
        kbm_v79_init(&g_v79_state);
        g_v79_state_init = 1;
    }
}
static void v79_tick_logged_locked(uint64_t now) {
    KbmV79Phase before = g_v79_state.phase;
    kbm_v79_tick(&g_v79_state, now);
    if (before != g_v79_state.phase &&
        (g_v79_state.phase == KBM_V79_DONE ||
         g_v79_state.phase == KBM_V79_REFUSED)) {
        KbmV79Diag d;
        kbm_v79_diag(&g_v79_state, 1, &d);
        KLOG("v79 key auto verdict=%s taps=%d/%d chatter=%d dropouts=%d duration=%ums\n",
             d.verdict, d.taps, d.taps_target, d.chatter_events,
             d.dropouts, d.duration_ms);
    }
}
static void api_v79_summary(void *u, KbmV79Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v79_lock);
    v79_ensure_locked();
    v79_tick_logged_locked(mono_ns());
    KbmV79State copy = g_v79_state;
    pthread_mutex_unlock(&g_v79_lock);
    kbm_v79_diag(&copy, 1, out);
}
static int api_v79_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    uint64_t now = mono_ns();
    pthread_mutex_lock(&g_v79_lock);
    v79_ensure_locked();
    int rc = 0;
    if (!strcmp(action, "start")) {
        rc = kbm_v79_start(&g_v79_state, now);
        snprintf(msg, n, "teste do teclado iniciado: segure o W por uns 3 segundos, solte e toque o W 10 vezes devagar (1 por segundo), só o W");
        KLOG("v79 key start\n");
    } else if (!strcmp(action, "stop")) {
        int ok = kbm_v79_stop(&g_v79_state, now);
        KbmV79Diag d;
        kbm_v79_diag(&g_v79_state, 1, &d);
        if (ok)
            snprintf(msg, n, "teclado W: %s (%d/%d toques, extras=%d, soltando segurando=%d)",
                     d.verdict, d.taps, d.taps_target,
                     d.chatter_events, d.dropouts);
        else {
            snprintf(msg, n, "teste do teclado recusado (%s): %s",
                     d.verdict, d.next_action_pt);
            rc = -1;
        }
        KLOG("v79 key stop verdict=%s taps=%d/%d chatter=%d dropouts=%d duration=%ums\n",
             d.verdict, d.taps, d.taps_target, d.chatter_events,
             d.dropouts, d.duration_ms);
    } else if (!strcmp(action, "cancel")) {
        kbm_v79_cancel(&g_v79_state);
        snprintf(msg, n, "teste do teclado cancelado");
    } else if (!strcmp(action, "status")) {
        v79_tick_logged_locked(now);
        KbmV79Diag d;
        kbm_v79_diag(&g_v79_state, 1, &d);
        snprintf(msg, n, "teclado W: %s; %s",
                 d.verdict, d.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: start, stop, cancel ou status");
        rc = -1;
    }
    pthread_mutex_unlock(&g_v79_lock);
    return rc;
}
static int save_config(void); /* v73: returns 1 saved, 0 failed (dirty kept) */
/* v71 summary/command: on/off/status. Default off; turning off
 * releases held counts on the next flush, nothing is dropped. */
static void api_v71_summary(void *u, KbmV71Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v71_lock);
    if (!g_v71_state_init) {
        kbm_v71_init(&g_v71_state);
        g_v71_state_init = 1;
    }
    KbmV71State copy = g_v71_state;
    pthread_mutex_unlock(&g_v71_lock);
    kbm_v71_diag(&copy, 1, out);
}
static int api_v71_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    int want = -1; /* v73: -1 status/invalid, 0 off, 1 on */
    pthread_mutex_lock(&g_v71_lock);
    if (!g_v71_state_init) {
        kbm_v71_init(&g_v71_state);
        g_v71_state_init = 1;
    }
    if (!g_v73_state_init) {
        kbm_v73_init(&g_v73_state, g_v71_state.enabled);
        g_v73_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v71_set_enabled(&g_v71_state, 1);
        kbm_v73_set_live(&g_v73_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v71_set_enabled(&g_v71_state, 0);
        kbm_v73_set_live(&g_v73_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV73Diag d73;
        kbm_v73_diag(&g_v73_state, 1, &d73);
        snprintf(msg, n, "anti-judder: %s; %s", d73.verdict,
                 d73.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int enabled_now = g_v71_state.enabled;
    pthread_mutex_unlock(&g_v71_lock);
    if (rc == 0 && want >= 0) {
        /* v73: remember the choice across boots. Locks taken
         * sequentially, never nested: g_lock for the config,
         * then g_v71_lock to record the save outcome. A failed
         * save stays save_pending and the dirty loop retries. */
        pthread_mutex_lock(&g_lock);
        g_cfg.anti_judder = want;
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v73 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v71_lock);
            kbm_v73_record_save(&g_v73_state, 0);
            pthread_mutex_unlock(&g_v71_lock);
        }
        if (want && saved)
            snprintf(msg, n, "anti-judder LIGADO e salvo: lote do mouse espalhado entre batimentos, counts conservados, flick sem atraso; volta ligado no próximo boot");
        else if (want)
            snprintf(msg, n, "anti-judder LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "anti-judder DESLIGADO e salvo: mira crua 1:1 de volta, também no próximo boot");
        else
            snprintf(msg, n, "anti-judder DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v71 anti-judder action=%s enabled=%d\n", action, enabled_now);
    return rc;
}
/* v73 summary: saved vs live anti-judder preference. */
static void api_v73_summary(void *u, KbmV73Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v71_lock);
    if (!g_v73_state_init) {
        kbm_v73_init(&g_v73_state, g_v71_state_init ? g_v71_state.enabled : 0);
        g_v73_state_init = 1;
    }
    KbmV73State copy = g_v73_state;
    pthread_mutex_unlock(&g_v71_lock);
    kbm_v73_diag(&copy, 1, out);
}
/* v86 summary: saved vs live TV-readable preference. */
static void api_v86_summary(void *u, KbmV86Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v86_lock);
    if (!g_v86_state_init) {
        kbm_v86_init(&g_v86_state, 0);
        g_v86_state_init = 1;
    }
    KbmV86State copy = g_v86_state;
    pthread_mutex_unlock(&g_v86_lock);
    kbm_v86_diag(&copy, 1, out);
}
/* v86 command: on/off/status, token-gated in kbm_api.c.
 * Display only; the choice is saved like v73. */
static int api_v86_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v86_lock);
    if (!g_v86_state_init) {
        kbm_v86_init(&g_v86_state, 0);
        g_v86_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v86_set_live(&g_v86_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v86_set_live(&g_v86_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV86Diag d86;
        kbm_v86_diag(&g_v86_state, 1, &d86);
        snprintf(msg, n, "modo TV legível: %s; %s", d86.verdict,
                 d86.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v86_state.live;
    pthread_mutex_unlock(&g_v86_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v73). */
        pthread_mutex_lock(&g_lock);
        g_cfg.tv_readable = want;
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v86 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v86_lock);
            kbm_v86_record_save(&g_v86_state, 0);
            pthread_mutex_unlock(&g_v86_lock);
        }
        if (want && saved)
            snprintf(msg, n, "modo TV legível LIGADO e salvo: fonte grande e alto contraste nesta tela e no próximo boot");
        else if (want)
            snprintf(msg, n, "modo TV legível LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "modo TV legível DESLIGADO e salvo: tela igual à v85, também no próximo boot");
        else
            snprintf(msg, n, "modo TV legível DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v86 tv-readable action=%s live=%d\n", action, live_now);
    return rc;
}
/* v87 summary: saved vs live toggle-aim preference plus the
 * engine latch. Runs under the API lock (g_lock), so reading
 * g_engine here is safe; the preference copy takes its own
 * lock briefly, same shape as v86. */
static void api_v87_summary(void *u, KbmV87Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v87_lock);
    if (!g_v87_state_init) {
        kbm_v87_init(&g_v87_state, 0);
        g_v87_state_init = 1;
    }
    KbmV87State copy = g_v87_state;
    pthread_mutex_unlock(&g_v87_lock);
    kbm_v87_diag(&copy, 1, g_engine.aim_latched,
                 kbm_is_down(&g_engine, KBM_KEY_MOUSE2),
                 g_engine.aim_latch_presses,
                 g_engine.aim_latch_resets, out);
}
/* v87 command: on/off/status, token-gated in kbm_api.c.
 * The engine flag flips under g_lock and any latch/held RMB
 * is cleared, so changing the preference mid-hold never
 * reinterprets the hold; the choice is saved like v86. */
static int api_v87_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v87_lock);
    if (!g_v87_state_init) {
        kbm_v87_init(&g_v87_state, 0);
        g_v87_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v87_set_live(&g_v87_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v87_set_live(&g_v87_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV87Diag d87;
        kbm_v87_diag(&g_v87_state, 1, 0, 0, 0, 0, &d87);
        snprintf(msg, n, "mirar por toque: %s; %s", d87.verdict,
                 d87.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v87_state.live;
    pthread_mutex_unlock(&g_v87_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v86). */
        pthread_mutex_lock(&g_lock);
        g_cfg.aim_toggle = want;
        g_engine.map.aim_toggle = want;
        kbm_aim_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v87 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v87_lock);
            kbm_v87_record_save(&g_v87_state, 0);
            pthread_mutex_unlock(&g_v87_lock);
        }
        if (want && saved)
            snprintf(msg, n, "mirar por toque LIGADO e salvo: um toque no botão direito mira, outro solta, também no próximo boot");
        else if (want)
            snprintf(msg, n, "mirar por toque LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "mirar por toque DESLIGADO e salvo: segurar o botão direito mira, também no próximo boot");
        else
            snprintf(msg, n, "mirar por toque DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v87 aim-toggle action=%s live=%d\n", action, live_now);
    return rc;
}
/* v88 summary: saved vs live toggle-sprint preference plus the
 * engine latch. Runs under the API lock (g_lock), so reading
 * g_engine here is safe; the preference copy takes its own
 * lock briefly, same shape as v86. */
static void api_v88_summary(void *u, KbmV88Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v88_lock);
    if (!g_v88_state_init) {
        kbm_v88_init(&g_v88_state, 0);
        g_v88_state_init = 1;
    }
    KbmV88State copy = g_v88_state;
    pthread_mutex_unlock(&g_v88_lock);
    kbm_v88_diag(&copy, 1, g_engine.sprint_latched,
                 kbm_is_down(&g_engine, KBM_KEY_LSHIFT) ||
                 kbm_is_down(&g_engine, 0xE5),
                 g_engine.sprint_latch_presses,
                 g_engine.sprint_latch_resets, out);
}
/* v88 command: on/off/status, token-gated in kbm_api.c.
 * The engine flag flips under g_lock and any latch/held Shift
 * is cleared, so changing the preference mid-hold never
 * reinterprets the hold; the choice is saved like v86. */
static int api_v88_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v88_lock);
    if (!g_v88_state_init) {
        kbm_v88_init(&g_v88_state, 0);
        g_v88_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v88_set_live(&g_v88_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v88_set_live(&g_v88_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV88Diag d88;
        kbm_v88_diag(&g_v88_state, 1, 0, 0, 0, 0, &d88);
        snprintf(msg, n, "correr por toque: %s; %s", d88.verdict,
                 d88.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v88_state.live;
    pthread_mutex_unlock(&g_v88_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v86). */
        pthread_mutex_lock(&g_lock);
        g_cfg.sprint_toggle = want;
        g_engine.map.sprint_toggle = want;
        kbm_sprint_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v88 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v88_lock);
            kbm_v88_record_save(&g_v88_state, 0);
            pthread_mutex_unlock(&g_v88_lock);
        }
        if (want && saved)
            snprintf(msg, n, "correr por toque LIGADO e salvo: um toque no Shift corre, outro solta, também no próximo boot");
        else if (want)
            snprintf(msg, n, "correr por toque LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "correr por toque DESLIGADO e salvo: segurar o Shift corre, também no próximo boot");
        else
            snprintf(msg, n, "correr por toque DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v88 sprint-toggle action=%s live=%d\n", action, live_now);
    return rc;
}
/* v89 summary: saved vs live toggle-walk preference plus the
 * engine latch. Runs under the API lock (g_lock), so reading
 * g_engine here is safe; the preference copy takes its own
 * lock briefly, same shape as v88. */
static void api_v89_summary(void *u, KbmV89Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v89_lock);
    if (!g_v89_state_init) {
        kbm_v89_init(&g_v89_state, 0);
        g_v89_state_init = 1;
    }
    KbmV89State copy = g_v89_state;
    pthread_mutex_unlock(&g_v89_lock);
    kbm_v89_diag(&copy, 1, g_engine.walk_latched,
                 kbm_is_down(&g_engine, KBM_KEY_W),
                 g_engine.walk_latch_presses,
                 g_engine.walk_latch_resets,
                 g_engine.walk_latch_cancels, out);
}
/* v89 command: on/off/status, token-gated in kbm_api.c.
 * The engine flag flips under g_lock and any latch/held W
 * is cleared, so changing the preference mid-hold never
 * reinterprets the hold; the choice is saved like v88. */
static int api_v89_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v89_lock);
    if (!g_v89_state_init) {
        kbm_v89_init(&g_v89_state, 0);
        g_v89_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v89_set_live(&g_v89_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v89_set_live(&g_v89_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV89Diag d89;
        kbm_v89_diag(&g_v89_state, 1, 0, 0, 0, 0, 0, &d89);
        snprintf(msg, n, "andar por toque: %s; %s", d89.verdict,
                 d89.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v89_state.live;
    pthread_mutex_unlock(&g_v89_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v88). */
        pthread_mutex_lock(&g_lock);
        g_cfg.walk_toggle = want;
        g_engine.map.walk_toggle = want;
        kbm_walk_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v89 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v89_lock);
            kbm_v89_record_save(&g_v89_state, 0);
            pthread_mutex_unlock(&g_v89_lock);
        }
        if (want && saved)
            snprintf(msg, n, "andar por toque LIGADO e salvo: um toque no W anda, outro toque ou o S para, também no próximo boot");
        else if (want)
            snprintf(msg, n, "andar por toque LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "andar por toque DESLIGADO e salvo: segurar o W anda, também no próximo boot");
        else
            snprintf(msg, n, "andar por toque DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v89 walk-toggle action=%s live=%d\n", action, live_now);
    return rc;
}
/* v90 summary: saved vs live toggle-crouch preference plus the
 * engine latch. Runs under the API lock (g_lock), so reading
 * g_engine here is safe; the preference copy takes its own
 * lock briefly, same shape as v88. */
static void api_v90_summary(void *u, KbmV90Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v90_lock);
    if (!g_v90_state_init) {
        kbm_v90_init(&g_v90_state, 0);
        g_v90_state_init = 1;
    }
    KbmV90State copy = g_v90_state;
    pthread_mutex_unlock(&g_v90_lock);
    kbm_v90_diag(&copy, 1, g_engine.crouch_latched,
                 kbm_is_down(&g_engine, KBM_KEY_LCTRL) ||
                 kbm_is_down(&g_engine, 0xE4),
                 g_engine.crouch_latch_presses,
                 g_engine.crouch_latch_resets,
                 g_engine.crouch_latch_cancels, out);
}
/* v90 command: on/off/status, token-gated in kbm_api.c.
 * The engine flag flips under g_lock and any latch/held Ctrl
 * is cleared, so changing the preference mid-hold never
 * reinterprets the hold; the choice is saved like v88. */
static int api_v90_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v90_lock);
    if (!g_v90_state_init) {
        kbm_v90_init(&g_v90_state, 0);
        g_v90_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v90_set_live(&g_v90_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v90_set_live(&g_v90_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV90Diag d89;
        kbm_v90_diag(&g_v90_state, 1, 0, 0, 0, 0, 0, &d89);
        snprintf(msg, n, "agachar por toque: %s; %s", d89.verdict,
                 d89.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v90_state.live;
    pthread_mutex_unlock(&g_v90_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v88). */
        pthread_mutex_lock(&g_lock);
        g_cfg.crouch_toggle = want;
        g_engine.map.crouch_toggle = want;
        kbm_crouch_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v90 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v90_lock);
            kbm_v90_record_save(&g_v90_state, 0);
            pthread_mutex_unlock(&g_v90_lock);
        }
        if (want && saved)
            snprintf(msg, n, "agachar por toque LIGADO e salvo: um toque no Ctrl agacha, outro toque levanta, também no próximo boot");
        else if (want)
            snprintf(msg, n, "agachar por toque LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "agachar por toque DESLIGADO e salvo: segurar o Ctrl agacha, também no próximo boot");
        else
            snprintf(msg, n, "agachar por toque DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v90 crouch-toggle action=%s live=%d\n", action, live_now);
    return rc;
}
/* v91 summary: saved vs live toggle-weapon-wheel preference plus the
 * engine latch. Runs under the API lock (g_lock), so reading
 * g_engine here is safe; the preference copy takes its own
 * lock briefly, same shape as v90. */
static void api_v91_summary(void *u, KbmV91Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v91_lock);
    if (!g_v91_state_init) {
        kbm_v91_init(&g_v91_state, 0);
        g_v91_state_init = 1;
    }
    KbmV91State copy = g_v91_state;
    pthread_mutex_unlock(&g_v91_lock);
    kbm_v91_diag(&copy, 1, g_engine.wheel_latched,
                 kbm_is_down(&g_engine, KBM_KEY_TAB),
                 g_engine.wheel_latch_presses,
                 g_engine.wheel_latch_resets,
                 g_engine.wheel_latch_cancels, out);
}
/* v91 command: on/off/status, token-gated in kbm_api.c.
 * The engine flag flips under g_lock and any latch/held Tab
 * is cleared, so changing the preference mid-hold never
 * reinterprets the hold; the choice is saved like v90. */
static int api_v91_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v91_lock);
    if (!g_v91_state_init) {
        kbm_v91_init(&g_v91_state, 0);
        g_v91_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v91_set_live(&g_v91_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v91_set_live(&g_v91_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV91Diag d91;
        kbm_v91_diag(&g_v91_state, 1, 0, 0, 0, 0, 0, &d91);
        snprintf(msg, n, "roda de armas por toque: %s; %s", d91.verdict,
                 d91.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v91_state.live;
    pthread_mutex_unlock(&g_v91_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v88). */
        pthread_mutex_lock(&g_lock);
        g_cfg.weapon_wheel_toggle = want;
        g_engine.map.weapon_wheel_toggle = want;
        kbm_weapon_wheel_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v91 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v91_lock);
            kbm_v91_record_save(&g_v91_state, 0);
            pthread_mutex_unlock(&g_v91_lock);
        }
        if (want && saved)
            snprintf(msg, n, "roda de armas por toque LIGADO e salvo: um toque no Tab abre a roda, outro toque fecha, também no próximo boot");
        else if (want)
            snprintf(msg, n, "roda de armas por toque LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "roda de armas por toque DESLIGADO e salvo: segurar o Tab abre a roda, também no próximo boot");
        else
            snprintf(msg, n, "roda de armas por toque DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v91 weapon-wheel-toggle action=%s live=%d\n", action, live_now);
    return rc;
}
/* v92 summary: saved vs live toggle-cruise preference plus the
 * engine latch. Runs under the API lock (g_lock), so reading
 * g_engine here is safe; the preference copy takes its own
 * lock briefly, same shape as v90. */
static void api_v92_summary(void *u, KbmV92Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v92_lock);
    if (!g_v92_state_init) {
        kbm_v92_init(&g_v92_state, 0);
        g_v92_state_init = 1;
    }
    KbmV92State copy = g_v92_state;
    pthread_mutex_unlock(&g_v92_lock);
    kbm_v92_diag(&copy, 1, g_engine.cruise_latched,
                 kbm_is_down(&g_engine, KBM_KEY_W),
                 g_engine.cruise_latch_presses,
                 g_engine.cruise_latch_resets,
                 g_engine.cruise_latch_cancels, out);
}
/* v92 command: on/off/status, token-gated in kbm_api.c.
 * The engine flag flips under g_lock and any latch/held W
 * is cleared, so changing the preference mid-hold never
 * reinterprets the hold; the choice is saved like v90. */
static int api_v92_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v92_lock);
    if (!g_v92_state_init) {
        kbm_v92_init(&g_v92_state, 0);
        g_v92_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v92_set_live(&g_v92_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v92_set_live(&g_v92_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV92Diag d92;
        kbm_v92_diag(&g_v92_state, 1, 0, 0, 0, 0, 0, &d92);
        snprintf(msg, n, "acelerar por toque: %s; %s", d92.verdict,
                 d92.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v92_state.live;
    pthread_mutex_unlock(&g_v92_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v88). */
        pthread_mutex_lock(&g_lock);
        g_cfg.cruise_toggle = want;
        g_engine.map.cruise_toggle = want;
        kbm_cruise_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v92 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v92_lock);
            kbm_v92_record_save(&g_v92_state, 0);
            pthread_mutex_unlock(&g_v92_lock);
        }
        if (want && saved)
            snprintf(msg, n, "acelerar por toque LIGADO e salvo: no carro/moto/barco um toque no W trava o acelerador, outro toque ou o freio solta, também no próximo boot");
        else if (want)
            snprintf(msg, n, "acelerar por toque LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "acelerar por toque DESLIGADO e salvo: segurar o W acelera, também no próximo boot");
        else
            snprintf(msg, n, "acelerar por toque DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v92 cruise-toggle action=%s live=%d\n", action, live_now);
    return rc;
}

/* v94 summary: saved vs live toggle-brake preference plus the
 * engine latch. Runs under the API lock (g_lock), so reading
 * g_engine here is safe; the preference copy takes its own
 * lock briefly, same shape as v92. */
static void api_v94_summary(void *u, KbmV94Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v94_lock);
    if (!g_v94_state_init) {
        kbm_v94_init(&g_v94_state, 0);
        g_v94_state_init = 1;
    }
    KbmV94State copy = g_v94_state;
    pthread_mutex_unlock(&g_v94_lock);
    kbm_v94_diag(&copy, 1, g_engine.brake_latched,
                 kbm_is_down(&g_engine, KBM_KEY_S),
                 g_engine.brake_latch_presses,
                 g_engine.brake_latch_resets,
                 g_engine.brake_latch_cancels, out);
}
/* v94 command: on/off/status, token-gated in kbm_api.c.
 * The engine flag flips under g_lock and any latch/held S
 * is cleared, so changing the preference mid-hold never
 * reinterprets the hold; the choice is saved like v92. */
static int api_v94_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1;
    pthread_mutex_lock(&g_v94_lock);
    if (!g_v94_state_init) {
        kbm_v94_init(&g_v94_state, 0);
        g_v94_state_init = 1;
    }
    int rc = 0;
    if (!strcmp(action, "on")) {
        want = 1;
        kbm_v94_set_live(&g_v94_state, 1);
    } else if (!strcmp(action, "off")) {
        want = 0;
        kbm_v94_set_live(&g_v94_state, 0);
    } else if (!strcmp(action, "status")) {
        KbmV94Diag d94;
        kbm_v94_diag(&g_v94_state, 1, 0, 0, 0, 0, 0, &d94);
        snprintf(msg, n, "freio por toque: %s; %s", d94.verdict,
                 d94.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    int live_now = g_v94_state.live;
    pthread_mutex_unlock(&g_v94_lock);
    if (rc == 0 && want >= 0) {
        /* Locks sequential, never nested (same as v92). */
        pthread_mutex_lock(&g_lock);
        g_cfg.brake_toggle = want;
        g_engine.map.brake_toggle = want;
        kbm_brake_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v94 inside */
        if (!saved) {
            pthread_mutex_lock(&g_v94_lock);
            kbm_v94_record_save(&g_v94_state, 0);
            pthread_mutex_unlock(&g_v94_lock);
        }
        if (want && saved)
            snprintf(msg, n, "freio por toque LIGADO e salvo: no carro/moto/barco um toque no S trava o freio/ré, outro toque ou o acelerador solta, também no próximo boot");
        else if (want)
            snprintf(msg, n, "freio por toque LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "freio por toque DESLIGADO e salvo: segurar o S freia, também no próximo boot");
        else
            snprintf(msg, n, "freio por toque DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v94 brake-toggle action=%s live=%d\n", action, live_now);
    return rc;
}

/* v93 summary: preset state over the eight v86-v92+v94
 * preferences. Runs under the API lock (g_lock), so g_cfg
 * holds the live values; each saved value is copied under
 * its own lock briefly, locks sequential never nested. */
static void api_v93_summary(void *u, KbmV93Diag *out) {
    (void)u;
    int live[KBM_V93_COUNT], saved[KBM_V93_COUNT];
    live[KBM_V93_TV] = g_cfg.tv_readable;
    live[KBM_V93_AIM] = g_cfg.aim_toggle;
    live[KBM_V93_SPRINT] = g_cfg.sprint_toggle;
    live[KBM_V93_WALK] = g_cfg.walk_toggle;
    live[KBM_V93_CROUCH] = g_cfg.crouch_toggle;
    live[KBM_V93_WHEEL] = g_cfg.weapon_wheel_toggle;
    live[KBM_V93_CRUISE] = g_cfg.cruise_toggle;
    live[KBM_V93_BRAKE] = g_cfg.brake_toggle;
#define V93_SAVED(idx, ver) do { \
    pthread_mutex_lock(&g_v##ver##_lock); \
    saved[idx] = g_v##ver##_state_init ? g_v##ver##_state.saved \
                                       : live[idx]; \
    pthread_mutex_unlock(&g_v##ver##_lock); } while (0)
    V93_SAVED(KBM_V93_TV, 86);
    V93_SAVED(KBM_V93_AIM, 87);
    V93_SAVED(KBM_V93_SPRINT, 88);
    V93_SAVED(KBM_V93_WALK, 89);
    V93_SAVED(KBM_V93_CROUCH, 90);
    V93_SAVED(KBM_V93_WHEEL, 91);
    V93_SAVED(KBM_V93_CRUISE, 92);
    V93_SAVED(KBM_V93_BRAKE, 94);
#undef V93_SAVED
    kbm_v93_diag(live, saved, 1, out);
}
/* v93 command: on/off/status, token-gated in kbm_api.c.
 * On turns the whole v86-v92+v94 set on, off turns it all
 * off, exactly as pressing each button; every individual
 * preference state is synced and saved through the same
 * atomic config path. Anti-judder and prompt icons are
 * not touched. Locks sequential, never nested. */
static int api_v93_command(void *u, const char *action,
                           int distance_cm_x10, char *msg, size_t n) {
    (void)u; (void)distance_cm_x10;
    if (!action) action = "status";
    int want = -1, rc = 0;
    if (!strcmp(action, "on")) want = 1;
    else if (!strcmp(action, "off")) want = 0;
    else if (!strcmp(action, "status")) {
        KbmV93Diag d93;
        pthread_mutex_lock(&g_lock);
        api_v93_summary(NULL, &d93);
        pthread_mutex_unlock(&g_lock);
        snprintf(msg, n, "preset de acessibilidade: %s (%d de 8); %s",
                 d93.verdict, d93.on_count, d93.next_action_pt);
    } else {
        snprintf(msg, n, "ação inválida: on, off ou status");
        rc = -1;
    }
    if (rc == 0 && want >= 0) {
#define V93_SET_LIVE(ver) do { \
    pthread_mutex_lock(&g_v##ver##_lock); \
    if (!g_v##ver##_state_init) { \
        kbm_v##ver##_init(&g_v##ver##_state, 0); \
        g_v##ver##_state_init = 1; \
    } \
    kbm_v##ver##_set_live(&g_v##ver##_state, want); \
    pthread_mutex_unlock(&g_v##ver##_lock); } while (0)
        V93_SET_LIVE(86);
        V93_SET_LIVE(87);
        V93_SET_LIVE(88);
        V93_SET_LIVE(89);
        V93_SET_LIVE(90);
        V93_SET_LIVE(91);
        V93_SET_LIVE(92);
        V93_SET_LIVE(94);
#undef V93_SET_LIVE
        pthread_mutex_lock(&g_lock);
        g_cfg.tv_readable = want;
        g_cfg.aim_toggle = want;
        g_engine.map.aim_toggle = want;
        kbm_aim_toggle_reset(&g_engine, 1);
        g_cfg.sprint_toggle = want;
        g_engine.map.sprint_toggle = want;
        kbm_sprint_toggle_reset(&g_engine, 1);
        g_cfg.walk_toggle = want;
        g_engine.map.walk_toggle = want;
        kbm_walk_toggle_reset(&g_engine, 1);
        g_cfg.crouch_toggle = want;
        g_engine.map.crouch_toggle = want;
        kbm_crouch_toggle_reset(&g_engine, 1);
        g_cfg.weapon_wheel_toggle = want;
        g_engine.map.weapon_wheel_toggle = want;
        kbm_weapon_wheel_toggle_reset(&g_engine, 1);
        g_cfg.cruise_toggle = want;
        g_engine.map.cruise_toggle = want;
        kbm_cruise_toggle_reset(&g_engine, 1);
        g_cfg.brake_toggle = want;
        g_engine.map.brake_toggle = want;
        kbm_brake_toggle_reset(&g_engine, 1);
        g_cfg_dirty = 1;
        pthread_mutex_unlock(&g_lock);
        int saved = save_config(); /* success syncs v86-v92+v94 inside */
        if (!saved) {
#define V93_SAVE_FAIL(ver) do { \
    pthread_mutex_lock(&g_v##ver##_lock); \
    kbm_v##ver##_record_save(&g_v##ver##_state, 0); \
    pthread_mutex_unlock(&g_v##ver##_lock); } while (0)
            V93_SAVE_FAIL(86);
            V93_SAVE_FAIL(87);
            V93_SAVE_FAIL(88);
            V93_SAVE_FAIL(89);
            V93_SAVE_FAIL(90);
            V93_SAVE_FAIL(91);
            V93_SAVE_FAIL(92);
            V93_SAVE_FAIL(94);
#undef V93_SAVE_FAIL
        }
        if (want && saved)
            snprintf(msg, n, "preset de acessibilidade LIGADO e salvo: TV legível e os 7 por toque ligados, também no próximo boot");
        else if (want)
            snprintf(msg, n, "preset de acessibilidade LIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
        else if (saved)
            snprintf(msg, n, "preset de acessibilidade DESLIGADO e salvo: segurar as teclas igual à v93, também no próximo boot");
        else
            snprintf(msg, n, "preset de acessibilidade DESLIGADO agora, mas salvar falhou; a LUNA tenta de novo sozinha");
    }
    if (rc == 0)
        KLOG("v93 accesspreset action=%s want=%d\n", action, want);
    return rc;
}
/* v72 summary: adaptive interval state (read-only). */
static void api_v72_summary(void *u, KbmV72Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v72_lock);
    if (!g_v72_state_init) {
        kbm_v72_init(&g_v72_state);
        g_v72_state_init = 1;
    }
    KbmV72State copy = g_v72_state;
    pthread_mutex_unlock(&g_v72_lock);
    kbm_v72_diag(&copy, 1, out);
}
/* v48 diagnostics snapshot from the scanner-published state. */
static void v48_diag_snapshot(KbmV48Diag *out) {
    pthread_mutex_lock(&g_v48_lock);
    if (g_v48_state_init) {
        KbmV48State copy = g_v48_state;
        pthread_mutex_unlock(&g_v48_lock);
        kbm_v48_diag(&copy, out);
        return;
    }
    pthread_mutex_unlock(&g_v48_lock);
    kbm_v48_diag(NULL, out);
}
static void api_v48_summary(void *u, KbmV48Diag *out) {
    (void)u;
    v48_diag_snapshot(out);
}
/* v49 diagnostics snapshot from the worker-published state. */
static void v49_diag_snapshot(KbmV49Diag *out) {
    pthread_mutex_lock(&g_v49_lock);
    if (g_v49_state_init) {
        KbmV49State copy = g_v49_state;
        pthread_mutex_unlock(&g_v49_lock);
        kbm_v49_diag(&copy, out);
        return;
    }
    pthread_mutex_unlock(&g_v49_lock);
    kbm_v49_diag(NULL, out);
}
static void api_v49_summary(void *u, KbmV49Diag *out) {
    (void)u;
    v49_diag_snapshot(out);
}
static void v50_diag_snapshot(KbmV50Diag *out) {
    pthread_mutex_lock(&g_v50_lock);
    if (g_v50_state_init) {
        KbmV50State copy = g_v50_state;
        pthread_mutex_unlock(&g_v50_lock);
        kbm_v50_diag(&copy, out);
        return;
    }
    pthread_mutex_unlock(&g_v50_lock);
    kbm_v50_diag(NULL, out);
}
static void api_v50_summary(void *u, KbmV50Diag *out) {
    (void)u;
    v50_diag_snapshot(out);
}
/* v53 reader: bounded open/read/close only (imports already used
 * by the bridge since long before v53; no new symbol, no E04). */
static KbmV53ReadResult v53_read_file(void *ctx, const char *path,
                                      char *buf, size_t cap,
                                      size_t *len_out) {
    (void)ctx;
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        if (errno == ENOENT || errno == ENOTDIR)
            return KBM_V53_READ_NOT_FOUND;
        if (errno == EACCES || errno == EPERM)
            return KBM_V53_READ_DENIED;
        return KBM_V53_READ_IO_ERROR;
    }
    size_t total = 0;
    for (;;) {
        if (total == cap) {
            char extra;
            ssize_t r = read(fd, &extra, 1);
            close(fd);
            if (r > 0) return KBM_V53_READ_TOO_BIG;
            if (r < 0 && errno != EINTR) return KBM_V53_READ_IO_ERROR;
            if (r < 0) { /* EINTR at cap: treat as complete */ }
            break;
        }
        ssize_t r = read(fd, buf + total, cap - total);
        if (r < 0) {
            if (errno == EINTR) continue;
            close(fd);
            return KBM_V53_READ_IO_ERROR;
        }
        if (r == 0) break;
        total += (size_t)r;
    }
    close(fd);
    if (!total) return KBM_V53_READ_EMPTY;
    *len_out = total;
    return KBM_V53_READ_OK;
}
static void api_v53_summary(void *u, KbmV53Diag *out) {
    (void)u;
    pthread_mutex_lock(&g_v53_lock);
    if (g_v53_init) *out = g_v53_collector.diag;
    else kbm_v53_diag_default(out);
    pthread_mutex_unlock(&g_v53_lock);
}
static void api_v54_summary(void *u, KbmV54Diag *out) {
    (void)u;
    gta6_v54_summary(out);
}
static void api_v55_summary(void *u, KbmV55Diag *out) {
    (void)u;
    gta6_v55_summary(out);
}
static void api_v56_summary(void *u, KbmV56Diag *out) {
    (void)u;
    gta6_v56_summary(out);
}
static void api_v57_summary(void *u, KbmV57Diag *out) {
    (void)u;
    gta6_v57_summary(out);
}
static void api_v58_summary(void *u, KbmV58Diag *out) {
    (void)u;
    gta6_v58_summary(out);
}
static void api_v60_summary(void *u, KbmV60ProbeDiag *out) {
    (void)u;
    pthread_mutex_lock(&g_v60_lock);
    if (g_v60_init) *out = g_v60_probe;
    else kbm_v60_probe_default(out);
    pthread_mutex_unlock(&g_v60_lock);
}
/* v64 persistent combo baseline store. Called with the API
 * lock held (load once, save rarely); takes no lock itself.
 * Only open/read/write/close/rename/unlink/mkdir/fsync, all
 * already imported by the payload (fsync via profiles_io):
 * no new symbol, no E04. A corrupt record is reported, never
 * deleted or overwritten here. */
static int api_v64_baseline_load(void *u, char *buf, size_t cap,
                                 size_t *len_out) {
    (void)u;
    if (!buf || !cap || !len_out) return KBM_V64_LOAD_IO_ERROR;
    int fd = open(KBM_COMBO_BASELINE, O_RDONLY);
    if (fd < 0) {
        if (errno == ENOENT || errno == ENOTDIR)
            return KBM_V64_LOAD_NOT_FOUND;
        KLOG("v64 baseline load open errno=%d\n", errno);
        return KBM_V64_LOAD_IO_ERROR;
    }
    size_t total = 0;
    for (;;) {
        if (total == cap) {
            char extra;
            ssize_t r = read(fd, &extra, 1);
            close(fd);
            if (r > 0) return KBM_V64_LOAD_TOO_BIG;
            if (r < 0 && errno != EINTR)
                return KBM_V64_LOAD_IO_ERROR;
            break;
        }
        ssize_t r = read(fd, buf + total, cap - total);
        if (r < 0) {
            if (errno == EINTR) continue;
            KLOG("v64 baseline load read errno=%d\n", errno);
            close(fd);
            return KBM_V64_LOAD_IO_ERROR;
        }
        if (r == 0) break;
        total += (size_t)r;
    }
    close(fd);
    *len_out = total;
    KLOG("v64 baseline loaded %zu bytes from %s\n", total,
         KBM_COMBO_BASELINE);
    return KBM_V64_LOAD_LOADED;
}
static int api_v64_baseline_save(void *u, const char *data,
                                 size_t len) {
    (void)u;
    if (!data || !len || len >= KBM_V64_RECORD_MAX) return -1;
    mkdir(KBM_CFG_DIR, 0755);
    int fd = open(KBM_COMBO_BASELINE ".tmp",
                  O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        KLOG("v64 baseline save open errno=%d\n", errno);
        return -1;
    }
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, data + off, len - off);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) {
            KLOG("v64 baseline save write errno=%d\n", errno);
            close(fd);
            unlink(KBM_COMBO_BASELINE ".tmp");
            return -1;
        }
        off += (size_t)w;
    }
    fsync(fd);
    if (close(fd) != 0 ||
        rename(KBM_COMBO_BASELINE ".tmp",
               KBM_COMBO_BASELINE) != 0) {
        KLOG("v64 baseline save rename errno=%d\n", errno);
        unlink(KBM_COMBO_BASELINE ".tmp");
        return -1;
    }
    KLOG("v64 baseline saved %zu bytes to %s\n", len,
         KBM_COMBO_BASELINE);
    return 0;
}
/* v65 quarantine: rename a corrupt/unreadable baseline record
 * aside, never delete or overwrite it (evidence preserved).
 * First free name wins: .corrupt, .corrupt-2, ... .corrupt-9.
 * Only open/close/rename/snprintf, already imported. Called
 * with the API lock held, only after the code-bound human
 * confirmation in kbm_v65 matched this exact record. */
static int api_v65_baseline_quarantine(void *u, char *msg,
                                       size_t n) {
    (void)u;
    char dst[256];
    for (int i = 1; i <= 9; i++) {
        if (i == 1)
            snprintf(dst, sizeof dst, "%s.corrupt",
                     KBM_COMBO_BASELINE);
        else
            snprintf(dst, sizeof dst, "%s.corrupt-%d",
                     KBM_COMBO_BASELINE, i);
        int fd = open(dst, O_RDONLY);
        if (fd >= 0) { close(fd); continue; }
        if (errno != ENOENT && errno != ENOTDIR) {
            KLOG("v65 quarantine probe errno=%d\n", errno);
            if (msg && n)
                snprintf(msg, n, "não foi possível guardar o "
                         "registro de lado (erro %d); ele não "
                         "foi apagado", errno);
            return -1;
        }
        if (rename(KBM_COMBO_BASELINE, dst) != 0) {
            KLOG("v65 quarantine rename errno=%d\n", errno);
            if (msg && n)
                snprintf(msg, n, "não foi possível guardar o "
                         "registro de lado (erro %d); ele não "
                         "foi apagado", errno);
            return -1;
        }
        KLOG("v65 baseline quarantined to %s\n", dst);
        if (msg && n)
            snprintf(msg, n, "registro corrompido guardado em "
                     "%s (não apagado); combo atual vira a "
                     "nova referência", dst);
        return 0;
    }
    if (msg && n)
        snprintf(msg, n, "já há 9 registros guardados de lado; "
                 "mandar foto desta linha, nada foi apagado");
    return -1;
}
/* Watcher-thread only: bounded stack/model probe. At most 10
 * rounds, >=30 s apart, stops once model classified and both
 * stack comms seen. Only sysctl/sysctlbyname/malloc/free, all
 * already imported by the bridge (no new symbol, no E04). */
static void v60_maybe_probe(uint64_t now_ns) {
    pthread_mutex_lock(&g_v60_lock);
    if (!g_v60_init) {
        kbm_v60_probe_default(&g_v60_probe);
        g_v60_init = 1;
    }
    int done = g_v60_probe.model_value[0] &&
               g_v60_probe.kstuff_comm[0] && g_v60_probe.elfldr_comm[0];
    int due = !done && g_v60_probe.rounds < 10 &&
              (!g_v60_last_ns ||
               now_ns - g_v60_last_ns >= 30000000000ull);
    if (!due) { pthread_mutex_unlock(&g_v60_lock); return; }
    g_v60_last_ns = now_ns;
    ++g_v60_probe.rounds;
    g_v60_probe.collected = 1;
    pthread_mutex_unlock(&g_v60_lock);

    KbmV60ProbeDiag d;
    api_v60_summary(NULL, &d);
    /* Process list: stack presence by comm name. */
    {
        int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
        size_t sz = 0;
        if (sysctl(mib, 4, NULL, &sz, NULL, 0) == 0 && sz &&
            sz <= 4u * 1024u * 1024u) {
            sz += sz / 4;
            uint8_t *buf = malloc(sz);
            if (buf && sysctl(mib, 4, buf, &sz, NULL, 0) == 0) {
                int scanned = 0;
                for (uint8_t *q = buf; q < buf + sz; ) {
                    struct kinfo_proc *ki = (struct kinfo_proc *)q;
                    if (ki->ki_structsize <= 0) break;
                    q += ki->ki_structsize;
                    if (ki->ki_pid <= 0) continue;
                    ++scanned;
                    char comm[32];
                    snprintf(comm, sizeof comm, "%s", ki->ki_comm);
                    if (!d.kstuff_comm[0] &&
                        kbm_v60_comm_is_kstuff(comm))
                        snprintf(d.kstuff_comm, sizeof d.kstuff_comm,
                                 "%s", comm);
                    if (!d.elfldr_comm[0] &&
                        kbm_v60_comm_is_elfldr(comm))
                        snprintf(d.elfldr_comm, sizeof d.elfldr_comm,
                                 "%s", comm);
                }
                d.proc_scanned = scanned;
            }
            free(buf);
        }
    }
    /* Model sysctl hypotheses: recorded raw, classified strict. */
    if (!d.model_value[0]) {
        static const char *const k_names[] = {
            "hw.model", "hw.machine", "machdep.model", "hw.product",
        };
        d.sysctl_tried = 0;
        d.sysctl_answered = 0;
        for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; ++i) {
            char raw[64];
            size_t len = sizeof raw - 1;
            ++d.sysctl_tried;
            if (sysctlbyname(k_names[i], raw, &len, NULL, 0) != 0 ||
                !len)
                continue;
            if (len >= sizeof raw) len = sizeof raw - 1;
            raw[len] = 0;
            for (size_t k = 0; raw[k]; ++k)
                if (raw[k] < 32 || raw[k] > 126) raw[k] = ' ';
            ++d.sysctl_answered;
            if (!d.model_raw[0])
                snprintf(d.model_raw, sizeof d.model_raw, "%s", raw);
            char value[16];
            kbm_v60_classify_model_raw(raw, value, sizeof value);
            if (value[0]) {
                snprintf(d.model_value, sizeof d.model_value, "%s",
                         value);
                snprintf(d.model_sysctl, sizeof d.model_sysctl,
                         "%s", k_names[i]);
                snprintf(d.model_raw, sizeof d.model_raw, "%s", raw);
                break;
            }
        }
    }
    pthread_mutex_lock(&g_v60_lock);
    int rounds = g_v60_probe.rounds;
    g_v60_probe = d;
    g_v60_probe.rounds = rounds;
    g_v60_probe.collected = 1;
    pthread_mutex_unlock(&g_v60_lock);
    KLOG("v60 profile-key probe round=%d proc=%d kstuff_comm=%s "
         "elfldr_comm=%s model=%s sysctl=%s raw=%s\n",
         rounds, d.proc_scanned,
         d.kstuff_comm[0] ? d.kstuff_comm : "-",
         d.elfldr_comm[0] ? d.elfldr_comm : "-",
         d.model_value[0] ? d.model_value : "unknown",
         d.model_sysctl[0] ? d.model_sysctl : "-",
         d.model_raw[0] ? d.model_raw : "-");
}
/* Watcher-thread only: one bounded probe round when due. */
static void v53_maybe_collect(const char *tid, uint64_t now_ns) {
    if (!tid || !tid[0]) return;
    int major, minor;
    pthread_mutex_lock(&g_lock);
    major = g_rt.firmware_major; minor = g_rt.firmware_minor;
    pthread_mutex_unlock(&g_lock);
    uint32_t fw = 0;
    if (major > 0 && major < 100 && minor >= 0 && minor < 100)
        fw = (uint32_t)(((major / 10) << 12) | ((major % 10) << 8) |
                        ((minor / 10) << 4) | (minor % 10));
    pthread_mutex_lock(&g_v53_lock);
    if (!g_v53_init) {
        kbm_v53_collector_init(&g_v53_collector);
        g_v53_init = 1;
    }
    int due = kbm_v53_should_collect(&g_v53_collector, tid, now_ns);
    int proven = 0;
    KbmV53Diag d;
    kbm_v53_diag_default(&d);
    if (due) {
        proven = kbm_v53_collect(&g_v53_collector, tid, fw, now_ns,
                                 v53_read_file, NULL,
                                 g_v53_buf, sizeof g_v53_buf);
        d = g_v53_collector.diag;
    }
    pthread_mutex_unlock(&g_v53_lock);
    if (due)
        KLOG("v53 identity collect %s round=%d tried=%d verdict=%s "
             "proven=%d source=%s last_error=%s\n",
             tid, d.rounds, d.candidates_tried, d.verdict, proven,
             d.source_path[0] ? d.source_path : "-", d.last_error);
}
static void v50_record(uint32_t desc_len, uint32_t fields,
                       uint32_t report_bytes, int parse_ok) {
    pthread_mutex_lock(&g_v50_lock);
    if (!g_v50_state_init) { kbm_v50_init(&g_v50_state); g_v50_state_init = 1; }
    kbm_v50_record(&g_v50_state, desc_len, fields, report_bytes, parse_ok);
    int large = g_v50_state.verdict == KBM_V50_VERDICT_LARGE_OK;
    pthread_mutex_unlock(&g_v50_lock);
    if (large)
        KLOG("v50 large HID descriptor accepted: desc=%u fields=%u report=%u (v49 caps 4096/384/64)\n",
             desc_len, fields, report_bytes);
}
static void v49_publish(const KbmV49State *state) {
    pthread_mutex_lock(&g_v49_lock);
    g_v49_state = *state;
    g_v49_state_init = 1;
    pthread_mutex_unlock(&g_v49_lock);
}
static void v47_publish(const KbmV47State *state) {
    pthread_mutex_lock(&g_v47_lock);
    g_v47_state = *state;
    g_v47_state_init = 1;
    pthread_mutex_unlock(&g_v47_lock);
}

/* Bounded USB recovery shared by F8, the guided test and the silent-mouse
 * watchdog. A retake drops every keyboard/mouse worker; never loop it. */
static int request_recovery(const char *source, int notify_user) {
    if (g_retake_req) return 0;
    pthread_mutex_lock(&g_lock);
    int allowed = kbm_test_recovery_request(&g_test, mono_ns());
    int attempts = g_test.recovery_attempts;
    int cooldown = g_test.recovery_cooldown_s;
    pthread_mutex_unlock(&g_lock);
    if (!allowed) {
        KLOG("USB recovery denied (%s): attempts=%d cooldown=%ds\n", source, attempts, cooldown);
        if (notify_user)
            NOTIFY("LUNA KBM VI: recuperação USB em espera (%d s). Confira os cabos USB do teclado e do mouse.", cooldown);
        return 0;
    }
    g_retake_req = 1;
    KLOG("USB recovery requested (%s): attempt %d/%d\n", source, attempts, KBM_TEST_RECOVERY_MAX);
    if (notify_user)
        NOTIFY("%s", "LUNA KBM VI: recuperando teclado e mouse USB...");
    return 1;
}

static void test_snapshot_locked(KbmTestState *out) {
    *out = g_test;
    out->now_ns = mono_ns();
    out->hub_ok = 1;
    out->receiver = g_rt.receiver;
    out->virtual_ok = g_rt.vda && g_rt.receiver && !g_rt.paused && !strcmp(g_rt.status, "active");
    out->paused = g_rt.paused;
    out->physical_seen = g_ds_ever_seen || g_ds.n_on > 0 || g_rt.ds_off > 0;
    out->physical_known = g_ds_msgbuf_ok || g_ds_tracked_event;
    out->physical_on_count = g_ds.n_on;
    out->launch_auto_enabled = KBM_ENABLE_LAUNCH_APP && !KBM_DIAG_ONLY;
    snprintf(out->current_title, sizeof(out->current_title), "%s", g_rt.title);
    memset(out->devices, 0, sizeof(out->devices));
    int n = 0;
    for (int i = 0; i < MAX_WORKERS && n < KBM_TEST_MAX_DEVICES; ++i) {
        const KbmWorker *w = &g_workers[i];
        if (!w->active || w->pad.type != KBM_PAD_NONE) continue;
        KbmTestDevice *d = &out->devices[n++];
        d->active = 1;
        snprintf(d->path, sizeof(d->path), "%s", w->path);
        d->vid = w->vid;
        d->pid = w->pid;
        d->keyboard_iface = w->layout.keyboard_iface;
        d->keyboard_ep = w->layout.keyboard_ep;
        d->mouse_iface = w->layout.mouse_iface;
        d->mouse_ep = w->layout.mouse_ep;
        if (w->inventory_valid) {
            d->candidate_count = w->inventory.candidate_count;
            d->useful_count = w->inventory.useful_count;
            d->ignored_count = w->inventory.ignored_count;
            d->inventory_flags = w->inventory.flags;
            if (w->inventory.best_keyboard >= 0)
                d->best_keyboard_score = w->inventory.candidates[w->inventory.best_keyboard].score_keyboard;
            if (w->inventory.best_mouse >= 0)
                d->best_mouse_score = w->inventory.candidates[w->inventory.best_mouse].score_mouse;
        }
    }
    out->hid = g_hid_diag;
    v46_diag_snapshot(&out->hid.v46, out->now_ns); /* v46, own lock */
    v47_diag_snapshot(&out->hid.v47, out->now_ns); /* v47, own lock */
    v48_diag_snapshot(&out->hid.v48);              /* v48, own lock */
    v49_diag_snapshot(&out->hid.v49);              /* v49, own lock */
    v50_diag_snapshot(&out->hid.v50);              /* v50, own lock */
    /* v44: report ages are computed at snapshot time, never stored
     * stale; -1 = no report of that kind yet this session. */
    out->hid.resync_kb_age_ms = out->kb_last_ns
        ? (int)((out->now_ns > out->kb_last_ns
                     ? out->now_ns - out->kb_last_ns : 0) / 1000000ull)
        : -1;
    out->hid.resync_mouse_age_ms = out->mouse_last_ns
        ? (int)((out->now_ns > out->mouse_last_ns
                     ? out->now_ns - out->mouse_last_ns : 0) / 1000000ull)
        : -1;
    {
        Gta6Info gi;
        gta6_info(&gi);
        out->cave.frame_hits = gi.frame_hits;
        out->cave.frame_hits_rate_hz_x10 = gi.frame_hits_rate_hz_x10;
        out->cave.camtime_ms = gi.camtime_ms;
        out->cave.camtime_valid = gi.camtime_valid;
        out->cave.cave_last_time_ms = gi.cave_last_time_ms;
        out->cave.hook_live = gi.hook_live;
        out->cave.zoom_x_milli = gi.zoom_x_milli;
        out->cave.zoom_y_milli = gi.zoom_y_milli;
        out->cave.zoom_valid = gi.zoom_valid;
        out->cave.zoom_age_ms = gi.zoom_age_ms;
        out->cave.zoom_usable = gi.zoom_usable;
        out->cave.zoom_scale_x_milli = gi.zoom_scale_x_milli;
        out->cave.zoom_scale_y_milli = gi.zoom_scale_y_milli;
        out->cave.zoom_user_pct = gi.zoom_user_pct;
        snprintf(out->cave.zoom_context, sizeof(out->cave.zoom_context),
                 "%s", kbm_v27_context_name((KbmV27Context)gi.zoom_context));
        snprintf(out->cave.zoom_source, sizeof(out->cave.zoom_source),
                 "%s", kbm_v27_source_name((KbmV27Source)gi.zoom_source));
        snprintf(out->cave.zoom_reason, sizeof(out->cave.zoom_reason),
                 "%s", kbm_v27_reason_name((KbmV27Reason)gi.zoom_reason));
    }
    kbm_test_evaluate(out);
}

/* ---------------------------------------------------------- LUNA launch */
/* The launch worker is the only caller of sceSystemServiceLaunchApp.  The
 * pure state machine in kbm_test.c reserves attempts exactly once; this
 * worker performs the bounded call(s), polls the raw running title (no 3 s
 * hold), and always leaves keyboard/mouse/virtual active on fallback. */
static volatile int g_launch_worker_running = 0;
static uint32_t g_launch_worker_generation = 0;
static int g_launch_worker_param = KBM_LAUNCH_PARAM_NONE;
static char g_launch_worker_title[12];
static void read_title(char *out, size_t n, int *app_id_out);

/* Copy runtime gates into g_test without evaluating; the caller either
 * evaluates once itself or feeds a report (which evaluates). v22: the old
 * path evaluated 3x per mouse report inside the USB callback. */
static void test_sync_runtime_locked_noeval(void) {
    g_test.now_ns = mono_ns();
    g_test.hub_ok = 1;
    g_test.receiver = g_rt.receiver;
    g_test.virtual_ok = g_rt.vda && g_rt.receiver && !g_rt.paused && !strcmp(g_rt.status, "active");
    g_test.paused = g_rt.paused;
    g_test.physical_seen = g_ds_ever_seen || g_ds.n_on > 0 || g_rt.ds_off > 0;
    g_test.physical_known = g_ds_msgbuf_ok || g_ds_tracked_event;
    g_test.physical_on_count = g_ds.n_on;
    g_test.launch_auto_enabled = KBM_ENABLE_LAUNCH_APP && !KBM_DIAG_ONLY;
    snprintf(g_test.current_title, sizeof(g_test.current_title), "%s", g_rt.title);
    /* devices[] is refreshed by test_snapshot_locked on API polls; the
     * hot path does not need it (evaluate only reads it for stage text
     * when the guided page is open, which polls test_state). */
}
static void test_sync_runtime_locked(void) {
    test_sync_runtime_locked_noeval();
    kbm_test_evaluate(&g_test);
}
/* v81: one-glance startup readiness provider. Called from
 * the prompt-icons API with the API lock held (= g_lock):
 * sync+evaluate the guided gates and read them directly.
 * Never re-take g_lock here (see the v69 deadlock fix). */
static void api_v81_summary(void *u, KbmV81Diag *out) {
    (void)u;
    test_sync_runtime_locked();
    KbmV81Input in;
    memset(&in, 0, sizeof(in));
    in.collected = 1;
    in.receiver = g_test.receiver;
    in.keyboard_ok = g_test.keyboard_ok;
    in.mouse_ok = g_test.mouse_ok;
    in.virtual_ok = g_test.virtual_ok;
    in.paused = g_test.paused;
    in.physical_known = g_test.physical_known;
    in.physical_on_count = g_test.physical_on_count;
    in.physical_off_confirmed = g_test.physical_off_confirmed;
    in.raw_active = g_rt.raw_active;
    snprintf(in.status, sizeof(in.status), "%s", g_rt.status);
    snprintf(in.launch_state, sizeof(in.launch_state), "%s",
             g_test.launch_state);
    snprintf(in.selected_title, sizeof(in.selected_title), "%s",
             g_test.selected_title);
    snprintf(in.current_title, sizeof(in.current_title), "%s",
             g_test.current_title);
    kbm_v81_evaluate(&in, out);
}
/* v22 hot-path gate: full guided-test bookkeeping (snapshot/sync/evaluate)
 * only while /test polled /api/test_state in the last 3 s, or while the
 * guided launch flow needs it (physical-off confirm / launching). Light
 * counters elsewhere keep auto-activation working with the page closed.
 * lock held. */
static int test_hot_path_locked(uint64_t now_ns) {
    if (g_test_query_ns && now_ns >= g_test_query_ns &&
        now_ns - g_test_query_ns < 3000000000ull) return 1;
    if (kbm_test_launch_in_progress(&g_test)) return 1;
    if (!strcmp(g_test.stage, "physical_off")) return 1;
    return 0;
}

static int call_launch_app(const char *title, int param_mode, int *symbol_available) {
    const char *argv[] = {NULL};
    *symbol_available = KBM_ENABLE_LAUNCH_APP && !KBM_DIAG_ONLY && sceSystemServiceLaunchApp != NULL;
    if (!*symbol_available) return 0;
    if (param_mode == KBM_LAUNCH_PARAM_CTX32) {
        unsigned char ctx[32];
        uint32_t structsize = (uint32_t)sizeof(ctx);
        memset(ctx, 0, sizeof(ctx));
        memcpy(ctx, &structsize, sizeof(structsize));
        return sceSystemServiceLaunchApp(title, argv, ctx);
    }
    return sceSystemServiceLaunchApp(title, argv, NULL);
}

static KbmLaunchAction launch_observe_raw(uint32_t *generation, int *param,
                                          char *state, size_t state_n,
                                          char *message, size_t message_n) {
    char raw[12];
    int app = 0;
    read_title(raw, sizeof(raw), &app);
    if (!strcmp(raw, KBM_LAUNCHER_TID)) { raw[0] = 0; app = 0; }
    pthread_mutex_lock(&g_lock);
    test_sync_runtime_locked();
    KbmLaunchAction action = kbm_test_launch_observe(&g_test, raw, app, mono_ns(), generation, param);
    if (state && state_n) snprintf(state, state_n, "%s", g_test.launch_state);
    if (message && message_n) snprintf(message, message_n, "%s", g_test.launch_message);
    pthread_mutex_unlock(&g_lock);
    return action;
}

static void *launch_worker(void *unused) {
    (void)unused;
    uint32_t generation;
    int param;
    char title[12];
    pthread_mutex_lock(&g_lock);
    generation = g_launch_worker_generation;
    param = g_launch_worker_param;
    snprintf(title, sizeof(title), "%s", g_launch_worker_title);
    pthread_mutex_unlock(&g_lock);

    int first = 1;
    while (g_running && !g_stop_requested) {
        if (first) {
            /* Let Enter be released and the browser/launcher settle; also
             * catches an already-open GTA or another title before calling. */
            for (int i = 0; i < 8 && g_running && !g_stop_requested; ++i) {
                char state[24], message[224];
                KbmLaunchAction action = launch_observe_raw(&generation, &param,
                                                            state, sizeof(state),
                                                            message, sizeof(message));
                if (action == KBM_LAUNCH_ACTION_CONFIRMED || action == KBM_LAUNCH_ACTION_FALLBACK) {
                    KLOG("guided launch: %s (%s)\n", state, title);
                    NOTIFY("LUNA KBM VI: %s", message);
                    goto done;
                }
                sleep_ns(100000000ull);
            }
            first = 0;
        }

        /* Revalidate immediately before the system call (TOCTOU guard). */
        {
            char block_code[48] = "LAUNCH_BLOCKED";
            char block_message[224] = "A abertura automática foi bloqueada antes da chamada. Abra o GTA pelo menu; teclado/mouse continuam ativos.";
            int blocked = 0;
            pthread_mutex_lock(&g_lock);
            test_sync_runtime_locked();
            if (generation != g_test.launch_generation || strcmp(g_test.launch_state, "launching")) {
                pthread_mutex_unlock(&g_lock);
                goto done;
            }
            if (!g_test.prephysical_ok) {
                blocked = 1;
                snprintf(block_code, sizeof(block_code), "LAUNCH_GATES_INCOMPLETE");
                snprintf(block_message, sizeof(block_message),
                         "Teclado, mouse ou DualSense virtual caiu antes da abertura. Confira a tela da LUNA; nada foi fechado.");
            } else if (g_test.physical_known && g_test.physical_on_count > 0) {
                blocked = 1;
                snprintf(block_code, sizeof(block_code), "PHYSICAL_DUALSENSE_STILL_ON");
                snprintf(block_message, sizeof(block_message),
                         "O DualSense físico ainda está ligado. Desligue ele e aperte Enter para abrir o GTA.");
            } else if (!g_test.physical_off_confirmed) {
                blocked = 1;
                snprintf(block_code, sizeof(block_code), "PHYSICAL_DUALSENSE_CONFIRMATION_PENDING");
                snprintf(block_message, sizeof(block_message),
                         "Desligue o DualSense físico e aperte Enter no teclado para abrir o GTA automaticamente.");
            } else if (!kbm_test_title_valid(g_test.selected_title)) {
                blocked = 1;
                snprintf(block_code, sizeof(block_code), "TITLE_ID_INVALID");
                snprintf(block_message, sizeof(block_message),
                         "Title ID inválido. Escolha o title ID do GTA na tela da LUNA.");
            } else if (g_test.current_title[0] && strcmp(g_test.current_title, g_test.selected_title)) {
                blocked = 1;
                snprintf(block_code, sizeof(block_code), "OTHER_TITLE_RUNNING");
                snprintf(block_message, sizeof(block_message),
                         "Outro jogo/app está aberto. Feche ele antes; a LUNA não fecha outro jogo sozinha.");
            } else if (!g_test.input_fresh_ok) {
                blocked = 1;
                snprintf(block_code, sizeof(block_code), "INPUT_STATE_STALE");
                snprintf(block_message, sizeof(block_message),
                         "Teclado ou mouse ficou sem sinal. Mexa o mouse, aperte uma tecla e tente de novo.");
            }
            if (blocked) kbm_test_launch_fail(&g_test, generation, block_code, block_message, mono_ns());
            pthread_mutex_unlock(&g_lock);
            if (blocked) {
                KLOG("guided launch blocked before call: %s (%s)\n", block_code, title);
                NOTIFY("LUNA KBM VI: %s", block_message);
                goto done;
            }
        }

        int symbol_available = 0;
        KLOG("guided launch attempt: title=%s generation=%u param=%s\n",
             title, generation, param == KBM_LAUNCH_PARAM_CTX32 ? "ctx32" : "null");
        int rc = call_launch_app(title, param, &symbol_available);
        char state[24], message[224];
        pthread_mutex_lock(&g_lock);
        test_sync_runtime_locked();
        (void)kbm_test_launch_result(&g_test, generation, rc, symbol_available, mono_ns());
        snprintf(state, sizeof(state), "%s", g_test.launch_state);
        snprintf(message, sizeof(message), "%s", g_test.launch_message);
        pthread_mutex_unlock(&g_lock);
        KLOG("guided launch result: title=%s rc=0x%08x symbol=%d state=%s\n",
             title, (unsigned)rc, symbol_available, state);
        if (!strcmp(state, "manual_fallback") || !strcmp(state, "launched") ||
            !strcmp(state, "already_running")) {
            NOTIFY("LUNA KBM VI: %s", message);
            goto done;
        }

        for (;;) {
            if (!g_running || g_stop_requested) goto done;
            KbmLaunchAction action = launch_observe_raw(&generation, &param,
                                                        state, sizeof(state),
                                                        message, sizeof(message));
            if (action == KBM_LAUNCH_ACTION_CALL) break;
            if (action == KBM_LAUNCH_ACTION_CONFIRMED || action == KBM_LAUNCH_ACTION_FALLBACK) {
                KLOG("guided launch: %s (%s)\n", state, title);
                NOTIFY("LUNA KBM VI: %s", message);
                goto done;
            }
            sleep_ns(500000000ull);
        }
    }
done:
    pthread_mutex_lock(&g_lock);
    g_launch_worker_running = 0;
    pthread_mutex_unlock(&g_lock);
    return NULL;
}

static int start_launch_worker(int explicit_retry, char *msg, size_t n) {
    uint32_t generation = 0;
    int param = KBM_LAUNCH_PARAM_NONE;
    KbmLaunchAction action;
    pthread_mutex_lock(&g_lock);
    test_sync_runtime_locked();
    if (g_launch_worker_running) {
        if (msg && n) snprintf(msg, n, "%s", g_test.launch_message[0] ? g_test.launch_message : "Abrindo o GTA VI automaticamente…");
        pthread_mutex_unlock(&g_lock);
        return 0;
    }
    action = kbm_test_launch_begin(&g_test, mono_ns(), explicit_retry, &generation, &param);
    if (msg && n) snprintf(msg, n, "%s", g_test.launch_message[0] ? g_test.launch_message : g_test.message);
    if (action == KBM_LAUNCH_ACTION_CALL) {
        g_launch_worker_running = 1;
        g_launch_worker_generation = generation;
        g_launch_worker_param = param;
        snprintf(g_launch_worker_title, sizeof(g_launch_worker_title), "%s", g_test.selected_title);
    }
    pthread_mutex_unlock(&g_lock);

    if (action == KBM_LAUNCH_ACTION_ALREADY || action == KBM_LAUNCH_ACTION_CONFIRMED)
        return 0;
    if (action != KBM_LAUNCH_ACTION_CALL)
        return -1;
    NOTIFY("%s", "LUNA KBM VI: abrindo o GTA VI automaticamente…");
    pthread_t thread;
    if (pthread_create(&thread, NULL, launch_worker, NULL) != 0) {
        pthread_mutex_lock(&g_lock);
        (void)kbm_test_launch_fail(&g_test, generation, "LAUNCH_THREAD_FAILED",
            "Não consegui iniciar a abertura automática. Abra o GTA pelo menu com WASD/setas, Z/X e Enter; teclado/mouse continuam ativos.",
            mono_ns());
        if (msg && n) snprintf(msg, n, "%s", g_test.launch_message);
        g_launch_worker_running = 0;
        pthread_mutex_unlock(&g_lock);
        return -1;
    }
    pthread_detach(thread);
    return 0;
}

static int confirm_and_launch(char *msg, size_t n) {
    int rc;
    pthread_mutex_lock(&g_lock);
    test_sync_runtime_locked();
    rc = kbm_test_confirm_physical_off(&g_test, mono_ns());
    if (rc < 0 && msg && n) {
        if (g_test.physical_known && g_test.physical_on_count > 0)
            snprintf(msg, n, "O DualSense físico ainda está ligado. Segure o botão PS dele por ~10 s até a luz apagar e aperte Enter no teclado.");
        else if (!g_test.prephysical_ok)
            snprintf(msg, n, "Ainda não: primeiro prove teclado, mouse e DualSense virtual. Não desligue o físico.");
        else
            snprintf(msg, n, "%s", g_test.message[0] ? g_test.message : "Confira a tela da LUNA antes de desligar o físico.");
    }
    pthread_mutex_unlock(&g_lock);
    if (rc < 0) return -1;
    /* Confirmation succeeded even if launch is blocked/falls back; the message
     * says exactly what to do next and keyboard/mouse stay active. */
    (void)start_launch_worker(0, msg, n);
    return 0;
}

static void maybe_auto_launch(void) {
    if (KBM_DIAG_ONLY || !g_running || g_stop_requested || g_launch_worker_running) return;
    int should = 0;
    pthread_mutex_lock(&g_lock);
    test_sync_runtime_locked();
    should = g_test.physical_off_confirmed && g_test.launch_ok &&
             (!strcmp(g_test.launch_state, "not_requested") ||
              !strcmp(g_test.launch_state, "blocked"));
    pthread_mutex_unlock(&g_lock);
    if (should) (void)start_launch_worker(0, NULL, 0);
}


/* ---------------------------------------------------------------- config */
/* PS key during a game: the PS5 menu is on screen while the game stays open.
 * g_overlay switches to the menu profile until the PS key is pressed again
 * or the running title changes. */
static int g_overlay = 0, g_overlay_saved_layer = KBM_LAYER_FOOT;
static uint64_t g_overlay_since_ns = 0;
static unsigned g_ps_seen = 0;
static int g_focus_ok = -1;   /* focus API: -1 not tried, 0 failed (PS-key fallback), 1 works */

static void apply_profile_locked(const char *title) {
    kbm_runtime_set_title(&g_rt, &g_cfg, title);
    if (g_overlay && title && title[0] && kbm_config_profile_c(&g_cfg, "ps_menu")) {
        snprintf(g_rt.profile, sizeof(g_rt.profile), "ps_menu");
        snprintf(g_rt.title_source, sizeof(g_rt.title_source), "overlay");
        g_rt.has_layers = 0;
        g_rt.mouse_dpad = 1;
    }
    g_rt.overlay = g_overlay && title && title[0];
    const KbmProfile *p = kbm_config_profile_c(&g_cfg, g_rt.profile);
    if (!p) p = &g_cfg.p[0];
    /* v45: letter mnemonics transform a COPY of the profile; the
     * stored bindings never change, movement stays positional, and
     * positional mode (default) is byte-for-byte the v44 mapping. */
    static KbmProfile v45copy;
    v45copy = *p;
    KbmV45Summary v45 = kbm_v45_apply_profile(
        g_cfg.keyboard_layout, g_cfg.layout_mnemonics, &v45copy);
    if (v45.changed || v45.refused_conflict)
        KLOG("v45 mnemonics layout=%s mode=%s cluster=%s changed=%zu refused=%zu\n",
             kbm_layout_code(g_cfg.keyboard_layout),
             kbm_mnemonics_code(g_cfg.layout_mnemonics),
             v45.movement_cluster, v45.changed, v45.refused_conflict);
    KbmMapping m;
    kbm_profile_to_mapping(&v45copy, &m);
    m.pointer_sens = g_cfg.pointer_sens;
    m.aim_toggle = g_cfg.aim_toggle; /* v87 global preference */
    m.sprint_toggle = g_cfg.sprint_toggle; /* v88 global preference */
    m.walk_toggle = g_cfg.walk_toggle; /* v89 global preference */
    m.crouch_toggle = g_cfg.crouch_toggle; /* v90 global preference */
    m.weapon_wheel_toggle = g_cfg.weapon_wheel_toggle; /* v91 global preference */
    m.cruise_toggle = g_cfg.cruise_toggle; /* v92 global preference */
    m.brake_toggle = g_cfg.brake_toggle; /* v94 global preference */
    g_engine.map = m;
    kbm_set_layer(&g_engine, g_engine.layer);   /* back to on foot if this profile has no layers */
    g_rt.has_layers = m.has_layers ? (int)m.layers : 0;
    g_rt.layer = g_engine.layer;
    g_rt.hz = kbm_config_effective_hz(&g_cfg);
}

/* lock held */
static void set_overlay_locked(int on, const char *why) {
    if (on == g_overlay) return;
    if (on) { g_overlay_saved_layer = g_engine.layer; g_overlay_since_ns = mono_ns(); }
    else g_overlay_since_ns = 0;
    g_overlay = on;
    if (on && kbm_is_gta6_title(g_rt.title)) {
        /* v21: PS menu exits manual vehicle layer for good. Death/respawn
         * has no proven signal; focus/context loss is the documented proxy. */
        kbm_exit_manual(&g_engine, "overlay_manual_exit_foot");
        kbm_v33_clear_pin(&g_v33);
        g_overlay_saved_layer = KBM_LAYER_FOOT;
    }
    kbm_cancel_weapon_macro(&g_engine);
    kbm_suppress_all(&g_engine);   /* v21: PS menu in/out releases everything held */
    apply_profile_locked(g_rt.title);
    if (!on) {
        /* v16: never blindly restore a vehicle layer.  If detection says
         * on foot now (exited during the overlay), stay on foot so S is
         * movement, not L2.  Unknown detection restores the saved layer. */
        if (kbm_is_gta6_title(g_rt.title) && g_rt.gta6_vehicle == 1)
            kbm_set_layer_reason(&g_engine, g_overlay_saved_layer, "overlay_restore_vehicle");
        else if (kbm_is_gta6_title(g_rt.title))
            /* v17: unknown/foot detection never restores a vehicle layer
             * after the PS menu; auto detection re-enters vehicle if real. */
            kbm_set_layer_reason(&g_engine, KBM_LAYER_FOOT,
                                 g_rt.gta6_vehicle == 0 ? "overlay_foot" : "overlay_unknown_foot");
        else
            kbm_set_layer_reason(&g_engine, g_overlay_saved_layer, "overlay_restore");
    }
    g_rt.layer = g_engine.layer;
    KLOG("%s: %s profile (%s)\n", g_rt.title, on ? "PS5 menu" : "game", why);
}

static void config_changed(void *u) {   /* lock held */
    (void)u;
    /* v34: bind/preset/reset/import while a key is held must not
     * reinterpret it under the new mapping (ghost button). */
    kbm_cancel_weapon_macro(&g_engine);
    kbm_suppress_all(&g_engine);
    apply_profile_locked(g_rt.title);
    refresh_status_locked();   /* f12_toggle may have changed */
    g_cfg_dirty = 1;
}

static int copy_file_bytes(const char *src, const char *dst) {
    int in = open(src, O_RDONLY);
    if (in < 0) return -1;
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) { close(in); return -1; }
    char buf[4096];
    ssize_t r;
    int ok = 1;
    while ((r = read(in, buf, sizeof(buf))) > 0) {
        ssize_t off = 0;
        while (off < r) {
            ssize_t w = write(out, buf + off, (size_t)(r - off));
            if (w <= 0) { ok = 0; break; }
            off += w;
        }
        if (!ok) break;
    }
    if (r < 0) ok = 0;
    close(in);
    if (close(out) != 0) ok = 0;
    return ok ? 0 : -1;
}

static int save_config(void) {
    static char buf[131072]; /* v34: binding backup snapshots */
    pthread_mutex_lock(&g_lock);
    int n = kbm_config_write(&g_cfg, buf, sizeof(buf));
    int aj_saved = g_cfg.anti_judder; /* v73: value this write carries */
    int tv_saved = g_cfg.tv_readable; /* v86: value this write carries */
    int at_saved = g_cfg.aim_toggle; /* v87: value this write carries */
    int st_saved = g_cfg.sprint_toggle; /* v88: value this write carries */
    int wt_saved = g_cfg.walk_toggle; /* v89: value this write carries */
    int ct_saved = g_cfg.crouch_toggle; /* v90: value this write carries */
    int ww_saved = g_cfg.weapon_wheel_toggle; /* v91: value this write carries */
    int cr_saved = g_cfg.cruise_toggle; /* v92: value this write carries */
    int br_saved = g_cfg.brake_toggle; /* v94: value this write carries */
    if (n > 0) g_cfg_dirty = 0; /* keep dirty on overflow so it can retry */
    pthread_mutex_unlock(&g_lock);
    if (n <= 0) { KLOG("config too large to save\n"); return 0; }
    mkdir(KBM_CFG_DIR, 0755);
    int fd = open(KBM_CFG_DIR "/config.ini.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) { KLOG("config save open errno=%d\n", errno); pthread_mutex_lock(&g_lock); g_cfg_dirty = 1; pthread_mutex_unlock(&g_lock); return 0; }
    ssize_t w = write(fd, buf, (size_t)n);
    close(fd);
    if (w != n) {
        KLOG("config save failed errno=%d\n", errno);
        pthread_mutex_lock(&g_lock); g_cfg_dirty = 1; pthread_mutex_unlock(&g_lock);
        return 0;
    }
    /* Keep one previous config + manifest for rollback. Best effort only:
     * a failed backup must not block saving the new config. */
    if (copy_file_bytes(KBM_CFG_PATH, KBM_CFG_DIR "/config.ini.bak") != 0)
        KLOG("config backup skipped (no previous config or copy failed)\n");
    else {
        struct stat so, sb;
        if (stat(KBM_CFG_PATH, &so) != 0 || stat(KBM_CFG_DIR "/config.ini.bak", &sb) != 0 ||
            so.st_size != sb.st_size)
            KLOG("config backup size mismatch (src=%lld bak=%lld); keeping new config anyway\n",
                 (long long)(stat(KBM_CFG_PATH, &so) == 0 ? so.st_size : -1),
                 (long long)(stat(KBM_CFG_DIR "/config.ini.bak", &sb) == 0 ? sb.st_size : -1));
    }
    if (rename(KBM_CFG_DIR "/config.ini.tmp", KBM_CFG_PATH) != 0) {
        KLOG("config save failed errno=%d\n", errno);
        pthread_mutex_lock(&g_lock); g_cfg_dirty = 1; pthread_mutex_unlock(&g_lock);
        return 0;
    }
    {
        char manifest[512];
        int mn = kbm_luna_backup_manifest(KBM_VERSION, "config.ini", buf, (size_t)n,
                                          manifest, sizeof(manifest));
        if (mn > 0) {
            int mf = open(KBM_CFG_DIR "/config.ini.manifest",
                          O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (mf >= 0) {
                (void)write(mf, manifest, (size_t)mn);
                close(mf);
            }
        }
    }
    {   /* v73: a successful write that carries the live value
         * closes save_pending, whoever triggered the save (the
         * toggle itself or the dirty-config retry loop). */
        pthread_mutex_lock(&g_v71_lock);
        if (g_v73_state_init && g_v73_state.save_pending &&
            aj_saved == g_v73_state.live)
            kbm_v73_record_save(&g_v73_state, 1);
        pthread_mutex_unlock(&g_v71_lock);
        pthread_mutex_lock(&g_v86_lock);
        if (g_v86_state_init && g_v86_state.save_pending &&
            tv_saved == g_v86_state.live)
            kbm_v86_record_save(&g_v86_state, 1);
        pthread_mutex_unlock(&g_v86_lock);
        pthread_mutex_lock(&g_v87_lock);
        if (g_v87_state_init && g_v87_state.save_pending &&
            at_saved == g_v87_state.live)
            kbm_v87_record_save(&g_v87_state, 1);
        pthread_mutex_unlock(&g_v87_lock);
        pthread_mutex_lock(&g_v88_lock);
        if (g_v88_state_init && g_v88_state.save_pending &&
            st_saved == g_v88_state.live)
            kbm_v88_record_save(&g_v88_state, 1);
        pthread_mutex_unlock(&g_v88_lock);
        pthread_mutex_lock(&g_v89_lock);
        if (g_v89_state_init && g_v89_state.save_pending &&
            wt_saved == g_v89_state.live)
            kbm_v89_record_save(&g_v89_state, 1);
        pthread_mutex_unlock(&g_v89_lock);
        pthread_mutex_lock(&g_v90_lock);
        if (g_v90_state_init && g_v90_state.save_pending &&
            ct_saved == g_v90_state.live)
            kbm_v90_record_save(&g_v90_state, 1);
        pthread_mutex_unlock(&g_v90_lock);
        pthread_mutex_lock(&g_v91_lock);
        if (g_v91_state_init && g_v91_state.save_pending &&
            ww_saved == g_v91_state.live)
            kbm_v91_record_save(&g_v91_state, 1);
        pthread_mutex_unlock(&g_v91_lock);
        pthread_mutex_lock(&g_v92_lock);
        if (g_v92_state_init && g_v92_state.save_pending &&
            cr_saved == g_v92_state.live)
            kbm_v92_record_save(&g_v92_state, 1);
        pthread_mutex_unlock(&g_v92_lock);
        pthread_mutex_lock(&g_v94_lock);
        if (g_v94_state_init && g_v94_state.save_pending &&
            br_saved == g_v94_state.live)
            kbm_v94_record_save(&g_v94_state, 1);
        pthread_mutex_unlock(&g_v94_lock);
    }
    return 1;
}

static void log_line(void *u, const char *m) { (void)u; KLOG("%s\n", m); }

static void load_config(void) {
    static char buf[131072]; /* v34: binding backup snapshots */
    kbm_config_defaults(&g_cfg);
    int ncustom = kbm_profiles_load_dir(&g_cfg, KBM_PROFILES_DIR, log_line, NULL);   /* before the INI: its tweaks apply on top */
    if (ncustom) KLOG("%d custom profile(s) from %s\n", ncustom, KBM_PROFILES_DIR);
    int fd = open(KBM_CFG_PATH, O_RDONLY);
    int loaded_backup = 0;
    if (fd < 0) {
        fd = open(KBM_CFG_DIR "/config.ini.bak", O_RDONLY);
        loaded_backup = 1;
        if (fd >= 0) KLOG("config.ini missing: restoring from config.ini.bak\n");
    }
    if (fd < 0) { KLOG("no %s yet: using defaults (PC-style RE keys)\n", KBM_CFG_PATH); g_cfg.luna_v27_migrated = 1; /* fresh install: baseline sens, nothing to migrate */ g_cfg_dirty = 1; return; }
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0 && !loaded_backup) {
        fd = open(KBM_CFG_DIR "/config.ini.bak", O_RDONLY);
        if (fd >= 0) {
            n = read(fd, buf, sizeof(buf) - 1);
            close(fd);
            if (n > 0) KLOG("config.ini empty: restoring from config.ini.bak\n");
        }
    }
    if (n <= 0) { g_cfg.luna_v27_migrated = 1; g_cfg_dirty = 1; return; }
    buf[n] = 0;
    int applied = kbm_config_parse(&g_cfg, buf);
    KLOG("config loaded: %d settings, default profile=%s, %d remembered games\n",
         applied, g_cfg.default_profile, g_cfg.n_titles);
    if (g_cfg.sens_migration_applied) {
        KLOG("v15 sensitivity migration: GTA analog sens 8->16, raw_sens=8 (manual values preserved)\n");
        g_cfg_dirty = 1;
    }
    if (g_cfg.input_repair_applied) {
        KLOG("v16 input repair: %s\n", g_cfg.input_repair_msg);
        snprintf(g_rt.input_repair, sizeof(g_rt.input_repair), "%s", g_cfg.input_repair_msg);
        g_cfg_dirty = 1;
    }
}

/* A launcher can ask for this session only: F12 toggle mode and / or standby (no virtual
 * DualSense until F12). The file is deleted once read and ignored when it is old. */
static void read_launch_hint(void) {
    struct stat st;
    const char *path = KBM_LAUNCH_HINT;
    if (stat(path, &st) != 0) { path = KBM_OLD_LAUNCH_HINT; if (stat(path, &st) != 0) return; }
    char buf[512];
    ssize_t n = -1;
    int fd = open(path, O_RDONLY);
    if (fd >= 0) { n = read(fd, buf, sizeof(buf) - 1); close(fd); }
    if (unlink(path) != 0) KLOG("launch hint: could not delete %s errno=%d\n", path, errno);
    if (n <= 0) return;
    buf[n] = 0;
    long age = (long)(time(NULL) - st.st_mtime);
    if (age < -60 || age > KBM_LAUNCH_HINT_MAX_AGE_S) { KLOG("launch hint ignored (%ld s old)\n", age); return; }
    KbmLaunchHint h;
    if (kbm_launch_hint_parse(buf, &h) <= 0) return;
    g_hint_f12 = h.f12_toggle;
    g_standby = KBM_DIAG_ONLY ? 0 : h.standby;
    snprintf(g_launch_from, sizeof(g_launch_from), "%s", h.from[0] ? h.from : "launcher");
    snprintf(g_rt.launched_by, sizeof(g_rt.launched_by), "%s", g_launch_from);
    refresh_status_locked();   /* before the threads start: no lock needed yet */
    KLOG("launch hint from %s: f12_toggle=%d standby=%d (this session only)\n", g_launch_from, h.f12_toggle, g_standby);
}

/* ---------------------------------------------------------------- API glue */
static void capture_start(void *u) {   /* lock held */
    (void)u;
    kbm_capture_arm(&g_engine);
    g_capture_started_ns = mono_ns();
}
static void capture_cancel(void *u) { (void)u; kbm_capture_cancel(&g_engine); }

/* Pointer mode: mouse drives the PS5 browser cursor. lock held. */
static volatile int g_pointer_notify = -1;   /* -1 none, 0 off, 1 on: shown by the watcher */
static volatile int g_settings_req = 0; /* KbmLunaSettingsAction for watcher */
static KbmLunaSettingsToggle g_settings_toggle; /* guarded by g_lock */
static int g_settings_app = 0; /* browser app id captured from focus, g_lock */
static void request_settings_toggle(const char *source) {
    pthread_mutex_lock(&g_lock);
    KbmLunaSettingsAction a = kbm_luna_settings_toggle(&g_settings_toggle, mono_ns());
    if (a != KBM_LUNA_SETTINGS_NONE) g_settings_req = (int)a;
    pthread_mutex_unlock(&g_lock);
    if (a == KBM_LUNA_SETTINGS_OPEN) KLOG("%s: opening LUNA settings\n", source);
    else if (a == KBM_LUNA_SETTINGS_CLOSE) KLOG("%s: closing LUNA settings, returning control to game\n", source);
    else KLOG("%s: settings toggle debounced\n", source);
}
static volatile int g_stick_notify = -1;     /* GTA VI F7: -1 none, 0 off, 1 on */
static int g_stick_mode = 0;                 /* lock held */
static void set_stick_locked(int on, const char *why) {
    if (g_stick_mode == on) return;
    g_stick_mode = on;
    g_rt.stick_mode = on;
    if (on) kbm_exit_manual(&g_engine, "stick_manual_exit_foot");
    kbm_suppress_all(&g_engine);
    g_stick_notify = on;
    KLOG("stick mode %s (%s)\n", on ? "ON" : "off", why);
}
static void set_pointer_locked(int on, const char *why) {
    if (g_engine.pointer_mode == on) return;
    g_engine.pointer_mode = on;
    g_rt.pointer_mode = on;
    /* Gate2: opening settings/pointer must NOT lose the END manual
     * layer; it is preserved (suppressed while pointer owns the mouse)
     * and resumes on close. PS overlay/stick/paused still exit manual. */
    kbm_suppress_all(&g_engine);
    g_pointer_notify = on;
    KLOG("pointer mode %s (%s)\n", on ? "ON" : "off", why);
}
static const char *layer_name(int l) {
    return l == KBM_LAYER_AIR ? "aircraft" :
           l == KBM_LAYER_FOOT ? "on foot" : kbm_layer_name(l);
}
/* PT-BR context names for toasts/logs (bicicleta is never "moto"). */
static const char *layer_name_pt(int l) {
    return l == KBM_LAYER_VEHICLE ? "carro" : l == KBM_LAYER_MOTO ? "moto" :
           l == KBM_LAYER_BIKE ? "bicicleta" : l == KBM_LAYER_AIR ? "aviao/helicoptero" :
           l == KBM_LAYER_PASSENGER ? "passageiro" :
           l == KBM_LAYER_SWIM ? "natacao" :
           l == KBM_LAYER_PARACHUTE ? "paraquedas" :
           l == KBM_LAYER_BOAT ? "barco" :
           l == KBM_LAYER_MAP ? "mapa" : "a pe";
}
static void api_set_pointer(void *u, int on) { (void)u; set_pointer_locked(on, "web UI"); }
static void api_set_stick(void *u, int on) { (void)u; set_stick_locked(on, "web UI"); }
/* F6 (soldsawn's ps5-gta6-rawaim, Issue #2): the virtual DualSense is deleted so a real DualSense
 * can take over; F6 again creates it again. gc_main.c does the delete / create. lock held. */
static volatile int g_pause_notify = -1;
static void set_paused_locked(int on, const char *why) {
    if (g_rt.paused == on) return;
    g_rt.paused = on;
    if (on) { kbm_exit_manual(&g_engine, "paused_manual_exit_foot"); kbm_v33_clear_pin(&g_v33); }
    kbm_suppress_all(&g_engine);
    refresh_status_locked();
    g_pause_notify = on;
    KLOG("bridge %s (%s)\n", on ? "PAUSED: virtual DualSense off" : "RESUMED", why);
}
static void api_set_paused(void *u, int on) { (void)u; set_paused_locked(on, "web UI"); }
static void api_set_layer(void *u, int layer) {   /* lock held */
    (void)u;
    kbm_set_layer_reason(&g_engine, layer, "web_ui");
    kbm_v33_manual_pin(&g_v33, g_engine.layer);
    g_engine.manual_layer_active = g_engine.layer != KBM_LAYER_FOOT;
    g_rt.layer = g_engine.layer;
    KLOG("MODE -> %s (web UI)\n", layer_name(g_engine.layer));
}
static void api_stop(void *u) { (void)u; g_stop_requested = 1; KLOG("stop requested from web UI\n"); }
#define KBM_LOG_PATH "/data/ghostpad/gc_status.log"
/* Diagnostics report, system part: firmware, devices held, tail of the log. */
static int api_diag_extra(void *u, char *buf, size_t n) {
    (void)u;
    size_t len = 0;
    #define APP(...) do { if (len < n) { int _w = snprintf(buf + len, n - len, __VA_ARGS__); if (_w > 0) len += (size_t)_w < n - len ? (size_t)_w : n - len - 1; } } while (0)
    uint32_t fw = kernel_get_fw_version();
    APP("--- system ---\nfirmware: 0x%08x (%x.%02x)\nuptime_s: %llu\nfocus_api: %d\nsystem_language: %d\ntakes: %d\nreleased_s_ago: %llu\n",
        (unsigned)fw, (unsigned)(fw >> 24), (unsigned)((fw >> 16) & 0xff), (unsigned long long)((mono_ns() - g_start_ns) / 1000000000ull),
        g_focus_ok, g_sys_lang, g_take_count,
        g_released_ns ? (unsigned long long)((mono_ns() - g_released_ns) / 1000000000ull) : 0ull);
    pthread_mutex_lock(&g_lock);
    for (int i = 0; i < MAX_WORKERS; ++i) {
        const KbmWorker *w = &g_workers[i];
        if (w->active) APP("device %d: %s %04x:%04x%s%s%s%s\n", i, w->path, w->vid, w->pid,
                           w->layout.keyboard_ep >= 0 ? " keyboard" : "", w->layout.mouse_ep >= 0 ? " mouse" : "",
                           w->pad.type != KBM_PAD_NONE ? " " : "", kbm_pad_name(w->pad.type));
    }
    pthread_mutex_unlock(&g_lock);
    APP("reports since last take: keyboard=%u mouse=%u; controller reports=%u\n", (unsigned)g_kb_since_take, (unsigned)g_mouse_since_take, (unsigned)g_pad_reports);
    pthread_mutex_lock(&g_lock);
    {
        KbmTestState snap;
        test_snapshot_locked(&snap);
        APP("guided test (no keystrokes): stage=%s error=%s kb accepted=%u rejected=%u mouse accepted=%u rejected=%u recovery=%d/%d selected_title=%s\n",
            snap.stage, snap.error_code, snap.kb_accepted, snap.kb_rejected,
            snap.mouse_accepted, snap.mouse_rejected, snap.recovery_attempts,
            snap.recovery_max, snap.selected_title);
    }
    pthread_mutex_unlock(&g_lock);
    int fd = open(KBM_LOG_PATH, O_RDONLY);
    if (fd >= 0) {
        off_t size = lseek(fd, 0, SEEK_END);
        size_t want = 24 * 1024;
        if (len + want + 64 > n) want = n > len + 64 ? n - len - 64 : 0;
        off_t from = size > (off_t)want ? size - (off_t)want : 0;
        APP("\n--- %s (last %u KB of %lld) ---\n", KBM_LOG_PATH, (unsigned)(want / 1024), (long long)size);
        if (want && lseek(fd, from, SEEK_SET) >= 0) {
            ssize_t r = read(fd, buf + len, want < n - len - 1 ? want : n - len - 1);
            if (r > 0) {
                size_t start = 0;
                if (from > 0) { while (start < (size_t)r && buf[len + start] != '\n') ++start; if (start < (size_t)r) ++start; }
                memmove(buf + len, buf + len + start, (size_t)r - start);
                len += (size_t)r - start;
                buf[len] = 0;
            }
        }
        close(fd);
    } else APP("\n(no %s)\n", KBM_LOG_PATH);
    #undef APP
    return (int)len;
}
static void api_activate(void *u) {   /* web UI: same as F12 in standby / F8 */
    (void)u;
    if (KBM_DIAG_ONLY) return;
    pthread_mutex_lock(&g_lock);
    g_standby = 0;
    if (!g_activation_requested) { g_activation_requested = 1; KLOG("activation requested from web UI\n"); }
    set_paused_locked(0, "web UI");
    refresh_status_locked();
    pthread_mutex_unlock(&g_lock);
}
#define KBM_GEARSCAN_FILE KBM_CFG_DIR "/gearscan.bin"
static int api_gearscan(void *u, int action, char *msg, size_t n) { (void)u; return gta6_gearscan(action, KBM_GEARSCAN_FILE, msg, n); }
static int api_exf_command(void *u, const char *action, const char *scene,
                           unsigned boot_id, char *msg, size_t n) {
    (void)u; return gta6_exf_command(action, scene, boot_id, msg, n);
}
static int api_exf_json(void *u, int full, char *buf, size_t n) {
    (void)u; return gta6_exf_json(full, buf, n);
}
static void api_exf_summary(void *u, KbmV28Summary *out) {
    (void)u; gta6_exf_summary(out);
}
static void mouse_calib_poll_locked(uint64_t now_ns) {
    if (!kbm_luna_mouse_calib_poll(&g_mouse_calib, now_ns)) {
        if (g_mouse_calib.active) {
            snprintf(g_rt.mouse_calib_state, sizeof(g_rt.mouse_calib_state), "running");
            snprintf(g_rt.mouse_jitter_state, sizeof(g_rt.mouse_jitter_state), "calibrating");
        }
        return;
    }
    snprintf(g_rt.mouse_calib_state, sizeof(g_rt.mouse_calib_state), "%s", g_mouse_calib.code);
    if (g_mouse_calib.valid && !g_mouse_calib_applied) {
        KbmProfile *p = kbm_config_profile(&g_cfg, "gta6");
        if (p) {
            p->mouse_bias_x_milli = g_mouse_calib.bias_x_milli;
            p->mouse_bias_y_milli = g_mouse_calib.bias_y_milli;
            p->mouse_noise_milli = g_mouse_calib.noise_milli;
            /* v21: still-mouse calibration never forces anti-jitter/Y
             * filters on; raw aim bypasses them and defaults are off. */
            kbm_profile_clamp(p);
            config_changed(NULL);
        }
        g_mouse_calib_applied = 1;
        KLOG("mouse centre/noise calibration: bias=%d,%d noise=%d reports=%u flips=%u,%u\n",
             g_mouse_calib.bias_x_milli, g_mouse_calib.bias_y_milli,
             g_mouse_calib.noise_milli, g_mouse_calib.reports,
             g_mouse_calib.flips_x, g_mouse_calib.flips_y);
    }
}
static int api_mouse_calibrate(void *u, const char *action, char *msg, size_t n) {
    (void)u;
    pthread_mutex_lock(&g_lock);
    uint64_t now = mono_ns();
    if (!strcmp(action, "start")) {
        kbm_luna_mouse_calib_start(&g_mouse_calib, now);
        g_mouse_calib_applied = 0;
        snprintf(g_rt.mouse_calib_state, sizeof(g_rt.mouse_calib_state), "running");
        snprintf(g_rt.mouse_jitter_state, sizeof(g_rt.mouse_jitter_state), "calibrating");
        snprintf(msg, n, "calibrando centro/ruído: não toque no mouse por 3 segundos");
    } else if (!strcmp(action, "cancel")) {
        kbm_luna_mouse_calib_cancel(&g_mouse_calib);
        snprintf(g_rt.mouse_calib_state, sizeof(g_rt.mouse_calib_state), "cancelled");
        snprintf(msg, n, "calibração do mouse cancelada");
    } else if (!strcmp(action, "status")) {
        mouse_calib_poll_locked(now);
        if (g_mouse_calib.active) snprintf(msg, n, "calibrando: não toque no mouse");
        else if (g_mouse_calib.valid)
            snprintf(msg, n, "centro/ruído calibrado: ruído %d, viés X %d, Y %d",
                     g_mouse_calib.noise_milli, g_mouse_calib.bias_x_milli, g_mouse_calib.bias_y_milli);
        else if (!strcmp(g_mouse_calib.code, "moved"))
            snprintf(msg, n, "o mouse mexeu durante a calibração; tente de novo sem tocar nele");
        else snprintf(msg, n, "calibração do mouse: %s", g_mouse_calib.code[0] ? g_mouse_calib.code : "idle");
    } else {
        pthread_mutex_unlock(&g_lock);
        snprintf(msg, n, "ação inválida: start, status ou cancel");
        return -1;
    }
    pthread_mutex_unlock(&g_lock);
    return 0;
}
static void api_retake(void *u) { (void)u; request_recovery("web UI", 1); }

static int api_test_state(void *u, KbmTestState *state) {
    (void)u;
    if (!state) return -1;
    g_test_query_ns = mono_ns();   /* v22: /test is watching: full bookkeeping */
    pthread_mutex_lock(&g_lock);
    test_snapshot_locked(state);
    pthread_mutex_unlock(&g_lock);
    return 0;
}

static int api_test_command(void *u, const char *action, const KbmQuery *q, char *msg, size_t n) {
    (void)u;
    g_test_query_ns = mono_ns();
    if (!strcmp(action, "recover")) {
        return request_recovery("guided test", 1)
            ? (snprintf(msg, n, "Recuperando teclado e mouse USB. Aguarde alguns segundos."), 0)
            : (snprintf(msg, n, "Recuperação USB em espera ou já em andamento. Confira os dois cabos USB."), -1);
    }
    if (!strcmp(action, "activate")) {
        api_activate(NULL);
        snprintf(msg, n, "Ativação do DualSense virtual solicitada.");
        return 0;
    }
    if (!strcmp(action, "reset")) {
        pthread_mutex_lock(&g_lock);
        test_sync_runtime_locked();
        if (kbm_test_launch_in_progress(&g_test) || g_launch_worker_running) {
            pthread_mutex_unlock(&g_lock);
            snprintf(msg, n, "Aguarde a abertura do GTA terminar antes de reiniciar o teste.");
            return -1;
        }
        kbm_test_reset(&g_test);
        test_sync_runtime_locked();
        pthread_mutex_unlock(&g_lock);
        snprintf(msg, n, "Teste reiniciado. Deixe o DualSense físico ligado.");
        return 0;
    }
    if (!strcmp(action, "select_title")) {
        const char *title = kbm_query_get(q, "title");
        if (!kbm_test_title_valid(title)) {
            snprintf(msg, n, "Title ID inválido. Use o formato PPSA seguido de 5 números.");
            return -1;
        }
        pthread_mutex_lock(&g_lock);
        test_sync_runtime_locked();
        int select_rc = kbm_test_select_title(&g_test, title, mono_ns());
        pthread_mutex_unlock(&g_lock);
        if (select_rc != 0) {
            snprintf(msg, n, "Aguarde a abertura do GTA terminar antes de trocar o title ID.");
            return -1;
        }
        snprintf(msg, n, "Title ID selecionado: %s", title);
        maybe_auto_launch();
        return 0;
    }
    if (!strcmp(action, "confirm_physical_off")) {
        return confirm_and_launch(msg, n);
    }
    if (!strcmp(action, "framegen_on") || !strcmp(action, "framegen_off")) {
        pthread_mutex_lock(&g_lock);
        g_test.framegen_enabled = 0;
        g_test.framegen_supported = 0;
        pthread_mutex_unlock(&g_lock);
        snprintf(msg, n, "Frame generation desligado: nenhum módulo foi integrado nesta versão e nenhuma versão foi comprovada.");
        return strcmp(action, "framegen_off") == 0 ? 0 : -1;
    }
    if (!strcmp(action, "launch")) {
        return start_launch_worker(1, msg, n);
    }
    snprintf(msg, n, "Ação de teste desconhecida.");
    return -1;
}

static int file_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }
static void refresh_autostart(void) {
    int avail = file_exists(KBM_AUTOSTART_ELF), on = avail && file_exists(KBM_AUTOSTART_MARKER);
    int etahen = file_exists("/data/etaHEN");
    pthread_mutex_lock(&g_lock);
    g_rt.etahen = etahen;
    g_rt.autostart_avail = avail;
    g_rt.autostart_on = on;
    pthread_mutex_unlock(&g_lock);
}
static int api_set_autostart(void *u, int on, char *msg, size_t n) {
    (void)u;
    if (!file_exists(KBM_AUTOSTART_ELF)) {
        if (file_exists(KBM_OLD_AUTOSTART_ELF))
            snprintf(msg, n, "%s", kbm_tr("Cambia ps5-kbm-bridge.elf por ps5-control-hub.elf en /data/etaHEN/payloads/ (FTP)",
                                          "Replace ps5-kbm-bridge.elf with ps5-control-hub.elf in /data/etaHEN/payloads/ (FTP)"));
        else snprintf(msg, n, "%s", kbm_tr("Primero copia ps5-control-hub.elf a /data/etaHEN/payloads/ por FTP",
                                           "First copy ps5-control-hub.elf to /data/etaHEN/payloads/ over FTP"));
        return -1;
    }
    int rc = 0;
    if (on) {
        int fd = open(KBM_AUTOSTART_MARKER, O_WRONLY | O_CREAT, 0644);
        if (fd < 0) rc = -1; else close(fd);
    } else if (file_exists(KBM_AUTOSTART_MARKER) && unlink(KBM_AUTOSTART_MARKER) != 0) {
        rc = -1;
    }
    if (rc) snprintf(msg, n, "no se pudo cambiar el autoarranque (errno %d)", errno);
    else KLOG("etaHEN autostart %s\n", on ? "ENABLED" : "disabled");
    refresh_autostart();
    return rc;
}

static void ds_check_locked(void);   /* real DualSense off, below */
static void ds_auto_resume_locked(void);
static void switch_combo_locked(void);

/* ---------------------------------------------------------------- GTA VI */
/* The game tells on foot / in a vehicle (read only, see kbm_gta6.c); the layer follows.
 * Paused / map (camera hook idle) and F7 stick mode use the on-foot layer: WASD = left stick.
 * In a vehicle: the mode learned for that vehicle class, else car. The vehicle-mode key
 * (B in GTA VI) still picks bike / aircraft, and that choice is remembered per class. lock held. */
static void gta6_auto_layer_locked(int is_gta6_any, int is_hook_title, const Gta6Info *gi) {
    if (!g_v33_init_done) { kbm_v33_init(&g_v33); g_v33_init_done = 1; }
    /* Manual picks made in the engine (B in vehicle, END without
     * detection) become an arbiter pin scoped to the confirmed
     * context. Web picks pin directly in api_set_layer. */
    if (g_engine.layer_seq != g_v33_seen_seq) {
        g_v33_seen_seq = g_engine.layer_seq;
        const char *r = g_engine.layer_reason;
        if (r && (!strcmp(r, "manual_b_in_vehicle") ||
                  !strcmp(r, "manual_b_layer") ||
                  !strcmp(r, "manual_end")))
            kbm_v33_manual_pin(&g_v33, g_engine.layer);
    }
    int live = is_hook_title && gi->in_vehicle >= 0 && g_engine.map.has_layers;
    g_rt.gta6_vehicle = is_hook_title ? gi->in_vehicle : -1;
    g_rt.gta6_in_menu = gi->in_menu;
    g_rt.gta6_learned_layer = gi->learned_layer;
    if (is_hook_title && gi->in_vehicle >= 0) g_gta6_read_ns = mono_ns();
    if (live && !g_v33_was_live && is_gta6_any)
        KLOG("AUTO-LAYER on (v33 arbiter, vehicle detection live)\n");
    if (!live && g_v33_was_live && is_gta6_any && !g_overlay)
        KLOG("AUTO-LAYER detection lost: v33 grace/pin/doubt-foot decides\n");
    g_v33_was_live = live;
    g_rt.gta6_class = gi->vehicle_class;
    snprintf(g_rt.gta6, sizeof(g_rt.gta6), "%s", gta6_state_name(gi->state));
    /* v24: real evidence for the prompt-icon gate. game_version is only
     * published when the camera code proved v01.002.001 (see
     * kbm_prompt_icons_collect); the toast fires once per GTA entry, as
     * soon as the hook state settles the version question either way. */
    {
        KbmPromptEvidence ev;
        kbm_prompt_icons_collect(&ev, g_rt.title, g_rt.firmware_major,
                                 g_rt.firmware_minor, g_rt.gta6);
        snprintf(g_rt.gta_version, sizeof(g_rt.gta_version), "%s",
                 ev.game_version);
        int settled = ev.version_by_camera_match ||
                      !strcmp(g_rt.gta6, "unsupported");
        if (!is_hook_title) g_evidence_announced = 0;
        else if (settled && !g_evidence_announced) {
            g_evidence_announced = 1;
            if (kbm_prompt_icons_summary_pt(&ev, g_evidence_toast,
                                            sizeof g_evidence_toast) > 0)
                g_evidence_toast_pending = 1;
            KLOG("PROMPT-ICONS EVIDENCE v25 toggle=%s title=%s version=%s source=%s fw=%d.%02d state=%s missing_mask=0x%02x kstuff=not_collected elfldr=not_collected\n",
                 g_cfg.prompt_icons_enabled ? "ON" : "OFF",
                 ev.title_id, ev.game_version[0] ? ev.game_version : "unknown",
                 ev.version_by_camera_match ? "camera_code_match" : "not_collected",
                 g_rt.firmware_major, g_rt.firmware_minor, ev.gta_state,
                 kbm_prompt_icons_missing_mask(&ev));
        }
    }
    g_gta6_class = gi->in_vehicle == 1 ? gi->vehicle_class : 0;
    if (!is_gta6_any) {
        /* Other titles keep their profile layer; arbiter is GTA-only.
         * Combat rescue still applies if the game says on foot. */
        if (!g_overlay && gi->in_vehicle == 0 && g_engine.layer != KBM_LAYER_FOOT &&
            g_engine.map.end_manual_only) {
            kbm_set_layer_reason(&g_engine, KBM_LAYER_FOOT, "game_on_foot_rescue");
            g_rt.layer = g_engine.layer;
        }
        return;
    }
    KbmV33Input in;
    memset(&in, 0, sizeof(in));
    in.now_ms = mono_ns() / 1000000ull;
    in.detection_live = is_hook_title && g_engine.map.has_layers;
    in.in_vehicle = gi->in_vehicle;
    in.in_menu = gi->in_menu;
    in.vehicle_class = gi->vehicle_class;
    in.learned_layer = gi->learned_layer;
    in.layers_mask = g_engine.map.layers;
    in.overlay = g_overlay;
    in.stick_mode = g_stick_mode;
    KbmV33Decision d = kbm_v33_step(&g_v33, &in);
    g_engine.auto_layer = d.auto_layer;
    g_engine.menu_mode = d.menu_mode;
    g_engine.in_vehicle = d.in_vehicle;
    if (g_engine.layer != d.want_layer) {
        kbm_set_layer_reason(&g_engine, d.want_layer, d.reason);
        g_rt.layer = g_engine.layer;
        if (d.source == KBM_V33_SRC_DOUBT) g_manual_notify = 1;
        KLOG("AUTO-LAYER v33 -> %s ctx=%s src=%s conf=%d (%s)\n",
             layer_name(g_engine.layer), kbm_v33_context_name(d.context),
             kbm_v33_source_name(d.source), d.confidence, d.reason);
    }
    g_engine.manual_layer_active = d.manual_active &&
                                  d.want_layer != KBM_LAYER_FOOT;
    snprintf(g_rt.ctx_context, sizeof(g_rt.ctx_context), "%s",
             kbm_v33_context_name(d.context));
    snprintf(g_rt.ctx_source, sizeof(g_rt.ctx_source), "%s",
             kbm_v33_source_name(d.source));
    snprintf(g_rt.ctx_reason, sizeof(g_rt.ctx_reason), "%s", d.reason);
    g_rt.ctx_confidence = d.confidence;
    g_rt.ctx_pin_layer = d.pin_layer;
    g_rt.ctx_transitions = g_v33.transitions;
    g_rt.ctx_flicker = g_v33.flicker_suppressed;
}

/* Gate1 B1: compute the ONE aim_reason, publish it to runtime/API and
 * feed the sustained-transition tracker (toast+log only after >1 s,
 * anti-spam 5 s). lock held. menu_jogo = game time frozen with the
 * camera hook idle; hook_stale = game time advancing but cave hits
 * stopped >1 s; camera_idle = attached but camera not calling the
 * hook right now. That separation is the video evidence: raw dropping
 * to the analog fallback must say WHY, on /hud and by toast. */
static void aim_reason_locked(int is_gta6, int raw_on, int hooks,
                              const Gta6Info *gi, int weapon_wheel,
                              uint64_t now_ns) {
    int hooked = gi && (gi->state == GTA6_ST_ATTACHED || gi->state == GTA6_ST_ACTIVE);
    int cam_frozen = !gi || gi->camtime_age_ms < 0 || gi->camtime_age_ms > 1000;
    KbmLunaAimInput in;
    memset(&in, 0, sizeof(in));
    in.raw_active = raw_on;
    in.is_gta6 = is_gta6;
    in.hooks_allowed = hooks;
    in.gta_state = gi ? gi->state : 0;
    in.paused = g_rt.paused;
    in.overlay = g_overlay;
    in.pointer_mode = g_engine.pointer_mode;
    in.stick_mode = g_stick_mode;
    in.calib_active = g_engine.calib_active;
    in.mouse_dpad = g_engine.map.mouse_dpad;
    in.weapon_wheel = weapon_wheel;
    in.menu_jogo = hooked && gi->in_menu == 1 && cam_frozen;
    in.hook_stale = hooked && gi->hook_age_ms > 1000 && !cam_frozen;
    in.camera_idle = hooked && !raw_on && gi->hook_age_ms > 350 &&
                     !in.menu_jogo && !in.hook_stale;
    const char *reason = kbm_luna_aim_reason(&in);
    snprintf(g_rt.aim_reason, sizeof(g_rt.aim_reason), "%s", reason);
    snprintf(g_rt.aim_label, sizeof(g_rt.aim_label), "%s",
             kbm_luna_aim_reason_label_pt(reason));
    g_rt.raw_active = raw_on;
    if (is_gta6 && kbm_v24_raw_history_feed(&g_raw_history, now_ns / 1000000ull,
            reason, g_rt.layer_name, gi ? gi->hook_age_ms : -1,
            gi ? gi->camtime_age_ms : -1, gi ? gi->zoom_x_milli : 0,
            gi ? gi->zoom_y_milli : 0, gi ? gi->zoom_valid : 0, raw_on)) {
        KLOG("RAW-HISTORY %s ctx=%s hook_age=%d camtime_age=%d zoom=%d/%d valid=%d raw=%d\n",
             reason, g_rt.layer_name, gi ? gi->hook_age_ms : -1,
             gi ? gi->camtime_age_ms : -1, gi ? gi->zoom_x_milli : 0,
             gi ? gi->zoom_y_milli : 0, gi ? gi->zoom_valid : 0, raw_on);
    }
    if (is_gta6 && kbm_luna_aim_tracker_feed(&g_aim_tracker, reason, now_ns)) {
        KLOG("AIM-TRANSITION %s (%s) zoom=%d/%d valid=%d\n", reason, g_rt.aim_label,
             gi ? gi->zoom_x_milli : 0, gi ? gi->zoom_y_milli : 0,
             gi ? gi->zoom_valid : 0);
        snprintf(g_aim_toast, sizeof(g_aim_toast), "%s", g_rt.aim_label);
        g_aim_toast_pending = 1;
    }
}

/* ---------------------------------------------------------------- injector */
/* v68: sliced sleep until the grid deadline; an input event
 * pending since the last tick wakes an extra tick early under the
 * kbm_v68 policy (rate-capped, grid phase untouched). Returns 1
 * when the next tick is an early tick. No new imports: nanosleep
 * slices + the existing pending-event stamp read under g_lock;
 * the policy runs under g_v68_lock only, never nested. */
static int v68_wait_until(uint64_t deadline, int hz,
                          uint64_t last_tick_start) {
    for (;;) {
        uint64_t now = mono_ns();
        if (now >= deadline || !g_running || g_stop_requested)
            return 0;
        pthread_mutex_lock(&g_lock);
        uint64_t pending = g_pending_evt_ns;
        pthread_mutex_unlock(&g_lock);
        if (pending) {
            pthread_mutex_lock(&g_v68_lock);
            if (!g_v68_state_init) {
                kbm_v68_init(&g_v68_state);
                g_v68_state_init = 1;
            }
            KbmV68Decision dec = kbm_v68_decide(
                &g_v68_state, hz, now, deadline, last_tick_start,
                pending);
            pthread_mutex_unlock(&g_v68_lock);
            if (dec == KBM_V68_WAKE) return 1;
        }
        uint64_t remain = deadline - now;
        sleep_ns(remain < 250000ull ? remain : 250000ull);
    }
}
static void *inject_thread(void *unused) {
    (void)unused;
    uint64_t next = mono_ns(), next_stats = 0, next_cam_stats = 0;
    KbmSamples ins = {0}, e2i = {0};
    int was_enabled = 0;
    int early_tick = 0; /* v68: extra tick, grid deadline kept */
    uint64_t frames = 0;
    while (g_running && !g_stop_requested) {
        pthread_mutex_lock(&g_lock);
        int hz = kbm_config_effective_hz(&g_cfg);
        pthread_mutex_unlock(&g_lock);
        if (!g_injection_enabled || g_rt.paused) {
            /* v26: raw ownership falls explicitly (paused / injection
             * off), pending motion dropped+counted, ring cleared. */
            pthread_mutex_lock(&g_lock);
            cam_ensure_init_locked();
            int is_gta6 = kbm_is_gta6_hook_title(g_rt.title), hooks = g_cfg.game_hooks;
            if (g_rt.paused) {
                switch_combo_locked();            /* v0.25: Create + Options held */
                ds_auto_resume_locked();          /* v0.24: wheel pressed -> back from the DualSense */
            }
            pthread_mutex_unlock(&g_lock);
            gta6_poll(mono_ns(), is_gta6, hooks);
            gta6_set_wanted(0);
            {
                Gta6Info gi; gta6_info(&gi);
                pthread_mutex_lock(&g_lock);
                KbmV26Input cin = { mono_ns() / 1000000ull,
                    !is_gta6 ? KBM_V26_REASON_NOT_GTA
                             : g_rt.paused ? KBM_V26_REASON_PAUSED
                                           : KBM_V26_REASON_HOOKS_OFF,
                    gi.hook_age_ms, -1 };
                KbmV26Step cstep = kbm_v26_hyst_step(&g_cam_hyst, &cin);
                cam_transition_locked(&cstep, gi.hook_age_ms);
                g_raw_active = 0;
                if (g_rt.paused) {   /* gate1: paused must still publish aim_reason=paused */
                    snprintf(g_rt.gta6, sizeof(g_rt.gta6), "%s", gta6_state_name(gi.state));
                    aim_reason_locked(is_gta6, 0, hooks, &gi, 0, mono_ns());
                    snprintf(g_rt.aim_mode, sizeof(g_rt.aim_mode), "analog_paused");
                }
                pthread_mutex_unlock(&g_lock);
            }
            was_enabled = 0;
            early_tick = 0;
            sleep_ns(16000000); next = mono_ns(); continue;
        }
        if (!was_enabled) {
            was_enabled = 1;
            pthread_mutex_lock(&g_lock);
            cam_ensure_init_locked();
            kbm_reset_motion(&g_engine);
            int64_t ddx = 0, ddy = 0;
            kbm_v26_accum_drop_all(&g_cam_accum, &ddx, &ddy);
            kbm_v26_stats_dropped_transition(&g_cam_stats, ddx, ddy);
            g_pending_evt_ns = 0;
            pthread_mutex_unlock(&g_lock);
            next_stats = mono_ns() + 5000000000ull;
            next_cam_stats = mono_ns() + 5000000000ull;
            /* v66: arm the deadline grid; first tick is immediate
             * (deadline = now), paused time never reads as late. */
            next = mono_ns();
            pthread_mutex_lock(&g_v66_lock);
            if (!g_v66_state_init) {
                kbm_v66_init(&g_v66_state);
                g_v66_state_init = 1;
            }
            kbm_v66_arm(&g_v66_state, hz,
                        next - kbm_v66_period_ns(hz));
            pthread_mutex_unlock(&g_v66_lock);
        }
        uint64_t tick_deadline = next;
        KbmFrame f;
        ScePadData pad;
        uint64_t now = mono_ns(), evt;
        /* v26 tick order: snapshot explicit blockers -> poll hook ->
         * hysteresis step (owner for this tick, transition side
         * effects under g_lock) -> cave enable -> drain+flush if RAW
         * -> frame (ring cleared + stick centred while raw owns).
         * A report arriving anywhere in here takes the owner snapshot
         * under the same g_lock, so it lands in exactly one place. */
        int is_gta6, is_gta6_any, hooks, weapon_wheel, in_gear;
        KbmV26Reason explicit_reason;
        int mouse_age_ms;
        pthread_mutex_lock(&g_lock);
        cam_ensure_init_locked();
        is_gta6 = kbm_is_gta6_hook_title(g_rt.title);
        is_gta6_any = kbm_is_gta6_title(g_rt.title);
        hooks = g_cfg.game_hooks;
        /* v22: scroll weapon-swap (macro kinds 1/2, a brief L1 pulse) no
         * longer pauses raw aim. Only the physical Tab weapon wheel, a
         * slot macro (it steers the right stick), overlay/pointer/
         * stick/calib/dpad are explicit blockers; menu/map is hook
         * silence, owned by the hysteresis. */
        weapon_wheel = kbm_weapon_wheel_is_down(&g_engine) ||
                       g_engine.macro_kind == 3 || g_engine.pending_kind == 3;
        explicit_reason = cam_explicit_reason_locked(is_gta6, hooks, weapon_wheel);
        in_gear = g_rt.wheel_gear;
        mouse_age_ms = g_cam_last_move_ns
            ? (int)((now - g_cam_last_move_ns) / 1000000ull) : -1;
        pthread_mutex_unlock(&g_lock);

        gta6_poll(now, is_gta6, hooks);
        Gta6Info gi;
        gta6_info(&gi);

        KbmV26State cam_state;
        int owner_raw;
        pthread_mutex_lock(&g_lock);
        {
            KbmV26Input cin = { now / 1000000ull, explicit_reason,
                                gi.hook_age_ms, mouse_age_ms };
            KbmV26Step cstep = kbm_v26_hyst_step(&g_cam_hyst, &cin);
            cam_transition_locked(&cstep, gi.hook_age_ms);
            cam_state = g_cam_hyst.state;
            owner_raw = kbm_v26_owner_raw(cam_state);
            g_raw_active = owner_raw;
            /* Holes: batch by observed game frames. Delivered/moved
             * are what happened since the previous batch. */
            if (is_gta6 && g_cam_hits_valid && gi.frame_hits != g_cam_prev_hits) {
                uint32_t dh = gi.frame_hits - g_cam_prev_hits;
                kbm_v26_stats_game_frames(&g_cam_stats, dh,
                                          g_cam_delivered_since_frame,
                                          g_cam_moved_since_frame);
                g_cam_delivered_since_frame = 0;
                g_cam_moved_since_frame = 0;
            }
            if (is_gta6) { g_cam_prev_hits = gi.frame_hits; g_cam_hits_valid = 1; }
            else g_cam_hits_valid = 0;
        }
        pthread_mutex_unlock(&g_lock);

        int raw_on = gta6_set_wanted_ex(owner_raw, cam_state == KBM_V26_HOLD,
                                        mouse_age_ms >= 0 && mouse_age_ms < 2500);
        g_gameplay_alive = gi.in_menu == 0;

        /* Flush only with a fresh hook (RAW): during HOLD the counts
         * stay buffered and age; stale >250 ms is dropped+counted at
         * drain, the rest lands in the camera in one pair. */
        if (cam_state == KBM_V26_RAW && raw_on) {
            int64_t fdx = 0, fdy = 0, sdx = 0, sdy = 0;
            int r_cm360, r_dpi, r_yratio, r_ads, r_scope, r_vehicle, r_invy, r_ads_active;
            KbmV26DrainInfo dinfo;
            pthread_mutex_lock(&g_lock);
            /* v67: ns drain, exact 250 ms stale boundary, batch
             * age measured for the v67 verdict below. */
            kbm_v26_accum_drain_ex(&g_cam_accum, now,
                                   (int64_t)KBM_V26_STALE_MS * 1000000ll,
                                   &fdx, &fdy, &sdx, &sdy, &dinfo);
            kbm_v26_stats_flush(&g_cam_stats, fdx, fdy, sdx, sdy);
            g_cam_delivered_since_frame +=
                (fdx < 0 ? -fdx : fdx) + (fdy < 0 ? -fdy : fdy);
            r_cm360 = g_engine.map.raw_cm360_x10; r_dpi = g_engine.map.mouse_dpi;
            r_yratio = g_engine.map.yratio; r_ads = g_engine.map.ads_pct;
            r_scope = g_engine.map.scope_pct; r_vehicle = g_engine.map.vehicle_pct;
            r_invy = g_engine.map.invert_y;
            r_ads_active = kbm_aim_is_down(&g_engine) &&
                           g_engine.layer == KBM_LAYER_FOOT && !g_engine.menu_mode &&
                           !g_overlay && !g_engine.pointer_mode;
            g_raw_cm360_x10 = r_cm360; g_raw_dpi = r_dpi; g_raw_yratio = r_yratio;
            g_raw_ads = r_ads; g_raw_invy = r_invy; g_raw_ads_active = r_ads_active;
            pthread_mutex_unlock(&g_lock);
            {   /* v67: record batch age (own lock, outside g_lock) */
                KbmV67Flush vf = { dinfo.reports, dinfo.stale_reports,
                                   dinfo.oldest_age_us,
                                   dinfo.newest_age_us,
                                   dinfo.weighted_age_us };
                pthread_mutex_lock(&g_v67_lock);
                if (!g_v67_state_init) {
                    kbm_v67_init(&g_v67_state);
                    g_v67_state_init = 1;
                }
                kbm_v67_record(&g_v67_state, hz, now, &vf);
                pthread_mutex_unlock(&g_v67_lock);
            }
            {   /* v71+v72: optional anti-judder (default off =
                 * identity), interval adapted to measured polling.
                 * Locks taken sequentially, never nested. */
                KbmV47Diag d47;
                v47_diag_snapshot(&d47, now);
                KbmV72Input v72in;
                v72in.injector_hz = hz;
                v72in.class_hz = d47.class_hz;
                v72in.gap_p50_us = d47.gap_p50_us;
                v72in.evidence_age_ms = d47.evidence_age_ms;
                pthread_mutex_lock(&g_v72_lock);
                if (!g_v72_state_init) {
                    kbm_v72_init(&g_v72_state);
                    g_v72_state_init = 1;
                }
                KbmV72Decision v72d =
                    kbm_v72_decide(&g_v72_state, &v72in, now);
                pthread_mutex_unlock(&g_v72_lock);
                pthread_mutex_lock(&g_v71_lock);
                if (!g_v71_state_init) {
                    kbm_v71_init(&g_v71_state);
                    g_v71_state_init = 1;
                }
                kbm_v71_step_ex(&g_v71_state, hz, v72d.interval_us,
                                now, fdx, fdy, &fdx, &fdy);
                pthread_mutex_unlock(&g_v71_lock);
            }
            while (fdx || fdy) {   /* chunk into the int milli feed */
                int64_t cx = fdx > 1000000000ll ? 1000000000ll
                             : fdx < -1000000000ll ? -1000000000ll : fdx;
                int64_t cy = fdy > 1000000000ll ? 1000000000ll
                             : fdy < -1000000000ll ? -1000000000ll : fdy;
                gta6_feed_cm360_ex((int)cx, (int)cy, r_cm360, r_dpi,
                                   r_yratio, r_ads, r_scope, r_vehicle,
                                   r_invy, r_ads_active);
                fdx -= cx; fdy -= cy;
            }
        }

        pthread_mutex_lock(&g_lock);
        if (owner_raw) kbm_clear_mouse_ring(&g_engine); /* ring clean under raw */
        kbm_frame(&g_engine, now, &f);
        if (owner_raw) { f.rx = 128; f.ry = 128; }   /* raw aim turns the camera: no mouse stick */
        switch_combo_locked();                   /* v0.25: Create + Options held 1 s switches */
        kbm_pad_merge(&f, &g_pad);               /* Xbox controller on top of keyboard/mouse */
        if (kbm_combo_held(g_pad.buttons)) f.buttons &= ~(KBM_BTN_CREATE | KBM_BTN_OPTIONS);   /* not for the game */
        if (g_rt.wheel) {                        /* WHEEL line: what the game got while a wheel is connected */
            if (!g_wdiag.frames) g_wdiag.lx_min = g_wdiag.lx_max = f.lx;
            else { if (f.lx < g_wdiag.lx_min) g_wdiag.lx_min = f.lx; if (f.lx > g_wdiag.lx_max) g_wdiag.lx_max = f.lx; }
            if (f.l2 > g_wdiag.l2_max) g_wdiag.l2_max = f.l2;
            if (f.r2 > g_wdiag.r2_max) g_wdiag.r2_max = f.r2;
            ++g_wdiag.frames;
        }
        /* PS leaves the browser: hand the mouse back to the camera */
        if (g_engine.pointer_mode && (f.buttons & KBM_BTN_PS)) set_pointer_locked(0, "PS button");
        evt = g_pending_evt_ns;
        g_pending_evt_ns = 0;
        pthread_mutex_unlock(&g_lock);

        gta6_note_input(f.r2, f.l2, f.lx, in_gear);
        pthread_mutex_lock(&g_lock);
        gta6_auto_layer_locked(is_gta6_any, is_gta6, &gi);
        {
            int st = !strcmp(g_rt.gta6, "waiting") ? 1 : !strcmp(g_rt.gta6, "unsupported") ? 2 :
                     !strcmp(g_rt.gta6, "blocked") ? 3 : !strcmp(g_rt.gta6, "detect") ? 4 :
                     !strcmp(g_rt.gta6, "attached") ? 5 : !strcmp(g_rt.gta6, "active") ? 6 : 0;
            snprintf(g_rt.aim_mode, sizeof(g_rt.aim_mode), "%s",
                     kbm_luna_aim_mode(is_gta6, owner_raw, st, g_overlay,
                                       g_engine.pointer_mode, g_stick_mode,
                                       weapon_wheel, hooks));
            aim_reason_locked(is_gta6, owner_raw, hooks, &gi, weapon_wheel, now);
            snprintf(g_rt.camera_state, sizeof(g_rt.camera_state), "%s",
                     kbm_v26_state_name(cam_state));
            snprintf(g_rt.camera_reason, sizeof(g_rt.camera_reason), "%s",
                     kbm_v26_reason_name(g_cam_hyst.last_reason));
            /* v27 zoom decision for API/UI: measured zoom, effective
             * scale, source and fallback reason, always declared. */
            g_rt.zoom_x_milli = gi.zoom_x_milli;
            g_rt.zoom_y_milli = gi.zoom_y_milli;
            g_rt.zoom_valid = gi.zoom_valid;
            g_rt.zoom_age_ms = gi.zoom_age_ms;
            g_rt.zoom_usable = gi.zoom_usable;
            g_rt.zoom_scale_x_milli = gi.zoom_scale_x_milli;
            g_rt.zoom_scale_y_milli = gi.zoom_scale_y_milli;
            g_rt.zoom_user_pct = gi.zoom_user_pct;
            snprintf(g_rt.zoom_context, sizeof(g_rt.zoom_context), "%s",
                     kbm_v27_context_name((KbmV27Context)gi.zoom_context));
            snprintf(g_rt.zoom_source, sizeof(g_rt.zoom_source), "%s",
                     kbm_v27_source_name((KbmV27Source)gi.zoom_source));
            snprintf(g_rt.zoom_reason, sizeof(g_rt.zoom_reason), "%s",
                     kbm_v27_reason_name((KbmV27Reason)gi.zoom_reason));
            g_rt.settings_open = g_settings_toggle.open;
            g_rt.auto_layer = g_engine.auto_layer;
            g_rt.manual_layer = g_engine.manual_layer_active;
            snprintf(g_rt.detection_mode, sizeof(g_rt.detection_mode), "%s",
                     g_engine.manual_layer_active ? "manual" :
                     g_engine.auto_layer ? "automatic" : "unknown");
            g_rt.gta6_read_age_ms = g_gta6_read_ns ?
                (int)((now - g_gta6_read_ns) / 1000000ull) : -1;
            snprintf(g_rt.layer_reason, sizeof(g_rt.layer_reason), "%s",
                     g_engine.layer_reason ? g_engine.layer_reason : "unknown");
            g_rt.layer_seq = g_engine.layer_seq;
            g_rt.move_x = (int)f.lx - 128; g_rt.move_y = (int)f.ly - 128;
            g_rt.lx = f.lx; g_rt.ly = f.ly; g_rt.rx = f.rx; g_rt.ry = f.ry;
            g_rt.buttons = f.buttons;
            g_raw_ads_active = kbm_aim_is_down(&g_engine) &&
                               g_engine.layer == KBM_LAYER_FOOT && !g_engine.menu_mode &&
                               !g_overlay && !g_engine.pointer_mode;
            g_rt.ads_active = g_raw_ads_active;
            g_rt.menu_mode = g_engine.menu_mode;
            g_rt.weapon_wheel = weapon_wheel;
            snprintf(g_rt.layer_name, sizeof(g_rt.layer_name), "%s",
                     g_overlay ? "ps_menu" : kbm_layer_name(g_engine.layer));
            mouse_calib_poll_locked(now);
            if (!g_mouse_calib.active)
                snprintf(g_rt.mouse_jitter_state, sizeof(g_rt.mouse_jitter_state), "%s",
                         kbm_luna_jitter_state(&g_engine.jitter, now));
            g_rt.mouse_deadband_milli = g_engine.jitter_deadband_milli;
            g_rt.mouse_noise_ema_milli = g_engine.jitter_noise_ema_milli;
            g_rt.mouse_oscillations = g_engine.jitter_oscillations;
        }
        pthread_mutex_unlock(&g_lock);
        memset(&pad, 0, sizeof(pad));
        pad.buttons = f.buttons;
        pad.leftStick.x = f.lx;  pad.leftStick.y = f.ly;
        pad.rightStick.x = f.rx; pad.rightStick.y = f.ry;
        pad.analogButtons.l2 = f.l2; pad.analogButtons.r2 = f.r2;
        pad.quat.w = 1.0f;
        pad.connected = 1;
        uint64_t t0 = mono_ns();
        g_inject(&pad);
        uint64_t t1 = mono_ns();
        ++frames;
        kbm_samples_add(&ins, (uint32_t)((t1 - t0) / 1000u));
        if (evt && t1 > evt) kbm_samples_add(&e2i, (uint32_t)((t1 - evt) / 1000u));
        if (t1 >= next_stats) {
            uint32_t n1, a50, a95, a99, amx, n2, b50, b95, b99, bmx;
            kbm_samples_take(&ins, &n1, &a50, &a95, &a99, &amx);
            kbm_samples_take(&e2i, &n2, &b50, &b95, &b99, &bmx);
            pthread_mutex_lock(&g_lock);
            if (n2) { g_rt.e2i_p50_us = b50; g_rt.e2i_p95_us = b95; }
            KbmWheelDiag wd = g_wdiag;
            memset(&g_wdiag, 0, sizeof(g_wdiag));
            int w_layers = g_engine.map.has_layers, w_layer = g_engine.layer;
            pthread_mutex_unlock(&g_lock);
            int long_window = (t1 - g_start_ns) > 120000000000ull;
            KLOG("INJECT %ds hz=%d frames=%u insert_us p50=%u p95=%u max=%u | usb_event->insert_us n=%u p50=%u p95=%u p99=%u max=%u | total=%llu\n",
                 long_window ? 60 : 5, hz, n1, a50, a95, amx, n2, b50, b95, b99, bmx, (unsigned long long)frames);
            {   /* v66 tick-latency window, same cadence as INJECT */
                KbmV66Diag d66;
                api_v66_summary(NULL, &d66);
                KLOG("v66 tick hz=%d verdict=%s win=%u late=%u%% severe=%u skipped=%u late_us p50=%u p95=%u max=%u work_us p50=%u p95=%u max=%u dev_max_us=%u\n",
                     d66.hz, d66.verdict, d66.window_ticks,
                     d66.late_pct, d66.severe_ticks,
                     d66.skipped_deadlines, d66.lateness_p50_us,
                     d66.lateness_p95_us, d66.lateness_max_us,
                     d66.work_p50_us, d66.work_p95_us,
                     d66.work_max_us, d66.interval_dev_max_us);
            }
            {   /* v67 raw-age window, same cadence as INJECT */
                KbmV67Diag d67;
                api_v67_summary(NULL, &d67);
                if (d67.flushes)
                    KLOG("v67 rawage hz=%d verdict=%s win_reports=%u per_flush_x100=%u oldest_us p50=%u p95=%u max=%u weighted_us p50=%u p95=%u mean=%u stale=%u\n",
                         d67.hz, d67.verdict, d67.window_reports,
                         d67.reports_per_flush_x100,
                         d67.oldest_p50_us, d67.oldest_p95_us,
                         d67.oldest_max_us, d67.weighted_p50_us,
                         d67.weighted_p95_us, d67.weighted_mean_us,
                         d67.stale_reports);
            }
            {   /* v68 early-wake window, same cadence as INJECT */
                KbmV68Diag d68;
                api_v68_summary(NULL, &d68);
                if (d68.wakes_total)
                    KLOG("v68 earlywake hz=%d verdict=%s win_wakes=%u suppressed_soon=%u suppressed_cap=%u saved_us p50=%u p95=%u mean=%u max=%u event_age_mean_us=%u\n",
                         d68.hz, d68.verdict, d68.window_wakes,
                         d68.window_suppressed_soon,
                         d68.window_suppressed_cap, d68.saved_p50_us,
                         d68.saved_p95_us, d68.saved_mean_us,
                         d68.saved_max_us, d68.event_age_mean_us);
            }
            {   /* v71 anti-judder window, same cadence as INJECT */
                KbmV71Diag d71;
                api_v71_summary(NULL, &d71);
                if (d71.enabled || d71.smoothed_flushes)
                    KLOG("v71 antijudder hz=%d verdict=%s enabled=%d k=%d flushes=%llu smoothed=%llu flick_bypass=%llu reversal=%llu age=%llu pending=%lld,%lld max_pending=%lld\n",
                         d71.hz, d71.verdict, d71.enabled, d71.k,
                         (unsigned long long)d71.flushes,
                         (unsigned long long)d71.smoothed_flushes,
                         (unsigned long long)d71.bypass_flick,
                         (unsigned long long)d71.reversal_flushes,
                         (unsigned long long)d71.age_flushes,
                         (long long)d71.pending_x, (long long)d71.pending_y,
                         (long long)d71.max_pending);
            }
            {   /* v72 adaptive-interval window, INJECT cadence */
                KbmV72Diag d72;
                api_v72_summary(NULL, &d72);
                if (d72.decisions)
                    KLOG("v72 adaptjudder hz=%d verdict=%s source=%s interval_us=%u candidate_us=%u k=%d holding=%d class_hz=%d gap_p50_us=%u evidence_age_ms=%d adoptions=%llu\n",
                         d72.injector_hz, d72.verdict, d72.source,
                         d72.interval_us, d72.candidate_us, d72.k,
                         d72.holding, d72.class_hz, d72.gap_p50_us,
                         d72.evidence_age_ms,
                         (unsigned long long)d72.adoptions);
            }
            {   /* v73 remembered-preference window, INJECT cadence */
                KbmV73Diag d73;
                api_v73_summary(NULL, &d73);
                if (d73.restored_on || d73.toggles || d73.save_pending)
                    KLOG("v73 judderpref verdict=%s saved=%d live=%d restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d73.verdict, d73.saved, d73.live,
                         d73.restored_on, d73.save_pending,
                         (unsigned long long)d73.toggles,
                         (unsigned long long)d73.saves_ok,
                         (unsigned long long)d73.saves_failed);
            }
            {   /* v86 remembered-preference window, INJECT cadence */
                KbmV86Diag d86;
                api_v86_summary(NULL, &d86);
                if (d86.restored_on || d86.toggles || d86.save_pending)
                    KLOG("v86 tvreadable verdict=%s saved=%d live=%d font_pct=%d restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d86.verdict, d86.saved, d86.live, d86.font_pct,
                         d86.restored_on, d86.save_pending,
                         (unsigned long long)d86.toggles,
                         (unsigned long long)d86.saves_ok,
                         (unsigned long long)d86.saves_failed);
            }
            {   /* v87 remembered-preference window, INJECT cadence */
                KbmV87Diag d87;
                pthread_mutex_lock(&g_lock);
                api_v87_summary(NULL, &d87);
                pthread_mutex_unlock(&g_lock);
                if (d87.restored_on || d87.toggles || d87.save_pending ||
                    d87.latch_presses)
                    KLOG("v87 aimtoggle verdict=%s saved=%d live=%d latch=%d physical=%d presses=%llu resets=%llu restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d87.verdict, d87.saved, d87.live,
                         d87.latch_active, d87.physical_down,
                         (unsigned long long)d87.latch_presses,
                         (unsigned long long)d87.latch_resets,
                         d87.restored_on, d87.save_pending,
                         (unsigned long long)d87.toggles,
                         (unsigned long long)d87.saves_ok,
                         (unsigned long long)d87.saves_failed);
            }
            {   /* v88 remembered-preference window, INJECT cadence */
                KbmV88Diag d88;
                pthread_mutex_lock(&g_lock);
                api_v88_summary(NULL, &d88);
                pthread_mutex_unlock(&g_lock);
                if (d88.restored_on || d88.toggles || d88.save_pending ||
                    d88.latch_presses)
                    KLOG("v88 sprinttoggle verdict=%s saved=%d live=%d latch=%d physical=%d presses=%llu resets=%llu restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d88.verdict, d88.saved, d88.live,
                         d88.latch_active, d88.physical_down,
                         (unsigned long long)d88.latch_presses,
                         (unsigned long long)d88.latch_resets,
                         d88.restored_on, d88.save_pending,
                         (unsigned long long)d88.toggles,
                         (unsigned long long)d88.saves_ok,
                         (unsigned long long)d88.saves_failed);
            }
            {   /* v89 remembered-preference window, INJECT cadence */
                KbmV89Diag d89;
                pthread_mutex_lock(&g_lock);
                api_v89_summary(NULL, &d89);
                pthread_mutex_unlock(&g_lock);
                if (d89.restored_on || d89.toggles || d89.save_pending ||
                    d89.latch_presses)
                    KLOG("v89 walktoggle verdict=%s saved=%d live=%d latch=%d physical=%d presses=%llu resets=%llu cancels=%llu restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d89.verdict, d89.saved, d89.live,
                         d89.latch_active, d89.physical_down,
                         (unsigned long long)d89.latch_presses,
                         (unsigned long long)d89.latch_resets,
                         (unsigned long long)d89.latch_cancels,
                         d89.restored_on, d89.save_pending,
                         (unsigned long long)d89.toggles,
                         (unsigned long long)d89.saves_ok,
                         (unsigned long long)d89.saves_failed);
            }
            {   /* v90 remembered-preference window, INJECT cadence */
                KbmV90Diag d90;
                pthread_mutex_lock(&g_lock);
                api_v90_summary(NULL, &d90);
                pthread_mutex_unlock(&g_lock);
                if (d90.restored_on || d90.toggles || d90.save_pending ||
                    d90.latch_presses)
                    KLOG("v90 crouchtoggle verdict=%s saved=%d live=%d latch=%d physical=%d presses=%llu resets=%llu cancels=%llu restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d90.verdict, d90.saved, d90.live,
                         d90.latch_active, d90.physical_down,
                         (unsigned long long)d90.latch_presses,
                         (unsigned long long)d90.latch_resets,
                         (unsigned long long)d90.latch_cancels,
                         d90.restored_on, d90.save_pending,
                         (unsigned long long)d90.toggles,
                         (unsigned long long)d90.saves_ok,
                         (unsigned long long)d90.saves_failed);
            }
            {   /* v91 remembered-preference window, INJECT cadence */
                KbmV91Diag d91;
                pthread_mutex_lock(&g_lock);
                api_v91_summary(NULL, &d91);
                pthread_mutex_unlock(&g_lock);
                if (d91.restored_on || d91.toggles || d91.save_pending ||
                    d91.latch_presses)
                    KLOG("v91 wheeltoggle verdict=%s saved=%d live=%d latch=%d physical=%d presses=%llu resets=%llu cancels=%llu restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d91.verdict, d91.saved, d91.live,
                         d91.latch_active, d91.physical_down,
                         (unsigned long long)d91.latch_presses,
                         (unsigned long long)d91.latch_resets,
                         (unsigned long long)d91.latch_cancels,
                         d91.restored_on, d91.save_pending,
                         (unsigned long long)d91.toggles,
                         (unsigned long long)d91.saves_ok,
                         (unsigned long long)d91.saves_failed);
            }
            {   /* v92 remembered-preference window, INJECT cadence */
                KbmV92Diag d92;
                pthread_mutex_lock(&g_lock);
                api_v92_summary(NULL, &d92);
                pthread_mutex_unlock(&g_lock);
                if (d92.restored_on || d92.toggles || d92.save_pending ||
                    d92.latch_presses)
                    KLOG("v92 cruisetoggle verdict=%s saved=%d live=%d latch=%d physical=%d presses=%llu resets=%llu cancels=%llu restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d92.verdict, d92.saved, d92.live,
                         d92.latch_active, d92.physical_down,
                         (unsigned long long)d92.latch_presses,
                         (unsigned long long)d92.latch_resets,
                         (unsigned long long)d92.latch_cancels,
                         d92.restored_on, d92.save_pending,
                         (unsigned long long)d92.toggles,
                         (unsigned long long)d92.saves_ok,
                         (unsigned long long)d92.saves_failed);
            }
            {   /* v94 remembered-preference window, INJECT cadence */
                KbmV94Diag d94;
                pthread_mutex_lock(&g_lock);
                api_v94_summary(NULL, &d94);
                pthread_mutex_unlock(&g_lock);
                if (d94.restored_on || d94.toggles || d94.save_pending ||
                    d94.latch_presses)
                    KLOG("v94 braketoggle verdict=%s saved=%d live=%d latch=%d physical=%d presses=%llu resets=%llu cancels=%llu restored_on=%d save_pending=%d toggles=%llu saves_ok=%llu saves_failed=%llu\n",
                         d94.verdict, d94.saved, d94.live,
                         d94.latch_active, d94.physical_down,
                         (unsigned long long)d94.latch_presses,
                         (unsigned long long)d94.latch_resets,
                         (unsigned long long)d94.latch_cancels,
                         d94.restored_on, d94.save_pending,
                         (unsigned long long)d94.toggles,
                         (unsigned long long)d94.saves_ok,
                         (unsigned long long)d94.saves_failed);
            }
            {   /* v93 preset window, INJECT cadence */
                KbmV93Diag d93;
                pthread_mutex_lock(&g_lock);
                api_v93_summary(NULL, &d93);
                pthread_mutex_unlock(&g_lock);
                if (d93.on_count || d93.save_pending)
                    KLOG("v93 accesspreset verdict=%s on=%d/8 saved_on=%d save_pending=%d missing=%s\n",
                         d93.verdict, d93.on_count, d93.saved_on_count,
                         d93.save_pending, d93.missing_pt);
            }
            if (wd.reports || wd.dropped || wd.frames) {
                /* steering / pedals the wheel sent vs what the virtual DualSense got (LX 128 = centre) */
                unsigned secs = long_window ? 60u : 5u;
                KLOG("WHEEL %us t=%llus reports=%u (%u/s) dropped=%u steer=%d..%d deg gas<=%d%% brake<=%d%% clutch<=%d%% buttons=0x%05x mode=%s"
                     " | to game: LX %d..%d L2<=%d R2<=%d (%u frames)\n",
                     secs, (unsigned long long)((t1 - g_start_ns) / 1000000000ull), wd.reports, wd.reports / secs, wd.dropped,
                     wd.reports ? wd.steer_min : 0, wd.reports ? wd.steer_max : 0, wd.gas_max, wd.brake_max, wd.clutch_max,
                     (unsigned)wd.buttons, w_layers ? layer_name(w_layer) : "no vehicle modes",
                     wd.frames ? wd.lx_min : 128, wd.frames ? wd.lx_max : 128, wd.l2_max, wd.r2_max, wd.frames);
            }
            next_stats = t1 + (long_window ? 60000000000ull : 5000000000ull);
        }
        if (t1 >= next_cam_stats) {
            /* v26 delivery log, always 5 s: holes/dropped/clip/falls. */
            KbmV26Stats win;
            KbmV26State cstate;
            int64_t pdx = 0, pdy = 0;
            uint32_t gp50, gp95;
            pthread_mutex_lock(&g_lock);
            cam_ensure_init_locked();
            kbm_v26_stats_window_take(&g_cam_stats, &win);
            cstate = g_cam_hyst.state;
            kbm_v26_accum_pending(&g_cam_accum, &pdx, &pdy, NULL);
            gp50 = g_hid_diag.gap_us_p50;
            gp95 = g_hid_diag.gap_us_p95;
            pthread_mutex_unlock(&g_lock);
            if (kbm_v26_stats_window_active(&win)) {
                char line[640];
                kbm_v26_format_log(line, sizeof(line), cstate, &win,
                                   pdx, pdy, gp50, gp95);
                KLOG("%s\n", line);
            }
            {   /* v27 zoom scale window, same 5 s cadence */
                char zline[640];
                if (gta6_zoom_log_take(zline, sizeof(zline)))
                    KLOG("%s\n", zline);
            }
            next_cam_stats = t1 + 5000000000ull;
        }
        /* v66: phase-preserving deadline grid. A late tick no
         * longer resets the cadence phase (the v65 judder source);
         * past grid points are skipped+counted, never burst.
         * v68: an early tick does not consume or shift the grid
         * deadline; the wait that follows is sliced so a pending
         * input event can wake the next extra tick early. */
        {
            uint64_t tick_end = mono_ns();
            if (!early_tick) {
                pthread_mutex_lock(&g_v66_lock);
                kbm_v66_advance(&g_v66_state, hz, tick_deadline,
                                now, tick_end);
                next = g_v66_state.next_deadline_ns;
                pthread_mutex_unlock(&g_v66_lock);
            }
            early_tick = v68_wait_until(next, hz, now);
        }
    }
    return NULL;
}

/* ---------------------------------------------------------------- probe */
#define PROBE_BOOT 1
#define PROBE_PAD  2
/* Bitmask: PROBE_BOOT = boot keyboard/mouse interfaces, PROBE_PAD = Xbox controller interface. */
/* USB product string (ASCII part), for telling a Hori wheel from a Hori pad. */
static void usb_product_string(int fd, const struct usb_device_descriptor *dev, char *out, size_t n) {
    out[0] = 0;
    if (!dev->iProduct || n < 2) return;
    uint8_t raw[128];
    struct usb_gen_descriptor g;
    memset(&g, 0, sizeof(g));
    g.ugd_data = raw; g.ugd_maxlen = sizeof(raw);
    g.ugd_string_index = dev->iProduct; g.ugd_lang_id = 0x0409;
    if (ioctl(fd, USB_GET_STRING_DESC, &g) != 0 || raw[1] != 3) return;
    size_t k = 0;
    for (int i = 2; i + 1 < raw[0] && i + 1 < (int)sizeof(raw) && k + 1 < n; i += 2)
        out[k++] = raw[i] >= 0x20 && raw[i] < 0x7f && !raw[i + 1] ? (char)raw[i] : '?';
    out[k] = 0;
}

/* Devices the bridge doesn't use, logged once each (a new wheel / pad shows up in the log). */
static void log_unused_once(const char *path, uint16_t vid, uint16_t pid, const uint8_t *d, size_t n) {
    static uint32_t seen[24];
    static char seen_path[24][16];
    uint32_t key = (uint32_t)vid << 16 | pid;
    for (int i = 0; i < 24; ++i) if (seen[i] == key && !strcmp(seen_path[i], path)) return;
    int slot = -1;
    for (int i = 0; i < 24 && slot < 0; ++i) if (!seen[i]) slot = i;
    if (slot < 0) return;   /* table full: stay quiet rather than log every second */
    seen[slot] = key;
    snprintf(seen_path[slot], sizeof(seen_path[slot]), "%s", path);
    char cls[96]; size_t k = 0; cls[0] = 0;
    for (size_t i = 0; i + 2 <= n && k + 12 < sizeof(cls);) {
        uint8_t len = d[i];
        if (len < 2 || len > n - i) break;
        if (d[i + 1] == 4 && len >= 9 && d[i + 3] == 0) k += (size_t)snprintf(cls + k, sizeof(cls) - k, "%s%02x/%02x/%02x", k ? " " : "", d[i + 5], d[i + 6], d[i + 7]);
        i += len;
    }
    KLOG("USB %04x:%04x at %s not used (interfaces class/sub/proto: %s)\n", vid, pid, path, cls[0] ? cls : "?");
}

/* v46 cheap identity check for the scanner cache: open + device
 * descriptor only (no full config fetch/parse). 1 = identity read
 * (Sony excluded, same rule as probe_device), 0 = absent/unreadable. */
static int probe_identity(const char *path, uint16_t *vid_out,
                          uint16_t *pid_out) {
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return 0;
    struct usb_device_descriptor dev;
    memset(&dev, 0, sizeof(dev));
    int have = ioctl(fd, USB_GET_DEVICE_DESC, &dev) == 0 &&
               UGETW(dev.idVendor) != KBM_SONY_VID;
    if (have) {
        *vid_out = UGETW(dev.idVendor);
        *pid_out = UGETW(dev.idProduct);
    }
    close(fd);
    return have;
}

static int probe_device(const char *path, HidBootLayout *layout, KbmPadLayout *pad, uint16_t *vid_out, uint16_t *pid_out, KbmHidInventory *inventory_out) {
    HidBootLayout dummy;
    KbmHidInventory inv_dummy;
    if (!layout) layout = &dummy;
    if (!inventory_out) inventory_out = &inv_dummy;
    memset(inventory_out, 0, sizeof(*inventory_out));
    inventory_out->best_keyboard = inventory_out->best_mouse = -1;
    layout->keyboard_iface = layout->keyboard_ep = layout->mouse_iface = layout->mouse_ep = -1;
    if (pad) { memset(pad, 0, sizeof(*pad)); pad->type = KBM_PAD_NONE; pad->iface = pad->ep_in = pad->ep_out = -1; }
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return 0;
    /* v41: composite gamer devices (audio+RGB+vendor) exceed 2048 B of
     * config descriptor and were invisible. Static 8 KiB, serialized:
     * probe runs on scanner/watcher threads. */
    static uint8_t data[8192];
    static pthread_mutex_t probe_lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&probe_lock);
    struct usb_gen_descriptor ugd;
    memset(&ugd, 0, sizeof(ugd));
    ugd.ugd_data = data;
    ugd.ugd_maxlen = sizeof(data);
    struct usb_device_descriptor dev;
    memset(&dev, 0, sizeof(dev));
    int have = ioctl(fd, USB_GET_DEVICE_DESC, &dev) == 0 && UGETW(dev.idVendor) != KBM_SONY_VID;
    int desc = have && ioctl(fd, USB_GET_FULL_DESC, &ugd) == 0 && ugd.ugd_actlen <= sizeof(data);
    int ok = 0;
    KbmWheelId wid;
    uint16_t vid = have ? UGETW(dev.idVendor) : 0, pid = have ? UGETW(dev.idProduct) : 0;
    char product[64] = "";
    KbmPadLayout xl;
    int xinput = desc && kbm_pad_find(data, ugd.ugd_actlen, &xl) && xl.type == KBM_PAD_X360;
    if (have && vid == KBM_HORI_VID) usb_product_string(fd, &dev, product, sizeof(product));
    int is_wheel = have && kbm_wheel_identify(vid, pid, UGETW(dev.bcdDevice), product, xinput, &wid);
    if (is_wheel && (wid.mode == KBM_WHEEL_COMPAT || wid.mode == KBM_WHEEL_G923_PS) && mono_ns() < g_wheel_switch_block_until)
        is_wheel = 0;   /* a mode switch just failed: don't retry every second */
    if (is_wheel && wid.mode == KBM_WHEEL_CAPTURE && wheel_captured((uint32_t)vid << 16 | pid))
        is_wheel = 0;   /* recorded once already this session */
    if (desc && !is_wheel) {
        int boot = hid_boot_find(data, ugd.ugd_actlen, layout);
        int inv_rc = kbm_hid_parse_config(data, ugd.ugd_actlen, inventory_out);
        if (inv_rc == KBM_HID_OK) {
            if (inventory_out->best_keyboard >= 0 && layout->keyboard_ep < 0) {
                const KbmHidCandidate *c = &inventory_out->candidates[inventory_out->best_keyboard];
                if (c->best_endpoint >= 0) {
                    layout->keyboard_iface = c->interface_number;
                    layout->keyboard_ep = c->endpoints[c->best_endpoint].address;
                }
            }
            if (inventory_out->best_mouse >= 0 && layout->mouse_ep < 0) {
                const KbmHidCandidate *c = &inventory_out->candidates[inventory_out->best_mouse];
                if (c->best_endpoint >= 0) {
                    layout->mouse_iface = c->interface_number;
                    layout->mouse_ep = c->endpoints[c->best_endpoint].address;
                }
            }
            if (layout->keyboard_ep >= 0 || layout->mouse_ep >= 0) ok |= PROBE_BOOT;
        } else if (boot) ok |= PROBE_BOOT;
    }
    if (desc && pad && !is_wheel && kbm_pad_find(data, ugd.ugd_actlen, pad)) ok |= PROBE_PAD;
    if (desc && pad && is_wheel) {
        int found = wid.mode == KBM_WHEEL_XINPUT ? xinput && (*pad = xl, 1) : kbm_wheel_find_iface(data, ugd.ugd_actlen, pad);
        if (found) {
            pad->type = KBM_PAD_WHEEL;
            if (g_probe_wid) *g_probe_wid = wid;
            ok |= PROBE_PAD;
        }
    }
    if (have && desc && !ok && pad) log_unused_once(path, vid, pid, data, ugd.ugd_actlen);
    if (vid_out) *vid_out = have ? UGETW(dev.idVendor) : 0;
    if (pid_out) *pid_out = have ? UGETW(dev.idProduct) : 0;
    close(fd);
    pthread_mutex_unlock(&probe_lock);
    return ok;
}
static int probe_boot_device(const char *path, HidBootLayout *layout, uint16_t *vid_out, uint16_t *pid_out) {
    return probe_device(path, layout, NULL, vid_out, pid_out, NULL) & PROBE_BOOT;
}

/* After a release: does the PS5 own the interfaces again? (0 = driver attached) */
static void log_native_driver_state(void) {
    int found = 0;
    for (int bus = KBM_BUS_MIN; bus <= KBM_BUS_MAX; bus++) {
        for (int dev = KBM_DEV_MIN; dev <= KBM_DEV_MAX; dev++) {
            char path[32];
            HidBootLayout l;
            snprintf(path, sizeof(path), "/dev/ugen%d.%d", bus, dev);
            if (!probe_boot_device(path, &l, NULL, NULL)) continue;
            int fd = open(path, O_RDONLY | O_NONBLOCK);
            if (fd < 0) continue;
            int a = l.keyboard_iface, b = l.mouse_iface;
            int ka = a >= 0 && ioctl(fd, USB_IFACE_DRIVER_ACTIVE, &a) == 0;
            int ma = b >= 0 && ioctl(fd, USB_IFACE_DRIVER_ACTIVE, &b) == 0;
            close(fd);
            KLOG("RELEASE check %s: PS5 driver keyboard=%s mouse=%s\n", path,
                 l.keyboard_iface < 0 ? "-" : ka ? "ATTACHED" : "none", l.mouse_iface < 0 ? "-" : ma ? "ATTACHED" : "none");
            found = 1;
        }
    }
    if (!found) KLOG("RELEASE check: no keyboard/mouse visible yet (still re-enumerating?)\n");
}

static int set_hid_protocol(int fd, int iface, int protocol) {
    struct usb_ctl_request req;
    memset(&req, 0, sizeof(req));
    req.ucr_request.bmRequestType = UT_WRITE_CLASS_INTERFACE;
    req.ucr_request.bRequest = 0x0b;
    USETW(req.ucr_request.wValue, (uint16_t)protocol);
    USETW(req.ucr_request.wIndex, (uint16_t)iface);
    USETW(req.ucr_request.wLength, 0);
    return ioctl(fd, USB_DO_REQUEST, &req);
}
/* v42 SET_IDLE(0): report only on change. An idle rate inherited
 * from the PS5 driver makes keyboards repeat the same report,
 * inflating polling stats and confusing anti-stuck. Failure is
 * non-fatal: some receivers stall this request and keep working. */
static int set_hid_idle_zero(int fd, int iface) {
    uint8_t b_request = 0;
    uint16_t wvalue = kbm_v42_set_idle_wvalue(0, 0, &b_request);
    struct usb_ctl_request req;
    memset(&req, 0, sizeof(req));
    req.ucr_request.bmRequestType = UT_WRITE_CLASS_INTERFACE;
    req.ucr_request.bRequest = b_request;
    USETW(req.ucr_request.wValue, wvalue);
    USETW(req.ucr_request.wIndex, (uint16_t)iface);
    USETW(req.ucr_request.wLength, 0);
    return ioctl(fd, USB_DO_REQUEST, &req);
}
/* v43 LED sync: SET_REPORT(Output) with the lock state. Descriptor
 * fields win; a boot keyboard without proven LED fields gets the
 * standard boot LED byte. Failure is non-fatal (some receivers
 * stall output reports) and counted. Runs on the worker thread
 * that owns the fd, never under g_lock. */
static int send_led_report(int fd, int iface, const KbmHidReportMap *map,
                           int map_valid, const KbmV43LockState *st) {
    uint8_t data[1 + KBM_HID_MAX_REPORT_BYTES];
    uint8_t report_id = 0;
    int len = 0;
    if (fd < 0 || iface < 0 || !st) return -1;
    if (map_valid && map && map->has_leds) {
        len = kbm_v43_build_led_report(map, st, data + 1,
                                       KBM_HID_MAX_REPORT_BYTES, &report_id);
        if (len <= 0) return -1;
        if (report_id) data[0] = report_id;
        else memmove(data, data + 1, (size_t)len);
    } else {
        data[0] = kbm_v43_boot_led_byte(st);
        len = 1;
    }
    uint8_t b_request = 0;
    uint16_t wvalue = kbm_v43_set_report_wvalue(report_id, &b_request);
    struct usb_ctl_request req;
    memset(&req, 0, sizeof(req));
    req.ucr_data = data;
    req.ucr_request.bmRequestType = UT_WRITE_CLASS_INTERFACE;
    req.ucr_request.bRequest = b_request;
    USETW(req.ucr_request.wValue, wvalue);
    USETW(req.ucr_request.wIndex, (uint16_t)iface);
    USETW(req.ucr_request.wLength, (uint16_t)(len + (report_id ? 1 : 0)));
    return ioctl(fd, USB_DO_REQUEST, &req);
}
/* v44 receiver resync: GET_REPORT(Input) for the current key/button
 * state. Runs on the worker thread that owns the fd, never under
 * g_lock. Failure (stall/refusal) is non-fatal and counted by the
 * caller; no state is invented without an answer. *got follows the
 * fetch_report_map convention: actlen when the driver sets it, else
 * the requested length (buffer is pre-zeroed by the caller, so a
 * silent receiver reads as an empty/zeroed report = released). */
static int get_input_report(int fd, int iface, uint8_t report_id,
                            uint8_t *buf, uint16_t want, int *got) {
    if (fd < 0 || iface < 0 || !buf || !want) return -1;
    uint8_t b_request = 0;
    uint16_t wvalue = kbm_v44_get_report_wvalue(report_id, &b_request);
    struct usb_ctl_request req;
    memset(&req, 0, sizeof(req));
    req.ucr_data = buf;
    req.ucr_request.bmRequestType = UT_READ_CLASS_INTERFACE;
    req.ucr_request.bRequest = b_request;
    USETW(req.ucr_request.wValue, wvalue);
    USETW(req.ucr_request.wIndex, (uint16_t)iface);
    USETW(req.ucr_request.wLength, want);
    int rc = ioctl(fd, USB_DO_REQUEST, &req);
    if (got) {
        int n = req.ucr_actlen ? (int)req.ucr_actlen : (int)want;
        if (n > (int)want) n = (int)want;
        *got = rc == 0 ? n : 0;
    }
    return rc;
}
static int sys_ioctl(int fd, unsigned long req, void *arg) { return ioctl(fd, req, arg); }

/* HID GET_PROTOCOL: 0 = boot, 1 = report, -1 = request failed. */
static int get_protocol(int fd, int iface) {
    struct usb_ctl_request req;
    uint8_t v = 0xff;
    memset(&req, 0, sizeof(req));
    req.ucr_data = &v;
    req.ucr_request.bmRequestType = UT_READ_CLASS_INTERFACE;
    req.ucr_request.bRequest = 0x03;
    USETW(req.ucr_request.wValue, 0);
    USETW(req.ucr_request.wIndex, (uint16_t)iface);
    USETW(req.ucr_request.wLength, 1);
    if (ioctl(fd, USB_DO_REQUEST, &req) != 0) return -1;
    return v;
}
/* SET_PROTOCOL(boot) and check it stuck (a PS5 driver that was still attaching
 * may have switched the interface back to report protocol). 0 ok. */
static int ensure_hid_protocol(int fd, int iface, int protocol, const char *what) {
    for (int attempt = 1; attempt <= 4; ++attempt) {
        if (set_hid_protocol(fd, iface, protocol) != 0) { KLOG("SET_PROTOCOL %s try %d errno=%d\n", what, attempt, errno); sleep_ns(100000000ull); continue; }
        int p = get_protocol(fd, iface);
        if (p == protocol || p == -1) {
            if (attempt > 1) KLOG("SET_PROTOCOL %s: protocol %d after %d tries\n", what, protocol, attempt);
            return 0;
        }
        KLOG("SET_PROTOCOL %s try %d: device still reports protocol %d (wanted %d)\n", what, attempt, p, protocol);
        sleep_ns(100000000ull);
    }
    return -1;
}
static int fetch_report_map(int fd, const KbmHidCandidate *cand, KbmHidReportMap *map) {
    /* Shared scratch, serialized: two workers fetching descriptors at once
     * must not swap maps. Mutex instead of TLS (payload TLS is unproven). */
    static uint8_t raw[KBM_HID_MAX_DESC_BYTES];
    static pthread_mutex_t raw_lock = PTHREAD_MUTEX_INITIALIZER;
    if (!cand || !map || cand->report_desc_len == 0) return -1;
    pthread_mutex_lock(&raw_lock);
    uint16_t want = cand->report_desc_len;
    if (want > sizeof(raw)) want = sizeof(raw);
    struct usb_ctl_request req;
    memset(&req, 0, sizeof(req));
    req.ucr_data = raw;
    req.ucr_request.bmRequestType = UT_READ_CLASS_INTERFACE;
    req.ucr_request.bRequest = UR_GET_DESCRIPTOR;
    USETW(req.ucr_request.wValue, 0x2200);
    USETW(req.ucr_request.wIndex, cand->interface_number);
    USETW(req.ucr_request.wLength, want);
    if (ioctl(fd, USB_DO_REQUEST, &req) != 0) { pthread_mutex_unlock(&raw_lock); return -1; }
    uint16_t got = req.ucr_actlen ? req.ucr_actlen : want;
    if (got > want) got = want;
    int rc = kbm_hid_parse_report_descriptor(raw, got, map);
    /* v50: record against old/new caps; declared length over the
     * buffer is an honest over-cap refusal, never a silent cut. */
    v50_record(cand->report_desc_len,
               rc == KBM_HID_OK ? map->field_count : 0,
               rc == KBM_HID_OK ? map->max_input_bytes : 0,
               rc == KBM_HID_OK && cand->report_desc_len <= sizeof(raw));
    pthread_mutex_unlock(&raw_lock);
    return rc;
}

/* Did a PS5 driver grab one of our interfaces again? Detach and restore protocol. */
/* kb_protocol/mouse_protocol: the protocols chosen at take time (v22 mouse
 * may be Report); -1 = unknown, fall back to the report-only flag. */
static int reclaim_ifaces_inv(int fd, const HidBootLayout *l, const KbmHidInventory *inv, const char *path,
                              int kb_protocol, int mouse_protocol,
                              int consumer_iface) {
    int n = 0;
    int seen[16]; int nseen = 0;
    for (int pass = 0; pass < 3; ++pass) {
        int count = pass == 0 ? 2 : pass == 1 ? (inv ? inv->candidate_count : 0) : 1;
        for (int k = 0; k < count; ++k) {
            int iface, protocol = 0;
            const char *what = "hid";
            if (pass == 0) {
                iface = k == 0 ? l->keyboard_iface : l->mouse_iface;
                what = k == 0 ? "kb" : "mouse";
                if (inv) {
                    int best = k == 0 ? inv->best_keyboard : inv->best_mouse;
                    if (best >= 0 && (inv->candidates[best].flags & KBM_HID_CAND_REPORT_ONLY)) protocol = 1;
                }
                int chosen = k == 0 ? kb_protocol : mouse_protocol;
                if (chosen == 0 || chosen == 1) protocol = chosen;
            } else if (pass == 2) {
                iface = consumer_iface; /* v42 media interface, report proto */
                protocol = 1;
                what = "consumer";
            } else {
                const KbmHidCandidate *c = &inv->candidates[k];
                if (c->flags & KBM_HID_CAND_IGNORED) continue;
                if (k != inv->best_keyboard && k != inv->best_mouse) continue;
                iface = c->interface_number;
                protocol = (c->flags & KBM_HID_CAND_REPORT_ONLY) ? 1 : 0;
                int chosen = k == inv->best_mouse && k != inv->best_keyboard ? mouse_protocol
                           : k == inv->best_keyboard && k != inv->best_mouse ? kb_protocol
                           : mouse_protocol >= 0 ? mouse_protocol : kb_protocol;
                if (chosen == 0 || chosen == 1) protocol = chosen;
            }
            if (iface < 0) continue;
            int dup = 0;
            for (int i = 0; i < nseen; ++i) dup |= seen[i] == iface;
            if (dup) continue;
            if (nseen < 16) seen[nseen++] = iface;
            int q = iface;
            if (ioctl(fd, USB_IFACE_DRIVER_ACTIVE, &q) != 0) continue;
            q = iface;
            int rc = ioctl(fd, USB_IFACE_DRIVER_DETACH, &q);
            int prc = ensure_hid_protocol(fd, iface, protocol, what);
            KLOG("RECLAIM %s iface=%d: PS5 driver attached again; detach rc=%d protocol %d %s\n",
                 path, iface, rc, protocol, prc == 0 ? "ok" : "FAILED");
            ++n;
        }
    }
    return n;
}

/* ---------------------------------------------------------------- report sink */
typedef struct {
    int owner;               /* worker index */
    unsigned mouse_logged, kb_logged;
    int f6_was, f7_was, f8_was, f9_was, f10_was, f11_was, f12_was;
    int menu_chord_was;
    int icons_chord_was; /* v25 Ctrl+Alt+I toggle/kill switch */
    int enter_was, mouse1_was;
    int touchpad_was;
    KbmLunaTripleTap touchpad_tap;
    unsigned aim_hotkey_was; /* bitmask: sens+/-, ads+/-, y+/- */
    KbmMouseFmt mfmt;        /* mice that don't send boot reports (issue #4) */
    int has_mouse;           /* this device also has a mouse interface */
    int kb_drop_logged;      /* non-boot keyboard reports ignored (issue #5) */
    KbmHidReportMap maps[KBM_MAX_EP];
    int map_valid[KBM_MAX_EP];
    int ep_kind[KBM_MAX_EP]; /* 1 kb, 2 mouse, 3 both on one endpoint */
    int kb_ep_owner;
    int mouse_ep_owner;
    /* v22 report-protocol watchdog: if the mouse interface was switched to
     * Report but nothing decodes, fall back to Boot on this same worker
     * thread (the only thread allowed to issue control transfers here). */
    int fd;
    int mouse_iface;
    KbmUsbFs *usb;
    unsigned proto_decodable;    /* mouse reports decoded in Report mode */
    unsigned proto_undecodable;  /* consecutive mouse decode failures */
    int proto_fallback_done;
    int mouse_owner_buttons;
    int consumer_iface;      /* v42 media interface taken, -1 none */
    int kb_iface;            /* v43 keyboard iface for LED SET_REPORT */
    int led_map_valid;       /* v43 descriptor LED fields proven */
    KbmHidReportMap led_map; /* v43 kb report map (LED output part) */
    KbmV46EpHealth ep_health[KBM_MAX_EP]; /* v46 per-endpoint health */
    uint32_t ep_prev_ok[KBM_MAX_EP], ep_prev_stall[KBM_MAX_EP];
    uint32_t ep_prev_other[KBM_MAX_EP], ep_prev_start_ok[KBM_MAX_EP];
    uint32_t ep_prev_start_err[KBM_MAX_EP];
    uint64_t next_health_check_ns; /* v46 decision throttle */
    KbmV47State v47;               /* v47 measured polling + drain */
    int v47_poll_ms;               /* v47 timeout for the next poll */
    int v47_adaptive_logged;
    int mouse_ep_idx;              /* v47 mouse endpoint, -1 none */
    int mouse_nominal_hz;          /* v47 descriptor nominal, 0 unknown */
    int mouse_usb_speed;           /* v47 v30 speed, 0 unknown */
    uint64_t v47_prev_total;       /* mouse total_reports at last window */
    uint64_t v47_prev_ns;
    uint64_t next_v47_check_ns;
    uint32_t v47_poll_ready_total, v47_poll_idle_total;
    uint32_t v47_poll_late_total, v47_poll_err_total;
    uint32_t v47_prev_ready, v47_prev_idle, v47_prev_late, v47_prev_err;
    uint32_t v47_max_batch_sub;    /* largest service batch, sub-window */
    KbmV44Resync kb_resync;    /* v44 GET_REPORT resync, keyboard */
    KbmV44Resync mouse_resync; /* v44 GET_REPORT resync, mouse */
    uint64_t next_resync_check_ns; /* v44 decision throttle */
    KbmHidMouseState mouse_state[KBM_MAX_EP]; /* axis carry per endpoint */
    KbmV49State v49[KBM_MAX_EP];   /* v49 absolute pointer per endpoint */
    int v49_logged;                /* v49 absolute mouse announced once */
} KbmSinkCtx;
#define KBM_KIND_BOTH 3

typedef struct { uint8_t buttons; int32_t dx, dy, wheel, hwheel; } KbmMouseI32;
/* v49: absolute pointer (trackball/trackpad/tablet) -> relative
 * delta. Returns 1 when this report carried an absolute X/Y pair
 * (mi dx/dy replaced with the converted delta, possibly zero after
 * a rebase); 0 when relative axes own the report or there is no
 * absolute pair. Buttons/wheel already decoded stay untouched. */
static int v49_apply_absolute(KbmSinkCtx *c, int ep_idx,
                              const KbmHidReportMap *map,
                              const uint8_t *buf, uint32_t len,
                              uint64_t t_ns, KbmMouseI32 *mi) {
    if (ep_idx < 0 || ep_idx >= KBM_MAX_EP) return 0;
    int32_t adx = 0, ady = 0;
    if (!kbm_v49_decode(&c->v49[ep_idx], map, buf, len, t_ns,
                        &adx, &ady))
        return 0;
    mi->dx = adx;
    mi->dy = ady;
    v49_publish(&c->v49[ep_idx]);
    if (!c->v49_logged) {
        c->v49_logged = 1;
        KLOG("worker %d: v49 absolute pointer mouse (range %d x %d, "
             "position->delta, rebase on lift/jump)\n",
             c->owner, c->v49[ep_idx].range_x, c->v49[ep_idx].range_y);
    }
    return 1;
}
static int on_report_inner(void *user, int kind, const uint8_t *buf, uint32_t len, uint64_t t_ns,
                           const KbmReportMeta *meta, const KbmMouseI32 *mouse_override);
static int on_report(void *user, int kind, const uint8_t *buf, uint32_t len, uint64_t t_ns, const KbmReportMeta *meta) {
    return on_report_inner(user, kind, buf, len, t_ns, meta, NULL);
}
static int on_report_inner(void *user, int kind, const uint8_t *buf, uint32_t len, uint64_t t_ns,
                           const KbmReportMeta *meta, const KbmMouseI32 *mouse_override) {
    KbmSinkCtx *c = (KbmSinkCtx *)user;
    int ok, active = 0, captured = -1;
    uint8_t decoded[8];
    uint8_t synth[4] = {0, 0, 0, 0};
    KbmMouseI32 mi = {0, 0, 0, 0, 0};
    int mouse_i32_valid = 0;
    /* v41 NKRO full set; boot view in decoded[] feeds guided/hotkeys. */
    KbmHidKeyboardState kb_full;
    int kb_full_valid = 0;
    memset(&kb_full, 0, sizeof(kb_full));
    if (mouse_override) { mi = *mouse_override; mouse_i32_valid = 1; }
    int ep_idx = meta ? meta->idx : -1;
    /* v42 consumer/media: extra interface (KBM_KIND_CONSUMER) or a
     * consumer report ID riding the kb/mouse interface in report
     * protocol. Applied before kb/mouse decode; MEDIA_* codes live
     * outside the keyboard range, so neither side clears the other.
     * Boot-protocol reports are never read as consumer. */
    int consumer_decoded = 0;
    if (!mouse_i32_valid && ep_idx >= 0 && ep_idx < KBM_MAX_EP &&
        c->map_valid[ep_idx] && c->maps[ep_idx].has_consumer &&
        (kind == KBM_KIND_CONSUMER || kind == KBM_KIND_BOTH ||
         (meta && meta->protocol == 1))) {
        KbmV42ConsumerState cs;
        int cr = kbm_v42_decode_consumer(&c->maps[ep_idx], buf, len, &cs);
        if (cr == 1) {
            consumer_decoded = 1;
            char cmoved[64] = {0};
            int ccaptured = -1;
            pthread_mutex_lock(&g_lock);
            int cok = kbm_consumer_keys(&g_engine, c->owner,
                                        cs.keys, cs.count);
            if (cok) {
                ++g_hid_diag.consumer_reports;
                g_hid_diag.consumer_last_count = cs.count;
                g_hid_diag.consumer_unknown += (uint32_t)cs.unknown;
                if (g_engine.captured >= 0) {
                    ccaptured = g_engine.captured;
                    g_engine.captured = -1;
                    if (g_rt.capture_active) {
                        if (kbm_key_reserved((uint8_t)ccaptured)) {
                            snprintf(g_rt.cap_result,
                                     sizeof(g_rt.cap_result), "reserved");
                        } else {
                            int brc = kbm_config_bind(
                                &g_cfg, g_rt.cap_profile, g_rt.cap_action,
                                g_rt.cap_slot, (uint8_t)ccaptured,
                                cmoved, sizeof(cmoved));
                            if (brc < 0) {
                                snprintf(g_rt.cap_result,
                                         sizeof(g_rt.cap_result), "rejected");
                            } else {
                                const char *nm =
                                    kbm_key_name((uint8_t)ccaptured);
                                snprintf(g_rt.cap_result,
                                         sizeof(g_rt.cap_result), "%s",
                                         nm ? nm : "?");
                                config_changed(NULL);
                            }
                        }
                        g_rt.capture_active = 0;
                    }
                }
                if (g_injection_enabled && g_pending_evt_ns == 0)
                    g_pending_evt_ns = t_ns;
            }
            pthread_mutex_unlock(&g_lock);
            if (ccaptured >= 0) {
                const char *nm = kbm_key_name((uint8_t)ccaptured);
                KLOG("capture -> %s%s%s\n", nm ? nm : "?",
                     cmoved[0] ? " (moved from " : "",
                     cmoved[0] ? cmoved : "");
            }
            if (kind == KBM_KIND_CONSUMER) {
                g_last_input_ns = t_ns;
                return cok ? 0 : -1;
            }
        } else if (kind == KBM_KIND_CONSUMER) {
            return -1; /* consumer endpoint, undecodable report */
        }
    }
    if (kind == KBM_KIND_CONSUMER) return -1;
    if (!mouse_i32_valid && ep_idx >= 0 && ep_idx < KBM_MAX_EP && c->map_valid[ep_idx]) {
        const KbmHidReportMap *map = &c->maps[ep_idx];
        /* v21: a Boot-protocol report is already in boot shape. Never
         * decode a 4-byte boot mouse (or 8-byte boot keyboard) through a
         * rich report descriptor just because the descriptor announces
         * report IDs / 16-bit axes: that corrupted Y. Known 16-bit-in-
         * boot mice are handled by kbm_mouse_fix_i32 below. */
        int boot_shape = meta->protocol == 0 &&
            ((kind == KBM_KIND_MOUSE && len == 4) ||
             (kind == KBM_KIND_KEYBOARD && len == 8));
        int want_decode = !boot_shape && !c->mfmt.known &&
            (meta->protocol == 1 || kind == KBM_KIND_BOTH ||
             (kind == KBM_KIND_KEYBOARD && len != 8) ||
             (kind == KBM_KIND_MOUSE && len != 4) ||
             (meta->protocol != 0 && map->has_report_id));
        if (want_decode) {
            int r = 0;
            if (kind == KBM_KIND_BOTH) {
                uint8_t kb_dec[8]; int32_t hw = 0;
                KbmMouseI32 half = {0, 0, 0, 0, 0};
                int both = kbm_hid_decode_both_full_i32(map, buf, len, &kb_full,
                                                   &half.buttons, &half.dx, &half.dy,
                                                   &half.wheel, &hw); half.hwheel = hw;
                /* v49: absolute axes on a shared interface. */
                if (v49_apply_absolute(c, ep_idx, map, buf, len, t_ns,
                                       &half))
                    both |= 2;
                if (both & 1) {
                    kb_full_valid = 1;
                    kbm_v41_boot_view(kb_full.modifiers, kb_full.keys,
                                      kb_full.count, kb_full.rollover, kb_dec);
                }
                if (both & 2) {
                    KbmReportMeta m2 = *meta; m2.idx = -1; m2.protocol = 0;
                    uint8_t dummy[4] = {half.buttons, 0, 0, 0};
                    (void)on_report_inner(user, KBM_KIND_MOUSE, dummy, 4, t_ns, &m2, &half);
                }
                if (both & 1) {
                    memcpy(decoded, kb_dec, 8);
                    kind = KBM_KIND_KEYBOARD; buf = decoded; len = 8; r = 1;
                } else if (both & 2) {
                    return 0;
                } else {
                    r = both < 0 ? both : 0;
                }
            } else if (kind == KBM_KIND_KEYBOARD) {
                r = kbm_hid_decode_keyboard_full(map, buf, len, &kb_full);
                if (r == 1) {
                    kb_full_valid = 1;
                    kbm_v41_boot_view(kb_full.modifiers, kb_full.keys,
                                      kb_full.count, kb_full.rollover, decoded);
                    buf = decoded; len = 8;
                }
            } else if (kind == KBM_KIND_MOUSE) {
                int32_t hw = 0;
                r = kbm_hid_decode_mouse_i32(map, buf, len, &mi.buttons, &mi.dx,
                                             &mi.dy, &mi.wheel, &hw); mi.hwheel = hw;
                /* v49: absolute pointer axes (skipped by the relative
                 * decoder) become a delta; an absolute-only report
                 * with no buttons/wheel decodes here too. */
                if (v49_apply_absolute(c, ep_idx, map, buf, len, t_ns,
                                       &mi))
                    r = 1;
                if (r == 1) mouse_i32_valid = 1;
            }
            if (r == 1 && kind != KBM_KIND_KEYBOARD && meta->protocol == 1) {
                ++c->proto_decodable;
                c->proto_undecodable = 0;
            }
            if (r != 1 && (meta->protocol == 1 || kind == KBM_KIND_BOTH)) {
                /* v22: Report protocol with no decodable mouse reports at
                 * all (device ignored SET_PROTOCOL or descriptor lies):
                 * fall back to Boot once, on this worker thread. */
                if (kind != KBM_KIND_KEYBOARD && meta->protocol == 1 &&
                    !c->proto_fallback_done && c->proto_decodable == 0 &&
                    ++c->proto_undecodable >= 8 && c->fd >= 0 && c->mouse_iface >= 0) {
                    c->proto_fallback_done = 1;
                    int frc = set_hid_protocol(c->fd, c->mouse_iface, 0);
                    KLOG("worker %d: no decodable report-protocol mouse reports: fallback to boot protocol rc=%d\n",
                         c->owner, frc);
                    if (frc == 0) {
                        if (c->usb && ep_idx >= 0 && ep_idx < KBM_MAX_EP)
                            c->usb->ep[ep_idx].protocol = 0;
                        g_hid_diag.protocol = 0;
                        snprintf(g_hid_diag.protocol_name, sizeof(g_hid_diag.protocol_name), "boot");
                        snprintf(g_hid_diag.fallback_reason, sizeof(g_hid_diag.fallback_reason),
                                 "no_decodable_reports");
                    }
                }
                if (consumer_decoded) return 0; /* v42 media-only report */
                pthread_mutex_lock(&g_lock);
                if (test_hot_path_locked(t_ns))
                    kbm_test_rejected(&g_test, kind == KBM_KIND_MOUSE ? KBM_KIND_MOUSE : KBM_KIND_KEYBOARD, t_ns);
                else
                    ++g_test.mouse_rejected;
                pthread_mutex_unlock(&g_lock);
                return -1;
            }
        }
    }
    if (kind == KBM_KIND_BOTH) return -1;
    if (ep_idx >= 0 && ep_idx < KBM_MAX_EP && len >= 3) {
        int report_active = kind == KBM_KIND_KEYBOARD
            ? (buf[0] != 0 || (len >= 8 && (buf[2] || buf[3] || buf[4] || buf[5] || buf[6] || buf[7])))
            : mouse_i32_valid
            ? (mi.buttons != 0 || mi.dx != 0 || mi.dy != 0 || mi.wheel != 0)
            : (buf[0] != 0 || buf[1] != 0 || buf[2] != 0 || (len >= 4 && buf[3] != 0));
        int *owner_ep = kind == KBM_KIND_KEYBOARD ? &c->kb_ep_owner : &c->mouse_ep_owner;
        if (*owner_ep >= 0 && *owner_ep != ep_idx) {
            if (!report_active) return 0; /* idle chatter from another endpoint */
            if (kind == KBM_KIND_MOUSE && c->mouse_owner_buttons) return -1;
        }
        if (report_active) *owner_ep = ep_idx;
        if (kind == KBM_KIND_MOUSE && *owner_ep == ep_idx)
            c->mouse_owner_buttons = mouse_i32_valid ? mi.buttons != 0 : buf[0] != 0;
    }
    if (kind == KBM_KIND_KEYBOARD && kbm_keyboard_ignore(len, c->has_mouse)) {
        pthread_mutex_lock(&g_lock);
        if (test_hot_path_locked(t_ns)) kbm_test_rejected(&g_test, kind, t_ns);
        else ++g_test.kb_rejected;
        pthread_mutex_unlock(&g_lock);
        if (!c->kb_drop_logged) {
            c->kb_drop_logged = 1;
            KLOG("worker %d: ignoring %u-byte keyboard reports (not boot key reports; macro keys of a mouse?)\n", c->owner, (unsigned)len);
        }
        return 0;
    }
    if (kind != KBM_KIND_KEYBOARD && !mouse_i32_valid) {
        int sw = 0;
        if (kbm_mouse_fix_i32(&c->mfmt, buf, len, &mi.buttons, &mi.dx, &mi.dy, &mi.wheel, &sw))
            mouse_i32_valid = 1;
        if (sw) KLOG("worker %d: mouse reports read as %s\n", c->owner,
                     sw == KBM_MFMT_HID16 ? "16-bit X/Y (bytes 4-7)" : "boot X/Y again (bytes 1-2)");
    }
    if (kind != KBM_KIND_KEYBOARD) {
        if (!mouse_i32_valid && len >= 3) {
            mi.buttons = buf[0]; mi.dx = (int8_t)buf[1]; mi.dy = (int8_t)buf[2];
            mi.wheel = len >= 4 ? (int8_t)buf[3] : 0;
            mouse_i32_valid = 1;
        }
        /* Synthetic boot-shaped view for diagnostics/test state only;
         * engine and raw aim always receive the full int32 deltas. */
        synth[0] = mi.buttons;
        synth[1] = (uint8_t)(int8_t)(mi.dx > 127 ? 127 : mi.dx < -127 ? -127 : mi.dx);
        synth[2] = (uint8_t)(int8_t)(mi.dy > 127 ? 127 : mi.dy < -127 ? -127 : mi.dy);
        synth[3] = (uint8_t)(int8_t)(mi.wheel > 127 ? 127 : mi.wheel < -127 ? -127 : mi.wheel);
        buf = synth; len = 4;
    }
    char moved[64] = {0};
    int led_changed = 0;              /* v43 lock toggle this report */
    KbmV43LockState led_snapshot;     /* state to push after unlock */
    memset(&led_snapshot, 0, sizeof(led_snapshot));
    uint8_t guided_suppressed[8];
    const uint8_t *engine_buf = buf;
    int guided_enter_pending = 0;
    pthread_mutex_lock(&g_lock);
    /* The confirming Enter must not also leak as Cross into the PS5 menu.
     * Only suppress a fresh rising Enter in the physical_off stage; normal
     * Enter navigation everywhere else is untouched. */
    if (kind == KBM_KIND_KEYBOARD && len >= 8 && !KBM_DIAG_ONLY &&
        !kbm_test_key_down(&g_test, 0x28)) {
        int enter_present = 0;
        for (int j = 2; j < 8; ++j) if (buf[j] == 0x28) enter_present = 1;
        if (kb_full_valid)
            for (int j = 0; j < kb_full.count; ++j)
                if (kb_full.keys[j] == 0x28) enter_present = 1;
        if (enter_present) {
            /* v22: no full snapshot/evaluate for one Enter edge; sync the
             * runtime gates and read g_test directly (lock held). */
            test_sync_runtime_locked_noeval();
            kbm_test_evaluate(&g_test);
            if (!strcmp(g_test.stage, "physical_off") && g_test.enter_armed &&
                !(g_test.physical_known && g_test.physical_on_count > 0)) {
                memcpy(guided_suppressed, buf, sizeof(guided_suppressed));
                for (int j = 2; j < 8; ++j)
                    if (guided_suppressed[j] == 0x28) guided_suppressed[j] = 0;
                engine_buf = guided_suppressed;
                if (kb_full_valid)
                    kb_full.count = kbm_v41_remove_key(kb_full.keys, kb_full.count, 0x28);
            }
        }
    }
    /* Triple touchpad/M opens the LUNA menu.  The first two quick M taps
     * still behave as touchpad/map; the third is suppressed so opening the
     * menu does not also toggle the map again.  Slow M presses reset the
     * detector and remain normal map opens. */
    int triple_touchpad_menu = 0;
    if (kind == KBM_KIND_KEYBOARD && len >= 8 && !KBM_DIAG_ONLY &&
        (g_cfg.menu_hotkey == KBM_MENU_HOTKEY_TRIPLE_TOUCHPAD ||
         g_cfg.menu_hotkey == KBM_MENU_HOTKEY_ALL) &&
        !((buf[0] & 0x11) && (buf[0] & 0x44))) {
        int m_down = 0;
        for (int j = 2; j < 8; ++j) if (buf[j] == 0x10) m_down = 1; /* M */
        if (kb_full_valid)
            for (int j = 0; j < kb_full.count; ++j)
                if (kb_full.keys[j] == 0x10) m_down = 1;
        if (m_down && !c->touchpad_was &&
            kbm_luna_triple_tap_edge(&c->touchpad_tap, t_ns)) {
            triple_touchpad_menu = 1;
            memcpy(guided_suppressed, buf, sizeof(guided_suppressed));
            for (int j = 2; j < 8; ++j)
                if (guided_suppressed[j] == 0x10) guided_suppressed[j] = 0;
            engine_buf = guided_suppressed;
            if (kb_full_valid)
                kb_full.count = kbm_v41_remove_key(kb_full.keys, kb_full.count, 0x10);
        }
        c->touchpad_was = m_down;
    } else if (kind == KBM_KIND_KEYBOARD && len >= 8) {
        int m_down = 0;
        for (int j = 2; j < 8; ++j) if (buf[j] == 0x10) m_down = 1;
        if (kb_full_valid)
            for (int j = 0; j < kb_full.count; ++j)
                if (kb_full.keys[j] == 0x10) m_down = 1;
        c->touchpad_was = m_down;
        if (!m_down && g_cfg.menu_hotkey != KBM_MENU_HOTKEY_TRIPLE_TOUCHPAD &&
            g_cfg.menu_hotkey != KBM_MENU_HOTKEY_ALL)
            kbm_luna_triple_tap_init(&c->touchpad_tap);
    }
    /* Ctrl+Alt menu/aim hotkeys are LUNA commands, not game input. */
    if (kind == KBM_KIND_KEYBOARD && len >= 8 && !KBM_DIAG_ONLY &&
        (buf[0] & 0x11) && (buf[0] & 0x44)) {
        int hot = 0;
        for (int j = 2; j < 8; ++j)
            if (buf[j] == 0x10 || buf[j] == KBM_KEY_UP || buf[j] == KBM_KEY_DOWN ||
                buf[j] == KBM_KEY_LEFT || buf[j] == KBM_KEY_RIGHT ||
                buf[j] == 0x4b || buf[j] == 0x4e) hot = 1;
        if (kb_full_valid)
            for (int j = 0; j < kb_full.count; ++j) {
                uint8_t k = kb_full.keys[j];
                if (k == 0x10 || k == KBM_KEY_UP || k == KBM_KEY_DOWN ||
                    k == KBM_KEY_LEFT || k == KBM_KEY_RIGHT ||
                    k == 0x4b || k == 0x4e) hot = 1;
            }
        if (hot) {
            memcpy(guided_suppressed, buf, sizeof(guided_suppressed));
            guided_suppressed[0] &= (uint8_t)~0x55; /* only Ctrl/Alt bits; Shift etc. stay */
            for (int j = 2; j < 8; ++j)
                if (guided_suppressed[j] == 0x10 || guided_suppressed[j] == KBM_KEY_UP ||
                    guided_suppressed[j] == KBM_KEY_DOWN || guided_suppressed[j] == KBM_KEY_LEFT ||
                    guided_suppressed[j] == KBM_KEY_RIGHT || guided_suppressed[j] == 0x4b ||
                    guided_suppressed[j] == 0x4e) guided_suppressed[j] = 0;
            engine_buf = guided_suppressed;
            if (kb_full_valid) {
                static const uint8_t hot_keys[] = {0x10, KBM_KEY_UP, KBM_KEY_DOWN,
                                                   KBM_KEY_LEFT, KBM_KEY_RIGHT, 0x4b, 0x4e};
                for (size_t j = 0; j < sizeof(hot_keys); ++j)
                    kb_full.count = kbm_v41_remove_key(kb_full.keys, kb_full.count, hot_keys[j]);
                kb_full.modifiers &= (uint8_t)~0x55;
            }
        }
    }
    int layer_before = g_engine.layer;
    /* v26 one owner: snapshot under the same g_lock the injector
     * transitions with. Raw owner -> motion goes to the accumulator
     * only (ring suppressed); fallback -> ring only. Never both. */
    cam_ensure_init_locked();
    int cam_raw_owner = kind != KBM_KIND_KEYBOARD &&
                        kbm_v26_owner_raw(g_cam_hyst.state);
    if (kind == KBM_KIND_KEYBOARD && kb_full_valid) {
        /* v41: engine gets every decoded key, not the 6-slot boot view. */
        ok = kbm_keyboard_keys(&g_engine, c->owner, kb_full.modifiers,
                               kb_full.keys, kb_full.count, kb_full.rollover);
        g_hid_diag.kb_last_count = kb_full.total;
        if (kb_full.total > g_hid_diag.kb_keys_max)
            g_hid_diag.kb_keys_max = kb_full.total;
        if (kb_full.total > 6) ++g_hid_diag.kb_over6_reports;
        if (kb_full.truncated) ++g_hid_diag.kb_truncated_reports;
    } else {
        ok = kind == KBM_KIND_KEYBOARD ? kbm_keyboard(&g_engine, c->owner, engine_buf, len)
                                       : kbm_mouse_i32_ex(&g_engine, c->owner, mi.buttons, mi.dx, mi.dy, mi.wheel, t_ns, cam_raw_owner);
    }
    if (kind != KBM_KIND_KEYBOARD && mi.hwheel)
        kbm_mouse_hwheel(&g_engine, c->owner, mi.hwheel, t_ns); /* v30 AC Pan */
    /* v43 LED lock sync: edge-triggered toggle from the real key
     * set (NKRO full when decoded, boot slots otherwise). The
     * SET_REPORT itself runs after g_lock is released. */
    if (kind == KBM_KIND_KEYBOARD && ok) {
        unsigned down = kb_full_valid
            ? kbm_v43_down_mask(kb_full.keys, kb_full.count)
            : kbm_v43_down_mask(engine_buf + 2, len >= 8 ? 6 : 0);
        if (!g_led_state_init) {
            kbm_v43_lock_init(&g_led_state);
            g_led_state_init = 1;
        }
        if (kbm_v43_lock_feed(&g_led_state, down)) {
            led_changed = 1;
            led_snapshot = g_led_state;
            g_hid_diag.led_caps = g_led_state.caps;
            g_hid_diag.led_num = g_led_state.num;
            g_hid_diag.led_scroll = g_led_state.scroll;
        }
    }
    if (g_engine.layer != layer_before) {
        g_rt.layer = g_engine.layer;
        if (g_engine.layer_reason && !strcmp(g_engine.layer_reason, "manual_end"))
            g_manual_layer_notify = g_engine.layer;
        KLOG("MODE -> %s (%s%s)\n", layer_name(g_engine.layer),
             g_engine.layer_reason ? g_engine.layer_reason : "mode key",
             g_engine.pointer_mode ? ", pointer mode on" : "");
        if (g_engine.auto_layer && g_engine.in_vehicle && g_gta6_class && !g_engine.menu_mode &&
            g_engine.layer != KBM_LAYER_PASSENGER &&
            g_engine.layer != KBM_LAYER_SWIM &&
            g_engine.layer != KBM_LAYER_PARACHUTE &&
            g_engine.layer != KBM_LAYER_MAP) {   /* gate2+v32: seat/context never persisted by class */
            gta6_learn_layer(g_gta6_class, g_engine.layer);
            KLOG("GTA VI: vehicle class %08x -> %s (remembered)\n", (unsigned)g_gta6_class, layer_name(g_engine.layer));
        }
    }
    if (g_engine.ps_presses != g_ps_seen) {          /* PS key: game <-> PS5 menu (only if focus can't be read) */
        g_ps_seen = g_engine.ps_presses;
        if (g_rt.title[0]) g_ps_edge_pending = 1; /* watcher reconciles with focus/gameplay */
    }
    /* v22: ADS sensitivity follows the RMB edge immediately, not at the
     * next injector tick. Only RMB counts (v87: or its toggle-aim
     * latch on foot); the T key (or any L2 action) never turns ADS on. */
    g_raw_ads_active = kbm_aim_is_down(&g_engine) &&
                       g_engine.layer == KBM_LAYER_FOOT && !g_engine.menu_mode &&
                       !g_overlay && !g_engine.pointer_mode;
    if (ok && kind != KBM_KIND_KEYBOARD) {
        int32_t adx = mi.dx < 0 ? -mi.dx : mi.dx;
        int32_t ady = mi.dy < 0 ? -mi.dy : mi.dy;
        if (adx > g_hid_diag.max_abs_dx) g_hid_diag.max_abs_dx = adx;
        if (ady > g_hid_diag.max_abs_dy) g_hid_diag.max_abs_dy = ady;
        unsigned clip_hits = 0;
        if (meta && meta->protocol == 0) {
            if (mi.dx == 127 || mi.dx == -127) ++clip_hits;
            if (mi.dy == 127 || mi.dy == -127) ++clip_hits;
        }
        g_hid_diag.clip_127_hits += clip_hits;
        ++g_hid_diag.reports;
        /* v26: producer is cheap -- one atomic pair into the
         * accumulator, no kernel_copyin per report. The injector
         * flushes at tick rate while the hook is fresh. */
        kbm_v26_stats_report(&g_cam_stats, cam_raw_owner, clip_hits);
        if (mi.dx || mi.dy) {
            g_cam_last_move_ns = t_ns;
            g_cam_moved_since_frame = 1;
            if (cam_raw_owner)
                kbm_v26_accum_add_ex(&g_cam_accum, t_ns,
                                  (int64_t)mi.dx * 1000, (int64_t)mi.dy * 1000);
        }
    }
    if (ok && g_injection_enabled && g_pending_evt_ns == 0) g_pending_evt_ns = t_ns;
    if (ok && g_engine.captured >= 0) {
        captured = g_engine.captured;
        g_engine.captured = -1;
        if (g_rt.capture_active) {
            if (kbm_key_reserved((uint8_t)captured)) {
                snprintf(g_rt.cap_result, sizeof(g_rt.cap_result), "reserved");
            } else {
                int brc = kbm_config_bind(&g_cfg, g_rt.cap_profile, g_rt.cap_action,
                                          g_rt.cap_slot, (uint8_t)captured,
                                          moved, sizeof(moved));
                if (brc < 0) {
                    snprintf(g_rt.cap_result, sizeof(g_rt.cap_result), "rejected");
                } else {
                    const char *nm = kbm_key_name((uint8_t)captured);
                    snprintf(g_rt.cap_result, sizeof(g_rt.cap_result), "%s", nm ? nm : "?");
                    config_changed(NULL);
                }
            }
            g_rt.capture_active = 0;
        }
    }
    if (ok) {
        /* v44: a real report proves the stream is alive; clear the
         * resync fail streak/escalation for that stream. A report
         * applied from GET_REPORT also lands here; the caller then
         * records the attempt, which re-arms the rate limit. */
        if (kind == KBM_KIND_KEYBOARD) kbm_v44_note_real_report(&c->kb_resync);
        else kbm_v44_note_real_report(&c->mouse_resync);
        /* v22 hot path: the guided-test state machine (sync + evaluate per
         * report) only runs while /test is being watched or the guided
         * launch flow needs it. Otherwise light counters only: the USB
         * endpoint was already re-armed before this callback, and this
         * keeps g_lock hold time (and kernel_copyin latency) minimal.
         * Auto-activation on device-ready does not depend on this. */
        if (test_hot_path_locked(t_ns)) {
            if (kind == KBM_KIND_KEYBOARD) {
                test_sync_runtime_locked_noeval();
                kbm_test_keyboard_report(&g_test, buf, len, t_ns);
                guided_enter_pending = kbm_test_take_enter_confirm(&g_test);
            } else {
                test_sync_runtime_locked_noeval();
                kbm_test_mouse_report(&g_test, buf, len, t_ns);
            }
        } else if (kind == KBM_KIND_KEYBOARD) {
            ++g_test.kb_accepted;
            g_test.kb_last_ns = t_ns;
        } else {
            ++g_test.mouse_accepted;
            g_test.mouse_last_ns = t_ns;
            g_test.mouse_last_dx = (int)mi.dx;
            g_test.mouse_last_dy = (int)mi.dy;
            g_test.mouse_last_wheel = (int)mi.wheel;
        }
        if (kind != KBM_KIND_KEYBOARD) {
            kbm_luna_mouse_calib_feed(&g_mouse_calib, mi.dx, mi.dy, t_ns);
            {   /* v69: raw counts for measured-DPI session;
                 * brief own lock, only while armed/measuring */
                pthread_mutex_lock(&g_v69_lock);
                if (g_v69_state_init &&
                    (g_v69_state.phase == KBM_V69_ARMED ||
                     g_v69_state.phase == KBM_V69_MEASURING))
                    kbm_v69_feed(&g_v69_state, mi.dx, mi.dy, t_ns);
                pthread_mutex_unlock(&g_v69_lock);
            }
            {   /* v70: same raw counts for the accel session */
                pthread_mutex_lock(&g_v70_lock);
                if (g_v70_state_init &&
                    (g_v70_state.phase == KBM_V70_ARMED_SLOW ||
                     g_v70_state.phase == KBM_V70_MEASURING_SLOW ||
                     g_v70_state.phase == KBM_V70_ARMED_FAST ||
                     g_v70_state.phase == KBM_V70_MEASURING_FAST))
                    kbm_v70_feed(&g_v70_state, mi.dx, mi.dy, t_ns);
                pthread_mutex_unlock(&g_v70_lock);
            }
            {   /* v74: same raw counts for the jitter session */
                pthread_mutex_lock(&g_v74_lock);
                if (g_v74_state_init &&
                    (g_v74_state.phase == KBM_V74_SETTLING ||
                     g_v74_state.phase == KBM_V74_MEASURING)) {
                    kbm_v74_feed(&g_v74_state, mi.dx, mi.dy, t_ns);
                    if (g_v74_state.phase == KBM_V74_DONE ||
                        g_v74_state.phase == KBM_V74_REFUSED)
                        KLOG("v74 jitter feed verdict=%s total=%lld net=%lld cps_x10=%d duration=%ums\n",
                             g_v74_state.verdict,
                             (long long)g_v74_state.path,
                             (long long)(g_v74_state.sum_dx < 0
                                 ? -g_v74_state.sum_dx
                                 : g_v74_state.sum_dx) +
                             (long long)(g_v74_state.sum_dy < 0
                                 ? -g_v74_state.sum_dy
                                 : g_v74_state.sum_dy),
                             g_v74_state.counts_per_sec_x10,
                             g_v74_state.duration_ms);
                }
                pthread_mutex_unlock(&g_v74_lock);
            }
            {   /* v75: raw button byte for the click session */
                pthread_mutex_lock(&g_v75_lock);
                if (g_v75_state_init &&
                    g_v75_state.phase >= KBM_V75_GRACE &&
                    g_v75_state.phase <= KBM_V75_SETTLE) {
                    KbmV75Phase before75 = g_v75_state.phase;
                    kbm_v75_feed(&g_v75_state, mi.buttons, t_ns);
                    if (before75 != g_v75_state.phase &&
                        (g_v75_state.phase == KBM_V75_DONE ||
                         g_v75_state.phase == KBM_V75_REFUSED))
                        KLOG("v75 click feed verdict=%s clicks=%d/%d bounce=%d dropouts=%d duration=%ums\n",
                             g_v75_state.verdict, g_v75_state.clicks,
                             KBM_V75_CLICKS_TARGET,
                             g_v75_state.bounce_events,
                             g_v75_state.dropouts,
                             g_v75_state.duration_ms);
                }
                pthread_mutex_unlock(&g_v75_lock);
            }
            {   /* v76: raw wheel delta + buttons for the scroll session */
                pthread_mutex_lock(&g_v76_lock);
                if (g_v76_state_init &&
                    g_v76_state.phase >= KBM_V76_GRACE &&
                    g_v76_state.phase <= KBM_V76_SETTLE) {
                    KbmV76Phase before76 = g_v76_state.phase;
                    kbm_v76_feed(&g_v76_state, mi.wheel, mi.buttons, t_ns);
                    if (before76 != g_v76_state.phase &&
                        (g_v76_state.phase == KBM_V76_DONE ||
                         g_v76_state.phase == KBM_V76_REFUSED))
                        KLOG("v76 scroll feed verdict=%s steps=%d+%d/%d reverse=%d burst=%d multi=%d duration=%ums\n",
                             g_v76_state.verdict, g_v76_state.steps_leg1,
                             g_v76_state.steps_leg2,
                             KBM_V76_STEPS_TARGET,
                             g_v76_state.reverse_events,
                             g_v76_state.burst_events,
                             g_v76_state.multi_reports,
                             g_v76_state.duration_ms);
                }
                pthread_mutex_unlock(&g_v76_lock);
            }
            {   /* v77: raw button byte for the aim session */
                pthread_mutex_lock(&g_v77_lock);
                if (g_v77_state_init &&
                    g_v77_state.phase >= KBM_V77_GRACE &&
                    g_v77_state.phase <= KBM_V77_SETTLE) {
                    KbmV77Phase before77 = g_v77_state.phase;
                    kbm_v77_feed(&g_v77_state, mi.buttons, t_ns);
                    if (before77 != g_v77_state.phase &&
                        (g_v77_state.phase == KBM_V77_DONE ||
                         g_v77_state.phase == KBM_V77_REFUSED))
                        KLOG("v77 aim feed verdict=%s clicks=%d/%d bounce=%d dropouts=%d duration=%ums\n",
                             g_v77_state.verdict, g_v77_state.clicks,
                             KBM_V77_CLICKS_TARGET,
                             g_v77_state.bounce_events,
                             g_v77_state.dropouts,
                             g_v77_state.duration_ms);
                }
                pthread_mutex_unlock(&g_v77_lock);
            }
            {   /* v78: raw deltas for the flick session */
                pthread_mutex_lock(&g_v78_lock);
                if (g_v78_state_init &&
                    g_v78_state.phase >= KBM_V78_GRACE &&
                    g_v78_state.phase <= KBM_V78_COLLECTING) {
                    KbmV78Phase before78 = g_v78_state.phase;
                    kbm_v78_feed(&g_v78_state, mi.dx, mi.dy, t_ns);
                    if (before78 != g_v78_state.phase &&
                        (g_v78_state.phase == KBM_V78_DONE ||
                         g_v78_state.phase == KBM_V78_REFUSED))
                        KLOG("v78 flick feed verdict=%s flicks=%d/%d clip=%d/%d reversals=%d duration=%ums\n",
                             g_v78_state.verdict, g_v78_state.flicks,
                             KBM_V78_FLICKS_TARGET,
                             g_v78_state.clip_reports,
                             g_v78_state.clip_flicks,
                             g_v78_state.reversal_events,
                             g_v78_state.duration_ms);
                }
                pthread_mutex_unlock(&g_v78_lock);
            }
            mouse_calib_poll_locked(t_ns);
        } else {
            /* v79: real key set reduced to W/other for the
             * keyboard session; brief own lock, only while
             * active. Nothing is suppressed: W on the /test
             * screen stays ordinary input. */
            int w_down = 0, other_down = 0;
            if (kb_full_valid) {
                other_down = kb_full.modifiers != 0;
                for (int j = 0; j < kb_full.count; ++j) {
                    if (kb_full.keys[j] == 0x1A) w_down = 1; /* W */
                    else if (kb_full.keys[j]) other_down = 1;
                }
                /* Guided/hotkey suppression may have removed a
                 * key (Enter/M/chord) from kb_full above; the
                 * original boot view in buf still shows it, so
                 * OR it in: another key must refuse by name,
                 * never slip through suppressed. */
                if (len >= 8) {
                    if (buf[0]) other_down = 1;
                    for (int j = 2; j < 8; ++j)
                        if (buf[j] && buf[j] != 0x1A) other_down = 1;
                }
            } else {
                other_down = len >= 1 && buf[0] != 0;
                if (len >= 8)
                    for (int j = 2; j < 8; ++j) {
                        if (engine_buf[j] == 0x1A) w_down = 1;
                        else if (engine_buf[j]) other_down = 1;
                    }
            }
            pthread_mutex_lock(&g_v79_lock);
            if (g_v79_state_init &&
                g_v79_state.phase >= KBM_V79_GRACE &&
                g_v79_state.phase <= KBM_V79_SETTLE) {
                KbmV79Phase before79 = g_v79_state.phase;
                kbm_v79_feed(&g_v79_state, w_down, other_down, t_ns);
                if (before79 != g_v79_state.phase &&
                    (g_v79_state.phase == KBM_V79_DONE ||
                     g_v79_state.phase == KBM_V79_REFUSED))
                    KLOG("v79 key feed verdict=%s taps=%d/%d chatter=%d dropouts=%d duration=%ums\n",
                         g_v79_state.verdict, g_v79_state.taps,
                         KBM_V79_TAPS_TARGET,
                         g_v79_state.chatter_events,
                         g_v79_state.dropouts,
                         g_v79_state.duration_ms);
            }
            pthread_mutex_unlock(&g_v79_lock);
        }
        /* Plug-and-play: once the guided keyboard+mouse tests are green,
         * request the virtual DualSense even if an old config disabled
         * auto-activate.  Standby/F12-toggle sessions still respect standby. */
        if (!KBM_DIAG_ONLY && !g_activation_requested && !g_standby &&
            g_test.keyboard_ok && g_test.mouse_ok) {
            g_activation_requested = 1;
            KLOG("guided test green: requesting virtual DualSense activation\n");
        }
    } else if (test_hot_path_locked(t_ns)) {
        kbm_test_rejected(&g_test, kind, t_ns);
    } else if (kind == KBM_KIND_KEYBOARD) {
        ++g_test.kb_rejected;
    } else {
        ++g_test.mouse_rejected;
    }
    pthread_mutex_unlock(&g_lock);
    if (led_changed && c->kb_iface >= 0 && c->fd > 0) {
        int lrc = send_led_report(c->fd, c->kb_iface, &c->led_map,
                                  c->led_map_valid, &led_snapshot);
        if (lrc == 0) ++g_hid_diag.led_reports_ok;
        else ++g_hid_diag.led_reports_fail;
        KLOG("LED sync caps=%d num=%d scroll=%d rc=%d%s\n",
             led_snapshot.caps, led_snapshot.num, led_snapshot.scroll,
             lrc, lrc == 0 ? "" : " (non-fatal)");
    }
    if (guided_enter_pending) {
        char launch_msg[224];
        if (confirm_and_launch(launch_msg, sizeof(launch_msg)) != 0)
            NOTIFY("LUNA KBM VI: %s", launch_msg);
    }
    if (!ok) return -1;
    /* v26: no direct feed here. Raw deltas were accumulated under
     * g_lock above; the injector drains/flushes them (stale-dropped,
     * counted) only while the hook is fresh. */
    g_last_input_ns = t_ns;
    if (captured >= 0) {
        const char *nm = kbm_key_name((uint8_t)captured);
        KLOG("capture -> %s%s%s\n", nm ? nm : "?", moved[0] ? " (moved from " : "", moved[0] ? moved : "");
    }

    if (kind == KBM_KIND_KEYBOARD) {
        ++g_win_kb;
        ++g_kb_since_take;
        int slots = 0, enter = 0, f6 = 0, f7 = 0, f8 = 0, f9 = 0, f10 = 0, f11 = 0, f12 = 0;
        unsigned aim_hotkeys = 0;
        int ctrl_alt = (buf[0] & 0x11) && (buf[0] & 0x44);
        int menu_chord = 0;
        int icons_chord = 0;
        for (int j = 2; j < 8; ++j) {
            if (buf[j]) ++slots;
            if (buf[j] == KBM_KEY_F6) f6 = 1;
            if (buf[j] == KBM_KEY_F7) f7 = 1;
            if (buf[j] == KBM_KEY_F8) f8 = 1;
            if (buf[j] == KBM_KEY_F9) f9 = 1;
            if (buf[j] == KBM_KEY_F10) f10 = 1;
            if (buf[j] == KBM_KEY_F11) f11 = 1;
            if (buf[j] == KBM_KEY_F12) f12 = 1;
            if (buf[j] == 0x28) enter = 1;
            if (ctrl_alt && buf[j] == 0x10) menu_chord = 1;              /* M */
            if (ctrl_alt && buf[j] == 0x0c) icons_chord = 1;             /* I: v25 icons toggle */
            if (ctrl_alt && buf[j] == KBM_KEY_UP) aim_hotkeys |= 1u;
            if (ctrl_alt && buf[j] == KBM_KEY_DOWN) aim_hotkeys |= 2u;
            if (ctrl_alt && buf[j] == KBM_KEY_RIGHT) aim_hotkeys |= 4u;
            if (ctrl_alt && buf[j] == KBM_KEY_LEFT) aim_hotkeys |= 8u;
            if (ctrl_alt && buf[j] == 0x4b) aim_hotkeys |= 16u;          /* PageUp */
            if (ctrl_alt && buf[j] == 0x4e) aim_hotkeys |= 32u;          /* PageDown */
        }
        active = (buf[0] != 0) || slots > 0;
        if (active && g_keyboard_activity++ == 0) KLOG("keyboard activity confirmed (keycodes not logged)\n");
        if (c->kb_logged < 12) { ++c->kb_logged; KLOG("kb sample #%u (take %d) len=%u modifiers_set=%d keys_down=%d\n", c->kb_logged, g_take_count, (unsigned)len, buf[0] != 0, slots); }
        if (f12 && !c->f12_was) {
            int shift = (buf[0] & 0x22) != 0;   /* left / right Shift */
            if (!KBM_DIAG_ONLY && !shift && f12_toggle_on()) {
                if (!g_activation_requested) {
                    pthread_mutex_lock(&g_lock);
                    g_standby = 0;
                    g_activation_requested = 1;
                    set_paused_locked(0, "F12");
                    refresh_status_locked();
                    pthread_mutex_unlock(&g_lock);
                    KLOG("F12 pressed: keyboard & mouse on (virtual controller requested)\n");
                } else {
                    pthread_mutex_lock(&g_lock);
                    set_paused_locked(!g_rt.paused, "F12");
                    pthread_mutex_unlock(&g_lock);
                }
            } else {
                g_stop_requested = 1;
                KLOG("%s pressed: stop requested\n", shift ? "Shift+F12" : "F12");
            }
        }
        if (!f8) g_f8_latched = 0; /* release observed: next press may fire */
        if (f8 && !c->f8_was && !g_f8_latched) {
            g_f8_latched = 1;
            int mouse_green_fresh = 0;
            pthread_mutex_lock(&g_lock);
            test_sync_runtime_locked();
            mouse_green_fresh = g_test.mouse_ok && g_test.mouse_fresh;
            pthread_mutex_unlock(&g_lock);
            KbmF8Action action = kbm_test_f8_decision(KBM_DIAG_ONLY, g_activation_requested,
                                                      mouse_green_fresh, g_retake_req);
            if (action == KBM_F8_ACTIVATE) {
                g_standby = 0;
                g_activation_requested = 1;
                KLOG("F8 pressed: virtual controller activation requested\n");
            } else if (action == KBM_F8_RETAKE) {
                /* Regression fix: normal mode, no activation yet and a silent
                 * mouse used to make F8 a no-op despite the notification. */
                KLOG("F8 pressed: USB recovery requested (activation=%d mouse_activity=%llu)\n",
                     g_activation_requested, (unsigned long long)g_mouse_activity);
                request_recovery("F8", 1);
            } else {
                KLOG("F8 pressed: USB recovery already in progress\n");
            }
        }
        if (f10 && !c->f10_was && KBM_DIAG_ONLY && !g_diag_release_until) {
            g_diag_release_until = mono_ns() + 20000000000ull;
            KLOG("F10 (diag): RELEASE TEST — handing receiver to the PS5 for 20 s\n");
            NOTIFY("%s", kbm_tr("LUNA KBM VI diag: teclado/mouse devueltos a la PS5 por 20 s", "LUNA KBM VI diag: keyboard/mouse handed back to the PS5 for 20 s"));
        }
        if (f10 && !c->f10_was && !KBM_DIAG_ONLY && (buf[0] & 0x22)) { /* Shift+F10 */
            int started = 0;
            pthread_mutex_lock(&g_lock);
            if (g_rt.vda && !g_engine.calib_active) {
                set_pointer_locked(0, "dead-zone finder");
                kbm_calib_start(&g_engine, mono_ns());
                started = 1;
            }
            pthread_mutex_unlock(&g_lock);
            if (!started) {
                NOTIFY("%s", "LUNA KBM VI: Shift+F10 mede a zona morta dentro do jogo (precisa do controle virtual ativo). F10/F11 abrem ajustes conforme o modo configurado.");
            }
            if (started) {
                KLOG("Shift+F10: dead-zone finder started\n");
                NOTIFY("%s", kbm_tr("LUNA KBM VI: midiendo la zona muerta. La camara va a girar despacio: hace clic apenas empiece a moverse (Esc cancela)",
                                    "LUNA KBM VI: measuring the dead zone. The camera will turn slowly: click as soon as it starts moving (Esc cancels)"));
            }
        }
        if (f9 && !c->f9_was && !KBM_DIAG_ONLY) {
            pthread_mutex_lock(&g_lock);
            set_pointer_locked(!g_engine.pointer_mode, "F9");
            pthread_mutex_unlock(&g_lock);
        }
        if (f6 && !c->f6_was && !KBM_DIAG_ONLY) {   /* pause: hand the game to a real DualSense */
            pthread_mutex_lock(&g_lock);
            set_paused_locked(!g_rt.paused, "F6");
            pthread_mutex_unlock(&g_lock);
        }
        if (f7 && !c->f7_was && !KBM_DIAG_ONLY) {   /* GTA VI: stick mode for minigames */
            pthread_mutex_lock(&g_lock);
            if (kbm_is_gta6_title(g_rt.title) || g_stick_mode) set_stick_locked(!g_stick_mode, "F7");
            pthread_mutex_unlock(&g_lock);
        }
        if (!KBM_DIAG_ONLY) {
            int menu_mode;
            pthread_mutex_lock(&g_lock);
            menu_mode = g_cfg.menu_hotkey;
            pthread_mutex_unlock(&g_lock);
            /* Gate2: one semantics table (kbm_luna_menu_hotkey_allows);
             * Shift+F10 is dead-zone only, never settings, in any mode. */
            if ((triple_touchpad_menu && kbm_luna_menu_hotkey_allows(menu_mode, 3)) ||
                (f10 && !c->f10_was && !(buf[0] & 0x22) &&
                 kbm_luna_menu_hotkey_allows(menu_mode, 0)) ||
                (f11 && !c->f11_was && kbm_luna_menu_hotkey_allows(menu_mode, 1)) ||
                (menu_chord && !c->menu_chord_was &&
                 kbm_luna_menu_hotkey_allows(menu_mode, 2))) {
                request_settings_toggle(triple_touchpad_menu ? "Triple touchpad/M" :
                                        menu_chord ? "Ctrl+Alt+M" :
                                        (f10 && !c->f10_was) ? "F10" : "F11");
            }
            if (icons_chord && !c->icons_chord_was) {
                /* v25 toggle/kill switch in-game: flips the persistent
                 * toggle; OFF is immediate rollback (decision drops to
                 * write_allowed=0, nothing was ever written without the
                 * gate). Saved via config_changed -> INI. */
                int now_on;
                pthread_mutex_lock(&g_lock);
                g_cfg.prompt_icons_enabled = !g_cfg.prompt_icons_enabled;
                now_on = g_cfg.prompt_icons_enabled;
                config_changed(NULL);
                pthread_mutex_unlock(&g_lock);
                KLOG("PROMPT-ICONS toggle %s via Ctrl+Alt+I (persisted)\n",
                     now_on ? "ON" : "OFF (kill switch/rollback)");
                NOTIFY("LUNA KBM VI: Icones reais %s (Ctrl+Alt+I alterna; F10/F11 mostra o estado).",
                       now_on ? "ON" : "OFF - kill switch/rollback imediato");
            }
            static uint64_t aim_repeat_next_ns = 0;
            unsigned fresh_aim = aim_hotkeys & ~c->aim_hotkey_was;
            if (!aim_hotkeys) aim_repeat_next_ns = 0;
            else if (fresh_aim) aim_repeat_next_ns = t_ns + 350000000ull;
            else if (aim_repeat_next_ns && t_ns >= aim_repeat_next_ns) {
                fresh_aim = aim_hotkeys; /* hold to repeat */
                aim_repeat_next_ns = t_ns + 120000000ull;
            }
            if (fresh_aim) {
                int sens_d = (fresh_aim & 1u ? 1 : 0) - (fresh_aim & 2u ? 1 : 0);
                int ads_d = (fresh_aim & 4u ? 5 : 0) - (fresh_aim & 8u ? 5 : 0);
                int y_d = (fresh_aim & 16u ? 5 : 0) - (fresh_aim & 32u ? 5 : 0);
                KbmLunaAimSettings aim = {0, 0, 0};
                char profile_id[KBM_ID_LEN] = {0};
                pthread_mutex_lock(&g_lock);
                const char *pid = kbm_is_gta6_title(g_rt.title) ? "gta6" :
                                  !strcmp(g_rt.profile, "ps_menu") ? "gta6" : g_rt.profile;
                KbmProfile *prof = kbm_config_profile(&g_cfg, pid);
                int raw_path = g_raw_active;
                int dpi = prof ? prof->mouse_dpi : 800;
                if (prof) {
                    aim.sens = raw_path ? prof->raw_sens : prof->sens;
                    aim.ads_pct = prof->ads_pct; aim.yratio = prof->yratio;
                    kbm_luna_adjust_aim(&aim, sens_d, ads_d, y_d);
                    if (raw_path) {
                        /* Ctrl+Alt arrows step cm/360 by 0.5 cm (finer = slower) */
                        prof->raw_cm360_x10 -= sens_d * 5;
                        prof->raw_sens = aim.sens;
                    } else prof->sens = aim.sens;
                    prof->ads_pct = aim.ads_pct; prof->yratio = aim.yratio;
                    kbm_profile_clamp(prof);
                    snprintf(profile_id, sizeof(profile_id), "%s", prof->id);
                    config_changed(NULL);
                }
                pthread_mutex_unlock(&g_lock);
                if (profile_id[0]) {
                    KLOG("aim hotkey: profile=%s mode=%s sens=%d ads=%d y=%d\n",
                         profile_id, raw_path ? "raw_1_1" : "analog", aim.sens, aim.ads_pct, aim.yratio);
                    if (raw_path) {
                        KbmProfile *pp2 = kbm_config_profile(&g_cfg, profile_id);
                        int cmx10 = pp2 ? pp2->raw_cm360_x10 : 71;
                        (void)dpi;
                        NOTIFY("LUNA KBM VI: Mira 1:1 %d,%d cm/360 · ADS %d%% · Y %d%%",
                               cmx10 / 10, cmx10 % 10, aim.ads_pct, aim.yratio);
                    } else
                        NOTIFY("LUNA KBM VI: Analógico %d · ADS %d%% · Y %d%%",
                               aim.sens, aim.ads_pct, aim.yratio);
                }
            }
        }
        if (enter && !c->enter_was) g_confirm_edge_pending = 1;
        c->enter_was = enter;
        c->f6_was = f6; c->f7_was = f7; c->f8_was = f8; c->f9_was = f9; c->f10_was = f10; c->f11_was = f11; c->f12_was = f12;
        c->menu_chord_was = menu_chord; c->aim_hotkey_was = aim_hotkeys;
        c->icons_chord_was = icons_chord;
    } else {
        ++g_win_mouse;
        ++g_mouse_since_take;
        active = buf[0] != 0 || buf[1] != 0 || buf[2] != 0;
        if ((buf[0] & 1) && !c->mouse1_was) g_confirm_edge_pending = 1;
        c->mouse1_was = (buf[0] & 1) != 0;
        if (active && g_mouse_activity++ == 0) KLOG("mouse activity confirmed\n");
        if (c->mouse_logged < 5) { ++c->mouse_logged; KLOG("mouse sample #%u (take %d) len=%u bytes=%02x %02x %02x %02x\n", c->mouse_logged, g_take_count, (unsigned)len, buf[0], buf[1], buf[2], len > 3 ? buf[3] : 0); }
    }
    if (!KBM_DIAG_ONLY && !g_activation_requested && g_keyboard_activity && g_mouse_activity) {
        pthread_mutex_lock(&g_lock);
        int autoa = g_cfg.auto_activate && !g_standby;
        pthread_mutex_unlock(&g_lock);
        if (autoa) {
            g_activation_requested = 1;
            KLOG("keyboard+mouse validated: auto-activating virtual DualSense (no F8 needed)\n");
        }
    }
    return active ? 1 : 0;
}

/* v44 receiver resync for one stream (kind 1 keyboard, 2 mouse) on
 * the worker thread that owns the fd. Held input + >2 s of silence
 * on a captured stream issues GET_REPORT(Input) outside g_lock; the
 * answer goes through the same decode/apply path as a real report
 * (mouse motion zeroed first: the answer is button state, not fresh
 * deltas). Empty/zeroed = released, keys/buttons = real state,
 * stall/error = counted and non-fatal. Never invents state. */
static void resync_stream(KbmSinkCtx *c, KbmUsbFs *u, int fd, int kind,
                          uint64_t now) {
    int idx = -1;
    int owner_ep = kind == 1 ? c->kb_ep_owner : c->mouse_ep_owner;
    if (owner_ep >= 0 && owner_ep < u->n_ep &&
        (c->ep_kind[owner_ep] == kind || c->ep_kind[owner_ep] == KBM_KIND_BOTH))
        idx = owner_ep;
    for (int i = 0; idx < 0 && i < u->n_ep; ++i)
        if (c->ep_kind[i] == kind || c->ep_kind[i] == KBM_KIND_BOTH) idx = i;
    if (idx < 0 || fd < 0) return;
    int held = 0, healthy = 0;
    uint64_t last_ns = 0;
    pthread_mutex_lock(&g_lock);
    if (kind == 1) {
        if (g_engine.keyboard_owner == c->owner)
            for (int code = 0x04; code <= 0xE7 && !held; ++code)
                held = g_engine.down[code] != 0;
        last_ns = g_test.kb_last_ns;
    } else {
        if (g_engine.mouse_owner == c->owner)
            for (int code = KBM_KEY_MOUSE1; code <= KBM_KEY_MOUSE8 && !held; ++code)
                held = g_engine.down[code] != 0;
        last_ns = g_test.mouse_last_ns;
    }
    healthy = g_rt.receiver;
    pthread_mutex_unlock(&g_lock);
    KbmV44Resync *st = kind == 1 ? &c->kb_resync : &c->mouse_resync;
    const char *name = kind == 1 ? "kb" : "mouse";
    KbmV44Action action = kbm_v44_decide(st, held, last_ns, now, healthy);
    if (action == KBM_V44_NONE) return;
    if (action == KBM_V44_ESCALATE) {
        snprintf(g_hid_diag.resync_last_reason,
                 sizeof(g_hid_diag.resync_last_reason), "%s_escalated", name);
        KLOG("resync %s: %d GET_REPORT attempts without answer; warning user (capture continues)\n",
             name, KBM_V44_MAX_CONSEC_FAIL);
        NOTIFY("%s", "LUNA KBM VI: tecla/botão segurado sem sinal do USB e o receiver não responde. Se travou, confira o cabo ou aperte F8.");
        return;
    }
    int iface = u->ep[idx].iface;
    int protocol = u->ep[idx].protocol;
    const KbmHidReportMap *map = c->map_valid[idx] ? &c->maps[idx] : NULL;
    uint8_t report_id = (protocol == 1 && map)
        ? kbm_v44_report_id(map, kind) : 0;
    uint16_t want = (uint16_t)(kind == 1 ? 8 : 4);
    if (protocol == 1 && map && map->max_input_bytes) {
        want = map->max_input_bytes;
        if (want > KBM_MAX_REPORT) want = KBM_MAX_REPORT;
    }
    uint8_t buf[KBM_MAX_REPORT];
    memset(buf, 0, sizeof(buf));
    int got = 0;
    int rc = get_input_report(fd, iface, report_id, buf, want, &got);
    KbmV44Resp resp = kbm_v44_classify(rc, buf, got, report_id != 0);
    int applied = 0;
    /* Boot answers must be full-size before the decode path sees
     * them; report-protocol answers are length-checked by decode. */
    int full_enough = protocol == 1 || got >= (kind == 1 ? 8 : 3);
    if (resp != KBM_V44_RESP_ERROR && got > 0 && full_enough) {
        if (kind == 2) kbm_v44_zero_mouse_motion(map, buf, (size_t)got);
        KbmReportMeta meta = { idx, u->ep[idx].ep_addr, iface,
                               u->ep[idx].candidate, protocol };
        applied = on_report(c, c->ep_kind[idx], buf, (uint32_t)got,
                            now, &meta) >= 0;
    }
    int ok = resp != KBM_V44_RESP_ERROR && applied;
    kbm_v44_note_attempt(st, now, ok);
    ++g_hid_diag.resync_attempts;
    if (ok) ++g_hid_diag.resync_ok; else ++g_hid_diag.resync_fail;
    snprintf(g_hid_diag.resync_last_reason,
             sizeof(g_hid_diag.resync_last_reason), "%s_%s", name,
             ok ? kbm_v44_resp_name(resp) : "error");
    KLOG("resync %s: GET_REPORT iface=%d id=%u rc=%d got=%d %s%s (attempts=%u ok=%u fail=%u)\n",
         name, iface, report_id, rc, got,
         ok ? kbm_v44_resp_name(resp) : "error",
         ok ? "" : " (non-fatal)",
         g_hid_diag.resync_attempts, g_hid_diag.resync_ok,
         g_hid_diag.resync_fail);
}

/* v46 endpoint health: feed each captured endpoint's health from the
 * deltas of the existing window stats (st_ok/st_stalled/st_other+
 * st_timeout/start_ok/start_err; cancelled is teardown, ignored).
 * A threshold crossing inside the window escalates ONCE per episode
 * (latched in kbm_v46 until success/reset) through the existing
 * bounded request_recovery — budget/cooldown there still apply, so
 * this can never loop a retake. Runs on the worker thread. */
static uint32_t v46_delta(uint32_t cur, uint32_t prev) {
    return cur >= prev ? cur - prev : cur; /* window reset by log_window */
}
static void health_check(KbmSinkCtx *c, KbmUsbFs *u, const char *path,
                         uint64_t now) {
    unsigned worst_stall = 0, worst_other = 0, worst_start = 0;
    for (int i = 0; i < u->n_ep; ++i) {
        KbmEp *e = &u->ep[i];
        if (!e->open) continue;
        KbmEpStats *s = &e->win;
        unsigned ok = v46_delta(s->st_ok, c->ep_prev_ok[i]);
        unsigned stall = v46_delta(s->st_stalled, c->ep_prev_stall[i]);
        unsigned other = v46_delta(s->st_other + s->st_timeout,
                                   c->ep_prev_other[i]);
        unsigned sok = v46_delta(s->start_ok, c->ep_prev_start_ok[i]);
        unsigned serr = v46_delta(s->start_err, c->ep_prev_start_err[i]);
        c->ep_prev_ok[i] = s->st_ok;
        c->ep_prev_stall[i] = s->st_stalled;
        c->ep_prev_other[i] = s->st_other + s->st_timeout;
        c->ep_prev_start_ok[i] = s->start_ok;
        c->ep_prev_start_err[i] = s->start_err;
        KbmV46EpHealth *h = &c->ep_health[i];
        KbmV46Reason reason = kbm_v46_health_note_batch(
            h, ok, stall, other, sok, serr, now);
        if (h->consec_stall > worst_stall) worst_stall = h->consec_stall;
        if (h->consec_other > worst_other) worst_other = h->consec_other;
        if (h->consec_start > worst_start) worst_start = h->consec_start;
        if (reason == KBM_V46_REASON_NONE) continue;
        const char *rname = kbm_v46_reason_name(reason);
        pthread_mutex_lock(&g_v46_lock);
        ++g_v46_diag.escalations;
        snprintf(g_v46_diag.last_reason, sizeof(g_v46_diag.last_reason),
                 "%s_ep%02x", rname, e->ep_addr);
        g_v46_diag.consec_stall = worst_stall;
        g_v46_diag.consec_other = worst_other;
        g_v46_diag.consec_start = worst_start;
        pthread_mutex_unlock(&g_v46_lock);
        KLOG("v46 endpoint health: %s ep=0x%02x %s streak stall=%u other=%u start=%u; escalating to bounded USB recovery (once per episode)\n",
             path, e->ep_addr, rname, h->consec_stall, h->consec_other,
             h->consec_start);
        NOTIFY("LUNA KBM VI: endpoint USB com erro repetido (%s). Recuperando teclado e mouse USB; se continuar, confira o cabo ou aperte F8.",
               rname);
        request_recovery(reason == KBM_V46_REASON_STALL
                             ? "v46 endpoint stall"
                             : reason == KBM_V46_REASON_OTHER
                                   ? "v46 endpoint other_status"
                                   : "v46 endpoint start_fail",
                         0);
        return; /* retake requested: no second escalation this pass */
    }
    pthread_mutex_lock(&g_v46_lock);
    g_v46_diag.consec_stall = worst_stall;
    g_v46_diag.consec_other = worst_other;
    g_v46_diag.consec_start = worst_start;
    pthread_mutex_unlock(&g_v46_lock);
}

/* v47 measured polling: feed one 250 ms sub-window (mouse report
 * delta from the monotonic total, gap percentiles peeked without
 * clearing, poll-counter deltas, sub-window max batch) into the
 * pure kbm_v47 state and publish it for the API/UI. Runs on the
 * worker thread at the same 250 ms cadence as the v46 health
 * check, so a high-rate mouse is classified within a second of
 * moving instead of at the 5 s/60 s log window. */
static void polling_check(KbmSinkCtx *c, KbmUsbFs *u, const char *path,
                          uint64_t now, int sleep_mode) {
    if (c->mouse_ep_idx < 0 || c->mouse_ep_idx >= u->n_ep) return;
    KbmEp *e = &u->ep[c->mouse_ep_idx];
    if (!c->v47_prev_ns) { /* first pass only arms the deltas */
        c->v47_prev_ns = now;
        c->v47_prev_total = e->total_reports;
        c->v47_prev_ready = c->v47_poll_ready_total;
        c->v47_prev_idle = c->v47_poll_idle_total;
        c->v47_prev_late = c->v47_poll_late_total;
        c->v47_prev_err = c->v47_poll_err_total;
        c->v47_max_batch_sub = 0;
        return;
    }
    uint32_t n, p50, p95, p99, mx;
    kbm_samples_peek(&e->gaps, &n, &p50, &p95, &p99, &mx);
    KbmV47Window w;
    memset(&w, 0, sizeof(w));
    w.reports = (uint32_t)(e->total_reports - c->v47_prev_total);
    w.window_ms = (uint32_t)((now - c->v47_prev_ns) / 1000000ull);
    w.gap_p50_us = p50; w.gap_p95_us = p95;
    w.gap_p99_us = p99; w.gap_max_us = mx;
    w.gap_samples = n;
    w.max_batch = c->v47_max_batch_sub;
    w.poll_ready = c->v47_poll_ready_total - c->v47_prev_ready;
    w.poll_idle = c->v47_poll_idle_total - c->v47_prev_idle;
    w.poll_late = c->v47_poll_late_total - c->v47_prev_late;
    w.poll_err = c->v47_poll_err_total - c->v47_prev_err;
    w.nominal_hz = c->mouse_nominal_hz;
    w.usb_speed = c->mouse_usb_speed;
    w.poll_timeout_ms = c->v47_poll_ms;
    w.sleep_mode = sleep_mode;
    KbmV47Verdict before = c->v47.verdict;
    KbmV47Verdict verdict = kbm_v47_note_window(&c->v47, &w, now);
    v47_publish(&c->v47);
    /* Fresher than the log window: gap percentiles (incl. p99) and
     * the sub-window report rate for /api/test_state. */
    g_hid_diag.gap_us_p50 = p50;
    g_hid_diag.gap_us_p95 = p95;
    g_hid_diag.gap_us_p99 = p99;
    g_hid_diag.gap_us_max = mx;
    g_hid_diag.max_batch = w.max_batch;
    g_hid_diag.polling_hz = c->v47.window_hz;
    if (verdict != before && verdict != KBM_V47_VERDICT_IDLE &&
        verdict != KBM_V47_VERDICT_UNKNOWN)
        KLOG("v47 polling %s measured=%dHz window=%d gap=%d class=%d "
             "peak=%d nominal=%d verdict=%s batch=%u late=%u/%u "
             "timeout=%dms%s\n",
             path, c->v47.measured_hz, c->v47.window_hz, c->v47.gap_hz,
             c->v47.class_hz, c->v47.peak_class_hz, w.nominal_hz,
             kbm_v47_verdict_name(verdict), w.max_batch, w.poll_late,
             w.reports, c->v47_poll_ms, sleep_mode ? " sleep_mode" : "");
    c->v47_prev_ns = now;
    c->v47_prev_total = e->total_reports;
    c->v47_prev_ready = c->v47_poll_ready_total;
    c->v47_prev_idle = c->v47_poll_idle_total;
    c->v47_prev_late = c->v47_poll_late_total;
    c->v47_prev_err = c->v47_poll_err_total;
    c->v47_max_batch_sub = 0;
}

static void log_window(KbmUsbFs *u, const char *path, uint32_t pr, uint32_t pi, uint32_t pl, uint32_t pe, uint64_t now, int secs) {
    static const char *names[3] = {"?", "kb", "mouse"};
    for (int i = 0; i < u->n_ep; ++i) {
        KbmEp *e = &u->ep[i];
        KbmEpStats *s = &e->win;
        uint32_t n, p50, p95, p99, mx;
        kbm_samples_take(&e->gaps, &n, &p50, &p95, &p99, &mx);
        uint64_t age_ms = e->last_report_ns ? (now - e->last_report_ns) / 1000000ull : 0;
        KLOG("RATE%ds %s ep=0x%02x rep=%u act=%u rej=%u st[ok=%u can=%u stall=%u to=%u oth=%u/%d] "
             "start[ok=%u busy=%u err=%u/%d] gap_us p50=%u p95=%u p99=%u max=%u last_ms=%llu total=%llu\n",
             secs, names[e->kind < 3 ? e->kind : 0], e->ep_addr, s->reports, s->active, s->rejected,
             s->st_ok, s->st_cancelled, s->st_stalled, s->st_timeout, s->st_other, s->last_other_status,
             s->start_ok, s->start_ebusy, s->start_err, s->last_start_errno,
             p50, p95, p99, mx, (unsigned long long)age_ms, (unsigned long long)e->total_reports);
        if (e->kind == KBM_KIND_MOUSE || e->kind == 3) {
            /* v22 diagnostics for /api/test_state (last window values). */
            g_hid_diag.gap_us_p50 = p50;
            g_hid_diag.gap_us_p95 = p95;
            g_hid_diag.gap_us_p99 = p99;
            g_hid_diag.gap_us_max = mx;
            g_hid_diag.max_batch = u->max_batch;
            g_hid_diag.polling_hz = secs > 0 ? (int)(s->reports / (uint32_t)secs) : 0;
            g_hid_diag.max_packet = (int)e->max_packet;
            g_hid_diag.req_len = (int)e->req_len;
            g_hid_diag.protocol = e->protocol;
            snprintf(g_hid_diag.protocol_name, sizeof(g_hid_diag.protocol_name), "%s",
                     e->protocol == 1 ? "report" : e->protocol == 0 ? "boot" : "unknown");
        }
        memset(s, 0, sizeof(*s));
    }
    KLOG("IO%ds %s completions=%u bad_index=%u complete_err=%u/%d max_batch=%u poll[ready=%u idle=%u late=%u err=%u]\n",
         secs, path, u->completions, u->bad_index, u->complete_err, u->last_complete_errno,
         u->max_batch, pr, pi, pl, pe);
    u->completions = u->bad_index = u->complete_err = u->max_batch = 0;
    /* v47: one polling summary per log window (measured class,
     * bottleneck verdict, drain timeout in force). */
    for (int i = 0; i < u->n_ep; ++i) {
        if (u->ep[i].kind != KBM_KIND_MOUSE && u->ep[i].kind != 3)
            continue;
        KbmV47Diag d47;
        v47_diag_snapshot(&d47, now);
        KLOG("v47 polling%ds %s measured=%dHz class=%d peak=%d "
             "nominal=%d verdict=%s timeout=%dms hs=%d batch=%u "
             "late=%u evidence_age_ms=%d transitions=%u backlog=%u\n",
             secs, path, d47.measured_hz, d47.class_hz,
             d47.peak_class_hz, d47.nominal_hz, d47.verdict,
             d47.poll_timeout_ms, d47.hs_proven, d47.max_batch,
             d47.poll_late, d47.evidence_age_ms,
             d47.drain_transitions, d47.backlog_drains);
        break;
    }
}

/* ---------------------------------------------------------------- device worker */
static void *device_thread(void *arg) {
    KbmWorker *w = (KbmWorker *)arg;
    HidBootLayout *l = &w->layout;
    static KbmUsbFs usb[MAX_WORKERS];
    static KbmSinkCtx ctxs[MAX_WORKERS];
    KbmUsbFs *u = &usb[w->idx];
    KbmSinkCtx *ctxp = &ctxs[w->idx];
#define ctx (*ctxp)
    int fd = -1, have_fs = 0, sleep_mode = 0, release = 0;
    uint32_t pr = 0, pi = 0, pl = 0, pe = 0, spurious = 0;

    memset(&ctx, 0, sizeof(ctx));
    ctx.owner = w->idx;
    ctx.kb_ep_owner = ctx.mouse_ep_owner = -1;
    ctx.consumer_iface = -1; /* v42 */
    ctx.kb_iface = -1;       /* v43 LED target */
    kbm_v47_init(&ctx.v47);  /* v47 measured polling + adaptive drain */
    ctx.v47_poll_ms = KBM_POLL_MS;
    ctx.mouse_ep_idx = -1;
    ctx.has_mouse = l->mouse_ep >= 0;
    kbm_mouse_fmt_init(&ctx.mfmt, w->vid, w->pid);
    if (ctx.mfmt.known) KLOG("worker %d: mouse sends 16-bit X/Y despite boot protocol (%04x:%04x)\n", w->idx, w->vid, w->pid);
    KLOG("worker %d %s %04x:%04x%s keyboard=%d/0x%x mouse=%d/0x%x\n", w->idx, w->path, w->vid, w->pid,
         (w->vid == KBM_LOGITECH_VID && w->pid == KBM_LOGITECH_PID) ? " (Logitech receiver)" : "",
         l->keyboard_iface, l->keyboard_ep & 0xff, l->mouse_iface, l->mouse_ep & 0xff);
    if (w->inventory_valid) {
        KLOG("HID inventory %s candidates=%u useful=%u ignored=%u flags=0x%x best_kb=%d best_mouse=%d\n",
             w->path, w->inventory.candidate_count, w->inventory.useful_count,
             w->inventory.ignored_count, w->inventory.flags,
             w->inventory.best_keyboard, w->inventory.best_mouse);
        for (int i = 0; i < w->inventory.candidate_count; ++i) {
            const KbmHidCandidate *c = &w->inventory.candidates[i];
            KLOG("HID cand %d iface=%u alt=%u class=%02x/%02x/%02x kind=%u flags=0x%x score_kb=%d score_mouse=%d eps=%u report_desc=%u\n",
                 i, c->interface_number, c->alt_setting, c->interface_class,
                 c->interface_subclass, c->interface_protocol, c->kind, c->flags,
                 c->score_keyboard, c->score_mouse, c->endpoint_count, c->report_desc_len);
        }
    }
    fd = open(w->path, O_RDWR);
    if (fd < 0) { KLOG("open %s errno=%d\n", w->path, errno); goto done; }
    {
        int detached[16]; int ndet = 0;
        for (int pass = 0; pass < 2; ++pass) {
            int cand_idx = pass == 0 ? (w->inventory_valid ? w->inventory.best_keyboard : -1)
                                     : (w->inventory_valid ? w->inventory.best_mouse : -1);
            int iface = cand_idx >= 0 ? w->inventory.candidates[cand_idx].interface_number
                                      : (pass == 0 ? l->keyboard_iface : l->mouse_iface);
            if (iface < 0) continue;
            int dup = 0;
            for (int i = 0; i < ndet; ++i) dup |= detached[i] == iface;
            if (dup) continue;
            if (ndet < 16) detached[ndet++] = iface;
            int q = iface;
            int rc = ioctl(fd, USB_IFACE_DRIVER_DETACH, &q);
            KLOG("detach iface=%d rc=%d errno=%d\n", iface, rc, rc < 0 ? errno : 0);
            if (cand_idx >= 0 && w->inventory.candidates[cand_idx].alt_setting > 0) {
                struct usb_alt_interface alt = { (uint8_t)iface, w->inventory.candidates[cand_idx].alt_setting };
                int arc = ioctl(fd, USB_SET_ALTINTERFACE, &alt);
                KLOG("set alt iface=%d alt=%u rc=%d errno=%d\n", iface,
                     w->inventory.candidates[cand_idx].alt_setting, arc, arc < 0 ? errno : 0);
            }
        }
    }
    if (kbm_usbfs_init(u, fd, sys_ioctl, on_report, &ctx) != 0) { KLOG("FS_INIT errno=%d\n", errno); goto done; }
    have_fs = 1;
    /* v22 mouse maximum: fetch the report descriptors BEFORE choosing the
     * protocol. A mouse whose descriptor decodes X/Y runs in Report
     * protocol (16-bit axes and extra buttons survive; boot would clip
     * deltas at +-127). Boot stays the safe fallback when the descriptor
     * is missing/invalid, SET_PROTOCOL(report) fails, or no report
     * decodes afterwards (watchdog in on_report). The keyboard stays in
     * boot unless it is report-only; a shared kb+mouse interface only
     * switches when its descriptor decodes both halves. */
    KbmHidReportMap pre_maps[2];
    memset(pre_maps, 0, sizeof(pre_maps));
    int pre_map_ok[2] = {0, 0};
    int chosen_protocol[2] = {0, 0};
    char mouse_fallback_reason[40] = "";
    w->kb_protocol = w->mouse_protocol = -1;
    ctx.fd = fd;
    ctx.usb = u;
    ctx.mouse_iface = l->mouse_iface;
    for (int pass = 0; pass < 2; ++pass) {
        int cand_idx = pass == 0 ? (w->inventory_valid ? w->inventory.best_keyboard : -1)
                                 : (w->inventory_valid ? w->inventory.best_mouse : -1);
        if (cand_idx < 0) continue;
        pre_map_ok[pass] = fetch_report_map(fd, &w->inventory.candidates[cand_idx],
                                            &pre_maps[pass]) == KBM_HID_OK;
        if (pre_map_ok[pass]) {
            int bx = 0, by = 0;
            int xy = kbm_hid_mouse_xy_bits(&pre_maps[pass], &bx, &by);
            KLOG("HID map iface=%u fields=%u report_id=%u kb=%u mouse=%u max_bytes=%u xy_bits=%d/%d%s\n",
                 w->inventory.candidates[cand_idx].interface_number,
                 pre_maps[pass].field_count, pre_maps[pass].has_report_id,
                 pre_maps[pass].has_keyboard, pre_maps[pass].has_mouse,
                 pre_maps[pass].max_input_bytes, bx, by, xy ? "" : " (no decodable X/Y)");
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        int cand_idx = pass == 0 ? (w->inventory_valid ? w->inventory.best_keyboard : -1)
                                 : (w->inventory_valid ? w->inventory.best_mouse : -1);
        int iface = cand_idx >= 0 ? w->inventory.candidates[cand_idx].interface_number
                                  : (pass == 0 ? l->keyboard_iface : l->mouse_iface);
        if (iface < 0) continue;
        int shared = w->inventory_valid && w->inventory.best_keyboard >= 0 &&
                     w->inventory.best_keyboard == w->inventory.best_mouse;
        if (pass == 1 && shared) {
            /* One interface serves both: the keyboard pass already set the
             * protocol for it (chosen with the shared rule below). */
            chosen_protocol[1] = chosen_protocol[0];
            w->mouse_protocol = chosen_protocol[1];
            ctx.mouse_iface = iface;
            continue;
        }
        int protocol;
        if (pass == 0 && shared) {
            protocol = kbm_hid_choose_mouse_protocol(
                &w->inventory.candidates[cand_idx],
                pre_map_ok[0] ? &pre_maps[0] : NULL, pre_map_ok[0], 1);
        } else if (pass == 1) {
            protocol = kbm_hid_choose_mouse_protocol(
                cand_idx >= 0 ? &w->inventory.candidates[cand_idx] : NULL,
                pre_map_ok[1] ? &pre_maps[1] : NULL, pre_map_ok[1], 0);
            if (!protocol && cand_idx >= 0 &&
                !(w->inventory.candidates[cand_idx].flags & KBM_HID_CAND_REPORT_ONLY))
                snprintf(mouse_fallback_reason, sizeof(mouse_fallback_reason), "no_descriptor");
            ctx.mouse_iface = iface;
        } else {
            protocol = cand_idx >= 0 &&
                (w->inventory.candidates[cand_idx].flags & KBM_HID_CAND_REPORT_ONLY) ? 1 : 0;
        }
        if (ensure_hid_protocol(fd, iface, protocol, pass == 0 ? "kb" : "mouse") != 0) {
            if (protocol == 1 && ensure_hid_protocol(fd, iface, 0, pass == 0 ? "kb" : "mouse") == 0) {
                KLOG("iface %d: SET_PROTOCOL(report) failed; boot protocol fallback\n", iface);
                protocol = 0;
                if (pass == 1 || shared)
                    snprintf(mouse_fallback_reason, sizeof(mouse_fallback_reason),
                             "set_protocol_failed");
            } else {
                KLOG("iface %d won't stay in protocol %d; continuing with report-map fallback if available\n", iface, protocol);
            }
        }
        chosen_protocol[pass] = protocol;
        if (pass == 0) w->kb_protocol = protocol; else w->mouse_protocol = protocol;
        if (shared && pass == 0) w->mouse_protocol = protocol;
        KLOG("worker %d %s iface=%d protocol=%d (%s)\n", w->idx,
             pass == 0 ? "kb" : "mouse", iface, protocol,
             protocol == 1 ? "report" : "boot");
    }
    /* v42 HID amplo: SET_IDLE(0) on every captured interface, then
     * look for ONE extra consumer/media interface (gamer keyboards
     * put volume/play/next there; until v41 it stayed with the PS5
     * driver and media keys never reached the engine). Descriptor
     * must prove consumer-only; vendor/macro/NKRO-secondary
     * interfaces are never stolen. All failures are non-fatal:
     * kb/mouse capture is the product, media is a bonus. */
    int consumer_cand = -1, set_idle_ok = 0, set_idle_fail = 0;
    KbmHidReportMap consumer_map;
    memset(&consumer_map, 0, sizeof(consumer_map));
    {
        int idle_ifaces[3] = {l->keyboard_iface, l->mouse_iface, -1};
        for (int i = 0; i < 2; ++i) {
            int iface = idle_ifaces[i];
            if (iface < 0) continue;
            if (i == 1 && iface == idle_ifaces[0]) continue;
            int irc = set_hid_idle_zero(fd, iface);
            if (irc == 0) ++set_idle_ok; else ++set_idle_fail;
            KLOG("SET_IDLE(0) iface=%d rc=%d%s\n", iface, irc,
                 irc == 0 ? "" : " (non-fatal)");
        }
    }
    /* v43 LED target: the keyboard interface + its descriptor LED
     * fields when proven. Boot keyboards fall back to the standard
     * boot LED byte in send_led_report. */
    ctx.kb_iface = (w->inventory_valid && w->inventory.best_keyboard >= 0)
        ? w->inventory.candidates[w->inventory.best_keyboard].interface_number
        : l->keyboard_iface;
    if (pre_map_ok[0]) {
        ctx.led_map = pre_maps[0];
        ctx.led_map_valid = 1;
    }
    if (w->inventory_valid) {
        for (int i = 0; i < w->inventory.candidate_count; ++i) {
            if (!kbm_v42_candidate_maybe_consumer(&w->inventory, i))
                continue;
            const KbmHidCandidate *cand = &w->inventory.candidates[i];
            KbmHidReportMap map;
            memset(&map, 0, sizeof(map));
            if (fetch_report_map(fd, cand, &map) != KBM_HID_OK) continue;
            if (!kbm_v42_map_consumer_only(&map)) {
                KLOG("HID extra iface=%u not consumer-only (kb=%u mouse=%u consumer=%u); left alone\n",
                     cand->interface_number, map.has_keyboard,
                     map.has_mouse, map.has_consumer);
                continue;
            }
            int iface = cand->interface_number;
            int q = iface;
            int drc = ioctl(fd, USB_IFACE_DRIVER_DETACH, &q);
            if (cand->alt_setting > 0) {
                struct usb_alt_interface alt = {(uint8_t)iface,
                                                cand->alt_setting};
                int arc = ioctl(fd, USB_SET_ALTINTERFACE, &alt);
                KLOG("consumer set alt iface=%d alt=%u rc=%d\n",
                     iface, cand->alt_setting, arc);
            }
            int prc = ensure_hid_protocol(fd, iface, 1, "consumer");
            int irc = set_hid_idle_zero(fd, iface);
            if (irc == 0) ++set_idle_ok; else ++set_idle_fail;
            consumer_cand = i;
            consumer_map = map;
            ctx.consumer_iface = iface;
            KLOG("consumer/media iface=%d captured detach rc=%d protocol rc=%d SET_IDLE rc=%d fields=%u max_bytes=%u\n",
                 iface, drc, prc, irc, map.field_count,
                 map.max_input_bytes);
            break; /* one consumer interface per device */
        }
    }
    {
        int a = l->keyboard_iface, b = l->mouse_iface;
        int kd = a >= 0 && ioctl(fd, USB_IFACE_DRIVER_ACTIVE, &a) == 0;
        int md = b >= 0 && ioctl(fd, USB_IFACE_DRIVER_ACTIVE, &b) == 0;
        ++g_take_count;
        KLOG("TAKE %d: PS5 driver after detach kb=%s mouse=%s; protocol kb=%d mouse=%d (0=boot)\n", g_take_count,
             kd ? "STILL-ATTACHED" : "none", md ? "STILL-ATTACHED" : "none",
             l->keyboard_iface >= 0 ? get_protocol(fd, l->keyboard_iface) : -2,
             l->mouse_iface >= 0 ? get_protocol(fd, l->mouse_iface) : -2);
        /* the PS5 sometimes re-attaches its own driver right after we detach
         * (seen on FW 5.02 when taking a device back): take it back at once */
        for (int k = 0; (kd || md) && k < 10; ++k) {
            sleep_ns(100000000ull);
            reclaim_ifaces_inv(fd, l, w->inventory_valid ? &w->inventory : NULL, w->path, w->kb_protocol, w->mouse_protocol, ctx.consumer_iface);
            a = l->keyboard_iface; b = l->mouse_iface;
            kd = a >= 0 && ioctl(fd, USB_IFACE_DRIVER_ACTIVE, &a) == 0;
            md = b >= 0 && ioctl(fd, USB_IFACE_DRIVER_ACTIVE, &b) == 0;
            if (!kd && !md) KLOG("TAKE %d: PS5 driver gone after %d reclaim(s)\n", g_take_count, k + 1);
        }
        /* issue #7: the PS5's own "keyboard/mouse disconnected" notice is how a take looks */
        static int take_notified, stuck_notified;
        if ((kd || md) && !stuck_notified) {
            stuck_notified = 1;
            NOTIFY("%s", kbm_tr("LUNA KBM VI: la PS5 no suelta el teclado/mouse. Manda /data/ghostpad/gc_status.log en un reporte de GitHub",
                                "LUNA KBM VI: the PS5 won't let go of the keyboard/mouse. Send /data/ghostpad/gc_status.log in a GitHub issue"));
        } else if (!kd && !md && !take_notified && !KBM_DIAG_ONLY) {
            take_notified = 1;
            NOTIFY("%s", kbm_tr("LUNA KBM VI tomo el teclado y mouse (la PS5 avisa que se desconectaron: es normal)",
                                "Control Hub took the keyboard and mouse (the PS5 says they disconnected: that's normal)"));
        }
    }
    {
        int idx = 0;
        if (w->inventory_valid && (w->inventory.best_keyboard >= 0 || w->inventory.best_mouse >= 0)) {
            for (int pass = 0; pass < 2 && idx < KBM_MAX_EP; ++pass) {
                int cand_idx = pass == 0 ? w->inventory.best_keyboard : w->inventory.best_mouse;
                if (cand_idx < 0) continue;
                if (pass == 1 && cand_idx == w->inventory.best_keyboard) continue;
                const KbmHidCandidate *cand = &w->inventory.candidates[cand_idx];
                int kind = cand_idx == w->inventory.best_keyboard && cand_idx == w->inventory.best_mouse
                           ? KBM_KIND_BOTH : (pass == 0 ? KBM_KIND_KEYBOARD : KBM_KIND_MOUSE);
                int protocol = chosen_protocol[pass];
                KbmHidReportMap map = pre_maps[pass];
                int map_ok = pre_map_ok[pass];
                if (!map_ok && protocol)
                    KLOG("HID map iface=%u unavailable; report-only decode may fail\n", cand->interface_number);
                for (int e = 0; e < cand->endpoint_count && idx < KBM_MAX_EP; ++e) {
                    const KbmHidEndpoint *ep = &cand->endpoints[e];
                    if (kbm_usbfs_open_ep_ex(u, idx, ep->address, kind, cand->interface_number,
                                             cand_idx, protocol, ep->max_packet) != 0) {
                        KLOG("FS_OPEN iface=%u ep=0x%02x errno=%d\n", cand->interface_number, ep->address, errno);
                        if (e == cand->best_endpoint) goto done;
                        continue;
                    }
                    ctx.ep_kind[idx] = kind;
                    if (map_ok) {
                        ctx.maps[idx] = map; ctx.map_valid[idx] = 1;
                        /* Request exactly one report, not one packet:
                         * a 16-byte NKRO report on an 8-byte MPS endpoint
                         * must collect both packets. */
                        if (map.max_input_bytes > 0) {
                            /* v13: never request the descriptor maximum blindly:
                             * full-packet reports would glue together waiting to
                             * fill it. Cap at two packets (NKRO 16 B on 8 B MPS
                             * still fits); longer reports decode partially. */
                            uint32_t cap = u->ep[idx].max_packet ? u->ep[idx].max_packet * 2u : 16u;
                            uint32_t want = map.max_input_bytes;
                            if (want > cap) want = cap;
                            if (want > KBM_MAX_REPORT) want = KBM_MAX_REPORT;
                            if (want > u->ep[idx].req_len) u->ep[idx].req_len = want;
                        }
                    }
                    ++idx;
                }
            }
        } else {
            if (l->keyboard_ep >= 0 && kbm_usbfs_open_ep(u, idx++, (uint8_t)l->keyboard_ep, KBM_KIND_KEYBOARD) != 0) { KLOG("FS_OPEN kb errno=%d\n", errno); goto done; }
            if (l->mouse_ep >= 0 && kbm_usbfs_open_ep(u, idx++, (uint8_t)l->mouse_ep, KBM_KIND_MOUSE) != 0) { KLOG("FS_OPEN mouse errno=%d\n", errno); goto done; }
        }
        /* v42: consumer endpoint(s) after kb/mouse; failure here
         * never kills the worker. */
        if (consumer_cand >= 0 && idx < KBM_MAX_EP) {
            const KbmHidCandidate *cand =
                &w->inventory.candidates[consumer_cand];
            for (int e = 0; e < cand->endpoint_count && idx < KBM_MAX_EP; ++e) {
                const KbmHidEndpoint *ep = &cand->endpoints[e];
                if (kbm_usbfs_open_ep_ex(u, idx, ep->address,
                                         KBM_KIND_CONSUMER,
                                         cand->interface_number,
                                         consumer_cand, 1,
                                         ep->max_packet) != 0) {
                    KLOG("FS_OPEN consumer iface=%u ep=0x%02x errno=%d (non-fatal)\n",
                         cand->interface_number, ep->address, errno);
                    continue;
                }
                ctx.ep_kind[idx] = KBM_KIND_CONSUMER;
                ctx.maps[idx] = consumer_map;
                ctx.map_valid[idx] = 1;
                if (consumer_map.max_input_bytes > 0) {
                    uint32_t cap = u->ep[idx].max_packet
                        ? u->ep[idx].max_packet * 2u : 16u;
                    uint32_t want = consumer_map.max_input_bytes;
                    if (want > cap) want = cap;
                    if (want > KBM_MAX_REPORT) want = KBM_MAX_REPORT;
                    if (want > u->ep[idx].req_len) u->ep[idx].req_len = want;
                }
                ++idx;
            }
        }
        if (idx == 0) { KLOG("no HID endpoints opened on %s\n", w->path); goto done; }
    }
    for (int i = 0; i < u->n_ep; ++i)
        if (kbm_usbfs_arm(u, i) < 0) { KLOG("initial arm %d errno=%d\n", i, errno); goto done; }
    /* v47: the mouse endpoint this worker measures/drains for. */
    for (int i = 0; i < u->n_ep; ++i)
        if (u->ep[i].kind == KBM_KIND_MOUSE || u->ep[i].kind == 3) {
            ctx.mouse_ep_idx = i;
            break;
        }
    {
        /* v22 diagnostics snapshot for /api/test_state. v42:
         * consumer counters may already have moved (endpoints are
         * armed above); preserve them across the reset. */
        uint32_t cons_reports = g_hid_diag.consumer_reports;
        uint32_t cons_unknown = g_hid_diag.consumer_unknown;
        int cons_last = g_hid_diag.consumer_last_count;
        memset(&g_hid_diag, 0, sizeof(g_hid_diag));
        g_hid_diag.consumer_reports = cons_reports;
        g_hid_diag.consumer_unknown = cons_unknown;
        g_hid_diag.consumer_last_count = cons_last;
        g_hid_diag.consumer_present = consumer_cand >= 0;
        g_hid_diag.consumer_iface = ctx.consumer_iface;
        g_hid_diag.set_idle_ok = set_idle_ok;
        g_hid_diag.set_idle_fail = set_idle_fail;
        g_hid_diag.present = l->mouse_ep >= 0 || (w->inventory_valid && w->inventory.best_mouse >= 0);
        g_hid_diag.vid = w->vid;
        g_hid_diag.pid = w->pid;
        g_hid_diag.protocol = w->mouse_protocol;
        snprintf(g_hid_diag.protocol_name, sizeof(g_hid_diag.protocol_name), "%s",
                 w->mouse_protocol == 1 ? "report" : w->mouse_protocol == 0 ? "boot" : "unknown");
        snprintf(g_hid_diag.fallback_reason, sizeof(g_hid_diag.fallback_reason), "%s",
                 mouse_fallback_reason);
        int mi2 = w->inventory_valid && w->inventory.best_mouse >= 0 &&
                  w->inventory.best_mouse == w->inventory.best_keyboard ? 0 : 1;
        if (pre_map_ok[mi2]) {
            int bx = 0, by = 0;
            if (kbm_hid_mouse_xy_bits(&pre_maps[mi2], &bx, &by)) {
                g_hid_diag.bits_x = bx;
                g_hid_diag.bits_y = by;
                g_hid_diag.xy_bits = bx < by ? bx : by;
            }
        } else if (w->mouse_protocol == 0) {
            g_hid_diag.bits_x = g_hid_diag.bits_y = g_hid_diag.xy_bits = 8;
            if (!g_hid_diag.fallback_reason[0])
                snprintf(g_hid_diag.fallback_reason, sizeof(g_hid_diag.fallback_reason),
                         "no_descriptor");
        }
        if (w->inventory_valid && w->inventory.best_mouse >= 0) {
            const KbmHidCandidate *mc = &w->inventory.candidates[w->inventory.best_mouse];
            if (mc->best_endpoint >= 0 && mc->best_endpoint < mc->endpoint_count) {
                g_hid_diag.b_interval = mc->endpoints[mc->best_endpoint].interval;
                g_hid_diag.max_packet = mc->endpoints[mc->best_endpoint].max_packet;
                /* v30: bInterval is not ms on high-speed; unknown speed
                 * stays unknown instead of a wrong ms/Hz claim. */
                g_hid_diag.usb_speed = kbm_v30_infer_speed(g_hid_diag.max_packet);
                g_hid_diag.interval_us = kbm_v30_interval_us(g_hid_diag.usb_speed, g_hid_diag.b_interval);
                g_hid_diag.nominal_hz = kbm_v30_nominal_hz(g_hid_diag.usb_speed, g_hid_diag.b_interval);
                g_hid_diag.b_interval_ms = g_hid_diag.interval_us / 1000;
            }
        }
        for (int i = 0; i < u->n_ep; ++i)
            if (u->ep[i].kind == KBM_KIND_MOUSE || u->ep[i].kind == KBM_KIND_BOTH) {
                g_hid_diag.max_packet = (int)u->ep[i].max_packet;
                g_hid_diag.req_len = (int)u->ep[i].req_len;
                g_hid_diag.protocol = u->ep[i].protocol;
                snprintf(g_hid_diag.protocol_name, sizeof(g_hid_diag.protocol_name), "%s",
                         u->ep[i].protocol == 1 ? "report" : "boot");
            }
        KLOG("HID diag %04x:%04x protocol=%s bits=%d/%d bInterval=%d max_packet=%d req_len=%d fallback=%s\n",
             w->vid, w->pid, g_hid_diag.protocol_name, g_hid_diag.bits_x,
             g_hid_diag.bits_y, g_hid_diag.b_interval, g_hid_diag.max_packet,
             g_hid_diag.req_len, g_hid_diag.fallback_reason[0] ? g_hid_diag.fallback_reason : "-");
        /* v47: descriptor nominal/speed for this worker's mouse
         * (0 = unknown, never guessed) and a fresh published state
         * for a new mouse capture; a keyboard-only worker leaves
         * the previous mouse measurement untouched. */
        if (ctx.mouse_ep_idx >= 0) {
            ctx.mouse_nominal_hz = g_hid_diag.nominal_hz;
            ctx.mouse_usb_speed = g_hid_diag.usb_speed;
            v47_publish(&ctx.v47);
            KLOG("v47 polling armed %s nominal=%dHz speed=%d "
                 "timeout=%dms (adaptive only with HS/high-rate proof)\n",
                 w->path, ctx.mouse_nominal_hz, ctx.mouse_usb_speed,
                 ctx.v47_poll_ms);
        }
    }
    /* v43 initial LED sync: physical LEDs start from the bridge
     * lock state (Num on, Caps/Scroll off, or whatever toggles
     * already happened this session), not the PS5 driver's leftover.
     * Diag snapshot above reset counters; LED fields are set here. */
    if (ctx.kb_iface >= 0) {
        KbmV43LockState st;
        pthread_mutex_lock(&g_lock);
        if (!g_led_state_init) {
            kbm_v43_lock_init(&g_led_state);
            g_led_state_init = 1;
        }
        st = g_led_state;
        pthread_mutex_unlock(&g_lock);
        int lrc = send_led_report(fd, ctx.kb_iface, &ctx.led_map,
                                  ctx.led_map_valid, &st);
        g_hid_diag.led_present = 1;
        g_hid_diag.led_iface = ctx.kb_iface;
        g_hid_diag.led_caps = st.caps;
        g_hid_diag.led_num = st.num;
        g_hid_diag.led_scroll = st.scroll;
        if (lrc == 0) ++g_hid_diag.led_reports_ok;
        else ++g_hid_diag.led_reports_fail;
        KLOG("LED initial sync iface=%d descriptor=%s caps=%d num=%d scroll=%d rc=%d%s\n",
             ctx.kb_iface,
             (ctx.led_map_valid && ctx.led_map.has_leds) ? "led-fields" : "boot-byte",
             st.caps, st.num, st.scroll, lrc,
             lrc == 0 ? "" : " (non-fatal)");
    }
    KLOG("USB HID v" KBM_VERSION " ready: %s%s%s req=%u/%u%s\n", w->path,
         l->keyboard_ep >= 0 ? " keyboard" : "", l->mouse_ep >= 0 ? " mouse" : "",
         u->ep[0].req_len, u->n_ep > 1 ? u->ep[1].req_len : 0, KBM_DIAG_ONLY ? " [DIAG: no virtual pad]" : "");
    pthread_mutex_lock(&g_lock);
    g_rt.receiver = 1;
    refresh_status_locked();
    pthread_mutex_unlock(&g_lock);
    /* Only the first worker of a take generation resets counters.  The
     * keyboard worker starting after the mouse used to erase mouse activity
     * and trigger a false "mouse silent" retake in the PS menu. */
    if (g_take_init_generation != g_take_generation) {
        g_take_init_generation = g_take_generation;
        g_take_ns = mono_ns();
        g_kb_since_take = g_mouse_since_take = 0;
        g_mouse_hint_done = 0;
    }

    uint64_t next_stats = mono_ns() + 5000000000ull, next_reclaim = mono_ns() + 2000000000ull;
    int reclaims = 0;
    while (g_running && !g_stop_requested && g_want_capture && !g_diag_release_until && !g_retake_req) {
        int p = 0;
        if (!sleep_mode) {
            struct pollfd pfd = { fd, POLLIN | POLLRDNORM | POLLOUT | POLLWRNORM, 0 };
            /* v47 adaptive drain: 2 ms default, 1 ms proven
             * high-rate + active, 0 ms proven backlog only. */
            p = poll(&pfd, 1, ctx.v47_poll_ms);
            if (p > 0) { ++pr; ++ctx.v47_poll_ready_total; }
            else if (p == 0) { ++pi; ++ctx.v47_poll_idle_total; }
            else { ++pe; ++ctx.v47_poll_err_total; if (errno != EINTR) sleep_ns(1000000); }
        } else sleep_ns(1000000);
        uint64_t now = mono_ns();
        /* now=0: each completion stamped at reap time, and the endpoint
         * is re-armed before on_report takes g_lock / kernel_copyin. */
        int rc = kbm_usbfs_service(u, 0, 1);
        if (rc < 0) { KLOG("USB lost/fatal on %s errno=%d\n", w->path, errno); goto done; }
        /* v47: sub-window batch + next poll timeout. The decision
         * is pure (kbm_v47): idle/generic keeps the v46 2 ms, so
         * this can never busy-loop a quiet device. */
        if ((uint32_t)rc > ctx.v47_max_batch_sub)
            ctx.v47_max_batch_sub = (uint32_t)rc;
        {
            uint32_t age_ms = UINT32_MAX;
            if (ctx.mouse_ep_idx >= 0 &&
                u->ep[ctx.mouse_ep_idx].last_report_ns &&
                now > u->ep[ctx.mouse_ep_idx].last_report_ns) {
                uint64_t age = (now - u->ep[ctx.mouse_ep_idx].last_report_ns)
                               / 1000000ull;
                age_ms = age > UINT32_MAX ? UINT32_MAX : (uint32_t)age;
            }
            int next_ms = kbm_v47_drain_timeout_ms(
                &ctx.v47, ctx.mouse_nominal_hz, ctx.mouse_usb_speed,
                age_ms, rc, sleep_mode, now);
            if (next_ms < KBM_POLL_MS && !ctx.v47_adaptive_logged) {
                ctx.v47_adaptive_logged = 1;
                KLOG("v47 adaptive drain %s: poll timeout %dms -> %dms "
                     "(nominal=%d class=%d rc=%d)\n",
                     w->path, KBM_POLL_MS, next_ms,
                     ctx.mouse_nominal_hz,
                     kbm_v47_effective_class_hz(&ctx.v47, now), rc);
            }
            ctx.v47_poll_ms = next_ms;
        }
        /* v44: receiver resync decision, throttled; the GET_REPORT
         * itself is rate-limited inside kbm_v44_decide. */
        if (now >= ctx.next_resync_check_ns) {
            ctx.next_resync_check_ns = now + 250000000ull;
            resync_stream(&ctx, u, fd, 1, now);
            resync_stream(&ctx, u, fd, 2, now);
        }
        /* v46: endpoint-health escalation from window-stat deltas. */
        if (now >= ctx.next_health_check_ns) {
            ctx.next_health_check_ns = now + 250000000ull;
            health_check(&ctx, u, w->path, now);
        }
        /* v47: measured-polling sub-window, same cadence. */
        if (now >= ctx.next_v47_check_ns) {
            ctx.next_v47_check_ns = now + 250000000ull;
            polling_check(&ctx, u, w->path, now, sleep_mode);
        }
        if (p == 0 && rc > 0) {
            pl += (uint32_t)rc;
            ctx.v47_poll_late_total += (uint32_t)rc;
        }
        if (p > 0 && rc == 0 && ++spurious > 5000 && !sleep_mode) {
            sleep_mode = 1;
            KLOG("poll() spurious wakeups: falling back to 1 ms sleep\n");
        }
        if (now >= next_reclaim) {   /* cheap: ioctls every 5 s; never stop checking */
            int before = reclaims;
            reclaims += reclaim_ifaces_inv(fd, l, w->inventory_valid ? &w->inventory : NULL, w->path, w->kb_protocol, w->mouse_protocol, ctx.consumer_iface);
            if (reclaims > before && (reclaims <= 10 || reclaims % 20 == 0))
                KLOG("RECLAIM %s: %d time(s) this take; continuing rate-limited checks\n", w->path, reclaims);
            next_reclaim = now + 5000000000ull;
        }
        if (now >= next_stats) {
            int long_window = (now - g_start_ns) > 120000000000ull;
            log_window(u, w->path, pr, pi, pl, pe, now, long_window ? 60 : 5);
            pr = pi = pl = pe = spurious = 0;
            next_stats = now + (long_window ? 60000000000ull : 5000000000ull);
        }
    }
    pthread_mutex_lock(&g_lock);
    release = (!g_want_capture) || g_diag_release_until || (g_stop_requested && g_cfg.release_on_exit);
    pthread_mutex_unlock(&g_lock);
done:
    if (have_fs) kbm_usbfs_teardown(u);
    pthread_mutex_lock(&g_lock);
    kbm_disconnect(&g_engine, w->idx);       /* release every key/button of this device */
    g_rt.receiver = kbm_workers_busy_locked() > 1;   /* other keyboard/mouse devices still held? (this one is leaving) */
    if (g_rt.capture_active) { g_rt.capture_active = 0; snprintf(g_rt.cap_result, sizeof(g_rt.cap_result), "cancelled"); }
    refresh_status_locked();
    pthread_mutex_unlock(&g_lock);
    if (fd >= 0 && release) {
        int dummy = 0;
        int rc = ioctl(fd, USB_DEVICEENUMERATE, &dummy);
        g_released_ns = mono_ns();
        KLOG("RELEASE: USB_DEVICEENUMERATE on %s rc=%d errno=%d (PS5 should re-attach its keyboard/mouse drivers)\n",
             w->path, rc, rc < 0 ? errno : 0);
    }
    if (fd >= 0) close(fd);
    if (release && !g_stop_requested) {
        sleep_ns(3000000000ull);
        log_native_driver_state();
    }
    /* v46 replug debounce: a flapping device that reappears on the
     * same path < 2 s after this release is held one pass instead of
     * recapturing in a loop. An intentional recovery retake is NOT
     * debounced (F8/silent-mouse/v46 recovery must retake at once). */
    if (have_fs && !g_retake_req) {
        pthread_mutex_lock(&g_v46_lock);
        kbm_v46_cache_note_released(&g_v46_cache, w->path, w->vid, w->pid,
                                    mono_ns());
        pthread_mutex_unlock(&g_v46_lock);
    }
    pthread_mutex_lock(&g_lock);
    w->active = 0;
    w->path[0] = '\0';
    pthread_mutex_unlock(&g_lock);
    KLOG("worker %d stopped (release=%d)\n", w->idx, release);
    return NULL;
#undef ctx
}

/* ---------------------------------------------------------------- Xbox controller worker */
/* Same USB_FS calls as Ghostcontrol's own Xbox slot (gc_main.c): one IN read at
 * a time with a 50 ms timeout, OUT for the GIP handshake/ACKs. */
static void *pad_thread(void *arg) {
    KbmWorker *w = (KbmWorker *)arg;
    const KbmPadLayout layout_copy = w->pad;    /* w->pad is cleared when this worker ends */
    const KbmPadLayout *L = &layout_copy;
    struct usb_fs_endpoint eps[2];
    struct usb_fs_init init;
    struct usb_fs_open op;
    uint8_t buf[64];
    void *bufs[1] = { buf };
    uint32_t lens[1] = { 64 };
    int fd = -1, inited = 0, in_open = 0, out_open = 0, streaming = 0;
    uint32_t logged = 0;
    KLOG("pad worker %d %s %04x:%04x %s\n", w->idx, w->path, w->vid, w->pid, kbm_pad_name(L->type));
    fd = open(w->path, O_RDWR);
    if (fd < 0) { KLOG("pad open %s errno=%d\n", w->path, errno); goto done; }
    { int i = L->iface; int rc = ioctl(fd, USB_IFACE_DRIVER_DETACH, &i); KLOG("pad detach iface=%d rc=%d\n", L->iface, rc); }
    sleep_ns(120000000ull);                      /* hub settle, as Ghostcontrol does */
    memset(eps, 0, sizeof(eps)); memset(&init, 0, sizeof(init));
    init.pEndpoints = eps; init.ep_index_max = 2;
    if (ioctl(fd, USB_FS_INIT, &init) != 0) { KLOG("pad FS_INIT errno=%d\n", errno); goto done; }
    inited = 1;
    memset(&op, 0, sizeof(op)); op.ep_index = 0; op.ep_no = (uint8_t)L->ep_in; op.max_bufsize = 64; op.max_frames = 1;
    if (ioctl(fd, USB_FS_OPEN, &op) != 0) { KLOG("pad IN 0x%02x errno=%d\n", L->ep_in & 0xff, errno); goto done; }
    in_open = 1;
    if (L->ep_out >= 0) {
        memset(&op, 0, sizeof(op)); op.ep_index = 1; op.ep_no = (uint8_t)L->ep_out; op.max_bufsize = 64; op.max_frames = 1;
        out_open = ioctl(fd, USB_FS_OPEN, &op) == 0;
    }
    KLOG("pad endpoints: in 0x%02x out 0x%02x (%s)\n", L->ep_in & 0xff, L->ep_out & 0xff, out_open ? "open" : "none");
    eps[0].ppBuffer = bufs; eps[0].pLength = lens; eps[0].nFrames = 1;
    eps[0].timeout = 50; eps[0].flags = USB_FS_FLAG_SINGLE_SHORT_OK | USB_FS_FLAG_MULTI_SHORT_OK;
    if (L->type == KBM_PAD_GIP) {
        if (!out_open) { KLOG("pad: GIP controller without an OUT endpoint, can't wake it up\n"); goto done; }
        xbox_gip_handshake(fd, eps);
        eps[0].ppBuffer = bufs; eps[0].pLength = lens; eps[0].nFrames = 1;   /* the handshake reused ep 0 */
        eps[0].timeout = 50; eps[0].flags = USB_FS_FLAG_SINGLE_SHORT_OK | USB_FS_FLAG_MULTI_SHORT_OK;
    }
    while (g_running && !g_stop_requested && !g_retake_req) {
        memset(buf, 0, sizeof(buf));
        lens[0] = 64; eps[0].aFrames = 0; eps[0].status = 0;
        struct usb_fs_start st; memset(&st, 0, sizeof(st)); st.ep_index = 0;
        if (ioctl(fd, USB_FS_START, &st) != 0) {
            if (errno == EBUSY) { struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); ioctl(fd, USB_FS_STOP, &sp); sleep_ns(5000000ull); continue; }
            KLOG("pad START errno=%d: controller gone\n", errno);
            break;
        }
        int ok = 0, gone = 0;
        for (int k = 0; k < 120; ++k) {          /* up to ~60 ms (the transfer itself times out at 50) */
            struct usb_fs_complete co; memset(&co, 0, sizeof(co)); co.ep_index = 0;
            if (ioctl(fd, USB_FS_COMPLETE, &co) == 0) { ok = 1; break; }
            if (errno == ENXIO || errno == ENOTTY || errno == ENODEV) { gone = 1; break; }
            if (errno != EBUSY) break;
            sleep_ns(500000ull);
        }
        if (gone) { KLOG("pad COMPLETE: controller gone\n"); break; }
        if (!ok) { struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); ioctl(fd, USB_FS_STOP, &sp); continue; }
        if (eps[0].status != 0 || eps[0].aFrames == 0 || lens[0] == 0) continue;   /* timeout: no change */
        uint32_t len = lens[0] > 64 ? 64 : lens[0];
        KbmPadState ns;
        int got = 0;
        pthread_mutex_lock(&g_lock);
        ns = g_pad;
        pthread_mutex_unlock(&g_lock);
        if (L->type == KBM_PAD_GIP) {
            ScePadData sp; memset(&sp, 0, sizeof(sp)); sp.quat.w = 1.0f;
            int r = xbox_handle_packet(fd, eps, buf, len, &sp);
            eps[0].ppBuffer = bufs; eps[0].pLength = lens;      /* (an ACK may have touched ep 1 only, but keep ep 0 ours) */
            if (r > 0 && buf[0] == 0x07) {                      /* Guide packet: only the PS button changes */
                ns.buttons = (ns.buttons & ~KBM_BTN_PS) | (sp.buttons & KBM_BTN_PS);
                ns.connected = 1; got = 1;
            } else if (r > 0) {
                ns.buttons = (sp.buttons & ~KBM_BTN_PS) | (ns.buttons & KBM_BTN_PS);
                ns.lx = sp.leftStick.x; ns.ly = sp.leftStick.y; ns.rx = sp.rightStick.x; ns.ry = sp.rightStick.y;
                ns.l2 = sp.analogButtons.l2; ns.r2 = sp.analogButtons.r2;
                ns.connected = 1; got = 1;
            }
        } else {
            got = kbm_pad_parse_x360(buf, len, &ns);
        }
        if (!got) continue;
        uint64_t now = mono_ns();
        int first = 0;
        pthread_mutex_lock(&g_lock);
        if (!KBM_DIAG_ONLY) { g_pad = ns; g_pad.connected = 1; }   /* diag: read only, never drive the virtual pad */
        ++g_pad_reports;
        if (!streaming) {
            streaming = first = 1;
            snprintf(g_rt.pad, sizeof(g_rt.pad), "%s", kbm_pad_name(L->type));
            refresh_status_locked();
        }
        int autoa = g_cfg.auto_activate && !g_standby;
        int ds_hint = first && !g_ds_hint_shown && !KBM_DIAG_ONLY;
        if (ds_hint) g_ds_hint_shown = 1;
        pthread_mutex_unlock(&g_lock);
        g_last_input_ns = now;
        if (first) {
            KLOG("%s controller streaming%s\n", kbm_pad_name(L->type), ds_hint ? " (DualSense off hint shown)" : "");
            if (ds_hint)
                NOTIFY2("LUNA KBM VI: mando %s conectado. Apaga tu DualSense (boton PS > Accesorios) para que el juego use este mando",
                        "LUNA KBM VI: %s controller connected. Turn your DualSense off (PS button > Accessories) so the game uses this one",
                        kbm_pad_name(L->type));
            else NOTIFY2("LUNA KBM VI: mando %s conectado", "LUNA KBM VI: %s controller connected", kbm_pad_name(L->type));
        }
        if (logged < 8) {
            ++logged;
            KLOG("pad sample #%u len=%u cmd=0x%02x buttons=0x%05x L=%u,%u R=%u,%u L2=%u R2=%u\n", logged, (unsigned)len, buf[0],
                 (unsigned)ns.buttons, ns.lx, ns.ly, ns.rx, ns.ry, ns.l2, ns.r2);
        }
        /* a real button press confirms it is a working controller: same gate as keyboard+mouse */
        if (ns.buttons && !KBM_DIAG_ONLY && !g_activation_requested && autoa) {
            g_activation_requested = 1;
            KLOG("%s controller button pressed: auto-activating virtual DualSense\n", kbm_pad_name(L->type));
        }
    }
done:
    if (in_open) { struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); sp.ep_index = 0; ioctl(fd, USB_FS_STOP, &sp);
                   struct usb_fs_close cl; memset(&cl, 0, sizeof(cl)); cl.ep_index = 0; ioctl(fd, USB_FS_CLOSE, &cl); }
    if (out_open) { struct usb_fs_close cl; memset(&cl, 0, sizeof(cl)); cl.ep_index = 1; ioctl(fd, USB_FS_CLOSE, &cl); }
    if (inited) { struct usb_fs_uninit un; memset(&un, 0, sizeof(un)); ioctl(fd, USB_FS_UNINIT, &un); }
    if (fd >= 0) close(fd);
    pthread_mutex_lock(&g_lock);
    memset(&g_pad, 0, sizeof(g_pad));            /* release every button of the controller */
    if (streaming) g_rt.pad[0] = 0;
    refresh_status_locked();
    w->active = 0;
    w->path[0] = '\0';
    w->pad.type = KBM_PAD_NONE;
    pthread_mutex_unlock(&g_lock);
    if (streaming && !g_stop_requested && !g_retake_req)
        NOTIFY2("LUNA KBM VI: mando %s desconectado", "LUNA KBM VI: %s controller disconnected", kbm_pad_name(L->type));
    KLOG("pad worker %d stopped (%u reports)\n", w->idx, (unsigned)g_pad_reports);
    return NULL;
}

/* ---------------------------------------------------------------- Logitech wheel */
/* One output report on the interrupt OUT endpoint (ep index 1). Only called between IN
 * transfers, so the completion is ours. 0 ok. */
static int wheel_out_raw(int fd, struct usb_fs_endpoint *eps, const uint8_t *b, uint32_t n) {
    uint8_t copy[64];
    if (n > sizeof(copy)) return -1;
    memcpy(copy, b, n);
    void *bufs[1] = { copy };
    uint32_t lens[1] = { n };
    eps[1].ppBuffer = bufs; eps[1].pLength = lens; eps[1].nFrames = 1;
    eps[1].timeout = 100; eps[1].flags = 0; eps[1].aFrames = 0; eps[1].status = 0;
    struct usb_fs_start st; memset(&st, 0, sizeof(st)); st.ep_index = 1;
    if (ioctl(fd, USB_FS_START, &st) != 0) return -1;
    for (int k = 0; k < 60; ++k) {
        struct usb_fs_complete co; memset(&co, 0, sizeof(co)); co.ep_index = 1;
        if (ioctl(fd, USB_FS_COMPLETE, &co) == 0) {
            if (co.ep_index != 1) continue;          /* a late IN completion: not ours */
            return eps[1].status == 0 ? 0 : -2;
        }
        if (errno != EBUSY) return -1;
        sleep_ns(2000000ull);
    }
    struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); sp.ep_index = 1; ioctl(fd, USB_FS_STOP, &sp);
    return -3;
}
/* Logitech classic command: [report id +] 7 bytes */
static int wheel_out(int fd, struct usb_fs_endpoint *eps, int report_id, const uint8_t cmd[7]) {
    uint8_t b[8];
    uint32_t n = 0;
    if (report_id) b[n++] = (uint8_t)report_id;
    memcpy(b + n, cmd, 7); n += 7;
    return wheel_out_raw(fd, eps, b, n);
}

/* Range + spring for this wheel's brand. Returns 0 when all were accepted. */
static int wheel_send_ffb(int fd, struct usb_fs_endpoint *eps, const KbmWheelId *id, int range, int spring) {
    int rc = 0;
    if (id->ffb == KBM_FFB_LOGI) {
        const int rid = id->mode == KBM_WHEEL_PS ? 0x30 : 0;   /* PS mode: classic commands behind report 0x30 */
        uint8_t c[7], sc[2][7];
        if (range > 0) { kbm_wheel_cmd_range(c, range); rc |= wheel_out(fd, eps, rid, c); }
        if (spring >= 0) {
            int n = kbm_wheel_cmd_spring(sc, spring);
            for (int k = 0; k < n; ++k) rc |= wheel_out(fd, eps, rid, sc[k]);
        }
    } else if (id->ffb == KBM_FFB_TM) {
        uint8_t c[KBM_TM_CMD_LEN], sc[2][KBM_TM_CMD_LEN];
        if (range > 0) { kbm_wheel_tm_range(c, range); rc |= wheel_out_raw(fd, eps, c, sizeof(c)); }
        if (spring >= 0) {
            kbm_wheel_tm_spring(sc, spring);
            rc |= wheel_out_raw(fd, eps, sc[0], sizeof(sc[0]));
            rc |= wheel_out_raw(fd, eps, sc[1], sizeof(sc[1]));
        }
    }
    return rc;
}

#ifndef USB_SHORT_XFER_OK
#define USB_SHORT_XFER_OK 0x0004   /* FreeBSD usbdi.h: a shorter reply is fine */
#endif
/* HID report descriptor of an interface, in hex, into the log (what a new wheel's reports mean). */
static void log_report_desc(int fd, int iface, const char *name) {
    uint8_t d[1024];
    struct usb_ctl_request req;
    memset(&req, 0, sizeof(req));
    req.ucr_data = d;
    req.ucr_flags = USB_SHORT_XFER_OK;
    req.ucr_request.bmRequestType = UT_READ_INTERFACE;
    req.ucr_request.bRequest = UR_GET_DESCRIPTOR;
    USETW(req.ucr_request.wValue, 0x2200);
    USETW(req.ucr_request.wIndex, (uint16_t)iface);
    USETW(req.ucr_request.wLength, sizeof(d));
    if (ioctl(fd, USB_DO_REQUEST, &req) != 0) { KLOG("%s: report descriptor not readable (errno=%d)\n", name, errno); return; }
    int n = req.ucr_actlen > 0 && req.ucr_actlen <= (int)sizeof(d) ? req.ucr_actlen : 0;
    KLOG("%s: report descriptor %d bytes\n", name, n);
    for (int off = 0; off < n; off += 48) {
        char hx[48 * 2 + 1];
        int m = n - off < 48 ? n - off : 48;
        for (int k = 0; k < m; ++k) snprintf(hx + k * 2, 3, "%02x", d[off + k]);
        KLOG("  rdesc+%03d %s\n", off, hx);
    }
}

static void log_hex(const char *what, unsigned idx, const uint8_t *b, uint32_t len) {
    char hx[64 * 2 + 1];
    for (uint32_t k = 0; k < len && k < 64; ++k) snprintf(hx + k * 2, 3, "%02x", b[k]);
    KLOG("%s #%u len=%u %s\n", what, idx, (unsigned)len, hx);
}

static void *wheel_thread(void *arg) {
    KbmWorker *w = (KbmWorker *)arg;
    const KbmPadLayout L = w->pad;
    const KbmWheelId id = w->wid;
    const char *name = kbm_wheel_name(&id);
    struct usb_fs_endpoint eps[2];
    struct usb_fs_init init;
    struct usb_fs_open op;
    uint8_t buf[64];
    void *bufs[1] = { buf };
    uint32_t lens[1] = { 64 };
    int fd = -1, inited = 0, in_open = 0, out_open = 0, streaming = 0, inverted = -1, give_back = 0;
    int sent_range = -1, sent_spring = -1, ffb_dead = 0, last_gear = -1, tm_opened = 0, last_axes = -1;
    uint32_t logged = 0, reports = 0, dropped = 0;
    uint64_t t_stream = 0;
    KLOG("wheel worker %d %s %04x:%04x %s\n", w->idx, w->path, w->vid, w->pid, name);
    fd = open(w->path, O_RDWR);
    if (fd < 0) { KLOG("wheel open %s errno=%d\n", w->path, errno); goto done; }
    { int i = L.iface; int rc = ioctl(fd, USB_IFACE_DRIVER_DETACH, &i); KLOG("wheel detach iface=%d rc=%d\n", L.iface, rc); }
    sleep_ns(120000000ull);
    if (id.mode != KBM_WHEEL_XINPUT) log_report_desc(fd, L.iface, name);
    memset(eps, 0, sizeof(eps)); memset(&init, 0, sizeof(init));
    init.pEndpoints = eps; init.ep_index_max = 2;
    if (ioctl(fd, USB_FS_INIT, &init) != 0) { KLOG("wheel FS_INIT errno=%d\n", errno); goto done; }
    inited = 1;
    memset(&op, 0, sizeof(op)); op.ep_index = 0; op.ep_no = (uint8_t)L.ep_in; op.max_bufsize = 64; op.max_frames = 1;
    if (ioctl(fd, USB_FS_OPEN, &op) != 0) { KLOG("wheel IN 0x%02x errno=%d\n", L.ep_in & 0xff, errno); goto done; }
    in_open = 1;
    if (L.ep_out >= 0) {
        memset(&op, 0, sizeof(op)); op.ep_index = 1; op.ep_no = (uint8_t)L.ep_out; op.max_bufsize = 64; op.max_frames = 1;
        out_open = ioctl(fd, USB_FS_OPEN, &op) == 0;
    }
    KLOG("wheel endpoints: in 0x%02x (bInterval %d, %d B) out 0x%02x (%s)\n", L.ep_in & 0xff, L.in_interval, L.in_maxpkt,
         L.ep_out & 0xff, out_open ? "open" : "none");

    /* "Driving Force" compat mode or G923 PS mode: switch to native; the wheel re-plugs with its native id.
     * The switch is undone by the wheel itself on its next USB reset / power cycle (lg4ff "revert mode"). */
    if (id.mode == KBM_WHEEL_COMPAT || id.mode == KBM_WHEEL_G923_PS) {
        uint8_t cmds[2][7]; int crid = 0;
        int n = kbm_wheel_cmd_native_switch(&id, cmds, &crid);
        if (KBM_DIAG_ONLY || !out_open || !n) {
            KLOG("wheel: %s needs a switch to native mode (%s): not done\n", name, KBM_DIAG_ONLY ? "diagnostics ELF" : "no OUT endpoint");
            goto done;
        }
        int rc = 0;
        for (int k = 0; k < n; ++k) rc |= wheel_out(fd, eps, crid, cmds[k]);
        ++g_wheel_switch_tries;
        KLOG("wheel: switch to native mode sent (rc=%d, try %d); waiting for it to re-plug\n", rc, g_wheel_switch_tries);
        if (g_wheel_switch_tries >= 3) {
            g_wheel_switch_block_until = mono_ns() + 60000000000ull;
            g_wheel_switch_tries = 0;
            KLOG("wheel: it kept coming back in the same mode; leaving it alone for 60 s. Try the PS4 position of the switch\n");
        }
        sleep_ns(1500000000ull);
        goto done;
    }
    g_wheel_switch_tries = 0;

    eps[0].ppBuffer = bufs; eps[0].pLength = lens; eps[0].nFrames = 1;
    eps[0].timeout = 50; eps[0].flags = USB_FS_FLAG_SINGLE_SHORT_OK | USB_FS_FLAG_MULTI_SHORT_OK;

    /* A wheel we can't read yet: record what it sends for 30 s, then hand it back to the PS5. */
    if (id.mode == KBM_WHEEL_CAPTURE) {
        uint32_t key = (uint32_t)w->vid << 16 | w->pid;
        for (int i = 0; i < 8; ++i) if (!g_wheel_captured[i]) { g_wheel_captured[i] = key; break; }
        give_back = 1;
        NOTIFY2("LUNA KBM VI: volante nuevo (%s): grabando 30 s. Gira a tope a cada lado, pisa cada pedal y aprieta botones",
                "LUNA KBM VI: new wheel (%s): recording for 30 s. Turn fully each way, press each pedal and some buttons", name);
        KLOG("wheel CAPTURE %04x:%04x %s: recording 30 s, then handing it back\n", w->vid, w->pid, name);
        uint8_t last[64]; uint32_t last_len = 0; uint64_t last_t = 0, end = mono_ns() + 30000000000ull;
        unsigned n_logged = 0;
        while (mono_ns() < end && n_logged < 80 && g_running && !g_stop_requested) {
            lens[0] = 64; eps[0].aFrames = 0; eps[0].status = 0;
            struct usb_fs_start st; memset(&st, 0, sizeof(st)); st.ep_index = 0;
            if (ioctl(fd, USB_FS_START, &st) != 0) { sleep_ns(10000000ull); continue; }
            int ok = 0;
            for (int k = 0; k < 120; ++k) {
                struct usb_fs_complete co; memset(&co, 0, sizeof(co)); co.ep_index = 0;
                if (ioctl(fd, USB_FS_COMPLETE, &co) == 0) { ok = 1; break; }
                if (errno != EBUSY) break;
                sleep_ns(500000ull);
            }
            if (!ok) { struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); ioctl(fd, USB_FS_STOP, &sp); continue; }
            if (eps[0].status || !eps[0].aFrames || !lens[0]) continue;
            uint32_t len = lens[0] > 64 ? 64 : lens[0];
            uint64_t now = mono_ns();
            if ((len != last_len || memcmp(buf, last, len)) && (n_logged < 3 || now - last_t > 150000000ull)) {
                log_hex("wheel capture", ++n_logged, buf, len);
                memcpy(last, buf, len); last_len = len; last_t = now;
            }
        }
        KLOG("wheel CAPTURE done: %u reports logged. Send /data/ghostpad/gc_status.log\n", n_logged);
        NOTIFY2("LUNA KBM VI: listo (%s). Manda /data/ghostpad/gc_status.log", "LUNA KBM VI: done (%s). Send /data/ghostpad/gc_status.log", name);
        goto done;
    }

    while (g_running && !g_stop_requested && !g_retake_req) {
        /* settings / vehicle changed: range and spring (between IN transfers) */
        pthread_mutex_lock(&g_lock);
        KbmWheelCfg wc = { g_cfg.wheel_car, g_cfg.wheel_bike, g_cfg.wheel_air, g_cfg.wheel_adz, g_cfg.wheel_pedal_adz, g_cfg.wheel_reverse };
        int ffb = g_cfg.wheel_ffb, spring = g_cfg.wheel_spring;
        int layer = g_engine.layer, has_layers = g_engine.map.has_layers;
        int axes_on = !(has_layers && g_engine.layer == KBM_LAYER_FOOT);
        pthread_mutex_unlock(&g_lock);
        if (axes_on != last_axes) {   /* GTA on foot: steering and pedals rest, buttons still pass */
            KLOG("wheel: steering + pedals %s (%s)\n", axes_on ? "on" : "off, buttons only",
                 has_layers ? layer_name(layer) : "profile without vehicle modes");
            last_axes = axes_on;
        }
        int can_ffb = id.ffb != KBM_FFB_NONE && out_open && !ffb_dead && !KBM_DIAG_ONLY;
        if (can_ffb && id.ffb == KBM_FFB_TM && !tm_opened) {   /* T300: takes forces only once "opened" */
            uint8_t c[KBM_TM_CMD_LEN];
            kbm_wheel_tm_open(c, 1); int rc = wheel_out_raw(fd, eps, c, sizeof(c));
            kbm_wheel_tm_gain(c, 100); rc |= wheel_out_raw(fd, eps, c, sizeof(c));
            KLOG("wheel: Thrustmaster open + gain 100%% (rc=%d)\n", rc);
            tm_opened = 1;
        }
        int want_range = kbm_wheel_degrees(&wc, layer);
        if (want_range > id.max_deg) want_range = id.max_deg;
        if (!ffb) want_range = id.max_deg;
        int want_spring = ffb ? spring : 0;
        if (can_ffb && (want_range != sent_range || want_spring != sent_spring)) {
            int rc = wheel_send_ffb(fd, eps, &id, want_range != sent_range ? want_range : 0,
                                    want_spring != sent_spring ? want_spring : -1);
            KLOG("wheel: range %d deg, centering spring %d%%%s (rc=%d)\n", want_range, want_spring,
                 id.ffb == KBM_FFB_LOGI && id.mode == KBM_WHEEL_PS ? " [PS mode, report 0x30]" : id.ffb == KBM_FFB_TM ? " [Thrustmaster 0x60]" : "", rc);
            if (rc && sent_range < 0) { ffb_dead = 1; KLOG("wheel: commands not accepted, steering uses %d degrees, no spring\n", id.max_deg); }
            else { sent_range = want_range; sent_spring = want_spring; }
        }
        memset(buf, 0, sizeof(buf));
        lens[0] = 64; eps[0].aFrames = 0; eps[0].status = 0;
        eps[0].ppBuffer = bufs; eps[0].pLength = lens;
        struct usb_fs_start st; memset(&st, 0, sizeof(st)); st.ep_index = 0;
        if (ioctl(fd, USB_FS_START, &st) != 0) {
            if (errno == EBUSY) { struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); ioctl(fd, USB_FS_STOP, &sp); sleep_ns(5000000ull); continue; }
            KLOG("wheel START errno=%d: wheel gone after %llu s streaming (%u reports)\n", errno,
                 t_stream ? (unsigned long long)((mono_ns() - t_stream) / 1000000000ull) : 0ull, (unsigned)reports);
            break;
        }
        int ok = 0, gone = 0;
        for (int k = 0; k < 120; ++k) {
            struct usb_fs_complete co; memset(&co, 0, sizeof(co)); co.ep_index = 0;
            if (ioctl(fd, USB_FS_COMPLETE, &co) == 0) { if (co.ep_index != 0) continue; ok = 1; break; }
            if (errno == ENXIO || errno == ENOTTY || errno == ENODEV) { gone = 1; break; }
            if (errno != EBUSY) break;
            sleep_ns(500000ull);
        }
        if (gone) {
            KLOG("wheel COMPLETE: wheel gone after %llu s streaming (%u reports)\n",
                 t_stream ? (unsigned long long)((mono_ns() - t_stream) / 1000000000ull) : 0ull, (unsigned)reports);
            break;
        }
        if (!ok) { struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); ioctl(fd, USB_FS_STOP, &sp); continue; }
        if (eps[0].status != 0 || eps[0].aFrames == 0 || lens[0] == 0) continue;
        uint32_t len = lens[0] > 64 ? 64 : lens[0];
        if (logged < 6) log_hex("wheel report", ++logged, buf, len);   /* checks the layout on a new wheel */
        if (inverted < 0) {
            inverted = kbm_wheel_guess_inverted(id.mode, buf, len);
            KLOG("wheel: pedals %s at rest\n", inverted ? "read max (inverted)" : "read 0");
        }
        KbmWheelRaw raw;
        if (!kbm_wheel_parse(id.mode, buf, len, inverted, &raw)) {   /* another report id or length */
            if (++dropped <= 3) log_hex("wheel report not read", dropped, buf, len);
            pthread_mutex_lock(&g_lock); ++g_wdiag.dropped; pthread_mutex_unlock(&g_lock);
            continue;
        }
        ++reports;
        KbmPadState ns;
        int hw = sent_range > 0 && !ffb_dead ? sent_range : id.max_deg;
        kbm_wheel_shape(&raw, &wc, layer, hw, axes_on, &ns);
        if (raw.gear != last_gear) {
            if (last_gear >= 0 || raw.gear) KLOG("wheel: gear %c\n", raw.gear == 7 ? 'R' : raw.gear ? (char)('0' + raw.gear) : 'N');
            last_gear = raw.gear;
        }
        uint64_t now = mono_ns();
        int first = 0;
        pthread_mutex_lock(&g_lock);
        if (!KBM_DIAG_ONLY) g_pad = ns;
        ++g_pad_reports;
        g_rt.wheel = 1;
        g_rt.wheel_ffb = can_ffb;
        g_rt.wheel_max = id.max_deg;
        g_rt.wheel_lock = kbm_wheel_degrees(&wc, layer) < hw ? kbm_wheel_degrees(&wc, layer) : hw;
        g_rt.wheel_hw = sent_range > 0 && !ffb_dead ? sent_range : 0;
        g_rt.wheel_angle = (int)(((int)raw.steer - 32768) * (long)hw / 65536);
        g_rt.wheel_gas = raw.gas * 100 / 65535; g_rt.wheel_brake = raw.brake * 100 / 65535; g_rt.wheel_clutch = raw.clutch * 100 / 65535;
        g_rt.wheel_gear = raw.gear;
        {   /* WHEEL line (the injector prints and resets it) */
            int ang = g_rt.wheel_angle;
            if (!g_wdiag.reports) g_wdiag.steer_min = g_wdiag.steer_max = ang;
            else { if (ang < g_wdiag.steer_min) g_wdiag.steer_min = ang; if (ang > g_wdiag.steer_max) g_wdiag.steer_max = ang; }
            ++g_wdiag.reports;
            if (g_rt.wheel_gas > g_wdiag.gas_max) g_wdiag.gas_max = g_rt.wheel_gas;
            if (g_rt.wheel_brake > g_wdiag.brake_max) g_wdiag.brake_max = g_rt.wheel_brake;
            if (g_rt.wheel_clutch > g_wdiag.clutch_max) g_wdiag.clutch_max = g_rt.wheel_clutch;
            g_wdiag.buttons |= raw.buttons;
        }
        if (!streaming) {
            streaming = first = 1;
            t_stream = now;
            snprintf(g_rt.pad, sizeof(g_rt.pad), "%s", name);
            refresh_status_locked();
        }
        int autoa = g_cfg.auto_activate && !g_standby;
        int ds_hint = first && !g_ds_hint_shown && !KBM_DIAG_ONLY;
        if (ds_hint) g_ds_hint_shown = 1;
        pthread_mutex_unlock(&g_lock);
        g_last_input_ns = now;
        if (first) {
            KLOG("%s streaming%s\n", name, ds_hint ? " (DualSense off hint shown)" : "");
            if (ds_hint)
                NOTIFY2("LUNA KBM VI: volante %s conectado. Apaga tu DualSense (boton PS > Accesorios) para que el juego use el volante",
                        "LUNA KBM VI: %s wheel connected. Turn your DualSense off (PS button > Accessories) so the game uses the wheel", name);
            else NOTIFY2("LUNA KBM VI: volante %s conectado", "LUNA KBM VI: %s wheel connected", name);
        }
        if (raw.buttons && !KBM_DIAG_ONLY && !g_activation_requested && autoa) {
            g_activation_requested = 1;
            KLOG("%s button pressed: auto-activating virtual DualSense\n", name);
        }
    }
    /* leaving (F12, retake, unplugged): full range and the default spring back */
    if (out_open && sent_range >= 0 && !ffb_dead && !KBM_DIAG_ONLY) {
        int rc = wheel_send_ffb(fd, eps, &id, id.max_deg, 40);
        if (id.ffb == KBM_FFB_TM) { uint8_t c[KBM_TM_CMD_LEN]; kbm_wheel_tm_open(c, 0); rc |= wheel_out_raw(fd, eps, c, sizeof(c)); }
        KLOG("wheel: range %d, spring back to default (rc=%d)\n", id.max_deg, rc);
    }
done:
    if (in_open) { struct usb_fs_stop sp; memset(&sp, 0, sizeof(sp)); sp.ep_index = 0; ioctl(fd, USB_FS_STOP, &sp);
                   struct usb_fs_close cl; memset(&cl, 0, sizeof(cl)); cl.ep_index = 0; ioctl(fd, USB_FS_CLOSE, &cl); }
    if (out_open) { struct usb_fs_close cl; memset(&cl, 0, sizeof(cl)); cl.ep_index = 1; ioctl(fd, USB_FS_CLOSE, &cl); }
    if (inited) { struct usb_fs_uninit un; memset(&un, 0, sizeof(un)); ioctl(fd, USB_FS_UNINIT, &un); }
    if (fd >= 0 && give_back) {   /* recorded wheel: the PS5 gets it back */
        int dummy = 0, rc = ioctl(fd, USB_DEVICEENUMERATE, &dummy);
        KLOG("wheel: handed back to the PS5 (USB_DEVICEENUMERATE rc=%d)\n", rc);
    }
    if (fd >= 0) close(fd);
    pthread_mutex_lock(&g_lock);
    memset(&g_pad, 0, sizeof(g_pad));
    if (streaming) { g_rt.pad[0] = 0; g_rt.wheel = 0; }
    refresh_status_locked();
    w->active = 0;
    w->path[0] = '\0';
    w->pad.type = KBM_PAD_NONE;
    pthread_mutex_unlock(&g_lock);
    if (streaming && !g_stop_requested && !g_retake_req)
        NOTIFY2("LUNA KBM VI: volante %s desconectado", "LUNA KBM VI: %s wheel disconnected", name);
    KLOG("wheel worker %d stopped (%u reports)\n", w->idx, (unsigned)reports);
    return NULL;
}

static void *scanner_thread(void *unused) {
    (void)unused;
    while (g_running && !g_stop_requested) {
        uint64_t now = mono_ns();
        if (g_diag_release_until && now >= g_diag_release_until) {
            pthread_mutex_lock(&g_lock);
            int busy = workers_busy_locked();
            pthread_mutex_unlock(&g_lock);
            if (!busy) {
                g_diag_release_until = 0;
                KLOG("F10 (diag): RETAKE — detaching PS5 drivers again\n");
                NOTIFY("%s", kbm_tr("LUNA KBM VI diag: retomando teclado/mouse", "LUNA KBM VI diag: taking keyboard/mouse back"));
            }
        }
        if (g_retake_req) {                      /* F8 / web UI: wait until every worker let go */
            pthread_mutex_lock(&g_lock);
            int busy = workers_busy_locked();
            pthread_mutex_unlock(&g_lock);
            if (busy) { sleep_ns(100000000ull); continue; }
            g_retake_req = 0;
            ++g_take_generation; if (!g_take_generation) ++g_take_generation;
            KLOG("reconnect: devices dropped, taking them again\n");
            sleep_ns(300000000ull);
        }
        /* Anti-stuck watchdog: held input + silent report stream releases
         * everything instead of leaving the character walking forever.
         * Holding a key while reports keep arriving only warns in /test. */
        {
            static uint64_t last_stuck_check_ns = 0;
            if (now - last_stuck_check_ns >= 1000000000ull) {
                last_stuck_check_ns = now;
                int release = 0;
                pthread_mutex_lock(&g_lock);
                g_test.now_ns = now;
                /* Silence alone is a legit hold on change-only HID.
                 * Only release when the stream is unhealthy (no receiver
                 * captured); on a healthy stream the device worker
                 * resyncs via GET_REPORT (v44) and this watchdog only
                 * warns as a backstop. */
                int stream_healthy = g_rt.receiver;
                KbmLunaStuckAction kb = kbm_luna_stuck_decision2(
                    g_test.keys_down_since_ns != 0, g_test.keys_down_since_ns,
                    g_test.kb_last_ns, now, stream_healthy);
                KbmLunaStuckAction ms = kbm_luna_stuck_decision2(
                    g_test.mouse_buttons_since_ns != 0, g_test.mouse_buttons_since_ns,
                    g_test.mouse_last_ns, now, stream_healthy);
                static int stuck_warned = 0;
                int warn_silent = (kb == KBM_LUNA_STUCK_WARN &&
                                   g_test.kb_last_ns && now - g_test.kb_last_ns > 10000000000ull) ||
                                  (ms == KBM_LUNA_STUCK_WARN &&
                                   g_test.mouse_last_ns && now - g_test.mouse_last_ns > 10000000000ull);
                if (warn_silent && !stuck_warned) {
                    stuck_warned = 1;
                    release = 2; /* notify-only path below */
                }
                if (!g_test.keys_down_since_ns && !g_test.mouse_buttons_since_ns)
                    stuck_warned = 0;
                if (kb == KBM_LUNA_STUCK_RELEASE || ms == KBM_LUNA_STUCK_RELEASE) {
                    kbm_release_all(&g_engine);
                    memset(g_test.keys_down, 0, sizeof(g_test.keys_down));
                    g_test.keys_down_since_ns = 0;
                    g_test.mouse_buttons = 0;
                    g_test.mouse_buttons_since_ns = 0;
                    g_test.stuck_releases++;
                    release = 1;
                }
                pthread_mutex_unlock(&g_lock);
                if (release == 1) {
                    KLOG("anti-stuck watchdog: released all keys/buttons (held input + silent reports)\n");
                    NOTIFY("%s", "LUNA KBM VI: soltei teclas/botões presos. Confira os cabos USB.");
                } else if (release == 2) {
                    KLOG("anti-stuck watchdog: held input + silent stream, receiver still captured; warning user\n");
                    NOTIFY("%s", "LUNA KBM VI: tecla/botão segurado sem sinal do USB. Se travou, confira o cabo ou aperte F8.");
                }
            }
        }
        /* Separate USB keyboard + simple USB mouse: if the keyboard is busy
         * but the captured mouse endpoint is silent, recover automatically
         * (bounded) instead of leaving the player at a dead notification. */
        if (!g_mouse_hint_done && !g_mouse_activity && g_take_ns && now - g_take_ns > 8000000000ull && g_kb_since_take >= 10 && g_mouse_since_take == 0) {
            pthread_mutex_lock(&g_lock);
            int mouse_held = 0;
            int mouse_proven = g_test.mouse_ok;
            uint32_t mouse_rejected = g_test.mouse_rejected;
            for (int i = 0; i < MAX_WORKERS; ++i) mouse_held |= g_workers[i].active && g_workers[i].layout.mouse_ep >= 0;
            pthread_mutex_unlock(&g_lock);
            if (mouse_proven) g_mouse_hint_done = 1; /* silence after proof is normal HID behaviour */
            else if (mouse_held) {
                g_mouse_hint_done = 1;
                KLOG("mouse silent since take %d (%u keyboard reports, 0 accepted mouse reports, %u rejected)\n",
                     g_take_count, (unsigned)g_kb_since_take, mouse_rejected);
                NOTIFY("%s", "LUNA KBM VI: teclado OK, mouse USB sem sinal. Recuperando USB; se continuar, aperte F8.");
                request_recovery("silent mouse watchdog", 0);
            }
        }
        /* which roles are already covered, which devices are already in use */
        pthread_mutex_lock(&g_lock);
        int can = g_want_capture && !g_diag_release_until;
        if (g_released_ns && now - g_released_ns < KBM_RETAKE_SETTLE_NS) can = 0;   /* let the PS5 finish re-attaching first */
        int have_kb = 0, have_mouse = 0, have_pad = 0, free_slot = -1;
        char used[MAX_WORKERS][32];
        for (int i = 0; i < MAX_WORKERS; ++i) {
            used[i][0] = 0;
            if (g_workers[i].active) {
                have_kb |= g_workers[i].layout.keyboard_ep >= 0;
                have_mouse |= g_workers[i].layout.mouse_ep >= 0;
                have_pad |= g_workers[i].pad.type != KBM_PAD_NONE;
                snprintf(used[i], sizeof(used[i]), "%s", g_workers[i].path);
            } else if (free_slot < 0) free_slot = i;
        }
        pthread_mutex_unlock(&g_lock);
        /* Take every keyboard/mouse device (up to 3): a gaming keyboard may also
         * offer a mouse interface and a gaming mouse a keyboard one, so "roles"
         * can't be decided from the descriptors. The engine lets whichever
         * device is being used drive the keyboard / the mouse. */
        int n_kbm = 0;
        pthread_mutex_lock(&g_lock);
        n_kbm = kbm_workers_busy_locked();
        pthread_mutex_unlock(&g_lock);
        can = can && n_kbm < KBM_MAX_KBM_WORKERS;
        (void)have_kb; (void)have_mouse;
        int want_pad = !have_pad && !g_diag_release_until; /* the Xbox controller doesn't care about native games */
        /* v48 extended scan range: primary box (bus 0-2 x dev 2-31,
         * the whole v47 range) every pass, plus one slice of the
         * extended box (bus 3 / dev 32-63, hub/KVM territory) per
         * pass, cost-measured with adaptive slicing (kbm_v48). */
        KbmV48State scan48;
        pthread_mutex_lock(&g_v48_lock);
        if (!g_v48_state_init) {
            kbm_v48_init(&g_v48_state);
            g_v48_state_init = 1;
        }
        scan48 = g_v48_state;
        pthread_mutex_unlock(&g_v48_lock);
        int scan48_active = free_slot >= 0 && (can || want_pad);
        uint64_t scan48_start_ns = mono_ns();
        if (scan48_active) kbm_v48_begin_pass(&scan48);
        unsigned scan48_cursor = 0;
        KbmV48Coord coord48;
        while (scan48_active && free_slot >= 0 && (can || want_pad) &&
               kbm_v48_next(&scan48, &scan48_cursor, &coord48)) {
                char path[32];
                HidBootLayout layout;
                KbmPadLayout pad;
                uint16_t vid = 0, pid = 0;
                snprintf(path, sizeof(path), "/dev/ugen%d.%d",
                         coord48.bus, coord48.dev);
                int scan48_skipped = 1; /* in use until a probe runs */
                int in_use = 0;
                for (int i = 0; i < MAX_WORKERS; ++i) in_use |= !strcmp(used[i], path);
                KbmWheelId wid;
                memset(&wid, 0, sizeof(wid));
                g_probe_wid = &wid;
                KbmHidInventory inventory;
                /* v46 scanner cache: a known non-HID/no-match path is
                 * skipped for a short TTL instead of a full probe on
                 * every pass. Present devices are identity-checked
                 * cheaply (VID/PID): a swap on the same path, or TTL
                 * expiry, re-probes at once. Absent paths skip even
                 * the open (shorter TTL, fresh plug seen within it). */
                int found = 0;
                if (!in_use) {
                    int skip = 0, neg = 0;
                    uint16_t cvid = 0;
                    pthread_mutex_lock(&g_v46_lock);
                    const KbmV46CacheEntry *ce =
                        kbm_v46_cache_lookup(&g_v46_cache, path);
                    if (ce && ce->negative && now < ce->expires_ns) {
                        neg = 1;
                        cvid = ce->vid;
                        if (!cvid)
                            skip = kbm_v46_cache_should_skip(
                                &g_v46_cache, path, 0, 0, now);
                    }
                    pthread_mutex_unlock(&g_v46_lock);
                    if (neg && cvid && !skip) {
                        uint16_t ivid = 0, ipid = 0;
                        if (probe_identity(path, &ivid, &ipid)) {
                            pthread_mutex_lock(&g_v46_lock);
                            skip = kbm_v46_cache_should_skip(
                                &g_v46_cache, path, ivid, ipid, now);
                            pthread_mutex_unlock(&g_v46_lock);
                        }
                    }
                    if (!skip) {
                        found = probe_device(path, &layout, &pad, &vid,
                                             &pid, &inventory);
                        pthread_mutex_lock(&g_v46_lock);
                        kbm_v46_cache_record(&g_v46_cache, path, vid, pid,
                                             found, now);
                        pthread_mutex_unlock(&g_v46_lock);
                    }
                    scan48_skipped = skip;
                }
                g_probe_wid = NULL;
                /* v48 cost/coverage accounting for this coordinate. */
                kbm_v48_note(&scan48, coord48.extended,
                             scan48_skipped, found != 0);
                if (coord48.extended && found)
                    KLOG("v48 extended scan: matched %04x:%04x at %s "
                         "(outside the v47 bus/dev range)\n",
                         vid, pid, path);
                if ((found & PROBE_PAD) && want_pad) {
                    KLOG("matched USB %04x:%04x at %s: %s (iface %d, in 0x%02x, out 0x%02x)\n", vid, pid, path,
                         pad.type == KBM_PAD_WHEEL ? kbm_wheel_name(&wid) : kbm_pad_name(pad.type), pad.iface, pad.ep_in & 0xff, pad.ep_out & 0xff);
                    pthread_mutex_lock(&g_lock);
                    KbmWorker *w = &g_workers[free_slot];
                    memset(w, 0, sizeof(*w));
                    w->idx = free_slot;
                    w->layout.keyboard_iface = w->layout.keyboard_ep = w->layout.mouse_iface = w->layout.mouse_ep = -1;
                    w->pad = pad;
                    w->wid = wid;
                    w->vid = vid; w->pid = pid;
                    snprintf(w->path, sizeof(w->path), "%s", path);
                    w->active = 1;
                    pthread_mutex_unlock(&g_lock);
                    pthread_t tid;
                    if (pthread_create(&tid, NULL, pad.type == KBM_PAD_WHEEL ? wheel_thread : pad_thread, w) == 0) pthread_detach(tid);
                    else { pthread_mutex_lock(&g_lock); w->active = 0; w->pad.type = KBM_PAD_NONE; pthread_mutex_unlock(&g_lock); }
                    free_slot = -1;   /* one new device per pass */
                    continue;
                }
                if (!can || !(found & PROBE_BOOT)) continue;
                if (layout.keyboard_ep < 0 && layout.mouse_ep < 0) continue;
                /* v46 replug debounce: same VID/PID + path < 2 s after
                 * release is held this pass, not recaptured in a loop. */
                pthread_mutex_lock(&g_v46_lock);
                int debounced = kbm_v46_cache_debounce(
                    &g_v46_cache, path, vid, pid, now);
                pthread_mutex_unlock(&g_v46_lock);
                if (debounced) {
                    KLOG("v46 replug debounce: %s %04x:%04x held (<2s after release)\n",
                         path, vid, pid);
                    continue;
                }
                KLOG("matched USB %04x:%04x at %s:%s%s\n", vid, pid, path,
                     layout.keyboard_ep >= 0 ? " keyboard" : "", layout.mouse_ep >= 0 ? " mouse" : "");
                pthread_mutex_lock(&g_lock);
                KbmWorker *w = &g_workers[free_slot];
                w->idx = free_slot;
                w->layout = layout;
                w->inventory = inventory;
                w->inventory_valid = 1;
                memset(&w->pad, 0, sizeof(w->pad));
                w->pad.type = KBM_PAD_NONE; w->pad.iface = w->pad.ep_in = w->pad.ep_out = -1;
                w->vid = vid; w->pid = pid;
                snprintf(w->path, sizeof(w->path), "%s", path);
                w->active = 1;
                pthread_mutex_unlock(&g_lock);
                pthread_t tid;
                if (pthread_create(&tid, NULL, device_thread, w) == 0) pthread_detach(tid);
                else { pthread_mutex_lock(&g_lock); w->active = 0; pthread_mutex_unlock(&g_lock); }
                can = 0; free_slot = -1;   /* one new device per pass; the next pass looks for what's still missing */
        }
        if (scan48_active) {
            uint32_t scan48_ms = (uint32_t)(
                (mono_ns() - scan48_start_ns) / 1000000ull);
            unsigned slices_before = scan48.slices;
            kbm_v48_end_pass(&scan48, scan48_ms);
            if (scan48.slices != slices_before)
                KLOG("v48 scan cost: pass %u ms, paths=%u probes=%u "
                     "skips=%u; slices %u -> %u (%s)\n",
                     scan48_ms, scan48.last_paths, scan48.last_probes,
                     scan48.last_skips, slices_before, scan48.slices,
                     kbm_v48_verdict_name(scan48.verdict));
            pthread_mutex_lock(&g_v48_lock);
            g_v48_state = scan48;
            g_v48_state_init = 1;
            pthread_mutex_unlock(&g_v48_lock);
        }
        sleep_ns(1000000000ull);
    }
    return NULL;
}

#if KBM_DIAG_ONLY
/* ---------------------------------------------------------------- media remote probe (diag only) */
/* Can a payload read the PS5 Media Remote? Read-only: opens pad ports for the
 * foreground / system users with every likely port type except the DualSense
 * ones (those are only looked up, never opened), logs what each one
 * is, then for 60 s logs any change in what they report while the player
 * presses the remote's buttons. Never creates a controller, never pairs or
 * unpairs anything; every handle it opened is closed at the end. */
extern int32_t scePadOpen(int32_t userId, int32_t type, int32_t index, const void *param);
extern int32_t scePadClose(int32_t handle);
extern int32_t scePadGetHandle(int32_t userId, int32_t type, int32_t index);
extern int32_t scePadReadState(int32_t handle, void *data);
extern int32_t scePadGetControllerInformation(int32_t handle, void *info);
extern int32_t sceUserServiceGetForegroundUser(int32_t *userId);

#define RP_MAX 16
static void rp_hex(char *out, const uint8_t *p, size_t n) {
    for (size_t i = 0; i < n; ++i) snprintf(out + i * 2, 3, "%02x", p[i]);
}
static void *remote_probe_thread(void *unused) {
    (void)unused;
    struct { int32_t h, user, type, ours; uint8_t last[64]; int seen; } hs[RP_MAX];
    int nh = 0;
    for (int i = 0; i < 80 && g_running && !g_stop_requested; ++i) sleep_ns(100000000ull);   /* let startup settle (8 s) */
    if (!g_running || g_stop_requested) return NULL;
    int32_t fg = -1;
    int frc = sceUserServiceGetForegroundUser(&fg);
    KLOG("REMOTE probe: foreground user rc=0x%x id=0x%x\n", (unsigned)frc, (unsigned)fg);
    const int32_t users[3] = { fg, 0xFF /* system */, 0xFE /* everyone */ };
    static const int32_t types[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 16, 32, 64 };
    for (int u = 0; u < 3; ++u) {
        if (users[u] < 0 || (u > 0 && users[u] == fg)) continue;
        for (size_t t = 0; t < sizeof(types) / sizeof(types[0]); ++t) {
            int32_t gh = scePadGetHandle(users[u], types[t], 0);
            /* never open the standard (DualSense) or virtual-DualSense ports: only look them up */
            int32_t oh = (types[t] == 0 || types[t] == 3) ? -1 : scePadOpen(users[u], types[t], 0, NULL);
            uint8_t info[64] __attribute__((aligned(16)));
            char hex[130] = "";
            int irc = 0;
            int32_t h = oh >= 0 ? oh : gh;
            if (h >= 0) {
                memset(info, 0, sizeof(info));
                irc = scePadGetControllerInformation(h, info);
                rp_hex(hex, info, 32);
            }
            if (gh >= 0 || oh >= 0 || types[t] == 0 || types[t] == 16)
                KLOG("REMOTE port user=0x%x type=%d get=0x%x open=0x%x info_rc=0x%x info=%s\n", (unsigned)users[u], (int)types[t],
                     (unsigned)gh, (unsigned)oh, (unsigned)irc, hex);
            if (h >= 0 && nh < RP_MAX) {
                hs[nh].h = h; hs[nh].user = users[u]; hs[nh].type = types[t]; hs[nh].ours = oh >= 0; hs[nh].seen = 0;
                memset(hs[nh].last, 0, sizeof(hs[nh].last));
                ++nh;
            }
        }
    }
    KLOG("REMOTE probe: %d port(s) to watch. Press every Media Remote button now (60 s)\n", nh);
    NOTIFY("%s", kbm_tr("LUNA KBM VI diag: apreta cada boton del control remoto (60 s). No toques el mando",
                        "LUNA KBM VI diag: press every Media Remote button (60 s). Don't touch the controller"));
    int lines = 0;
    uint64_t end = mono_ns() + 60000000000ull;
    while (nh && g_running && !g_stop_requested && mono_ns() < end && lines < 400) {
        for (int i = 0; i < nh; ++i) {
            ScePadData d;
            uint8_t raw[256] __attribute__((aligned(16)));
            memset(raw, 0, sizeof(raw));
            int rc = scePadReadState(hs[i].h, raw);
            memcpy(&d, raw, sizeof(d));
            /* compare what a button press can change: buttons, sticks, triggers, connected, ext, unknown */
            uint8_t cur[64];
            memset(cur, 0, sizeof(cur));
            memcpy(cur, &d.buttons, 4);
            cur[4] = d.leftStick.x; cur[5] = d.leftStick.y; cur[6] = d.rightStick.x; cur[7] = d.rightStick.y;
            cur[8] = d.analogButtons.l2; cur[9] = d.analogButtons.r2; cur[10] = d.connected;
            memcpy(cur + 11, d.ext, 16);
            memcpy(cur + 27, d.unknown, 15);
            memcpy(cur + 42, &rc, 4);
            if (hs[i].seen && !memcmp(cur, hs[i].last, sizeof(cur))) continue;
            hs[i].seen = 1;
            memcpy(hs[i].last, cur, sizeof(cur));
            char ext[40], unk[40];
            rp_hex(ext, d.ext, 16); rp_hex(unk, d.unknown, 15);
            KLOG("REMOTE read user=0x%x type=%d rc=0x%x conn=%u buttons=0x%08x L=%u,%u R=%u,%u L2=%u R2=%u ext=%s unk=%s\n",
                 (unsigned)hs[i].user, (int)hs[i].type, (unsigned)rc, d.connected, (unsigned)d.buttons,
                 d.leftStick.x, d.leftStick.y, d.rightStick.x, d.rightStick.y, d.analogButtons.l2, d.analogButtons.r2, ext, unk);
            ++lines;
        }
        sleep_ns(30000000ull);
    }
    for (int i = 0; i < nh; ++i) if (hs[i].ours) scePadClose(hs[i].h);
    KLOG("REMOTE probe done (%d change lines)\n", lines);
    NOTIFY("%s", kbm_tr("LUNA KBM VI diag: prueba del control remoto terminada", "LUNA KBM VI diag: Media Remote test finished"));
    return NULL;
}
#endif

/* ---------------------------------------------------------------- game watcher */
static void read_title(char *out, size_t n, int *app_id_out) {
    out[0] = 0;
    int app = sceSystemServiceGetAppIdOfRunningBigApp();
    *app_id_out = app;
    if (app <= 0) return;   /* no game (home screen / system app) */
    char tid[64];
    memset(tid, 0, sizeof(tid));
    int rc = sceSystemServiceGetAppTitleId(app, tid);
    tid[sizeof(tid) - 1] = 0;
    if (rc == 0 && kbm_valid_title_id(tid)) snprintf(out, n, "%s", tid);
}

static void update_ip(void) {
    struct ifaddrs *ifa = NULL, *i;
    if (getifaddrs(&ifa) != 0) return;
    for (i = ifa; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
        struct sockaddr_in *s = (struct sockaddr_in *)i->ifa_addr;
        uint32_t a = ntohl(s->sin_addr.s_addr);
        if ((a >> 24) == 127) continue;
        char txt[48];
        if (!inet_ntop(AF_INET, &s->sin_addr, txt, sizeof(txt))) continue;
        pthread_mutex_lock(&g_lock);
        snprintf(g_rt.ip, sizeof(g_rt.ip), "%s", txt);
        pthread_mutex_unlock(&g_lock);
        break;
    }
    freeifaddrs(ifa);
}

static void *watch_thread(void *unused) {
    (void)unused;
    char last[12] = "";
    int first = 1, last_app = -2, last_layer = -1, empty_reads = 0;
    uint64_t launcher_seen_ns = 0, open_browser_at = 0;
    unsigned tick = 0;
    while (g_running && !g_stop_requested) {
        char tid[12];
        int app = 0;
        read_title(tid, sizeof(tid), &app);
        /* A game can read as "no game" for a moment (e.g. while the system shows
         * an overlay). Keep the previous title for up to 3 s so the profile and
         * the on-foot / vehicle mode are not reset by a blip. */
        if (!tid[0] && last[0] && !first) {
            if (++empty_reads <= 3) {
                if (empty_reads == 1) KLOG("title read empty (app_id=0x%x): keeping %s for now\n", (unsigned)app, last);
                snprintf(tid, sizeof(tid), "%s", last);
            }
        } else empty_reads = 0;
#if KBM_DIAG_ONLY
        if ((tick % 2) == 0) focus_probe(app);
#endif
        uint64_t now = mono_ns();
        if (!strcmp(tid, KBM_LAUNCHER_TID)) {
            /* our launcher is in the foreground: let its notification show, then close it */
            if (!launcher_seen_ns) launcher_seen_ns = now;
            if (now - launcher_seen_ns >= 1500000000ull) {
                int rc = sceSystemServiceKillApp(app, -1, 0, 0);
                KLOG("closed home-screen launcher %s (app_id=0x%x) rc=0x%x\n", KBM_LAUNCHER_TID, (unsigned)app, (unsigned)rc);
                launcher_seen_ns = 0;
                open_browser_at = now + 800000000ull;  /* guided test, after the app is gone */
            }
            tid[0] = 0;   /* not a game: no profile/native decisions for it */
            app = 0;
        } else {
            launcher_seen_ns = 0;
        }
        if (g_settings_req == KBM_LUNA_SETTINGS_OPEN) {
            g_settings_req = 0;
            {
                int mm, manual_layer;
                pthread_mutex_lock(&g_lock);
                mm = g_cfg.menu_hotkey;
                manual_layer = g_engine.manual_layer_active ? g_engine.layer : -1;
                pthread_mutex_unlock(&g_lock);
                if (manual_layer >= 0)
                    NOTIFY("LUNA KBM VI: ajustes abertos. Camada manual (END) %s preservada; %s de novo fecha e volta ao jogo.",
                           layer_name_pt(manual_layer), kbm_luna_menu_hotkey_label_pt(mm));
                else
                    NOTIFY("LUNA KBM VI: ajustes abertos. %s de novo fecha e volta ao jogo.",
                           kbm_luna_menu_hotkey_label_pt(mm));
            }
            open_browser_at = now;
        } else if (g_settings_req == KBM_LUNA_SETTINGS_CLOSE) {
            g_settings_req = 0;
            open_browser_at = 0;
            char title[12]; int settings_app;
            pthread_mutex_lock(&g_lock);
            snprintf(title, sizeof(title), "%s", g_rt.title);
            settings_app = g_settings_app;
            set_pointer_locked(0, "settings closed");
            set_overlay_locked(0, "settings closed");
            kbm_reset_motion(&g_engine);
            g_rt.settings_open = 0;
            pthread_mutex_unlock(&g_lock);
            int rc = -1;
            if (title[0] && sceSystemServiceLaunchApp)
                rc = sceSystemServiceLaunchApp(title, NULL, NULL);
            KLOG("settings close: LaunchApp(%s) rc=0x%x settings_app=0x%x game_app=0x%x\n",
                 title[0] ? title : "none", (unsigned)rc, (unsigned)settings_app, (unsigned)app);
            if (rc != 0 && settings_app > 0 && settings_app != app) {
                int krc = sceSystemServiceKillApp(settings_app, -1, 0, 0);
                KLOG("settings close fallback: KillApp(browser 0x%x) rc=0x%x\n",
                     (unsigned)settings_app, (unsigned)krc);
            }
            NOTIFY("%s", "LUNA KBM VI: ajustes fechados. Controle devolvido ao jogo.");
        }
        if (open_browser_at && now >= open_browser_at) {
            open_browser_at = 0;
            char url[160];
            snprintf(url, sizeof(url), "%s?token=%s", KBM_TEST_URL, g_test_token);
            int rc = sceSystemServiceLaunchWebBrowser(url, NULL);
            KLOG("guided test in PS5 browser: sceSystemServiceLaunchWebBrowser(%s) rc=0x%x\n", KBM_TEST_URL, (unsigned)rc);
            if (rc == 0) {
                pthread_mutex_lock(&g_lock);
                g_settings_toggle.open = 1;
                g_rt.settings_open = 1;
                set_pointer_locked(1, "guided test opened");
                pthread_mutex_unlock(&g_lock);
            } else {
                pthread_mutex_lock(&g_lock);
                g_settings_toggle.open = 0;
                g_rt.settings_open = 0;
                pthread_mutex_unlock(&g_lock);
            }
        }
        pthread_mutex_lock(&g_lock);
        int calib = -1, calib_dz = 0;
        int mode_msg = -1;                          /* on foot / vehicle switch to announce */
        if (g_rt.has_layers && g_engine.layer != last_layer) {
            if (last_layer >= 0 && g_cfg.notify_mode) mode_msg = g_engine.layer;
            last_layer = g_engine.layer;
        } else if (!g_rt.has_layers) last_layer = -1;
        char calib_prof[64] = "";
        if (g_engine.calib_result != -1) {           /* dead-zone finder finished */
            calib = g_engine.calib_result;
            g_engine.calib_result = -1;
            KbmProfile *cp = kbm_config_profile(&g_cfg, g_rt.profile);
            if (calib >= 0 && cp) {
                cp->deadzone = calib;
                kbm_profile_clamp(cp);
                calib_dz = cp->deadzone;
                snprintf(calib_prof, sizeof(calib_prof), "%s", cp->name);
                config_changed(NULL);
            }
        }
        int changed = first || strcmp(tid, last) != 0;
        if (changed) {
            g_overlay = 0; g_overlay_since_ns = 0;      /* new game (or closed): leave the menu state */
            if (g_engine.layer != KBM_LAYER_FOOT) KLOG("MODE -> on foot (title changed to %s)\n", tid[0] ? tid : "none");
            kbm_exit_manual(&g_engine, "title_change_foot"); /* new game: start on foot, manual over */
            kbm_suppress_all(&g_engine);                /* v21: nothing held carries across titles */
            apply_profile_locked(tid);
            if (tid[0]) {
                set_pointer_locked(0, "game started");
                set_stick_locked(0, "game started");
                KLOG("title %s \"%s\": profile=%s (%s)%s\n", tid, g_rt.title_name[0] ? g_rt.title_name : "?",
                     g_rt.profile, g_rt.title_source, g_rt.native_suggested ? " [db: native KB+M on PS5]" : "");
            }
        }
        int native = tid[0] && g_cfg.native_switch && kbm_config_title_is_native(&g_cfg, tid);
        char prof[KBM_ID_LEN], game[64], pname[64];
        snprintf(prof, sizeof(prof), "%s", g_rt.profile);
        snprintf(game, sizeof(game), "%s", g_rt.title_name[0] ? g_rt.title_name : tid);
        {
            const KbmProfile *pp = kbm_config_profile_c(&g_cfg, g_rt.profile);
            snprintf(pname, sizeof(pname), "%s", pp ? pp->name : g_rt.profile);
        }
        int suggest = g_rt.native_suggested;
        /* capture timeout */
        if (g_rt.capture_active && now - g_capture_started_ns > KBM_CAPTURE_TIMEOUT_S * 1000000000ull) {
            g_rt.capture_active = 0;
            kbm_capture_cancel(&g_engine);
            snprintf(g_rt.cap_result, sizeof(g_rt.cap_result), "timeout");
        }
        g_rt.uptime_s = (uint32_t)((now - g_start_ns) / 1000000000ull);
        g_rt.layer = g_engine.layer;
        g_rt.idle_s = kbm_bridge_idle_seconds();
        if ((tick % 5) == 4) {
            g_rt.kb_reports_5s = g_win_kb; g_rt.mouse_reports_5s = g_win_mouse;
            g_win_kb = 0; g_win_mouse = 0;
        }
        int dirty = g_cfg_dirty;
        pthread_mutex_unlock(&g_lock);
        if (g_aim_toast_pending) {
            char toast[96];
            pthread_mutex_lock(&g_lock);
            snprintf(toast, sizeof(toast), "%s", g_aim_toast);
            g_aim_toast_pending = 0;
            pthread_mutex_unlock(&g_lock);
            if (toast[0]) NOTIFY("LUNA KBM VI: %s", toast);
        }
        if (g_evidence_toast_pending) {
            char toast[512];
            pthread_mutex_lock(&g_lock);
            snprintf(toast, sizeof(toast), "%s", g_evidence_toast);
            g_evidence_toast_pending = 0;
            pthread_mutex_unlock(&g_lock);
            if (toast[0]) NOTIFY("LUNA KBM VI: %s", toast);
        }
        if (g_manual_notify) {
            g_manual_notify = 0;
            NOTIFY("%s", "LUNA KBM VI: deteccao de veiculo indisponivel, camada a pe. END troca camada manual (carro/moto/passageiro/bicicleta/aviao/barco/natacao/paraquedas/mapa). F so entra/sai.");
        }
        int manual_toast_layer = -1;
        if (g_manual_layer_notify >= 0) {
            int ml = g_manual_layer_notify; g_manual_layer_notify = -1;
            manual_toast_layer = ml;
            NOTIFY("LUNA KBM VI: camada manual (END): %s", layer_name_pt(ml));
        }
        if (mode_msg >= 0 && mode_msg != manual_toast_layer) {
            /* Context toast via the existing text notify (no proven
             * iconUri path: fail-closed). Anti-spam: same context is
             * announced at most once per 4 s, so detection flicker near
             * a vehicle door cannot flood the notification queue. */
            static int toast_layer = -1;
            static uint64_t toast_ns = 0;
            if (mode_msg != toast_layer || now - toast_ns >= 4000000000ull) {
                toast_layer = mode_msg;
                toast_ns = now;
                NOTIFY("LUNA KBM VI: %s", layer_name_pt(mode_msg));
            }
        }
        if (calib >= 0) {
            KLOG("dead-zone finder: %d -> profile %s deadzone=%d\n", calib, calib_prof, calib_dz);
            NOTIFY2("LUNA KBM VI: zona muerta = %d (perfil %s). Ajustable en la pagina", "LUNA KBM VI: dead zone = %d (profile %s). Adjustable on the page", calib_dz, calib_prof);
        } else if (calib == -2 || calib == -3) {
            KLOG("dead-zone finder: %s\n", calib == -2 ? "cancelled" : "no click before the end of the ramp");
            NOTIFY("%s", calib == -2 ? kbm_tr("LUNA KBM VI: medicion cancelada", "LUNA KBM VI: measurement cancelled")
                                     : kbm_tr("LUNA KBM VI: no hubo clic; la zona muerta no cambio", "LUNA KBM VI: no click; dead zone unchanged"));
        }

        if (changed || app != last_app) {
            KLOG("GAME %s (app_id=0x%x) -> profile=%s%s\n", tid[0] ? tid : "none", (unsigned)app, prof,
                 native ? " NATIVE" : "");
            last_app = app;
        }
        if (changed && !first) {
            if (tid[0] && kbm_is_gta6_title(tid) && !kbm_is_gta6_hook_title(tid))
                NOTIFY("%s", "LUNA KBM VI: GTA VI modo manual (END troca camada, F entra/sai). Mira 1:1 so na edicao comprovada.");
            if (tid[0] && !native) NOTIFY("LUNA KBM VI: %s -> %s%s", game, pname,
                                          suggest ? kbm_tr(" (tiene teclado/mouse nativo: F11)", " (supports keyboard/mouse natively: F11)") : "");
        }
        if (KBM_DIAG_ONLY) {
            if (changed && native) KLOG("DIAG: %s is marked native; bridge build would release the receiver here\n", tid);
        } else if (native && g_want_capture) {
            g_want_capture = 0;
            KLOG("native title %s: releasing receiver to the PS5\n", tid);
            NOTIFY2("LUNA KBM VI: %s usa teclado/mouse nativo. Receptor liberado", "LUNA KBM VI: %s uses native keyboard/mouse. Receiver released", game);
        } else if (!native && !g_want_capture) {
            g_want_capture = 1;
            KLOG("left native title: retaking receiver\n");
            NOTIFY("%s", kbm_tr("LUNA KBM VI: retomando teclado/mouse", "LUNA KBM VI: taking keyboard/mouse back"));
        }
        pthread_mutex_lock(&g_lock);
        refresh_status_locked();
        pthread_mutex_unlock(&g_lock);
        if (!g_want_capture) g_last_input_ns = now;  /* native time is not idle time */
        if (g_pointer_notify >= 0) {
            int on = g_pointer_notify;
            g_pointer_notify = -1;
            if (on) NOTIFY("%s", kbm_tr("LUNA KBM VI: modo puntero (mouse = cursor). F9 o boton PS para volver",
                                        "LUNA KBM VI: pointer mode (mouse = cursor). F9 or PS button to go back"));
            else NOTIFY("%s", kbm_tr("LUNA KBM VI: mouse = camara", "LUNA KBM VI: mouse = camera"));
        }
        if (g_pause_notify >= 0) {
            int on = g_pause_notify;
            g_pause_notify = -1;
            if (on == 2)
                NOTIFY("%s", kbm_tr("LUNA KBM VI: volviste al DualSense, volante en pausa. Toca un boton del volante o el acelerador para volver",
                                    "LUNA KBM VI: back to your DualSense, wheel paused. Press a wheel button or the gas to switch back"));
            else if (on == 4)
                NOTIFY("%s", kbm_tr("Control Hub en pausa: usa tu DualSense (prendelo con su boton PS). Create + Options 1 s en el volante para volver",
                                    "Control Hub paused: use your DualSense (turn it on with its PS button). Hold Create + Options 1 s on the wheel to come back"));
            else if (on == 5)
                NOTIFY("%s", kbm_tr("LUNA KBM VI: de vuelta al volante (apaga el DualSense si el juego no responde)",
                                    "LUNA KBM VI: back to the wheel (turn the DualSense off if the game doesn't respond)"));
            else if (on == 3)
                NOTIFY("%s", kbm_tr("LUNA KBM VI: de vuelta al volante, apagando el DualSense",
                                    "LUNA KBM VI: back to the wheel, turning the DualSense off"));
            else if (on && f12_toggle_on())
                NOTIFY("%s", kbm_tr("LUNA KBM VI: teclado y mouse apagados, juega con tu DualSense. F12 = teclado y mouse otra vez",
                                    "LUNA KBM VI: keyboard & mouse off, play with your DualSense. F12 = keyboard & mouse again"));
            else if (on) NOTIFY("%s", kbm_tr("LUNA KBM VI: DualSense virtual apagado. Usa tu DualSense; F6 para volver (apaga antes el DualSense)",
                                        "LUNA KBM VI: virtual DualSense off. Use your DualSense; F6 to come back (turn the DualSense off first)"));
        }
        if (g_stick_notify >= 0) {
            int on = g_stick_notify;
            g_stick_notify = -1;
            if (on) NOTIFY("%s", kbm_tr("LUNA KBM VI: modo stick (mouse = stick derecho, WASD = stick izquierdo) para minijuegos. F7 para volver",
                                        "LUNA KBM VI: stick mode (mouse = right stick, WASD = left stick) for minigames. F7 to go back"));
            else NOTIFY("%s", kbm_tr("LUNA KBM VI: punteria 1:1 del mouse de nuevo", "LUNA KBM VI: 1:1 mouse aim again"));
        }
        {   /* GTA VI extras: say once per game session what happened */
            static int said_on, said_blocked, said_unsup;
            char st[16];
            pthread_mutex_lock(&g_lock);
            snprintf(st, sizeof(st), "%s", g_rt.gta6);
            pthread_mutex_unlock(&g_lock);
            if (!st[0] || !strcmp(st, "off")) said_on = said_blocked = said_unsup = 0;
            else if (!strcmp(st, "active") && !said_on) {
                said_on = 1;
                { int mm; pthread_mutex_lock(&g_lock); mm = g_cfg.menu_hotkey; pthread_mutex_unlock(&g_lock);
                  NOTIFY("LUNA KBM VI: Mira 1:1 ATIVA no GTA. %s ajustes; F7 modo stick.", kbm_luna_menu_hotkey_label_pt(mm)); }
            } else if (!strcmp(st, "blocked") && !said_blocked) {
                said_blocked = 1;
                { int mm; pthread_mutex_lock(&g_lock); mm = g_cfg.menu_hotkey; pthread_mutex_unlock(&g_lock);
                  NOTIFY("LUNA KBM VI: Mira 1:1 INATIVA — outro patch bloqueou o hook (analógico). %s ajustes.", kbm_luna_menu_hotkey_label_pt(mm)); }
            } else if (!strcmp(st, "unsupported") && !said_unsup) {
                said_unsup = 1;
                { int mm; pthread_mutex_lock(&g_lock); mm = g_cfg.menu_hotkey; pthread_mutex_unlock(&g_lock);
                  NOTIFY("LUNA KBM VI: Mira 1:1 INATIVA — versão do GTA sem suporte (analógico). %s ajustes.", kbm_luna_menu_hotkey_label_pt(mm)); }
            }
        }
        gta6_save_learned_if_dirty(KBM_GTA6_LEARNED);
        if (dirty) save_config();
        if ((tick % 30) == 0) update_ip();
        if ((tick % 5) == 0) refresh_autostart();
        pthread_mutex_lock(&g_lock);
        ds_check_locked();
        pthread_mutex_unlock(&g_lock);
        v53_maybe_collect(tid, now);
        v60_maybe_probe(now); /* v60 profile-key stack/model probe */
        gta6_v54_maybe_collect(tid); /* v54 AOB rung-2 + v55 context rung-3 + v56 cave/state rung-4 collector */
        maybe_auto_launch();
        snprintf(last, sizeof(last), "%s", tid);
        first = 0;
        ++tick;
        for (int i = 0; i < 10 && !g_settings_req && g_running && !g_stop_requested; ++i) {
            sleep_ns(100000000ull);   /* 1 s, but react to F10/F11 within ~0.1 s */
            if ((i & 1) || !tid[0] || app <= 0 || KBM_DIAG_ONLY) continue;
            int fa = 0, focus_known = 0;
            {
                /* v21: retry forever (a single error must not latch the
                 * fallback for the session) and only trust a positive
                 * focused app id. rc==0 with fa==0/invalid is unknown,
                 * never "PS menu", so it cannot trap ps_menu overlay. */
                int rc = focused_app_id(&fa);
                if (rc != 0 || fa <= 0) {
                    if (g_focus_ok == 1)
                        KLOG("focus: invalid sample rc=0x%x fa=0x%x -> unknown, retrying\n", (unsigned)rc, (unsigned)fa);
                    g_focus_ok = 0;
                } else {
                    focus_known = 1;
                    if (g_focus_ok != 1) { g_focus_ok = 1; KLOG("focus: detection works (focused=0x%x game=0x%x)\n", (unsigned)fa, (unsigned)app); }
                }
            }
            pthread_mutex_lock(&g_lock);
            g_rt.focus_auto = focus_known;
            g_rt.focus_app = focus_known ? fa : 0;
            g_rt.game_app = app;
            if (focus_known && g_settings_toggle.open && fa != app && fa > 0)
                g_settings_app = fa; /* browser/settings app, for close fallback */
            KbmLunaOverlayInput ov;
            memset(&ov, 0, sizeof(ov));
            ov.overlay_on = g_overlay;
            ov.title_is_game = tid[0] != 0;
            ov.focus_known = focus_known;
            ov.focus_is_game = focus_known && fa == app;
            ov.focus_is_settings = focus_known && g_settings_toggle.open && fa != app;
            ov.ps_edge = g_ps_edge_pending;
            ov.confirm_edge = g_confirm_edge_pending;
            ov.gameplay_alive = g_gameplay_alive;
            ov.overlay_since_ns = g_overlay_since_ns;
            ov.now_ns = mono_ns();
            KbmLunaOverlayAction act = kbm_luna_overlay_decision(&ov);
            if (act == KBM_LUNA_OVERLAY_ON) set_overlay_locked(1, "PS5 menu has focus/PS key");
            else if (act == KBM_LUNA_OVERLAY_OFF) {
                set_overlay_locked(0, ov.focus_is_game ? "game has focus" :
                                   ov.ps_edge ? "PS key return" :
                                   ov.confirm_edge ? "confirm/card return" : "gameplay camera alive");
                if (g_engine.pointer_mode) set_pointer_locked(0, "game has focus again");
                if (ov.focus_is_game && g_settings_toggle.open) {
                    g_settings_toggle.open = 0;
                    g_rt.settings_open = 0;
                }
            }
            g_ps_edge_pending = 0;
            g_confirm_edge_pending = 0;
            pthread_mutex_unlock(&g_lock);
        }
    }
    if (g_cfg_dirty) save_config();
    return NULL;
}

/* ---------------------------------------------------------------- keyboard and mouse from a PC (issue #8) */
/* The browser page /play sends boot-style reports over a WebSocket (kbm_netin.c); they go
 * through on_report like a USB device, as engine owner KBM_NET_OWNER. */
#define KBM_NET_OWNER MAX_WORKERS
static KbmSinkCtx g_net_ctx;
static int on_report(void *user, int kind, const uint8_t *buf, uint32_t len, uint64_t t_ns, const KbmReportMeta *meta);

static int net_enabled(void *u) {
    (void)u;
    pthread_mutex_lock(&g_lock);
    int on = g_cfg.lan_input && !KBM_DIAG_ONLY;
    pthread_mutex_unlock(&g_lock);
    return on;
}
static void net_report(void *u, int kind, const uint8_t *r, size_t n) {
    (void)u;
    on_report(&g_net_ctx, kind == KBM_NET_KEYS ? KBM_KIND_KEYBOARD : KBM_KIND_MOUSE, r, (uint32_t)n, mono_ns(), NULL);
    pthread_mutex_lock(&g_lock);
    ++g_rt.lan_reports;
    pthread_mutex_unlock(&g_lock);
}
static void net_connected(void *u, int on, const char *peer) {
    (void)u;
    pthread_mutex_lock(&g_lock);
    if (on) {
        memset(&g_net_ctx, 0, sizeof(g_net_ctx));
        g_net_ctx.owner = KBM_NET_OWNER;
        g_net_ctx.mfmt.mode = KBM_MFMT_HID16;    /* 16-bit X/Y, large moves carried over */
        g_net_ctx.mfmt.known = 1;
        snprintf(g_rt.lan_peer, sizeof(g_rt.lan_peer), "%s", peer ? peer : "?");
    } else {
        kbm_disconnect(&g_engine, KBM_NET_OWNER);   /* release every key and button */
        g_rt.lan_peer[0] = 0;
    }
    pthread_mutex_unlock(&g_lock);
    KLOG("LAN: PC %s %s\n", peer ? peer : "?", on ? "connected" : "left");
    if (on) NOTIFY2("LUNA KBM VI: teclado y mouse de la PC %s", "LUNA KBM VI: keyboard and mouse from PC %s", peer ? peer : "?");
    else NOTIFY2("LUNA KBM VI: la PC %s se desconecto", "LUNA KBM VI: PC %s disconnected", peer ? peer : "?");
}

/* ---------------------------------------------------------------- real DualSense off (v0.22, opt-in) */
/* See kbm_dsoff.h. g_dsoff_req hands one device id to the Ghostcontrol main loop, which
 * calls shellui_pad_disconnect_device() (SceShellUI) and reports back. */
static uint64_t g_dsoff_req, g_dsoff_busy;
static int g_dev_lines_logged, g_ds_noid_logged;
/* v0.24 automatic switch: the DualSense was turned back on while the wheel/controller was
 * playing -> pause (like F6). A deliberate wheel/controller press brings Control Hub back. */
static int g_auto_paused, g_auto_rest_seen;
static uint64_t g_auto_paused_ns;
static KbmCombo g_combo;      /* v0.25: Create + Options held 1 s on the wheel / controller */
static uint64_t g_force_dsoff_until;   /* v0.26: the combo turns the DualSense off even without the setting */

/* Called every frame, active or paused. */
static void switch_combo_locked(void) {
    if (KBM_DIAG_ONLY || (!g_rt.wheel && !g_pad.connected)) { g_combo.since = 0; return; }
    if (!kbm_combo_step(&g_combo, g_pad.buttons, mono_ns())) return;
    if (!g_rt.paused) {
        set_paused_locked(1, "wheel/controller combo");
        g_auto_paused = g_cfg.ds_auto_off;      /* with the switch setting, a press brings it back */
        g_auto_rest_seen = 0; g_auto_paused_ns = mono_ns();
        g_pause_notify = 4;
    } else {
        g_auto_paused = 0;
        kbm_ds_forget_done(&g_ds);
        set_paused_locked(0, "wheel/controller combo");
        g_force_dsoff_until = mono_ns() + 10000000000ull;   /* asked for explicitly: turn the DualSense off */
        g_pause_notify = 3;
    }
}

static void ds_line_locked(const char *line, const char *src) {
    if (!strstr(line, "DEVICE_")) return;
    if (g_dev_lines_logged < 60) {             /* learn the real format from testers' logs */
        ++g_dev_lines_logged;
        KLOG("DEV %s: %.300s\n", src, line);
    }
    KbmDevEvent e;
    if (!kbm_dev_parse_klog(line, &e)) return;
    if (!strcmp(src, "klog") && kbm_dev_is_real_added(&e) && g_cfg.ds_auto_off && !KBM_DIAG_ONLY &&
        g_rt.vda && !g_rt.paused && (g_rt.wheel || g_pad.connected)) {
        set_paused_locked(1, "DualSense turned back on");
        g_auto_paused = 1; g_auto_rest_seen = 0; g_auto_paused_ns = mono_ns();
        g_pause_notify = 2;
    }
    if (kbm_dev_is_real_added(&e)) g_ds_ever_seen = 1;
    if (kbm_ds_track(&g_ds, &e)) {
        g_ds_tracked_event = 1;
        if (g_ds.n_on > 0) g_ds_ever_seen = 1;
        KLOG("DEV real controller %s: 0x%llx (battery=%d subType=%d)%s, %d connected\n",
             e.event == KBM_DEV_ADDED ? "on" : "off", (unsigned long long)e.id, e.battery, e.subtype,
             e.event == KBM_DEV_ADDED && kbm_ds_is_done(&g_ds, e.id) ? " - turned on again by the user: left alone" : "",
             g_ds.n_on);
        g_rt.ds_seen = g_ds.n_on;
    }
}

void kbm_bridge_klog_line(const char *line) {
    if (!line) return;
    pthread_mutex_lock(&g_lock);
    ds_line_locked(line, "klog");
    pthread_mutex_unlock(&g_lock);
}

/* Controllers connected before Control Hub started: look for their lines in the kernel
 * message buffer, if the PS5 offers it. Only logged; harmless when missing. */
static void ds_scan_msgbuf(void) {
    size_t len = 0;
    if (sysctlbyname("kern.msgbuf", NULL, &len, NULL, 0) != 0 || !len) {
        KLOG("DEV kern.msgbuf not available (errno %d): only controllers turned on from now are seen\n", errno);
        return;
    }
    if (len > (1u << 20)) len = 1u << 20;
    char *b = (char *)malloc(len + 1);
    if (!b) return;
    if (sysctlbyname("kern.msgbuf", b, &len, NULL, 0) != 0) { KLOG("DEV kern.msgbuf read errno %d\n", errno); free(b); return; }
    b[len] = 0;
    int lines = 0;
    pthread_mutex_lock(&g_lock);
    g_ds_msgbuf_ok = 1;
    for (char *p = b; p && *p;) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = 0;
        if (strstr(p, "DEVICE_")) { ++lines; ds_line_locked(p, "msgbuf"); }
        p = nl ? nl + 1 : NULL;
    }
    int n = g_ds.n_on;
    pthread_mutex_unlock(&g_lock);
    KLOG("DEV kern.msgbuf: %u bytes, %d device lines, %d real controller(s) connected\n", (unsigned)len, lines, n);
    free(b);
}

/* Once a second: a wheel or controller is in use, the virtual DualSense is up and the
 * setting is on -> ask for the next real controller to be turned off. */
static void ds_check_locked(void) {
    int forced = g_force_dsoff_until && mono_ns() < g_force_dsoff_until;
    if (g_force_dsoff_until && !forced) {
        g_force_dsoff_until = 0;
        KLOG("DEV combo: DualSense not turned off within 10 s\n");
    }
    if (KBM_DIAG_ONLY || (!g_cfg.ds_auto_off && !forced) || !g_rt.vda || g_rt.paused) return;
    if (!g_rt.wheel && !g_pad.connected) return;
    if (g_dsoff_req || g_dsoff_busy) return;
    uint64_t id = kbm_ds_pick(&g_ds);
    if (id) g_force_dsoff_until = 0;
    if (!id && forced) {
        g_force_dsoff_until = 0;
        KLOG("DEV combo: no real controller known to turn off\n");
        g_pause_notify = 5;            /* "turn the DualSense off if the game doesn't respond" */
        return;
    }
    if (!id) {
        if (!g_ds_noid_logged) {
            g_ds_noid_logged = 1;
            KLOG("DEV ds_auto_off: no real controller known (turned on before Control Hub started?)\n");
        }
        return;
    }
    g_dsoff_req = id;
    KLOG("DEV ds_auto_off: asking to turn off 0x%llx\n", (unsigned long long)id);
}

/* Paused by the switch above: a deliberate wheel / controller press switches back. */
static void ds_auto_resume_locked(void) {
    if (!g_auto_paused) return;
    if (!g_rt.paused) { g_auto_paused = 0; return; }       /* resumed some other way (F6, page) */
    if (!g_cfg.ds_auto_off || (!g_rt.wheel && !g_pad.connected)) return;
    if (mono_ns() - g_auto_paused_ns < 1500000000ull) return;   /* hands still on the wheel */
    if (g_pad.buttons & (KBM_BTN_CREATE | KBM_BTN_OPTIONS)) return;   /* maybe the switch combo: leave it to that */
    if (kbm_pad_at_rest(g_pad.buttons, g_pad.l2, g_pad.r2)) { g_auto_rest_seen = 1; return; }
    if (!g_auto_rest_seen || !kbm_pad_deliberate(g_pad.buttons, g_pad.l2, g_pad.r2)) return;
    g_auto_paused = 0;
    kbm_ds_forget_done(&g_ds);                  /* the DualSense may be turned off again */
    set_paused_locked(0, "wheel / controller pressed");
    g_pause_notify = 3;
}

uint64_t kbm_bridge_take_dsoff(void) {
    pthread_mutex_lock(&g_lock);
    uint64_t id = g_dsoff_req;
    g_dsoff_req = 0;
    g_dsoff_busy = id;
    pthread_mutex_unlock(&g_lock);
    return id;
}

void kbm_bridge_dsoff_result(uint64_t id, int rc) {
    pthread_mutex_lock(&g_lock);
    kbm_ds_mark_done(&g_ds, id);                /* never twice, whatever happened */
    g_dsoff_busy = 0;
    if (rc == 0) ++g_rt.ds_off;
    pthread_mutex_unlock(&g_lock);
    KLOG("DEV ds_auto_off: 0x%llx -> %d\n", (unsigned long long)id, rc);
    if (rc == 0)
        NOTIFY("%s", kbm_tr("LUNA KBM VI: apague tu DualSense para que el juego use el volante o mando. Boton PS lo vuelve a prender",
                            "LUNA KBM VI: turned your DualSense off so the game uses the wheel or controller. Its PS button turns it back on"));
    else
        NOTIFY("%s", kbm_tr("LUNA KBM VI: no pude apagar tu DualSense. Apagalo a mano (boton PS > Accesorios)",
                            "LUNA KBM VI: couldn't turn your DualSense off. Turn it off by hand (PS button > Accessories)"));
}

/* ---------------------------------------------------------------- public */
int kbm_bridge_start(kbm_inject_cb inject, kbm_notify_cb notify) {
    if (!inject) return -1;
    g_inject = inject;
    g_notify = notify;
    g_start_ns = mono_ns();
    g_last_input_ns = g_start_ns;
    kbm_init(&g_engine);
    memset(&g_rt, 0, sizeof(g_rt));
    kbm_test_init(&g_test);
    {
        unsigned char raw[32];
        arc4random_buf(raw, sizeof(raw));
        for (int i = 0; i < 32; ++i) snprintf(g_test_token + i * 2, 3, "%02x", raw[i]);
        g_test_token[64] = 0;
    }
    g_rt.version = KBM_VERSION;
    g_rt.diag = KBM_DIAG_ONLY;
    {
        char mmsg[256];
        if (kbm_migrate_settings(KBM_OLD_CFG_DIR, KBM_CFG_DIR, mmsg, sizeof(mmsg)) != 0 || mmsg[0]) KLOG("%s\n", mmsg);
        if (file_exists(KBM_OLD_AUTOSTART_ELF) && !file_exists(KBM_AUTOSTART_ELF))
            KLOG("etaHEN: %s is from PS5 KBM Bridge; replace it with ps5-control-hub.elf\n", KBM_OLD_AUTOSTART_ELF);
    }
    load_config();
    {   /* v73: restore the remembered anti-judder before the
         * first flush; default saved=0 keeps raw 1:1 identity. */
        pthread_mutex_lock(&g_v71_lock);
        kbm_v71_init(&g_v71_state);
        g_v71_state_init = 1;
        kbm_v71_set_enabled(&g_v71_state, g_cfg.anti_judder);
        kbm_v73_init(&g_v73_state, g_cfg.anti_judder);
        g_v73_state_init = 1;
        pthread_mutex_unlock(&g_v71_lock);
        KLOG("v73 anti-judder restored=%s (saved in config)\n",
             g_cfg.anti_judder ? "on" : "off");
    }
    {   /* v86: restore the remembered TV-readable mode before
         * the test screen is served; default saved=0 = v85 look. */
        pthread_mutex_lock(&g_v86_lock);
        kbm_v86_init(&g_v86_state, g_cfg.tv_readable);
        g_v86_state_init = 1;
        pthread_mutex_unlock(&g_v86_lock);
        KLOG("v86 tv-readable restored=%s (saved in config)\n",
             g_cfg.tv_readable ? "on" : "off");
    }
    {   /* v87: restore the remembered toggle aim before the
         * first frame; default saved=0 = hold-to-aim (v86).
         * apply_profile_locked below carries it into the map. */
        pthread_mutex_lock(&g_v87_lock);
        kbm_v87_init(&g_v87_state, g_cfg.aim_toggle);
        g_v87_state_init = 1;
        pthread_mutex_unlock(&g_v87_lock);
        KLOG("v87 aim-toggle restored=%s (saved in config)\n",
             g_cfg.aim_toggle ? "on" : "off");
    }
    {   /* v88: restore the remembered toggle sprint before the
         * first frame; default saved=0 = hold-Shift (v87).
         * apply_profile_locked below carries it into the map. */
        pthread_mutex_lock(&g_v88_lock);
        kbm_v88_init(&g_v88_state, g_cfg.sprint_toggle);
        g_v88_state_init = 1;
        pthread_mutex_unlock(&g_v88_lock);
        KLOG("v88 sprint-toggle restored=%s (saved in config)\n",
             g_cfg.sprint_toggle ? "on" : "off");
    }
    {   /* v89: restore the remembered toggle walk before the
         * first frame; default saved=0 = hold-W (v88).
         * apply_profile_locked below carries it into the map. */
        pthread_mutex_lock(&g_v89_lock);
        kbm_v89_init(&g_v89_state, g_cfg.walk_toggle);
        g_v89_state_init = 1;
        pthread_mutex_unlock(&g_v89_lock);
        KLOG("v89 walk-toggle restored=%s (saved in config)\n",
             g_cfg.walk_toggle ? "on" : "off");
    }
    {   /* v90: restore the remembered toggle crouch before the
         * first frame; default saved=0 = hold-Ctrl (v89).
         * apply_profile_locked below carries it into the map. */
        pthread_mutex_lock(&g_v90_lock);
        kbm_v90_init(&g_v90_state, g_cfg.crouch_toggle);
        g_v90_state_init = 1;
        pthread_mutex_unlock(&g_v90_lock);
        KLOG("v90 crouch-toggle restored=%s (saved in config)\n",
             g_cfg.crouch_toggle ? "on" : "off");
    }
    {   /* v91: restore the remembered toggle weapon wheel before the
         * first frame; default saved=0 = hold-Tab (v90).
         * apply_profile_locked below carries it into the map. */
        pthread_mutex_lock(&g_v91_lock);
        kbm_v91_init(&g_v91_state, g_cfg.weapon_wheel_toggle);
        g_v91_state_init = 1;
        pthread_mutex_unlock(&g_v91_lock);
        KLOG("v91 weapon-wheel-toggle restored=%s (saved in config)\n",
             g_cfg.weapon_wheel_toggle ? "on" : "off");
    }
    {   /* v92: restore the remembered toggle cruise before the
         * first frame; default saved=0 = hold-W (v91).
         * apply_profile_locked below carries it into the map. */
        pthread_mutex_lock(&g_v92_lock);
        kbm_v92_init(&g_v92_state, g_cfg.cruise_toggle);
        g_v92_state_init = 1;
        pthread_mutex_unlock(&g_v92_lock);
        KLOG("v92 cruise-toggle restored=%s (saved in config)\n",
             g_cfg.cruise_toggle ? "on" : "off");
    }
    {   /* v94: restore the remembered toggle brake before the
         * first frame; default saved=0 = hold-S (v93).
         * apply_profile_locked below carries it into the map. */
        pthread_mutex_lock(&g_v94_lock);
        kbm_v94_init(&g_v94_state, g_cfg.brake_toggle);
        g_v94_state_init = 1;
        pthread_mutex_unlock(&g_v94_lock);
        KLOG("v94 brake-toggle restored=%s (saved in config)\n",
             g_cfg.brake_toggle ? "on" : "off");
    }
    if (g_cfg.input_repair_applied)
        NOTIFY("LUNA KBM VI: mapa reparado na v16. Confira WASD na tela de teste (F10).");
    read_launch_hint();
    ds_scan_msgbuf();
    {
        int id = -1;
        int rc = sceSystemServiceParamGetInt(KBM_SYS_PARAM_LANG, &id);
        g_sys_lang = rc == 0 ? kbm_lang_from_system(id) : KBM_LANG_AUTO;
        g_rt.sys_lang = g_sys_lang;
        KLOG("system language: rc=0x%x id=%d -> %s (setting: %s)\n", (unsigned)rc, id,
             g_sys_lang == KBM_LANG_ES ? "es" : g_sys_lang == KBM_LANG_EN ? "en" : "unknown, using English",
             kbm_lang_code(g_cfg.lang));
    }
    apply_profile_locked("");
    refresh_status_locked();
    gta6_load_learned(KBM_GTA6_LEARNED);
    g_running = 1;

    g_api.cfg = &g_cfg; g_api.rt = &g_rt; g_api.user = NULL;
    g_api.lock = lock; g_api.unlock = unlock; g_api.config_changed = config_changed;
    g_api.capture_start = capture_start; g_api.capture_cancel = capture_cancel; g_api.stop = api_stop;
    g_api.set_autostart = api_set_autostart;
    g_api.set_pointer = api_set_pointer;
    g_api.set_stick = api_set_stick;
    g_api.set_paused = api_set_paused;
    g_api.set_layer = api_set_layer;
    g_api.profiles_dir = KBM_PROFILES_DIR;
    g_api.retake = api_retake;
    g_api.gearscan = api_gearscan;
    g_api.gearscan_file = KBM_GEARSCAN_FILE;
    g_api.activate = api_activate;
    g_api.diag_extra = api_diag_extra;
    g_api.mouse_calibrate = api_mouse_calibrate;
    g_api.test_state = api_test_state;
    g_api.test_command = api_test_command;
    g_api.exf_command = api_exf_command;
    g_api.exf_json = api_exf_json;
    g_api.exf_summary = api_exf_summary;
    g_api.v46_summary = api_v46_summary;
    g_api.v47_summary = api_v47_summary;
    g_api.v48_summary = api_v48_summary;
    g_api.v49_summary = api_v49_summary;
    g_api.v50_summary = api_v50_summary;
    g_api.v53_summary = api_v53_summary;
    g_api.v54_summary = api_v54_summary;
    g_api.v55_summary = api_v55_summary;
    g_api.v56_summary = api_v56_summary;
    g_api.v57_summary = api_v57_summary;
    g_api.v58_summary = api_v58_summary;
    g_api.v60_summary = api_v60_summary;
    g_api.v64_baseline_load = api_v64_baseline_load;
    g_api.v64_baseline_save = api_v64_baseline_save;
    g_api.v65_baseline_quarantine = api_v65_baseline_quarantine;
    g_api.v66_summary = api_v66_summary;
    g_api.v67_summary = api_v67_summary;
    g_api.v68_summary = api_v68_summary;
    g_api.v69_summary = api_v69_summary;
    g_api.v69_command = api_v69_command;
    g_api.v70_summary = api_v70_summary;
    g_api.v70_command = api_v70_command;
    g_api.v71_summary = api_v71_summary;
    g_api.v71_command = api_v71_command;
    g_api.v72_summary = api_v72_summary;
    g_api.v73_summary = api_v73_summary;
    g_api.v86_summary = api_v86_summary;
    g_api.v86_command = api_v86_command;
    g_api.v87_summary = api_v87_summary;
    g_api.v87_command = api_v87_command;
    g_api.v88_summary = api_v88_summary;
    g_api.v88_command = api_v88_command;
    g_api.v89_summary = api_v89_summary;
    g_api.v89_command = api_v89_command;
    g_api.v90_summary = api_v90_summary;
    g_api.v90_command = api_v90_command;
    g_api.v91_summary = api_v91_summary;
    g_api.v91_command = api_v91_command;
    g_api.v92_summary = api_v92_summary;
    g_api.v92_command = api_v92_command;
    g_api.v93_summary = api_v93_summary;
    g_api.v93_command = api_v93_command;
    g_api.v94_summary = api_v94_summary;
    g_api.v94_command = api_v94_command;
    g_api.v74_summary = api_v74_summary;
    g_api.v74_command = api_v74_command;
    g_api.v75_summary = api_v75_summary;
    g_api.v75_command = api_v75_command;
    g_api.v76_summary = api_v76_summary;
    g_api.v76_command = api_v76_command;
    g_api.v77_summary = api_v77_summary;
    g_api.v77_command = api_v77_command;
    g_api.v78_summary = api_v78_summary;
    g_api.v78_command = api_v78_command;
    g_api.v79_summary = api_v79_summary;
    g_api.v79_command = api_v79_command;
    g_api.v81_summary = api_v81_summary;
    g_api.test_token = g_test_token;
    /* Single instance: the settings port doubles as a lock. If it is taken,
     * another bridge (e.g. autostarted by etaHEN) already owns the receiver. */
    if (kbm_http_start(KBM_HTTP_PORT, &g_api) != 0) {
        int e = errno;
        KLOG("settings server :%d failed errno=%d: another bridge is probably running; exiting\n", KBM_HTTP_PORT, e);
        NOTIFY("%s", kbm_tr("LUNA KBM VI: ya esta corriendo (ajustes en http://IP-PS5:8099)",
                            "LUNA KBM VI: já está rodando; abra o app para o teste"));
        g_running = 0;
        return -5;
    }
    KLOG("settings/test server on port %d\n", KBM_HTTP_PORT);
    {
        KbmNetInCb cb = { NULL, net_enabled, net_report, net_connected };
        if (kbm_netin_start(KBM_NETIN_PORT, &cb) == 0) KLOG("LAN keyboard/mouse server on port %d (setting lan_input)\n", KBM_NETIN_PORT);
        else KLOG("LAN keyboard/mouse server :%d failed errno=%d\n", KBM_NETIN_PORT, errno);
    }

    pthread_t a, b, c;
    if (pthread_create(&a, NULL, inject_thread, NULL) != 0) { g_running = 0; return -2; }
    pthread_detach(a);
    if (pthread_create(&b, NULL, scanner_thread, NULL) != 0) { g_running = 0; return -3; }
    pthread_detach(b);
    if (pthread_create(&c, NULL, watch_thread, NULL) != 0) { g_running = 0; return -4; }
    pthread_detach(c);
#if KBM_DIAG_ONLY
    pthread_t d;
    if (pthread_create(&d, NULL, remote_probe_thread, NULL) == 0) pthread_detach(d);
#endif
    {
        uint32_t fw = kernel_get_fw_version();
        g_rt.firmware_major = (int)((fw >> 28) * 10 + ((fw >> 24) & 0xf));
        g_rt.firmware_minor = (int)(((fw >> 20) & 0xf) * 10 + ((fw >> 16) & 0xf));
        KLOG("firmware 0x%08x (%d.%02d)\n", (unsigned)fw,
             g_rt.firmware_major, g_rt.firmware_minor);
    }
    KLOG("v" KBM_VERSION "%s started: profile=%s hz=%d auto_activate=%d native_switch=%d idle_exit_min=%d autostart_elf=%d\n",
         KBM_DIAG_ONLY ? " DIAG" : "", g_rt.profile, g_rt.hz, g_cfg.auto_activate, g_cfg.native_switch,
         g_cfg.idle_exit_min, file_exists(KBM_AUTOSTART_ELF));
    return 0;
}

int kbm_bridge_activation_requested(void) { return KBM_DIAG_ONLY ? 0 : g_activation_requested; }
int kbm_bridge_f12_toggle(void) {
    pthread_mutex_lock(&g_lock);
    int t = f12_toggle_on();
    pthread_mutex_unlock(&g_lock);
    return t;
}
int kbm_bridge_standby(void) { return g_standby && !g_activation_requested; }
void kbm_bridge_activation_failed(void) {
    pthread_mutex_lock(&g_lock);
    g_activation_requested = 0;
    if (f12_toggle_on()) g_standby = 1;
    refresh_status_locked();
    pthread_mutex_unlock(&g_lock);
}
int kbm_bridge_stop_requested(void) { return g_stop_requested; }
uint32_t kbm_bridge_idle_limit_s(void) {
    pthread_mutex_lock(&g_lock);
    uint32_t m = (uint32_t)g_cfg.idle_exit_min;
    pthread_mutex_unlock(&g_lock);
    return m * 60u;
}
uint32_t kbm_bridge_idle_seconds(void) {
    uint64_t last = g_last_input_ns, now = mono_ns();
    if (!last || now <= last) return 0;
    return (uint32_t)((now - last) / 1000000000ull);
}
void kbm_bridge_enable_injection(void) { if (!KBM_DIAG_ONLY) g_injection_enabled = 1; }
void kbm_bridge_disable_injection(void) { g_injection_enabled = 0; }
int kbm_bridge_is_paused(void) {
    pthread_mutex_lock(&g_lock);
    int p = g_rt.paused;
    pthread_mutex_unlock(&g_lock);
    return p;
}
void kbm_bridge_set_paused(int on) {
    pthread_mutex_lock(&g_lock);
    set_paused_locked(on ? 1 : 0, "virtual DualSense");
    pthread_mutex_unlock(&g_lock);
}
void kbm_bridge_set_vda(int created) {
    pthread_mutex_lock(&g_lock);
    g_rt.vda = created;
    refresh_status_locked();
    pthread_mutex_unlock(&g_lock);
}
void kbm_bridge_shutdown(void) {
    g_injection_enabled = 0;
    g_raw_active = 0;
    gta6_shutdown();
    gta6_save_learned_if_dirty(KBM_GTA6_LEARNED);
    g_stop_requested = 1;
    /* wait for the worker to tear down (and hand the receiver back) */
    for (int i = 0; i < 30; ++i) {
        pthread_mutex_lock(&g_lock);
        int busy = workers_busy_locked();
        pthread_mutex_unlock(&g_lock);
        if (!busy) break;
        sleep_ns(100000000ull);
    }
    if (g_cfg_dirty) save_config();
    kbm_http_stop();
    kbm_netin_stop();
    g_running = 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later
 * GTA VI (PPSA38500 v01.002.001): 1:1 raw mouse aim and live vehicle detection.
 *
 * Raw aim, the camera hook, its code cave and the in-vehicle flag were reverse
 * engineered by soldsawn (https://github.com/soldsawn/ps5-gta6-rawaim, GPL-3.0).
 * This port adds: a check that the cave and state memory are free (other GTA VI
 * patches use the same .text padding), a stale-process guard before any write,
 * read-only vehicle detection that works without the hook, and per-vehicle-class
 * mode learning (car / bike / aircraft) from the vehicle's C++ vtable.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_v27.h"
#include "kbm_v28.h"
#include "kbm_v54.h"
#include "kbm_v55.h"
#include "kbm_v56.h"
#include "kbm_v57.h"
#include "kbm_v58.h"

#define GTA6_TITLE_ID "PPSA38500"   /* only title with proven raw-aim hook */
/* All known GTA VI editions get the gta6 profile/manual layers; the hook
 * (raw aim + vehicle detection) stays PPSA38500-only until proven. */
static inline int kbm_is_gta6_title(const char *tid) {
    return tid && (!__builtin_strcmp(tid, "PPSA38500") ||
                   !__builtin_strcmp(tid, "PPSA01547") ||
                   !__builtin_strcmp(tid, "PPSA29660"));
}
static inline int kbm_is_gta6_hook_title(const char *tid) {
    return tid && !__builtin_strcmp(tid, GTA6_TITLE_ID);
}

enum {
    GTA6_ST_OFF = 0,        /* not GTA VI / not running */
    GTA6_ST_WAITING,        /* GTA VI has focus, process not found yet */
    GTA6_ST_UNSUPPORTED,    /* camera code doesn't match v01.002.001: nothing read or written */
    GTA6_ST_BLOCKED,        /* another patch uses our cave / state memory: detection only */
    GTA6_ST_DETECT,         /* vehicle detection only (game hooks turned off) */
    GTA6_ST_ATTACHED,       /* hook installed, raw aim paused (menu, pointer, F7, weapon wheel) */
    GTA6_ST_ACTIVE,         /* 1:1 raw aim */
};

typedef struct {
    int state;              /* GTA6_ST_* */
    int in_vehicle;         /* -1 unknown, 0 on foot, 1 in a vehicle */
    int in_menu;            /* -1 unknown (no hook), 0 gameplay camera running, 1 paused / map / menu */
    uint32_t vehicle_class; /* vtable RVA of the current vehicle, 0 = none / unknown */
    int learned_layer;      /* KBM layer remembered for this vehicle class, -1 = none */
    /* v22 read-only cave telemetry (sampled in gta6_poll; no offset, gate
     * or cave behaviour changes). camtime_valid = 0 when not attached or
     * the g_camtime_ms read failed: consumers must not invent a value. */
    uint32_t frame_hits;
    int frame_hits_rate_hz_x10;
    uint32_t camtime_ms;
    int camtime_valid;
    uint32_t cave_last_time_ms;
    int hook_live;
    int hook_age_ms;        /* ms since frame_hits last advanced, -1 unknown */
    int camtime_age_ms;     /* ms since g_camtime_ms last advanced, -1 unknown/invalid */
    /* v24: [rbx+0x30]/[rbx+0x34] multiplier pair x1000 (zoom/FOV
     * hypothesis). v27: sampled every 16 ms and used as the ONE zoom
     * scale when plausible+fresh (kbm_v27 gates); otherwise declared
     * fallback. zoom_* below describe the last feed decision. */
    int zoom_x_milli, zoom_y_milli, zoom_valid;
    int zoom_age_ms;        /* sample age, -1 unknown */
    int zoom_usable;        /* pair passed every v27 gate */
    int zoom_scale_x_milli, zoom_scale_y_milli; /* effective scale */
    int zoom_user_pct;      /* preference applied exactly once */
    int zoom_context;       /* KbmV27Context */
    int zoom_source;        /* KbmV27Source */
    int zoom_reason;        /* KbmV27Reason (fallback reason) */
} Gta6Info;

/* Call often (inject thread). Attaches / detaches by itself; cheap when nothing changes. */
void gta6_poll(uint64_t now_ns, int is_gta6_title, int hooks_allowed);
/* want = every condition for raw aim is met except the hook itself. Returns 1 when raw aim is on. */
int  gta6_set_wanted(int want);
/* v26 hysteresis form: hold_silent=1 keeps the cave enabled through a
 * silent hook while the bridge still owns the mouse for raw (the
 * buffered accumulator flushes when frames return). mouse_recent
 * drives the vehicle look-around hold. */
int  gta6_set_wanted_ex(int want, int hold_silent, int mouse_recent);
void gta6_info(Gta6Info *out);
const char *gta6_state_name(int st);
/* Mouse report from the owning mouse; only does anything while raw aim is on.
 * The milli form is the v17 path: fractional vector components reach the
 * double camera accumulators directly, so a shallow diagonal is not
 * stair-stepped into cardinal counts by an int8 truncation. */
void gta6_feed(int dx, int dy, int sens, int yratio, int ads_pct, int invert_y, int l2_held);
void gta6_feed_milli(int dx_milli, int dy_milli, int sens, int yratio, int ads_pct, int invert_y, int l2_held);
/* v21: raw aim by cm/360 (x10) + user-informed DPI; ads_active is the
 * physical RMB aim context, not any L2. Falls back to legacy sens scale
 * only when cm360/dpi are invalid. */
void gta6_feed_cm360(int dx_milli, int dy_milli, int cm360_x10, int dpi,
                     int yratio, int ads_pct, int invert_y, int ads_active);
/* v27: separate persisted preferences per context (ADS/scope/vehicle,
 * %; 100 = neutral). The measured game zoom is the only zoom scale;
 * the preference is applied exactly once on top of it (kbm_v27). */
void gta6_feed_cm360_ex(int dx_milli, int dy_milli, int cm360_x10, int dpi,
                        int yratio, int ads_pct, int scope_pct,
                        int vehicle_pct, int invert_y, int ads_active);
/* v27: take the 5 s CAMERA-ZOOM log window. Returns 1 and fills buf
 * when there was feed activity, else 0. */
int gta6_zoom_log_take(char *buf, size_t n);
/* Remember the KBM layer the player picked for the current vehicle class. */
void gta6_learn_layer(uint32_t vehicle_class, int layer);
/* Load / save the learned vehicle classes (watch loop, not the inject thread). */
void gta6_load_learned(const char *path);
void gta6_save_learned_if_dirty(const char *path);
/* v0.27 gear finder (read only): while on, every 250 ms in a vehicle, append a
 * snapshot of the current CVehicle (GTA6_SCAN_LEN bytes) plus what we sent
 * (throttle, brake, steering, wheel gear) to `path`. action: 1 start (new file),
 * 0 stop, -1 status only. Writes a one-line status to msg. Returns 1 while on. */
#define GTA6_SCAN_LEN   0x4000
#define GTA6_SCAN_MAX   (64u * 1024 * 1024)
int  gta6_gearscan(int action, const char *path, char *msg, size_t n);
/* What the game got this frame (inject thread, cheap). */
void gta6_note_input(int r2, int l2, int lx, int wheel_gear);
/* Undo the hook (if the game is still alive) before the payload exits. */
void gta6_shutdown(void);

/* v25 E x F scanner backend (read-only). Captures one labelled scene
 * (N/E/F/V/M) in a worker thread: vmmap classification by page-table
 * walk + kernel_get_vmem_protection (XO/DEVICE excluded, never DMAP-
 * read), then the guarded reader over the same CR3/DMAP primitives
 * as the camera hook, identity revalidated per 64 KiB chunk. Only
 * page hashes/candidates are kept; nothing is written to the game.
 * action: "capture" (scene letter, boot_id), "cancel", "reset",
 * "status". Returns 0 ok / -1 + msg. JSON via gta6_exf_json. */
int gta6_exf_command(const char *action, const char *scene,
                     unsigned boot_id, char *msg, size_t n);
int gta6_exf_json(int full_export, char *buf, size_t n);
/* v28: real summary + persistence at /data/ps5-control-hub/
 * exf-session.bin (hashes only), resumed automatically. */
void gta6_exf_summary(KbmV28Summary *out);
/* v54: AOB signature collector (ladder rung 2), read-only worker.
 * maybe_collect is watcher-thread, bounded, one finished scan per
 * pid; summary is a cheap locked copy (not_collected on host). */
void gta6_v54_maybe_collect(const char *title_id);
void gta6_v54_summary(KbmV54Diag *out);
/* v55: site-context collector (ladder rung 3), read-only, driven
 * by the v54 worker: re-reads a +-32-byte window around the
 * unique hit/jump through the same guarded reader, re-validates
 * the site bytes and hashes the context. No expected context is
 * frozen in code yet, so the honest verdict is context_unknown
 * (collect) and rung 3 does not count. Summary is a cheap locked
 * copy (not_collected on host). */
void gta6_v55_summary(KbmV55Diag *out);
/* v56: cave/state cleanliness collector (ladder rung 4), read-only,
 * driven by the v54 worker: classifies the candidate cave/state
 * RVAs through the same guarded reader (XO/DEVICE never DMAP-read)
 * and counts rung 4 only with proven provenance (unique site at
 * the known HOOK_RVA, or our verified hook live in this process)
 * and cave/state each zero or provably ours. A candidate probe on
 * another combo collects classes/hashes and counts nothing.
 * Summary is a cheap locked copy (not_collected on host). */
void gta6_v56_summary(KbmV56Diag *out);
/* v57: writable-proof journal (ladder rung 5). Records the existing
 * camera-hook install sequence (state/cave/jump writes + read-backs,
 * now including a state read-back) with identity stability; adds no
 * new write to the game. Rung 5 counts only a fresh full install in
 * this process; found-ours is partial, candidate/blocked unknown,
 * proven-layout write failure known-no, cave overwrite after install
 * invalidates. Summary is a cheap locked copy (not_collected on
 * host). */
void gta6_v57_summary(KbmV57Diag *out);
/* v58: rollback rehearsal (ladder rung 6). Once per game process,
 * only on the proven combo with raw aim still off, staged across
 * poll ticks: drain (enabled=0 read back + frame_hits advancing),
 * restore the original hook bytes + read back, quiet (frame_hits
 * frozen while camtime advances), reinstall our jump + read back,
 * resume (frame_hits advancing again, enabled still 0). Ends where
 * it started; timeouts/aborts are unknown, proven restore/reinstall
 * failure is known-no. Summary is a cheap locked copy
 * (not_collected on host). */
void gta6_v58_summary(KbmV58Diag *out);

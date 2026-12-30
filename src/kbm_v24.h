/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v24 action-first core (clean-room recreation of the architecture
 * learned from public TrueKeys/larp-more-better analyses; no third-party
 * code, offsets, GFx library or game assets).
 *
 * Miguel's acceptance: real PC icons inside GTA (triangle->F first), not a
 * legend; raw mouse 1:1 with no deadzone/acceleration/assist; no missing
 * key; E/F separated; map index; PS-menu return; one input owner;
 * title/version/signature gate fail-closed; rollback to v23.
 *
 * This pure module is the decision layer a PS5 renderer/injector and the
 * existing virtual-pad fallback share. It never writes to the game.
 * Unknown evidence keeps the safe virtual-pad path and collect-only icons.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    KBM_V24_CTX_FOOT = 0, KBM_V24_CTX_AIM, KBM_V24_CTX_WHEEL,
    KBM_V24_CTX_CAR, KBM_V24_CTX_MOTO, KBM_V24_CTX_BICYCLE,
    KBM_V24_CTX_BOAT, KBM_V24_CTX_HELI, KBM_V24_CTX_PLANE,
    KBM_V24_CTX_PASSENGER, KBM_V24_CTX_MENU, KBM_V24_CTX_MAP,
    KBM_V24_CTX_PHONE, KBM_V24_CTX_MINIGAME, KBM_V24_CTX_PS_MENU,
    KBM_V24_CTX_SETTINGS, KBM_V24_CTX_SWIM, KBM_V24_CTX_PARACHUTE,
    KBM_V24_CTX_COUNT
} KbmV24Context;

typedef enum {
    KBM_V24_OWNER_NONE = 0, KBM_V24_OWNER_KBM, KBM_V24_OWNER_DUALSENSE,
    KBM_V24_OWNER_PS_MENU, KBM_V24_OWNER_SETTINGS
} KbmV24Owner;

/* One action = one logical PC input in one context. ps_prompt is what the
 * game would draw; pc_key is the keycap that must replace it in-game. */
typedef struct {
    KbmV24Context context;
    const char *action_id;
    const char *pc_key;
    const char *ps_prompt;
    const char *fallback_pad; /* safe virtual-pad output when not native */
    int native_candidate;     /* may become action-native with evidence */
} KbmV24Action;

const KbmV24Action *kbm_v24_actions(size_t *count);
const KbmV24Action *kbm_v24_find_action(KbmV24Context ctx, const char *action_id);
/* Prompt resolver: given the drawn PS prompt + context, which PC keycap
 * replaces it? Returns NULL when the prompt is ambiguous in that context
 * (e.g. triangle on foot without an action signal: E vs F must not guess). */
const KbmV24Action *kbm_v24_resolve_prompt(KbmV24Context ctx,
                                           const char *ps_prompt,
                                           const char *action_signal);
int kbm_v24_context_from_name(const char *name, KbmV24Context *out);
const char *kbm_v24_context_name(KbmV24Context ctx);
const char *kbm_v24_owner_name(KbmV24Owner owner);

/* One-owner arbitration (larp lesson): KBM, physical DualSense, PS menu
 * and LUNA settings never drive the game at the same time. A context
 * switch releases held inputs and discards accumulated mouse movement. */
typedef struct {
    KbmV24Owner owner;
    KbmV24Context context;
    uint64_t owner_since_ms;
    uint64_t last_kbm_ms, last_pad_ms;
    int release_all;       /* set on every owner/context transition */
    int discard_mouse;     /* stale movement must never replay */
} KbmV24Arbiter;

void kbm_v24_arbiter_init(KbmV24Arbiter *a);
/* Feed events; returns the single owner after arbitration. quiet_ms is the
 * DualSense silence needed before KBM retakes ownership (default 300). */
KbmV24Owner kbm_v24_arbitrate(KbmV24Arbiter *a, uint64_t now_ms,
                              int kbm_event, int pad_event,
                              int ps_menu_open, int settings_open,
                              KbmV24Context context, uint64_t quiet_ms);

/* Raw mouse accumulator (TrueKeys/larp lesson): dx/dy are one atomic pair,
 * drained once per game look/frame. No per-axis clamp, no deadzone, no
 * acceleration, no smoothing in the raw path. Overflow saturates the pair
 * proportionally so diagonal angle is preserved. */
typedef struct {
    int64_t dx_milli, dy_milli; /* accumulated counts x1000 */
    uint64_t reports, drains, discarded;
    int64_t last_drain_dx_milli, last_drain_dy_milli;
} KbmV24RawMouse;

void kbm_v24_raw_init(KbmV24RawMouse *m);
void kbm_v24_raw_add(KbmV24RawMouse *m, int dx, int dy);
void kbm_v24_raw_add_milli(KbmV24RawMouse *m, int64_t dx_milli, int64_t dy_milli);
/* Drain for one look/frame. scale_milli: 1000 = 1:1. ads_pct/yratio are
 * explicit user scales (100 = unchanged), never hidden acceleration. */
void kbm_v24_raw_drain(KbmV24RawMouse *m, int scale_milli, int ads_pct,
                       int yratio_pct, int64_t *out_dx_milli,
                       int64_t *out_dy_milli);
void kbm_v24_raw_discard(KbmV24RawMouse *m); /* focus/context switch */

/* Fail-closed inject gate. Every field must be proven on the console;
 * anything unknown keeps collect-only + virtual-pad fallback. */
typedef struct {
    const char *title_id;      /* PPSA38500 */
    const char *game_version;  /* 01.002.001 */
    uint32_t firmware;         /* 0x1423 */
    int signature_unique;      /* -1 unknown, 0 no, 1 yes */
    int prompt_signal_ok;      /* action signal distinguishes E vs F */
    int backup_verified;
    int user_approved;
    int kill_switch_ready;
    int rollback_v23_ready;    /* v23 PKG preserved as rollback */
} KbmV24Gate;

typedef struct {
    int inject_allowed;
    int collect_only;
    const char *reason;
    const char *missing_pt;
} KbmV24GateDecision;

KbmV24GateDecision kbm_v24_gate_decide(const KbmV24Gate *g);

/* Raw-drop history (Claude Etapa 1): last 64 aim-reason transitions with
 * hook/camtime age, context and zoom pair, so one log explains every fall
 * from raw to analog. No keystrokes are recorded. */
typedef struct {
    uint64_t at_ms;
    char reason[32];
    char context[16];
    int hook_age_ms, camtime_age_ms;
    int zoom_x_milli, zoom_y_milli, zoom_valid;
    int raw_active;
} KbmV24RawEvent;
typedef struct {
    KbmV24RawEvent events[64];
    unsigned head, count;
    char last_reason[32];
} KbmV24RawHistory;
void kbm_v24_raw_history_init(KbmV24RawHistory *h);
/* Returns 1 when a transition was recorded (reason changed). */
int kbm_v24_raw_history_feed(KbmV24RawHistory *h, uint64_t at_ms,
                             const char *reason, const char *context,
                             int hook_age_ms, int camtime_age_ms,
                             int zoom_x_milli, int zoom_y_milli,
                             int zoom_valid, int raw_active);
const KbmV24RawEvent *kbm_v24_raw_history_get(const KbmV24RawHistory *h,
                                              unsigned index_from_oldest);

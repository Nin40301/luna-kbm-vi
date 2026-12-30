/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v81 — plug-and-play band (v81-99) opener:
 * "pronto para jogar" in one glance.
 *
 * Gap closed: the guided flow already proves keyboard, mouse
 * and the virtual DualSense, then asks for the physical pad
 * off + Enter and auto-launches the GTA. But the answer to
 * the only question the player asks at startup — "can I play
 * now, and if not, what exactly is missing?" — was spread
 * over the stage text, the launch block code, the runtime
 * status and 80 diagnostic lines. Worse, opening the test
 * screen itself could freeze the bridge: the v69 summary
 * callback re-took g_lock, which the prompt-icons API already
 * holds while calling every summary (non-recursive mutex =
 * deadlock, whole bridge stuck). v81 fixes that re-entry and
 * adds the one-glance readiness verdict.
 *
 * v81 folds the seven startup gates (USB captured, keyboard
 * proven, mouse proven, virtual pad active, physical pad
 * off/confirmed, GTA running, raw aim active) into:
 *  - one verdict naming the FIRST blocker in play order
 *    (paused > USB > keyboard > mouse > virtual > other
 *    title > manual fallback > launching > physical off >
 *    waiting GTA > physical still on > raw fallback >
 *    ready_raw);
 *  - per-gate state ok / waiting / warn / blocked (a gate
 *    that was never proven is waiting, never ok);
 *  - exactly ONE next step in plain Portuguese.
 * Read-only: no gate is loosened, nothing is launched or
 * applied by this module, raw 1:1 aim is untouched. The
 * bridge provider runs under the API lock and must never
 * re-take it. Pure C, no allocation.
 */
#pragma once
#include <stdint.h>

#define KBM_V81_GATES 7

typedef enum {
    KBM_V81_GATE_USB = 0,      /* receiver captured */
    KBM_V81_GATE_KEYBOARD = 1, /* WASD+Enter+Esc proven */
    KBM_V81_GATE_MOUSE = 2,    /* move X/Y + LMB + RMB proven */
    KBM_V81_GATE_VIRTUAL = 3,  /* virtual DualSense active */
    KBM_V81_GATE_PHYSICAL = 4, /* physical pad off/confirmed */
    KBM_V81_GATE_GTA = 5,      /* selected GTA running */
    KBM_V81_GATE_RAW = 6       /* raw 1:1 aim active */
} KbmV81Gate;

typedef enum {
    KBM_V81_WAITING = 0,  /* not proven yet: never ok */
    KBM_V81_OK = 1,
    KBM_V81_WARN = 2,     /* playable, degraded */
    KBM_V81_BLOCKED = 3   /* needs a human fix first */
} KbmV81State;

typedef struct {
    int collected;            /* 1 = bridge provider present */
    int receiver;             /* USB keyboard/mouse captured */
    int keyboard_ok;          /* guided proof done */
    int mouse_ok;             /* guided proof done */
    int virtual_ok;           /* virtual DualSense active */
    int paused;               /* F6: virtual pad paused */
    int physical_known;       /* tracker count meaningful */
    int physical_on_count;    /* real pads connected now */
    int physical_off_confirmed;
    int raw_active;           /* raw 1:1 aim live */
    char status[24];          /* waiting|standby|active|paused|... */
    char launch_state[24];    /* not_requested|launching|... */
    char selected_title[12];
    char current_title[12];   /* "" = none running */
} KbmV81Input;

typedef struct {
    int collected;
    int gates_total;          /* always KBM_V81_GATES */
    int gates_ok;
    int ready_to_play;        /* GTA running + kb/mouse/virtual */
    int raw_ready;            /* ready_to_play + raw aim */
    int state[KBM_V81_GATES]; /* KbmV81State per gate */
    char verdict[32];
    char blocker_id[16];      /* first blocker gate or "" */
    char next_action_pt[224];
} KbmV81Diag;

/* Stable id / state names for API + UI. */
const char *kbm_v81_gate_id(int gate);
const char *kbm_v81_state_name(int state);

/* Fold the startup gates into the readiness verdict. */
void kbm_v81_evaluate(const KbmV81Input *in, KbmV81Diag *out);

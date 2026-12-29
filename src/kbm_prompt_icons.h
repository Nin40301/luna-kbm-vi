/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v23 real prompt icons: pure, host-tested decision layer.
 *
 * Miguel asked for real icons, not legends. This module is the fail-closed
 * brain that decides WHICH prompt may be replaced, in which order, and what
 * evidence is still missing. It never writes to the game: a renderer/injector
 * may only act when kbm_prompt_icons_decide() returns an allowed action for
 * the exact title/version/signature evidence collected on the console.
 * Unknown title/version/signature = collect only, never guess.
 */
#pragma once
#include <stdint.h>

#define KBM_PROMPT_ICONS_TITLE "PPSA38500"
#define KBM_PROMPT_ICONS_VERSION "01.002.001"
#define KBM_PROMPT_ICONS_FW_MIN 0x1400u
#define KBM_PROMPT_ICONS_FW_MAX 0x1442u

typedef enum {
    KBM_PROMPT_STAGE_COLLECT = 0, /* automatic collection, read-only */
    KBM_PROMPT_STAGE_TRIANGLE_F,
    KBM_PROMPT_STAGE_E,
    KBM_PROMPT_STAGE_SPACE,
    KBM_PROMPT_STAGE_R,
    KBM_PROMPT_STAGE_TAB,
    KBM_PROMPT_STAGE_DPAD,
    KBM_PROMPT_STAGE_DONE
} KbmPromptStage;

typedef enum {
    KBM_PROMPT_MODE_OFF = 0,
    KBM_PROMPT_MODE_COLLECT = 1,     /* Exp3 read-only census/snapshots */
    KBM_PROMPT_MODE_OVERLAY = 2,     /* Exp2 SceShellUI card over the game */
    KBM_PROMPT_MODE_NATIVE = 3       /* native glyph swap, evidence-gated */
} KbmPromptMode;

/* Evidence collected automatically on the console (never typed by hand when
 * the runtime can read it). -1 = unknown, 0 = no, 1 = yes. */
typedef struct {
    char title_id[12];        /* running title, "" unknown */
    char game_version[16];    /* "" unknown */
    uint32_t firmware;        /* 0x1423 style, 0 unknown */
    int shellui_overlay_ok;   /* Exp2 passed on this FW/stack */
    int toast_icon_ok;        /* Exp1 iconUri passed */
    int prompt_signal_ok;     /* Exp3: context signal readable (E vs F) */
    int signature_unique;     /* exactly one signature match for the stage */
    int backup_verified;      /* save backup verified outside console */
    int user_approved;        /* Miguel approved this stage/experiment */
    int kill_switch_ready;    /* toggle/reboot reversal defined+tested */
} KbmPromptEvidence;

typedef struct {
    int allowed;              /* renderer/injector may act for this stage */
    int collect_only;         /* only automatic collection may run */
    KbmPromptStage stage;
    const char *ps_prompt;    /* e.g. "triangle" */
    const char *pc_key;       /* e.g. "F" */
    const char *action_pt;    /* human action in PT-BR */
    const char *reason;       /* machine reason code */
    const char *missing;      /* next missing evidence, PT-BR */
} KbmPromptDecision;

/* One prompt at a time, in Miguel's order. stage is clamped. */
const char *kbm_prompt_stage_ps(KbmPromptStage stage);
const char *kbm_prompt_stage_pc(KbmPromptStage stage);
const char *kbm_prompt_stage_action_pt(KbmPromptStage stage);
const char *kbm_prompt_stage_name(KbmPromptStage stage);

KbmPromptDecision kbm_prompt_icons_decide(KbmPromptMode mode,
                                          KbmPromptStage stage,
                                          const KbmPromptEvidence *ev);

/* Overlay card model (Exp2): a real keycap drawn over the game at the prompt
 * anchor, not a legend page. Coordinates are permille of the screen so the
 * renderer stays resolution-independent. visible=0 hides instantly (kill). */
typedef struct {
    int visible;
    int x_permille, y_permille;   /* top-left anchor */
    int w_permille, h_permille;
    const char *pc_key;
    const char *action_pt;
    const char *icon_file;        /* original LUNA keycap PNG name */
} KbmPromptCard;

KbmPromptCard kbm_prompt_icons_card(KbmPromptMode mode, KbmPromptStage stage,
                                    const KbmPromptEvidence *ev,
                                    int context_matches_stage);

/* Automatic collection checklist: bitmask of what the runtime still has to
 * collect by itself before any native swap. */
#define KBM_PROMPT_NEED_TITLE     0x01u
#define KBM_PROMPT_NEED_VERSION   0x02u
#define KBM_PROMPT_NEED_FIRMWARE  0x04u
#define KBM_PROMPT_NEED_SIGNAL    0x08u
#define KBM_PROMPT_NEED_SIGNATURE 0x10u
#define KBM_PROMPT_NEED_BACKUP    0x20u
#define KBM_PROMPT_NEED_APPROVAL  0x40u
#define KBM_PROMPT_NEED_KILL      0x80u
uint32_t kbm_prompt_icons_missing_mask(const KbmPromptEvidence *ev);

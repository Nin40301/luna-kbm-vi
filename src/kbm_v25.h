/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v25: persistent real-icons toggle + extensible title/version/
 * firmware profiles + immediate kill switch/rollback decision layer.
 *
 * Miguel's requirements: toggle ON/OFF in the UI (F10/F11 screen) and API,
 * persisted, SAFE default OFF; known profile PPSA38500 01.002.001; other
 * versions/editions/firmwares run in compatibility mode (signature
 * detection + evidence collection only); experimental activation only with
 * a unique signature + verified backup + ready kill switch; unknown never
 * writes. No version is promised supported without console proof.
 *
 * This module is pure and host-tested. It never writes to the game: it
 * decides whether a renderer/injector MAY activate triangle->F (first
 * prompt) and guarantees that toggle OFF is an immediate rollback state
 * (write_allowed=0, card hidden) regardless of any other evidence.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* ---- extensible profile table -------------------------------------------
 * Add a row only with console evidence for that exact title+version.
 * fw_min/fw_max are BCD style (14.23 = 0x1423). support:
 *   KNOWN        = proven on console for this title+version+fw range
 *   COMPAT       = known title family, unproven version/fw: collect only,
 *                  experimental activation possible under the strict gate
 * A title/version with no row classifies as UNKNOWN: collect only, and
 * experimental activation is refused (unknown never writes). */
typedef enum {
    KBM_V25_SUPPORT_UNKNOWN = 0,
    KBM_V25_SUPPORT_COMPAT = 1,
    KBM_V25_SUPPORT_KNOWN = 2
} KbmV25Support;

typedef struct {
    const char *profile_id;   /* stable id, e.g. "gta6-ppsa38500-01002001" */
    const char *title_id;     /* exact Title ID, "" = any edition of family */
    const char *game_version; /* exact version, "" = any (compat rows) */
    uint32_t fw_min, fw_max;  /* BCD firmware range, 0 = unbounded */
    KbmV25Support support;
    const char *note_pt;
} KbmV25Profile;

const KbmV25Profile *kbm_v25_profiles(size_t *count);

/* Classification of what is actually running. */
typedef enum {
    KBM_V25_CLASS_UNKNOWN = 0, /* no profile row matches: never writes */
    KBM_V25_CLASS_COMPAT,      /* known family, unproven combo: collect,
                                  experimental only under strict gate */
    KBM_V25_CLASS_KNOWN,       /* exact proven title+version+fw */
    KBM_V25_CLASS_REFUSED      /* named family, combo refused (research5:
                                  only 38500/01.002.001 known and
                                  38500+01547/01.003.001 compat; rest refused) */
} KbmV25Class;

typedef struct {
    KbmV25Class cls;
    const KbmV25Profile *profile; /* matched row or NULL */
    const char *reason;           /* machine code */
} KbmV25Classification;

/* title_id/game_version "" = not collected yet (classifies UNKNOWN/COMPAT
 * by title only, never KNOWN). firmware 0 = not collected. */
KbmV25Classification kbm_v25_classify(const char *title_id,
                                      const char *game_version,
                                      uint32_t firmware);
const char *kbm_v25_class_name(KbmV25Class cls);

/* ---- toggle + activation gate -------------------------------------------
 * Evidence fields: -1 unknown, 0 no, 1 yes. backup_verified is the user's
 * explicit confirmation in UI/API (attestation, labeled as such); the
 * runtime cannot verify a save backup by itself. */
typedef struct {
    int toggle_on;            /* persistent user toggle (default OFF) */
    int experimental_ack;     /* user explicitly accepted experimental */
    int prompt_signal_ok;     /* E vs F context signal readable */
    int signature_unique;     /* exactly one signature match */
    int backup_verified;      /* user-confirmed save backup */
    int kill_switch_ready;    /* toggle OFF / Ctrl+Alt+I / reboot revert */
    int renderer_ready;       /* proven in-game renderer/injector exists */
    int stack_ok;             /* kstuff+elfldr versions proven for this fw */
    int expected_bytes_ok;    /* AOB unique AND expected bytes at site */
    int writable_ok;          /* target memory writable proven (XO retail
                                 aborts; PPSA has no ptrace path) */
} KbmV25GateInput;

typedef enum {
    KBM_V25_STATE_OFF = 0,        /* toggle OFF: kill switch / rollback */
    KBM_V25_STATE_COLLECT,        /* ON, known profile, evidence missing */
    KBM_V25_STATE_COMPAT_COLLECT, /* ON, compat/unknown: collect only */
    KBM_V25_STATE_EXPERIMENTAL_BLOCKED, /* compat + ack, strict gate unmet */
    KBM_V25_STATE_TRIANGLE_F_ARMED,     /* gate passed, renderer pending */
    KBM_V25_STATE_TRIANGLE_F_ACTIVE     /* gate + renderer: F replaces △ */
} KbmV25State;

typedef struct {
    KbmV25State state;
    int write_allowed;     /* renderer may write/swap the prompt now */
    int collect_only;      /* only read-only collection may run */
    int triangle_f;        /* triangle->F is the armed/active prompt */
    int experimental;      /* activation would be experimental (compat) */
    const char *reason;    /* machine code */
    const char *missing_pt;/* next missing requirement, PT-BR */
} KbmV25Decision;

KbmV25Decision kbm_v25_decide(const KbmV25Classification *cls,
                              const KbmV25GateInput *in);
const char *kbm_v25_state_name(KbmV25State state);

/* Kill switch: applying toggle OFF to any prior decision yields the OFF
 * rollback decision immediately. Pure helper so UI/API/hotkey share it. */
KbmV25Decision kbm_v25_kill(void);

/* Kill switch 3 levels (research5): drain (stop new writes/input) ->
 * restore (put original bytes/state back) -> verify (read back and
 * compare), with a journal entry per level. Pure stepper: feed the
 * result of each level; any failure stays at that level and reports it,
 * never silently claims rollback. With nothing written, restore/verify
 * are trivially satisfied but still journaled. */
typedef enum {
    KBM_V25_KILL_DRAIN = 0, KBM_V25_KILL_RESTORE, KBM_V25_KILL_VERIFY,
    KBM_V25_KILL_DONE, KBM_V25_KILL_FAILED
} KbmV25KillLevel;
typedef struct {
    KbmV25KillLevel level;
    int journal[3]; /* per-level result: -1 pending, 0 fail, 1 ok */
    const char *reason;
} KbmV25KillSwitch;
void kbm_v25_killswitch_init(KbmV25KillSwitch *k);
/* Record outcome (1 ok / 0 fail) of the current level; returns new level. */
KbmV25KillLevel kbm_v25_killswitch_step(KbmV25KillSwitch *k, int ok);
const char *kbm_v25_kill_level_name(KbmV25KillLevel level);

/* Profile key firmware x title x version x kstuff x elfldr (research5):
 * the full identity a proven row must match. Unknown parts render as
 * "?" so a partial key can never look complete. Returns length. */
int kbm_v25_profile_key(char *buf, size_t n, uint32_t firmware,
                        const char *title_id, const char *game_version,
                        const char *kstuff, const char *elfldr);

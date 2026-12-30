/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v45 — layout mnemonics by printed letter (HID amplo).
 *
 * Gap closed: v37 relabels the keycap with the printed legend, but the
 * binding itself stayed positional for every action. On AZERTY the
 * factory map key "M" is the position printed "," (the printed M sits
 * at the SEMICOLON position), and on QWERTZ objective "Z" / suboptions
 * "Y" sit on each other's printed letter. A player who reads the
 * legend presses the printed letter and nothing happens.
 *
 * v45 adds an opt-in mode (config layout_mnemonics, persisted):
 *   positional (default, = v44 behaviour): every binding is the HID
 *     usage/position, exactly as captured/stored.
 *   letter: mnemonic actions (map, objective, suboptions, inventory,
 *     pause, reload, talk, lights, mod/freecam chords, ...) whose
 *     stored key is a letter name follow the printed letter of the
 *     chosen layout (AZERTY M -> SEMICOLON position, QWERTZ Y<->Z).
 * Movement and the WASD-adjacent cluster (W/A/S/D, Q cover, arrows,
 * radio , . /, brackets) ALWAYS stay positional in both modes: on
 * AZERTY movement is the printed ZQSD cluster, never scattered to the
 * printed W/A positions (objective Z on AZERTY would land on the
 * movement-forward position, so it is refused and stays positional).
 * A transform that would collide with a
 * non-moving binding in an overlapping layer (same chord modifier)
 * is refused and the original key is kept — never a silent steal.
 * Stored bindings are never rewritten; the transform runs on a copy
 * when the bridge builds the engine mapping, so switching back to
 * positional is an instant rollback.
 *
 * Tradeoff of letter mode, by design: bindings are read as letter
 * names. A key captured by pressing the printed letter on AZERTY/
 * QWERTZ (stored as the position usage) would be reinterpreted;
 * positional mode remains the capture-faithful default.
 * Pure C, no allocation, host-tested.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_config.h"

#define KBM_MNEMONICS_POSITIONAL 0
#define KBM_MNEMONICS_LETTER     1

/* HID usage of the position that PRINTS `letter` ('A'..'Z') in the
 * layout, 0 when letter is not A-Z. Identity for US/ABNT2/ISO/JIS
 * (letters do not move there); AZERTY A/Q/W/Z/M and QWERTZ Y/Z move. */
uint8_t kbm_v45_letter_position(int layout, char letter);

/* Printed movement cluster for the layout: "WASD", AZERTY "ZQSD".
 * Writes into buf (needs >= 8 bytes), returns buf. */
const char *kbm_v45_movement_cluster(int layout, char *buf, size_t n);

/* 1 when the action id is a letter-mnemonic action (map = M, ...). */
int kbm_v45_is_mnemonic_action(const char *action_id);

typedef struct {
    int layout;
    int mode;
    size_t mnemonic_bindings; /* mnemonic slots holding a letter key */
    size_t changed;           /* slots moved to the printed letter */
    size_t refused_conflict;  /* slots kept: target already bound */
    size_t cluster_bindings;  /* W/A/S/D slots kept positional */
    char movement_cluster[8]; /* printed legends, e.g. "ZQSD" */
} KbmV45Summary;

/* Dry-run summary for a profile (never mutates it). */
KbmV45Summary kbm_v45_summary(int layout, int mode,
                              const KbmProfile *p);

/* Apply the letter transform in place on a COPY of a profile (the
 * bridge copies, transforms, builds the mapping; the stored profile
 * is untouched). Returns the same summary the dry run reports. */
KbmV45Summary kbm_v45_apply_profile(int layout, int mode,
                                    KbmProfile *copy);

/* Effective key code of one action slot after the transform
 * (0 = action/slot unknown or unbound). For API/UI display. */
uint8_t kbm_v45_effective_key(int layout, int mode,
                              const KbmProfile *p,
                              const char *action_id, int slot);

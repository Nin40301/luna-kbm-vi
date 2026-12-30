/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v45 — layout mnemonics by printed letter (kbm_v45.h). */
#include "kbm_v45.h"
#include "kbm_keys.h"
#include "kbm_v37.h"
#include <stdio.h>
#include <string.h>

/* Letter name -> HID usage. Keyboard usages 0x04..0x1D are A..Z. */
static uint8_t letter_code(char letter) {
    if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    if (letter < 'A' || letter > 'Z') return 0;
    return (uint8_t)(0x04 + (letter - 'A'));
}
static char code_letter(uint8_t code) {
    if (code < 0x04 || code > 0x1D) return 0;
    return (char)('A' + (code - 0x04));
}

uint8_t kbm_v45_letter_position(int layout, char letter) {
    if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    uint8_t code = letter_code(letter);
    if (!code) return 0;
    if (layout == KBM_LAYOUT_AZERTY) {
        switch (letter) {
        case 'A': return letter_code('Q'); /* printed A at Q position */
        case 'Q': return letter_code('A');
        case 'W': return letter_code('Z');
        case 'Z': return letter_code('W');
        case 'M': return 0x33;             /* printed M at SEMICOLON */
        default: break;
        }
    } else if (layout == KBM_LAYOUT_QWERTZ) {
        if (letter == 'Y') return letter_code('Z');
        if (letter == 'Z') return letter_code('Y');
    }
    /* US/ABNT2/ISO/JIS: letters print at their US position. */
    return code;
}

const char *kbm_v45_movement_cluster(int layout, char *buf, size_t n) {
    if (!buf || !n) return "";
    /* Printed legends of the positional W/A/S/D usages (v37 table). */
    static const char *pos[4] = { "W", "A", "S", "D" };
    size_t len = 0;
    buf[0] = 0;
    for (int i = 0; i < 4; ++i) {
        char label[16];
        if (kbm_v37_layout_label(layout, pos[i], label, sizeof label) ==
            KBM_V36_KIND_NONE)
            snprintf(label, sizeof label, "%s", pos[i]);
        size_t ll = strlen(label);
        if (len + ll + 1 > n) break;
        memcpy(buf + len, label, ll + 1);
        len += ll;
    }
    return buf;
}

/* Actions whose factory letter IS the mnemonic (M=map, R=reload,
 * T=talk, H=headlights, I=inventory, P=pause, Y/Z GTA V/VI scan and
 * objective, Ctrl+M/Shift+M mod/freecam). Cluster actions (cover Q,
 * movement, dive, indicate, weapon-swap Q) are deliberately absent:
 * they are ergonomic positions next to WASD, not letter meanings, and
 * moving them on AZERTY would scatter the cluster or collide with
 * movement (printed Z is the forward position). */
static const char *MNEMONIC_IDS[] = {
    "map", "map_close", "objective", "suboptions",
    "mod_menu", "vip_freecam",
    "inventory", "pause", "reload", "pass_reload",
    "talk", "veh_talk", "boat_talk",
    "veh_lights", "boat_lights",
    "interact", "vehicle", "swim_interact", "para_cut",
    "veh_horn", "bike_bell", "boat_horn",
    "melee", "veh_melee", "bike_melee", "look_back", "shoulder",
    "veh_shoulder", "bike_shoulder", "air_shoulder",
    "partner", "veh_partner", "bike_partner", "pass_partner",
    "veh_trunk", "mode_vehicle", "mode_bike", "mode_air",
    "mode_moto", "mode_passenger", "mode_swim", "mode_para",
    "mode_boat", "mode_map",
};

int kbm_v45_is_mnemonic_action(const char *action_id) {
    if (!action_id) return 0;
    for (size_t i = 0; i < sizeof(MNEMONIC_IDS) / sizeof(MNEMONIC_IDS[0]); ++i)
        if (!strcmp(action_id, MNEMONIC_IDS[i])) return 1;
    return 0;
}

static int is_cluster_code(uint8_t code) {
    return code == letter_code('W') || code == letter_code('A') ||
           code == letter_code('S') || code == letter_code('D');
}

static int layers_overlap(int a, int b) {
    return a == b || a == KBM_LAYER_BOTH || b == KBM_LAYER_BOTH;
}

/* Two-phase plan: targets[i][s] = key after transform (== original
 * when kept). A move is refused when its target is held by a binding
 * that is not itself moving away, in an overlapping layer with the
 * same chord modifier. The QWERTZ Y<->Z swap therefore passes (both
 * move), while AZERTY map M->SEMICOLON refuses if the user already
 * bound SEMICOLON to something else in that layer. */
static void plan(int layout, int mode, const KbmProfile *p,
                 uint8_t targets[KBM_MAX_ACTIONS][2],
                 KbmV45Summary *sum) {
    memset(sum, 0, sizeof(*sum));
    sum->layout = layout;
    sum->mode = mode;
    kbm_v45_movement_cluster(layout, sum->movement_cluster,
                             sizeof sum->movement_cluster);
    if (!p) return;
    int n = p->n < KBM_MAX_ACTIONS ? p->n : KBM_MAX_ACTIONS;
    for (int i = 0; i < n; ++i)
        for (int s = 0; s < 2; ++s) targets[i][s] = p->a[i].key[s];
    for (int i = 0; i < n; ++i) {
        const KbmAction *a = &p->a[i];
        for (int s = 0; s < 2; ++s) {
            uint8_t key = a->key[s];
            if (!key) continue;
            if (is_cluster_code(key)) ++sum->cluster_bindings;
            if (!kbm_v45_is_mnemonic_action(a->id)) continue;
            char letter = code_letter(key);
            if (!letter) continue;
            ++sum->mnemonic_bindings;
            if (mode != KBM_MNEMONICS_LETTER) continue;
            uint8_t target = kbm_v45_letter_position(layout, letter);
            if (!target || target == key) continue;
            targets[i][s] = target; /* tentative; conflict pass below */
        }
    }
    if (mode != KBM_MNEMONICS_LETTER) return;
    /* Iterate to a fixed point: refusing one move can re-occupy a
     * position another move counted as freed, so re-scan until no
     * tentative move collides with a binding that stays. */
    for (;;) {
        int reverted = 0;
        for (int i = 0; i < n; ++i) {
            const KbmAction *a = &p->a[i];
            for (int s = 0; s < 2; ++s) {
                uint8_t target = targets[i][s];
                if (target == a->key[s]) continue;
                int conflict = 0;
                for (int j = 0; j < n && !conflict; ++j) {
                    const KbmAction *b = &p->a[j];
                    if (b->mod != a->mod) continue;
                    if (!layers_overlap(a->layer, b->layer)) continue;
                    for (int t = 0; t < 2; ++t) {
                        if (j == i && t == s) continue;
                        /* Held by a binding that stays (its planned
                         * key is still the target) = real collision.
                         * A binding moving away frees the position. */
                        if (targets[j][t] == target &&
                            p->a[j].key[t] == target)
                            conflict = 1;
                    }
                }
                if (conflict) {
                    targets[i][s] = a->key[s];
                    ++sum->refused_conflict;
                    reverted = 1;
                }
            }
        }
        if (!reverted) break;
    }
    for (int i = 0; i < n; ++i)
        for (int s = 0; s < 2; ++s)
            if (targets[i][s] != p->a[i].key[s]) ++sum->changed;
}

KbmV45Summary kbm_v45_summary(int layout, int mode,
                              const KbmProfile *p) {
    uint8_t targets[KBM_MAX_ACTIONS][2];
    KbmV45Summary sum;
    plan(layout, mode, p, targets, &sum);
    return sum;
}

KbmV45Summary kbm_v45_apply_profile(int layout, int mode,
                                    KbmProfile *copy) {
    uint8_t targets[KBM_MAX_ACTIONS][2];
    KbmV45Summary sum;
    plan(layout, mode, copy, targets, &sum);
    if (copy) {
        int n = copy->n < KBM_MAX_ACTIONS ? copy->n : KBM_MAX_ACTIONS;
        for (int i = 0; i < n; ++i)
            for (int s = 0; s < 2; ++s) copy->a[i].key[s] = targets[i][s];
    }
    return sum;
}

uint8_t kbm_v45_effective_key(int layout, int mode,
                              const KbmProfile *p,
                              const char *action_id, int slot) {
    if (!p || !action_id || slot < 0 || slot > 1) return 0;
    uint8_t targets[KBM_MAX_ACTIONS][2];
    KbmV45Summary sum;
    plan(layout, mode, p, targets, &sum);
    int n = p->n < KBM_MAX_ACTIONS ? p->n : KBM_MAX_ACTIONS;
    for (int i = 0; i < n; ++i)
        if (!strcmp(p->a[i].id, action_id)) return targets[i][slot];
    return 0;
}

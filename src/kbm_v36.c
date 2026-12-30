/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v36.h"
#include <stdio.h>
#include <string.h>

/* Internal name -> human keycap. Single letters/digits/F-keys pass
 * through unchanged; everything else gets a short PT-BR label so the
 * cap never shows an enum name inside the game. */
typedef struct { const char *internal; const char *label; } Label;
static const Label LABELS[] = {
    {"ENTER", "Enter"}, {"ESC", "Esc"}, {"BACKSPACE", "Backsp."},
    {"TAB", "Tab"}, {"SPACE", "Espaço"}, {"MINUS", "-"},
    {"EQUAL", "="}, {"LBRACKET", "["}, {"RBRACKET", "]"},
    {"BACKSLASH", "\\"}, {"SEMICOLON", ";"}, {"QUOTE", "'"},
    {"GRAVE", "`"}, {"COMMA", ","}, {"PERIOD", "."}, {"SLASH", "/"},
    {"CAPSLOCK", "Caps"}, {"PRINTSCREEN", "Print"},
    {"SCROLLLOCK", "Scroll"}, {"PAUSE", "Pause"}, {"INSERT", "Insert"},
    {"HOME", "Home"}, {"PAGEUP", "PgUp"}, {"DELETE", "Del"},
    {"END", "End"}, {"PAGEDOWN", "PgDn"},
    {"RIGHT", "→"}, {"LEFT", "←"},
    {"DOWN", "↓"}, {"UP", "↑"},
    {"NUMLOCK", "Num"}, {"KP_SLASH", "Num /"}, {"KP_STAR", "Num *"},
    {"KP_MINUS", "Num -"}, {"KP_PLUS", "Num +"},
    {"KP_ENTER", "Num Enter"}, {"KP_DOT", "Num ."},
    {"KP_COMMA", "Num ,"},
    {"NONUS_HASH", "#"}, {"ISO_BACKSLASH", "\\"}, {"MENU", "Menu"},
    {"MUTE", "Mudo"}, {"VOL_UP", "Vol +"}, {"VOL_DOWN", "Vol -"},
    {"INTL_RO", "Ro"}, {"INTL2", "Intl 2"}, {"INTL_YEN", "Yen"},
    {"INTL4", "Intl 4"}, {"INTL5", "Intl 5"},
    {"LANG1", "Lang 1"}, {"LANG2", "Lang 2"},
    {"LCTRL", "Ctrl esq."}, {"LSHIFT", "Shift esq."},
    {"LALT", "Alt esq."}, {"LGUI", "Win esq."},
    {"RCTRL", "Ctrl dir."}, {"RSHIFT", "Shift dir."},
    {"RALT", "Alt dir."}, {"RGUI", "Win dir."},
    {"MOUSE1", "LMB"}, {"MOUSE2", "RMB"},
    {"MOUSE3", "MMB"}, {"MOUSE4", "Mouse 4"},
    {"MOUSE5", "Mouse 5"}, {"MOUSE6", "Mouse 6"},
    {"MOUSE7", "Mouse 7"}, {"MOUSE8", "Mouse 8"},
    {"WHEEL_UP", "Roda cima"}, {"WHEEL_DOWN", "Roda baixo"},
    {"WHEEL_LEFT", "Roda esq."}, {"WHEEL_RIGHT", "Roda dir."},
    {"MEDIA_MUTE", "Mudo"}, {"MEDIA_VOL_UP", "Vol +"},
    {"MEDIA_VOL_DOWN", "Vol -"}, {"MEDIA_PLAY_PAUSE", "Play/Pau."},
    {"MEDIA_NEXT", "Próxima"}, {"MEDIA_PREV", "Anterior"},
    {"MEDIA_STOP", "Stop"}, {"MEDIA_HOME", "Home"},
};

static int starts(const char *s, const char *prefix) {
    size_t n = strlen(prefix);
    return !strncmp(s, prefix, n);
}

static KbmV36Kind base_label(const char *name, char *label, size_t n) {
    if (!name || !*name) { if (n) label[0] = 0; return KBM_V36_KIND_NONE; }
    for (size_t i = 0; i < sizeof(LABELS) / sizeof(LABELS[0]); ++i) {
        if (strcmp(name, LABELS[i].internal)) continue;
        snprintf(label, n, "%s", LABELS[i].label);
        if (starts(name, "MOUSE")) return KBM_V36_KIND_MOUSE;
        if (starts(name, "WHEEL_")) return KBM_V36_KIND_WHEEL;
        return KBM_V36_KIND_KEYBOARD;
    }
    /* KP0..KP9 keypad digits. */
    if (name[0] == 'K' && name[1] == 'P' && name[2] >= '0' &&
        name[2] <= '9' && !name[3]) {
        snprintf(label, n, "Num %c", name[2]);
        return KBM_V36_KIND_KEYBOARD;
    }
    /* Single letter/digit and F1..F24 pass through as-is. */
    size_t len = strlen(name);
    if (len == 1 && ((name[0] >= 'A' && name[0] <= 'Z') ||
                     (name[0] >= '0' && name[0] <= '9'))) {
        snprintf(label, n, "%s", name);
        return KBM_V36_KIND_KEYBOARD;
    }
    if (name[0] == 'F' && len >= 2 && len <= 3 &&
        name[1] >= '1' && name[1] <= '9' &&
        (len == 2 || (name[2] >= '0' && name[2] <= '9'))) {
        snprintf(label, n, "%s", name);
        return KBM_V36_KIND_KEYBOARD;
    }
    if (n) label[0] = 0;
    return KBM_V36_KIND_NONE;
}

KbmV36Kind kbm_v36_keycap_label(const char *internal, char *label,
                                size_t label_n) {
    if (!label || !label_n) return KBM_V36_KIND_NONE;
    label[0] = 0;
    if (!internal || !*internal) return KBM_V36_KIND_NONE;
    const char *mod = NULL;
    const char *base = internal;
    if (starts(internal, "CTRL+")) { mod = "Ctrl"; base += 5; }
    else if (starts(internal, "SHIFT+")) { mod = "Shift"; base += 6; }
    char base_lab[32];
    KbmV36Kind kind = base_label(base, base_lab, sizeof base_lab);
    if (kind == KBM_V36_KIND_NONE) return KBM_V36_KIND_NONE;
    if (mod) {
        snprintf(label, label_n, "%s+%s", mod, base_lab);
        return KBM_V36_KIND_CHORD;
    }
    snprintf(label, label_n, "%s", base_lab);
    return kind;
}

const char *kbm_v36_kind_name(KbmV36Kind kind) {
    switch (kind) {
    case KBM_V36_KIND_KEYBOARD: return "keyboard";
    case KBM_V36_KIND_MOUSE: return "mouse";
    case KBM_V36_KIND_WHEEL: return "wheel";
    case KBM_V36_KIND_CHORD: return "chord";
    default: return "none";
    }
}

const char *kbm_v36_gesture(const char *prompt_id) {
    if (!prompt_id) return "tap";
    /* Weapon wheel and map are held in the game (label_pt says
     * "segurar"); the renderer must draw the hold ring for these. */
    if (strstr(prompt_id, "holster") || !strcmp(prompt_id, "touchpad_map"))
        return "hold";
    return "tap";
}

/* Width estimate in milli-square-keys: padding plus per-glyph widths.
 * UTF-8 continuation bytes are not glyphs. */
int kbm_v36_width_units(const char *label) {
    if (!label || !*label) return 0;
    int w = 520; /* cap padding both sides */
    for (const unsigned char *s = (const unsigned char *)label; *s; ++s) {
        if ((*s & 0xC0) == 0x80) continue; /* continuation byte */
        if (*s == ' ') w += 340;
        else if (strchr("ilI.,;:'`", *s)) w += 300;
        else if (strchr("mwMW", *s)) w += 880;
        else if (*s >= 'A' && *s <= 'Z') w += 680;
        else w += 560;
    }
    return w < 1000 ? 1000 : w;
}

int kbm_v36_font_permille(int width_units) {
    /* Rendered cap may occupy at most 3.6 square keys in the prompt
     * slot; shrink the font to fit. Below 450 permille the label is
     * unreadable on a TV and the plan refuses (never truncates). */
    if (width_units <= 0) return 0;
    if (width_units <= 3600) return 1000;
    return 3600000 / width_units;
}

int kbm_v36_plan(const KbmV35Resolution *res, KbmV36Plan *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->kind = "none";
    out->alt_kind = "none";
    out->gesture = "tap";
    out->reason = "keycap_unknown";
    out->reason_pt = "sem tecla resolvida; mantem o prompt";
    if (!res) return -1;
    if (res->def) out->gesture = kbm_v36_gesture(res->def->id);

    KbmV36Kind kind = kbm_v36_keycap_label(res->resolved_key,
                                           out->display_label,
                                           sizeof out->display_label);
    out->kind = kbm_v36_kind_name(kind);
    KbmV36Kind alt = kbm_v36_keycap_label(res->alt_key, out->alt_label,
                                          sizeof out->alt_label);
    out->alt_kind = kbm_v36_kind_name(alt);
    out->width_units = kbm_v36_width_units(out->display_label);
    out->font_permille = kbm_v36_font_permille(out->width_units);
    out->label_fits = kind != KBM_V36_KIND_NONE && out->font_permille >= 450;

    if (!res->show_allowed) {
        /* The v35 gate reason wins: toggle/kill/E x F/conflict. */
        out->reason = res->reason;
        out->reason_pt = res->reason_pt;
        return 0;
    }
    if (kind == KBM_V36_KIND_NONE) {
        out->reason = "keycap_unknown";
        out->reason_pt = "tecla sem keycap conhecido; mantem o prompt";
        return 0;
    }
    if (!out->label_fits) {
        out->reason = "keycap_too_wide";
        out->reason_pt = "keycap nao cabe legivel; mantem o prompt";
        return 0;
    }
    out->plan_allowed = 1;
    out->draw_allowed = res->draw_allowed; /* renderer still unproven */
    out->reason = "ok";
    out->reason_pt = "plano de keycap pronto";
    return 0;
}

KbmV36Summary kbm_v36_summary(const KbmProfile *p, const KbmV35Input *in) {
    KbmV36Summary s;
    memset(&s, 0, sizeof s);
    size_t n = 0;
    const KbmV35PromptDef *defs = kbm_v35_prompts(&n);
    s.total = n;
    for (size_t i = 0; i < n; ++i) {
        KbmV35Resolution r;
        KbmV36Plan plan;
        if (kbm_v35_resolve(p, &defs[i], in, &r) != 0) continue;
        if (kbm_v36_plan(&r, &plan) != 0) continue;
        if (r.resolved_key[0]) {
            ++s.labels_total;
            if (plan.label_fits) ++s.labels_fit;
        }
        if (plan.width_units > s.max_width_units)
            s.max_width_units = plan.width_units;
        if (!plan.plan_allowed) continue;
        ++s.planned;
        if (!strcmp(plan.gesture, "hold")) ++s.hold;
        if (!strcmp(plan.kind, "mouse")) ++s.mouse;
        if (!strcmp(plan.kind, "wheel")) ++s.wheel;
        if (!strcmp(plan.kind, "chord")) ++s.chord;
    }
    return s;
}

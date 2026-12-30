/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v37.h"
#include <stdio.h>
#include <string.h>

/* Positional internal name -> legend printed at that position.
 * Only positions whose printed legend differs from US are listed;
 * everything else falls back to the v36 label. Unshifted legend. */
typedef struct { const char *internal; const char *label; } Legend;

static const Legend ABNT2[] = {
    {"GRAVE", "'"}, {"LBRACKET", "´"}, {"RBRACKET", "["},
    {"BACKSLASH", "]"}, {"SEMICOLON", "Ç"}, {"QUOTE", "~"},
    {"SLASH", ";"}, {"NONUS_HASH", "]"}, {"ISO_BACKSLASH", "/"},
    {"RALT", "AltGr"}, {"KP_DOT", "Num ,"},
};
static const Legend AZERTY[] = {
    {"Q", "A"}, {"A", "Q"}, {"W", "Z"}, {"Z", "W"},
    {"M", ","}, {"COMMA", ";"}, {"PERIOD", ":"}, {"SLASH", "!"},
    {"SEMICOLON", "M"}, {"QUOTE", "ù"}, {"LBRACKET", "^"},
    {"RBRACKET", "$"}, {"GRAVE", "²"}, {"MINUS", ")"},
    {"1", "&"}, {"2", "é"}, {"3", "\""}, {"4", "'"}, {"5", "("},
    {"6", "-"}, {"7", "è"}, {"8", "_"}, {"9", "ç"}, {"0", "à"},
    {"RALT", "AltGr"},
};
static const Legend QWERTZ[] = {
    {"Y", "Z"}, {"Z", "Y"}, {"SEMICOLON", "Ö"}, {"QUOTE", "Ä"},
    {"LBRACKET", "Ü"}, {"MINUS", "ß"}, {"EQUAL", "´"},
    {"GRAVE", "^"}, {"SLASH", "-"}, {"BACKSLASH", "#"},
    {"NONUS_HASH", "'"}, {"ISO_BACKSLASH", "<"},
    {"RALT", "AltGr"},
};
static const Legend JIS[] = {
    {"EQUAL", "^"}, {"LBRACKET", "@"}, {"RBRACKET", "["},
    {"BACKSLASH", "]"}, {"QUOTE", ":"}, {"GRAVE", "半全"},
    {"NONUS_HASH", "]"}, {"INTL_RO", "\\"}, {"INTL_YEN", "¥"},
};
static const Legend ISO_UK[] = {
    {"BACKSLASH", "#"}, {"NONUS_HASH", "#"},
    {"ISO_BACKSLASH", "\\"}, {"RALT", "AltGr"},
};

static const Legend *table_for(int layout, size_t *n) {
    switch (layout) {
    case KBM_LAYOUT_ABNT2: *n = sizeof(ABNT2) / sizeof(ABNT2[0]); return ABNT2;
    case KBM_LAYOUT_AZERTY: *n = sizeof(AZERTY) / sizeof(AZERTY[0]); return AZERTY;
    case KBM_LAYOUT_QWERTZ: *n = sizeof(QWERTZ) / sizeof(QWERTZ[0]); return QWERTZ;
    case KBM_LAYOUT_JIS: *n = sizeof(JIS) / sizeof(JIS[0]); return JIS;
    case KBM_LAYOUT_ISO: *n = sizeof(ISO_UK) / sizeof(ISO_UK[0]); return ISO_UK;
    default: *n = 0; return NULL;
    }
}

static int starts(const char *s, const char *prefix) {
    return !strncmp(s, prefix, strlen(prefix));
}

static const char *legend_for(int layout, const char *base) {
    size_t n = 0;
    const Legend *t = table_for(layout, &n);
    for (size_t i = 0; i < n; ++i)
        if (!strcmp(base, t[i].internal)) return t[i].label;
    return NULL;
}

KbmV36Kind kbm_v37_layout_label(int layout, const char *internal,
                                char *label, size_t label_n) {
    if (!label || !label_n) return KBM_V36_KIND_NONE;
    label[0] = 0;
    if (!internal || !*internal) return KBM_V36_KIND_NONE;
    const char *mod = NULL;
    const char *base = internal;
    if (starts(internal, "CTRL+")) { mod = "Ctrl"; base += 5; }
    else if (starts(internal, "SHIFT+")) { mod = "Shift"; base += 6; }
    const char *legend = legend_for(layout, base);
    if (!legend) /* same legend as US: v36 label verbatim */
        return kbm_v36_keycap_label(internal, label, label_n);
    if (mod) {
        snprintf(label, label_n, "%s+%s", mod, legend);
        return KBM_V36_KIND_CHORD;
    }
    snprintf(label, label_n, "%s", legend);
    return KBM_V36_KIND_KEYBOARD;
}

int kbm_v37_is_relabeled(int layout, const char *internal) {
    if (!internal || !*internal) return 0;
    char us[32], lay[32];
    if (kbm_v36_keycap_label(internal, us, sizeof us) == KBM_V36_KIND_NONE)
        return 0;
    if (kbm_v37_layout_label(layout, internal, lay, sizeof lay) ==
        KBM_V36_KIND_NONE)
        return 0;
    return strcmp(us, lay) != 0;
}

int kbm_v37_plan(int layout, const KbmV35Resolution *res,
                 KbmV37Plan *out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->layout = layout;
    if (kbm_v36_plan(res, &out->plan) != 0) return -1;
    if (!res) return 0;
    /* Relabel display + alternate with the layout legend and
     * re-size: a wider legend must shrink/refuse, never truncate. */
    KbmV36Kind kind = kbm_v37_layout_label(
        layout, res->resolved_key, out->plan.display_label,
        sizeof out->plan.display_label);
    out->plan.kind = kbm_v36_kind_name(kind);
    KbmV36Kind alt = kbm_v37_layout_label(
        layout, res->alt_key, out->plan.alt_label,
        sizeof out->plan.alt_label);
    out->plan.alt_kind = kbm_v36_kind_name(alt);
    out->relabeled = kbm_v37_is_relabeled(layout, res->resolved_key);
    out->alt_relabeled = kbm_v37_is_relabeled(layout, res->alt_key);
    out->plan.width_units = kbm_v36_width_units(out->plan.display_label);
    out->plan.font_permille = kbm_v36_font_permille(out->plan.width_units);
    out->plan.label_fits =
        kind != KBM_V36_KIND_NONE && out->plan.font_permille >= 450;
    if (out->plan.plan_allowed && !out->plan.label_fits) {
        out->plan.plan_allowed = 0;
        out->plan.draw_allowed = 0;
        out->plan.reason = "keycap_too_wide";
        out->plan.reason_pt = "keycap nao cabe legivel; mantem o prompt";
    }
    return 0;
}

KbmV37Summary kbm_v37_summary(int layout, const KbmProfile *p,
                              const KbmV35Input *in) {
    KbmV37Summary s;
    memset(&s, 0, sizeof s);
    size_t n = 0;
    const KbmV35PromptDef *defs = kbm_v35_prompts(&n);
    s.total = n;
    for (size_t i = 0; i < n; ++i) {
        KbmV35Resolution r;
        KbmV37Plan plan;
        if (kbm_v35_resolve(p, &defs[i], in, &r) != 0) continue;
        if (kbm_v37_plan(layout, &r, &plan) != 0) continue;
        if (r.resolved_key[0]) {
            ++s.labels_total;
            if (plan.plan.label_fits) ++s.labels_fit;
            if (plan.relabeled) ++s.relabeled;
        }
        if (plan.plan.width_units > s.max_width_units)
            s.max_width_units = plan.plan.width_units;
        if (plan.plan.plan_allowed) ++s.planned;
    }
    return s;
}

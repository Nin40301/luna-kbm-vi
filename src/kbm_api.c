/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_api.h"
#include "kbm_keys.h"
#include "kbm_builtin_gen.h"
#include "kbm_profiles_io.h"
#include "kbm_luna.h"
#include "kbm_prompt_icons.h"
#include "kbm_v24.h"
#include "kbm_v25.h"
#include "kbm_v31.h"
#include "kbm_exf_collect.h"
#ifndef KBM_LAYER_MOTO
#define KBM_LAYER_MOTO 5      /* v22 (engine header is the source of truth) */
#endif
#ifndef KBM_LAYER_PASSENGER
#define KBM_LAYER_PASSENGER 6 /* v22 */
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static int hexv(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static void url_decode(char *dst, size_t n, const char *s, size_t len) {
    size_t o = 0;
    for (size_t i = 0; i < len && o + 1 < n; ++i) {
        if (s[i] == '+') dst[o++] = ' ';
        else if (s[i] == '%' && i + 2 < len && hexv(s[i+1]) >= 0 && hexv(s[i+2]) >= 0) {
            dst[o++] = (char)(hexv(s[i+1]) * 16 + hexv(s[i+2])); i += 2;
        } else dst[o++] = s[i];
    }
    dst[o] = 0;
}

void kbm_query_parse(const char *qs, KbmQuery *q) {
    memset(q, 0, sizeof(*q));
    while (qs && *qs && q->n < 16) {
        const char *amp = strchr(qs, '&');
        size_t len = amp ? (size_t)(amp - qs) : strlen(qs);
        const char *eq = memchr(qs, '=', len);
        size_t kl = eq ? (size_t)(eq - qs) : len;
        url_decode(q->k[q->n], sizeof(q->k[0]), qs, kl);
        if (eq) url_decode(q->v[q->n], sizeof(q->v[0]), eq + 1, len - kl - 1);
        if (q->k[q->n][0]) ++q->n;
        qs = amp ? amp + 1 : NULL;
    }
}
const char *kbm_query_get(const KbmQuery *q, const char *k) {
    for (int i = 0; i < q->n; ++i) if (!strcmp(q->k[i], k)) return q->v[i];
    return NULL;
}

int kbm_config_bind(KbmConfig *c, const char *profile, const char *action, int slot,
                    uint8_t code, char *moved_from, size_t mf_n) {
    if (moved_from && mf_n) moved_from[0] = 0;
    KbmProfile *p = kbm_config_profile(c, profile);
    KbmAction *a = kbm_profile_action(p, action);
    if (!a || slot < 0 || slot > 1 || kbm_key_reserved(code)) return -1;
    /* v16: a button bind can never steal a movement key (that recreated
     * S=L2 on foot), and movement can never be left unbound by a bind. */
    if (!strncmp(action, "move_", 5)) {
        if (!code && !a->key[1 - slot]) return -2;
    } else if (code) {
        for (int i = 0; i < p->n; ++i) {
            if (strncmp(p->a[i].id, "move_", 5)) continue;
            int la = a->layer, lb = p->a[i].layer;
            int fight = la == lb || (la == KBM_LAYER_BOTH && lb == KBM_LAYER_FOOT) ||
                        (lb == KBM_LAYER_BOTH && la == KBM_LAYER_FOOT);
            if (fight && (p->a[i].key[0] == code || p->a[i].key[1] == code)) return -2;
        }
    }
    if (code) {
        for (int i = 0; i < p->n; ++i) {
            for (int s = 0; s < 2; ++s) {
                if (&p->a[i] == a && s == slot) continue;
                /* Actions compete for a key when they'd fight over it on foot: same mode,
                 * or an on-foot action against an "every mode" one. A car/bike/plane key
                 * can also stay on an "every mode" action (issue #6): in that vehicle
                 * the vehicle action wins, everywhere else the other one still works
                 * (kbm_profile_to_mapping), so RMB can walk forward and be the gas. */
                int la = a->layer, lb = p->a[i].layer;
                int fight = a->mod == p->a[i].mod && (la == lb ||
                            (la == KBM_LAYER_BOTH && lb == KBM_LAYER_FOOT) ||
                            (lb == KBM_LAYER_BOTH && la == KBM_LAYER_FOOT));
                if (!fight) continue;
                if (p->a[i].key[s] == code) {
                    p->a[i].key[s] = 0;
                    if (moved_from && mf_n && !moved_from[0]) snprintf(moved_from, mf_n, "%s", p->a[i].id);
                }
            }
        }
    }
    a->key[slot] = code;
    return 0;
}

int kbm_config_shadowed(const KbmConfig *c, const char *profile, const char *action, uint8_t code,
                        char *other, size_t n) {
    if (other && n) other[0] = 0;
    KbmProfile *p = kbm_config_profile((KbmConfig *)c, profile);
    KbmAction *a = kbm_profile_action(p, action);
    if (!a || !code) return 0;
    for (int i = 0; i < p->n; ++i) {
        const KbmAction *o = &p->a[i];
        if (o == a || o->layer == a->layer || o->mod != a->mod) continue;
        /* a vehicle-mode key hides an "every mode" action in that mode (and the other way round) */
        int la = a->layer, lb = o->layer;
        if (!((la == KBM_LAYER_BOTH && lb != KBM_LAYER_FOOT) || (lb == KBM_LAYER_BOTH && la != KBM_LAYER_FOOT))) continue;
        if (o->key[0] == code || o->key[1] == code) {
            if (other && n) snprintf(other, n, "%s", o->id);
            return 1;
        }
    }
    return 0;
}

static void rt_json(KbmJson *j, const KbmRuntime *r) {
    kbm_json_raw(j, "{\"version\":"); kbm_json_str(j, r->version ? r->version : "?");
    kbm_json_fmt(j, ",\"diag\":%d,\"status\":", r->diag); kbm_json_str(j, r->status);
    kbm_json_fmt(j, ",\"vda\":%d,\"receiver\":%d,\"title\":", r->vda, r->receiver); kbm_json_str(j, r->title);
    kbm_json_raw(j, ",\"title_name\":"); kbm_json_str(j, r->title_name);
    kbm_json_raw(j, ",\"title_source\":"); kbm_json_str(j, r->title_source);
    kbm_json_fmt(j, ",\"native_suggested\":%d,\"layer\":%d,\"has_layers\":%d,\"mouse_dpad\":%d,\"overlay\":%d,\"focus_auto\":%d", r->native_suggested, r->layer, r->has_layers, r->mouse_dpad, r->overlay, r->focus_auto);
    kbm_json_raw(j, ",\"profile\":"); kbm_json_str(j, r->profile);
    kbm_json_raw(j, ",\"auto_profile\":"); kbm_json_str(j, r->auto_profile);
    kbm_json_fmt(j, ",\"hz\":%d,\"kb_reports_5s\":%u,\"mouse_reports_5s\":%u,\"e2i_p50_us\":%u,\"e2i_p95_us\":%u,"
                 "\"uptime_s\":%u,\"idle_s\":%u,\"autostart_avail\":%d,\"autostart_on\":%d,\"etahen\":%d,\"pointer_mode\":%d,\"ip\":", r->hz, r->kb_reports_5s, r->mouse_reports_5s,
                 r->e2i_p50_us, r->e2i_p95_us, r->uptime_s, r->idle_s, r->autostart_avail, r->autostart_on, r->etahen, r->pointer_mode);
    kbm_json_str(j, r->ip);
    kbm_json_fmt(j, ",\"sys_lang\":\"%s\",\"lang\":\"%s\"", r->sys_lang ? kbm_lang_code(r->sys_lang) : "", kbm_lang_code(r->lang));
    kbm_json_raw(j, ",\"pad\":"); kbm_json_str(j, r->pad);
    kbm_json_fmt(j, ",\"paused\":%d,\"ds_seen\":%d,\"ds_off\":%d", r->paused, r->ds_seen, r->ds_off);
    kbm_json_fmt(j, ",\"lan_reports\":%u,\"lan_peer\":", r->lan_reports);
    kbm_json_str(j, r->lan_peer);
    kbm_json_fmt(j, ",\"f12_toggle\":%d,\"launched_by\":", r->f12_toggle); kbm_json_str(j, r->launched_by);
    kbm_json_fmt(j, ",\"stick_mode\":%d,\"gta6\":", r->stick_mode); kbm_json_str(j, r->gta6[0] ? r->gta6 : "off");
    kbm_json_fmt(j, ",\"gta6_vehicle\":%d,\"gta6_class\":\"%08x\",\"gta6_in_menu\":%d,\"gta6_learned_layer\":%d,\"gta6_read_age_ms\":%d,\"manual_layer\":%d",
                 r->gta6_vehicle, r->gta6_class, r->gta6_in_menu, r->gta6_learned_layer,
                 r->gta6_read_age_ms, r->manual_layer);
    kbm_json_raw(j, ",\"detection_mode\":"); kbm_json_str(j, r->detection_mode[0] ? r->detection_mode : "unknown");
    kbm_json_raw(j, ",\"aim_mode\":"); kbm_json_str(j, r->aim_mode[0] ? r->aim_mode : "analog_raw_not_active");
    kbm_json_raw(j, ",\"aim_reason\":"); kbm_json_str(j, r->aim_reason[0] ? r->aim_reason : "aguardando");
    kbm_json_raw(j, ",\"aim_label\":"); kbm_json_str(j, r->aim_label[0] ? r->aim_label : "Mira 1:1 INATIVA");
    kbm_json_fmt(j, ",\"raw_active\":%d,\"settings_open\":%d,\"focus_app\":%d,\"game_app\":%d",
                 r->raw_active, r->settings_open, r->focus_app, r->game_app);
    kbm_json_raw(j, ",\"camera_state\":"); kbm_json_str(j, r->camera_state[0] ? r->camera_state : "fallback");
    kbm_json_raw(j, ",\"camera_reason\":"); kbm_json_str(j, r->camera_reason[0] ? r->camera_reason : "hook_unknown");
    kbm_json_fmt(j, ",\"zoom_x_milli\":%d,\"zoom_y_milli\":%d,\"zoom_valid\":%d,\"zoom_age_ms\":%d,\"zoom_usable\":%d,\"zoom_scale_x_milli\":%d,\"zoom_scale_y_milli\":%d,\"zoom_user_pct\":%d,\"zoom_context\":",
                 r->zoom_x_milli, r->zoom_y_milli, r->zoom_valid, r->zoom_age_ms,
                 r->zoom_usable, r->zoom_scale_x_milli, r->zoom_scale_y_milli,
                 r->zoom_user_pct ? r->zoom_user_pct : 100);
    kbm_json_str(j, r->zoom_context[0] ? r->zoom_context : "hip");
    kbm_json_raw(j, ",\"zoom_source\":"); kbm_json_str(j, r->zoom_source[0] ? r->zoom_source : "fallback");
    kbm_json_raw(j, ",\"zoom_reason\":"); kbm_json_str(j, r->zoom_reason[0] ? r->zoom_reason : "no_sample");
    kbm_json_raw(j, ",\"mouse_jitter_state\":"); kbm_json_str(j, r->mouse_jitter_state[0] ? r->mouse_jitter_state : "stable");
    kbm_json_fmt(j, ",\"mouse_deadband_milli\":%d,\"mouse_noise_ema_milli\":%d,\"mouse_oscillations\":%u,\"mouse_calib_state\":",
                 r->mouse_deadband_milli, r->mouse_noise_ema_milli, r->mouse_oscillations);
    kbm_json_str(j, r->mouse_calib_state[0] ? r->mouse_calib_state : "idle");
    kbm_json_raw(j, ",\"layer_name\":"); kbm_json_str(j, r->layer_name[0] ? r->layer_name : "foot");
    kbm_json_fmt(j, ",\"auto_layer\":%d,\"move_x\":%d,\"move_y\":%d,\"lx\":%d,\"ly\":%d,\"rx\":%d,\"ry\":%d,\"buttons\":%u",
                 r->auto_layer, r->move_x, r->move_y, r->lx, r->ly, r->rx, r->ry, r->buttons);
    kbm_json_raw(j, ",\"layer_reason\":"); kbm_json_str(j, r->layer_reason[0] ? r->layer_reason : "unknown");
    kbm_json_fmt(j, ",\"layer_seq\":%u,\"ads_active\":%d,\"menu_mode\":%d,\"weapon_wheel\":%d",
                 r->layer_seq, r->ads_active, r->menu_mode, r->weapon_wheel);
    kbm_json_raw(j, ",\"ctx_context\":"); kbm_json_str(j, r->ctx_context[0] ? r->ctx_context : "unknown");
    kbm_json_raw(j, ",\"ctx_source\":"); kbm_json_str(j, r->ctx_source[0] ? r->ctx_source : "none");
    kbm_json_raw(j, ",\"ctx_reason\":"); kbm_json_str(j, r->ctx_reason[0] ? r->ctx_reason : "unknown");
    kbm_json_fmt(j, ",\"ctx_confidence\":%d,\"ctx_pin_layer\":%d,\"ctx_transitions\":%u,\"ctx_flicker\":%u",
                 r->ctx_confidence, r->ctx_pin_layer, r->ctx_transitions, r->ctx_flicker);
    kbm_json_raw(j, ",\"input_repair\":"); kbm_json_str(j, r->input_repair);
    kbm_json_fmt(j, ",\"wheel_ffb\":%d,\"wheel_max\":%d", r->wheel_ffb, r->wheel_max);
    kbm_json_fmt(j, ",\"wheel\":%d,\"wheel_lock\":%d,\"wheel_hw\":%d,\"wheel_angle\":%d,\"wheel_gas\":%d,\"wheel_brake\":%d,\"wheel_clutch\":%d,\"wheel_gear\":%d",
                 r->wheel, r->wheel_lock, r->wheel_hw, r->wheel_angle, r->wheel_gas, r->wheel_brake, r->wheel_clutch, r->wheel_gear);
    kbm_json_fmt(j, ",\"capture\":{\"active\":%d,\"profile\":", r->capture_active);
    kbm_json_str(j, r->cap_profile);
    kbm_json_raw(j, ",\"action\":"); kbm_json_str(j, r->cap_action);
    kbm_json_fmt(j, ",\"slot\":%d,\"result\":", r->cap_slot); kbm_json_str(j, r->cap_result);
    kbm_json_raw(j, "}}");
}

void kbm_runtime_set_title(KbmRuntime *rt, const KbmConfig *c, const char *tid) {
    KbmResolved r;
    kbm_config_resolve(c, tid, &r);
    snprintf(rt->title, sizeof(rt->title), "%s", tid ? tid : "");
    snprintf(rt->title_name, sizeof(rt->title_name), "%s", r.info.name);
    snprintf(rt->title_source, sizeof(rt->title_source), "%s", r.source);
    rt->native_suggested = r.native_suggested;
    snprintf(rt->profile, sizeof(rt->profile), "%s", r.p->id);
    snprintf(rt->auto_profile, sizeof(rt->auto_profile), "%s", r.auto_p->id);
    rt->lang = kbm_lang_effective(c, rt->sys_lang);
    rt->has_layers = kbm_profile_has_layers(r.p);
    rt->mouse_dpad = r.p->mouse_dpad;
    if (!rt->has_layers) rt->layer = 0;
}

int kbm_api_state_json(KbmApi *api, const char *edit, char *buf, size_t n) {
    KbmJson j; kbm_json_init(&j, buf, n);
    api->lock(api->user);
    kbm_json_raw(&j, "{\"runtime\":");
    rt_json(&j, api->rt);
    kbm_json_raw(&j, ",\"config\":");
    if (!j.overflow) {
        int w = kbm_config_json(api->cfg, (edit && *edit) ? edit : api->rt->profile, j.buf + j.len, j.n - j.len);
        if (w < 0) j.overflow = 1; else j.len += (size_t)w;
    }
    api->unlock(api->user);
    kbm_json_raw(&j, ",\"keys\":[");
    int first = 1;
    for (int c = 1; c < 256; ++c) {
        const char *nm = kbm_key_name((uint8_t)c);
        if (!nm || kbm_key_reserved((uint8_t)c)) continue;
        if (!first) kbm_json_raw(&j, ",");
        kbm_json_str(&j, nm);
        first = 0;
    }
    kbm_json_raw(&j, "]}");
    return j.overflow ? -1 : (int)j.len;
}

static void test_key_list(KbmJson *j, const uint8_t bits[32]) {
    kbm_json_raw(j, "[");
    int first = 1;
    for (int code = 0; code < 256; ++code) {
        if (!((bits[code >> 3] >> (code & 7)) & 1u)) continue;
        const char *name = kbm_key_name((uint8_t)code);
        if (!name) continue;
        if (!first) kbm_json_raw(j, ",");
        kbm_json_str(j, name);
        first = 0;
    }
    kbm_json_raw(j, "]");
}

static long long test_age_ms(const KbmTestState *s, uint64_t last_ns) {
    if (!last_ns || !s->now_ns || s->now_ns < last_ns) return -1;
    return (long long)((s->now_ns - last_ns) / 1000000ull);
}

static long long test_remaining_ms(const KbmTestState *s, uint64_t deadline_ns) {
    if (!deadline_ns || !s->now_ns) return -1;
    if (deadline_ns <= s->now_ns) return 0;
    return (long long)((deadline_ns - s->now_ns + 999999ull) / 1000000ull);
}

static const char *launch_param_name(int mode) {
    return mode == KBM_LAUNCH_PARAM_CTX32 ? "ctx32" :
           mode == KBM_LAUNCH_PARAM_NULL ? "null" : "none";
}

static void health_json(KbmJson *j, const KbmLunaHealth *h, uint64_t now_ns) {
    KbmLunaHealthSnapshot snap;
    kbm_luna_health_snapshot(h, now_ns, &snap);
    kbm_json_fmt(j, "{\"polling_hz\":%d,\"avg_gap_ms_x10\":%d,\"jitter_ms_x10\":%d,"
                    "\"max_gap_ms\":%u,\"gaps_over_50ms\":%u,\"age_ms\":%lld,\"status\":",
                 snap.polling_hz, snap.avg_gap_ms_x10, snap.jitter_ms_x10,
                 snap.max_gap_ms, snap.gaps_over_50ms, snap.age_ms);
    kbm_json_str(j, snap.status);
    kbm_json_raw(j, "}");
}

int kbm_api_test_state_json(KbmApi *api, char *buf, size_t n) {
    KbmTestState s;
    if (!api->test_state || api->test_state(api->user, &s) != 0) {
        KbmJson j; kbm_json_init(&j, buf, n);
        kbm_json_raw(&j, "{\"ok\":false,\"error\":\"test state not available\"}");
        return j.overflow ? -1 : (int)j.len;
    }
    kbm_test_evaluate(&s);
    KbmJson j; kbm_json_init(&j, buf, n);
    kbm_json_raw(&j, "{\"ok\":true,\"stage\":"); kbm_json_str(&j, s.stage);
    kbm_json_raw(&j, ",\"error_code\":"); kbm_json_str(&j, s.error_code);
    kbm_json_raw(&j, ",\"message\":"); kbm_json_str(&j, s.message);
    kbm_json_raw(&j, ",\"selected_title\":"); kbm_json_str(&j, s.selected_title);
    kbm_json_raw(&j, ",\"current_title\":"); kbm_json_str(&j, s.current_title);
    kbm_json_raw(&j, ",\"launch_state\":"); kbm_json_str(&j, s.launch_state);
    kbm_json_raw(&j, ",\"launch_message\":"); kbm_json_str(&j, s.launch_message);
    kbm_json_fmt(&j, ",\"hub_ok\":%d,\"receiver\":%d,\"virtual_ok\":%d,\"paused\":%d,\"physical_seen\":%d,"
                     "\"physical_known\":%d,\"physical_on_count\":%d,\"physical_off_confirmed\":%d,"
                     "\"launch_auto_enabled\":%d,\"framegen_enabled\":%d,\"framegen_supported\":%d",
                 s.hub_ok, s.receiver, s.virtual_ok, s.paused, s.physical_seen,
                 s.physical_known, s.physical_on_count, s.physical_off_confirmed,
                 s.launch_auto_enabled, s.framegen_enabled, s.framegen_supported);
    kbm_json_fmt(&j, ",\"gates\":{\"keyboard_ok\":%d,\"mouse_ok\":%d,\"keyboard_fresh\":%d,\"mouse_fresh\":%d,"
                     "\"input_fresh_ok\":%d,\"prephysical_ok\":%d,\"launch_ok\":%d}",
                 s.keyboard_ok, s.mouse_ok, s.keyboard_fresh, s.mouse_fresh,
                 s.input_fresh_ok, s.prephysical_ok, s.launch_ok);
    kbm_json_raw(&j, ",\"launch\":{\"state\":"); kbm_json_str(&j, s.launch_state);
    kbm_json_raw(&j, ",\"block_code\":"); kbm_json_str(&j, s.launch_block_code);
    kbm_json_fmt(&j, ",\"generation\":%u,\"attempts\":%d,\"max_attempts\":%d,\"param_mode\":",
                 s.launch_generation, s.launch_attempts, KBM_TEST_LAUNCH_MAX_ATTEMPTS);
    kbm_json_str(&j, launch_param_name(s.launch_param_mode));
    kbm_json_raw(&j, ",\"next_param_mode\":"); kbm_json_str(&j, launch_param_name(s.launch_next_param_mode));
    kbm_json_fmt(&j, ",\"rc_valid\":%d,\"rc\":%d,\"rc_hex\":\"0x%08x\",\"app_id\":%d,\"current_app_id\":%d,"
                     "\"requested_age_ms\":%lld,\"deadline_remaining_ms\":%lld,\"next_attempt_in_ms\":%lld,"
                     "\"confirmed_age_ms\":%lld}",
                 s.launch_rc_valid, s.launch_rc, (unsigned)s.launch_rc,
                 s.launch_app_id, s.launch_current_app_id,
                 test_age_ms(&s, s.launch_requested_ns),
                 test_remaining_ms(&s, s.launch_deadline_ns),
                 test_remaining_ms(&s, s.launch_next_attempt_ns),
                 test_age_ms(&s, s.launch_confirmed_ns));
    kbm_json_raw(&j, ",\"keyboard\":{\"down\":");
    test_key_list(&j, s.keys_down);
    kbm_json_raw(&j, ",\"validated\":");
    test_key_list(&j, s.keys_validated);
    kbm_json_fmt(&j, ",\"modifiers\":%u,\"accepted\":%u,\"rejected\":%u,\"age_ms\":%lld}",
                 s.modifiers, s.kb_accepted, s.kb_rejected, test_age_ms(&s, s.kb_last_ns));
    kbm_json_fmt(&j, ",\"mouse\":{\"buttons\":%d,\"last_dx\":%d,\"last_dy\":%d,\"last_wheel\":%d,"
                     "\"total_abs_dx\":%u,\"total_abs_dy\":%u,\"move_x\":%d,\"move_y\":%d,"
                     "\"lmb\":%d,\"rmb\":%d,\"wheel_validated\":%d,\"accepted\":%u,\"rejected\":%u,\"age_ms\":%lld,"
                     "\"vector_x_milli\":%d,\"vector_y_milli\":%d,\"vector_window_ms\":%d,\"vector_seq\":%u}",
                 s.mouse_buttons, s.mouse_last_dx, s.mouse_last_dy, s.mouse_last_wheel,
                 s.mouse_total_abs_dx, s.mouse_total_abs_dy, s.mouse_move_x, s.mouse_move_y,
                 s.mouse_lmb, s.mouse_rmb, s.mouse_wheel_validated,
                 s.mouse_accepted, s.mouse_rejected, test_age_ms(&s, s.mouse_last_ns),
                 s.mouse_vec_x_milli, s.mouse_vec_y_milli,
                 KBM_TEST_MOUSE_VEC_WINDOW_MS, s.mouse_vec_seq);
    kbm_json_raw(&j, ",\"health\":{\"keyboard\":");
    health_json(&j, &s.kb_health, s.now_ns);
    kbm_json_raw(&j, ",\"mouse\":");
    health_json(&j, &s.mouse_health, s.now_ns);
    kbm_json_fmt(&j, ",\"stuck_warning\":%d,\"stuck_releases\":%d}",
                 s.stuck_warning, s.stuck_releases);
    kbm_json_fmt(&j, ",\"recovery\":{\"attempts\":%d,\"max\":%d,\"cooldown_s\":%d,\"state\":",
                 s.recovery_attempts, s.recovery_max, s.recovery_cooldown_s);
    kbm_json_str(&j, s.recovery_state);
    {
        KbmLunaCompatibility compat;
        const KbmProfile *prof = api->cfg && api->rt ?
            kbm_config_profile_c(api->cfg,
                !strcmp(api->rt->profile, "ps_menu") ? "gta6" : api->rt->profile) : NULL;
        kbm_luna_classify_compatibility(api->rt ? api->rt->firmware_major : 0,
                                        api->rt ? api->rt->firmware_minor : 0,
                                        s.selected_title,
                                        api->rt ? api->rt->gta_version : "",
                                        &compat);
        kbm_json_raw(&j, "},\"autotest\":{\"category\":");
        kbm_json_str(&j, kbm_luna_autotest_category(s.stage, s.error_code));
        kbm_json_fmt(&j, ",\"steps\":[{\"id\":\"install\",\"status\":\"%s\"},"
                         "{\"id\":\"keyboard\",\"status\":\"%s\"},"
                         "{\"id\":\"mouse\",\"status\":\"%s\"},"
                         "{\"id\":\"virtual\",\"status\":\"%s\"},"
                         "{\"id\":\"physical_off\",\"status\":\"%s\"},"
                         "{\"id\":\"launch\",\"status\":\"%s\"}]}",
                     s.hub_ok ? "ok" : "pending",
                     s.keyboard_ok ? "ok" : !strcmp(s.stage, "keyboard") ? "current" : "pending",
                     s.mouse_ok ? "ok" : !strcmp(s.stage, "mouse") ? "current" : "pending",
                     s.virtual_ok ? "ok" : !strcmp(s.stage, "virtual") ? "current" : "pending",
                     s.physical_off_confirmed ? "ok" : !strcmp(s.stage, "physical_off") ? "current" : "pending",
                     !strcmp(s.stage, "launched") ? "ok" :
                     !strcmp(s.stage, "launching") || !strcmp(s.stage, "confirming") ? "current" :
                     !strcmp(s.stage, "manual_fallback") || !strcmp(s.stage, "blocked") ? "attention" : "pending");
        kbm_json_raw(&j, ",\"compatibility\":{\"firmware\":");
        if (api->rt && api->rt->firmware_major)
            kbm_json_fmt(&j, "\"%d.%02d\"", api->rt->firmware_major, api->rt->firmware_minor);
        else kbm_json_raw(&j, "\"unknown\"");
        kbm_json_raw(&j, ",\"firmware_status\":"); kbm_json_str(&j, compat.firmware_status);
        kbm_json_raw(&j, ",\"title_status\":"); kbm_json_str(&j, compat.title_status);
        kbm_json_raw(&j, ",\"gta_version\":");
        kbm_json_str(&j, api->rt && api->rt->gta_version[0] ? api->rt->gta_version : "unknown");
        kbm_json_raw(&j, ",\"raw_aim_status\":"); kbm_json_str(&j, compat.raw_aim_status);
        kbm_json_fmt(&j, ",\"kbm_fallback_allowed\":%d,\"raw_aim_hook_allowed\":%d,\"framegen_allowed\":%d",
                     compat.kbm_fallback_allowed, compat.raw_aim_hook_allowed,
                     compat.framegen_allowed);
        kbm_json_raw(&j, ",\"pkg_contract\":"); kbm_json_str(&j, compat.pkg_contract);
        kbm_json_raw(&j, ",\"readiness_message\":"); kbm_json_str(&j, compat.readiness_message);
        kbm_json_fmt(&j, ",\"loader_port\":%d", compat.loader_port);
        kbm_json_raw(&j, ",\"technical_fallback\":"); kbm_json_str(&j, compat.technical_fallback);
        kbm_json_raw(&j, "}");
        kbm_json_raw(&j, ",\"menu\":{\"hotkey\":");
        kbm_json_str(&j, kbm_menu_hotkey_code(api->cfg ? api->cfg->menu_hotkey : 0));
        kbm_json_raw(&j, ",\"language\":");
        kbm_json_str(&j, kbm_lang_code(api->cfg ? kbm_lang_effective(api->cfg, api->rt ? api->rt->sys_lang : 0) : KBM_LANG_EN));
        kbm_json_raw(&j, ",\"profile\":");
        kbm_json_str(&j, prof ? prof->id : (api->rt ? api->rt->profile : ""));
        kbm_json_fmt(&j, ",\"sens\":%d,\"raw_sens\":%d,\"raw_cm360_x10\":%d,\"shift_mode\":%d,\"analog_sat_cps\":%d,\"mouse_dpi\":%d,\"cm360_x100\":%d,\"ads_pct\":%d,\"scope_pct\":%d,\"vehicle_pct\":%d,\"yratio\":%d,\"aim_mode\":",
                     prof ? prof->sens : 0, prof ? prof->raw_sens : 0,
                     prof ? prof->raw_cm360_x10 : 0, prof ? prof->shift_mode : 1,
                     prof ? prof->analog_sat_cps : 3000, prof ? prof->mouse_dpi : 0,
                     prof ? prof->raw_cm360_x10 * 10 : 0,
                     prof ? prof->ads_pct : 0, prof ? prof->scope_pct : 100,
                     prof ? prof->vehicle_pct : 100, prof ? prof->yratio : 0);
        kbm_json_str(&j, api->rt && api->rt->aim_mode[0] ? api->rt->aim_mode : "analog_raw_not_active");
        kbm_json_raw(&j, ",\"aim_reason\":");
        kbm_json_str(&j, api->rt && api->rt->aim_reason[0] ? api->rt->aim_reason : "aguardando");
        kbm_json_raw(&j, ",\"aim_label\":");
        kbm_json_str(&j, api->rt && api->rt->aim_label[0] ? api->rt->aim_label : "Mira 1:1 INATIVA");
        kbm_json_fmt(&j, ",\"paused\":%d,\"dpi_informed\":%d", api->rt ? api->rt->paused : 0,
                     prof ? prof->mouse_dpi : 0);
        kbm_json_fmt(&j, ",\"raw_active\":%d,\"settings_open\":%d,\"anti_jitter\":%d,\"y_stabilize\":%d,\"mouse_bias_x_milli\":%d,\"mouse_bias_y_milli\":%d,\"mouse_noise_milli\":%d,\"mouse_jitter_state\":",
                     api->rt ? api->rt->raw_active : 0,
                     api->rt ? api->rt->settings_open : 0,
                     prof ? prof->anti_jitter : 0, prof ? prof->y_stabilize : 0,
                     prof ? prof->mouse_bias_x_milli : 0, prof ? prof->mouse_bias_y_milli : 0,
                     prof ? prof->mouse_noise_milli : 0);
        kbm_json_str(&j, api->rt && api->rt->mouse_jitter_state[0] ? api->rt->mouse_jitter_state : "stable");
        kbm_json_fmt(&j, ",\"mouse_deadband_milli\":%d,\"mouse_noise_ema_milli\":%d,\"mouse_oscillations\":%u,\"mouse_calib_state\":",
                     api->rt ? api->rt->mouse_deadband_milli : 0,
                     api->rt ? api->rt->mouse_noise_ema_milli : 0,
                     api->rt ? api->rt->mouse_oscillations : 0);
        kbm_json_str(&j, api->rt && api->rt->mouse_calib_state[0] ? api->rt->mouse_calib_state : "idle");
        kbm_json_raw(&j, "}");
    }
    kbm_json_raw(&j, ",\"input\":{\"profile\":");
    kbm_json_str(&j, api->rt ? api->rt->profile : "");
    kbm_json_raw(&j, ",\"layer_name\":");
    kbm_json_str(&j, api->rt && api->rt->layer_name[0] ? api->rt->layer_name : "foot");
    kbm_json_fmt(&j, ",\"layer\":%d,\"auto_layer\":%d,\"overlay\":%d,\"pointer_mode\":%d,"
                     "\"move_x\":%d,\"move_y\":%d,\"lx\":%d,\"ly\":%d,\"rx\":%d,\"ry\":%d,\"buttons\":%u,"
                     "\"gta6_vehicle\":%d",
                 api->rt ? api->rt->layer : 0, api->rt ? api->rt->auto_layer : 0,
                 api->rt ? api->rt->overlay : 0, api->rt ? api->rt->pointer_mode : 0,
                 api->rt ? api->rt->move_x : 0, api->rt ? api->rt->move_y : 0,
                 api->rt ? api->rt->lx : 128, api->rt ? api->rt->ly : 128,
                 api->rt ? api->rt->rx : 128, api->rt ? api->rt->ry : 128,
                 api->rt ? api->rt->buttons : 0, api->rt ? api->rt->gta6_vehicle : -1);
    kbm_json_fmt(&j, ",\"gta6_class\":\"%08x\",\"gta6_in_menu\":%d,\"gta6_learned_layer\":%d,\"gta6_read_age_ms\":%d,\"manual_layer\":%d,\"gta6_state\":",
                 api->rt ? api->rt->gta6_class : 0, api->rt ? api->rt->gta6_in_menu : -1,
                 api->rt ? api->rt->gta6_learned_layer : -1,
                 api->rt ? api->rt->gta6_read_age_ms : -1,
                 api->rt ? api->rt->manual_layer : 0);
    kbm_json_str(&j, api->rt && api->rt->gta6[0] ? api->rt->gta6 : "off");
    kbm_json_raw(&j, ",\"detection_mode\":");
    kbm_json_str(&j, api->rt && api->rt->detection_mode[0] ? api->rt->detection_mode : "unknown");
    kbm_json_raw(&j, ",\"ctx_context\":");
    kbm_json_str(&j, api->rt && api->rt->ctx_context[0] ? api->rt->ctx_context : "unknown");
    kbm_json_raw(&j, ",\"ctx_source\":");
    kbm_json_str(&j, api->rt && api->rt->ctx_source[0] ? api->rt->ctx_source : "none");
    kbm_json_raw(&j, ",\"ctx_reason\":");
    kbm_json_str(&j, api->rt && api->rt->ctx_reason[0] ? api->rt->ctx_reason : "unknown");
    kbm_json_fmt(&j, ",\"ctx_confidence\":%d,\"ctx_pin_layer\":%d,\"ctx_transitions\":%u,\"ctx_flicker\":%u",
                 api->rt ? api->rt->ctx_confidence : 0,
                 api->rt ? api->rt->ctx_pin_layer : -1,
                 api->rt ? api->rt->ctx_transitions : 0,
                 api->rt ? api->rt->ctx_flicker : 0);
    kbm_json_raw(&j, ",\"input_repair\":");
    kbm_json_str(&j, api->rt ? api->rt->input_repair : "");
    kbm_json_raw(&j, ",\"layer_reason\":");
    kbm_json_str(&j, api->rt && api->rt->layer_reason[0] ? api->rt->layer_reason : "unknown");
    kbm_json_fmt(&j, ",\"layer_seq\":%u,\"ads_active\":%d,\"aiming\":%d,\"menu_mode\":%d,"
                     "\"weapon_wheel\":%d,\"stick_mode\":%d}",
                 api->rt ? api->rt->layer_seq : 0,
                 api->rt ? api->rt->ads_active : 0, api->rt ? api->rt->ads_active : 0,
                 api->rt ? api->rt->menu_mode : 0, api->rt ? api->rt->weapon_wheel : 0,
                 api->rt ? api->rt->stick_mode : 0);
    /* v22 HID mouse diagnostics + cave telemetry: stable field names for
     * the /test page. Values come from the bridge snapshot; when no mouse
     * worker published yet, present=0 and the numbers are zero/unknown,
     * never invented. */
    kbm_json_fmt(&j, ",\"hid\":{\"present\":%d,\"vid\":\"%04x\",\"pid\":\"%04x\",\"vid_pid\":\"%04x:%04x\","
                     "\"protocol\":%d,\"protocol_name\":",
                 s.hid.present, s.hid.vid, s.hid.pid, s.hid.vid, s.hid.pid, s.hid.protocol);
    kbm_json_str(&j, s.hid.protocol_name[0] ? s.hid.protocol_name :
                     s.hid.protocol == 1 ? "report" : s.hid.protocol == 0 ? "boot" : "unknown");
    kbm_json_fmt(&j, ",\"bits_x\":%d,\"bits_y\":%d,\"xy_bits\":%d,\"hid_xy_bits\":%d,"
                     "\"b_interval\":%d,\"b_interval_ms\":%d,\"bInterval_ms\":%d,\"usb_speed\":%d,\"interval_us\":%d,\"nominal_hz\":%d,"
                     "\"max_packet\":%d,\"req_len\":%d,\"max_abs_dx\":%d,\"max_abs_dy\":%d,"
                     "\"max_dx\":%d,\"max_dy\":%d,\"clip_127_hits\":%u,\"boot_clip_127_hits\":%u,"
                     "\"polling_hz\":%d,\"poll_hz_est\":%d,\"gap_us_p50\":%u,\"gap_us_p95\":%u,"
                     "\"gap_us_max\":%u,\"max_batch\":%u,\"reports\":%u,\"fallback_reason\":",
                 s.hid.bits_x, s.hid.bits_y, s.hid.xy_bits, s.hid.xy_bits,
                 s.hid.b_interval, s.hid.b_interval_ms, s.hid.b_interval_ms, s.hid.usb_speed, s.hid.interval_us, s.hid.nominal_hz,
                 s.hid.max_packet, s.hid.req_len, s.hid.max_abs_dx, s.hid.max_abs_dy,
                 s.hid.max_abs_dx, s.hid.max_abs_dy, s.hid.clip_127_hits,
                 s.hid.clip_127_hits, s.hid.polling_hz, s.hid.polling_hz,
                 s.hid.gap_us_p50, s.hid.gap_us_p95, s.hid.gap_us_max,
                 s.hid.max_batch, s.hid.reports);
    kbm_json_str(&j, s.hid.fallback_reason);
    {   /* Gate1 B4: Boot protocol clips deltas at +-127: flicks lose
         * counts. Warn loudly instead of a silent counter. */
        int boot = s.hid.protocol == 0 || !strcmp(s.hid.protocol_name, "boot");
        int warn = boot && s.hid.clip_127_hits > 0;
        kbm_json_fmt(&j, ",\"boot_clip_warning\":%d,\"boot_clip_warning_pt\":", warn);
        kbm_json_str(&j, warn
            ? "AVISO: mouse em protocolo Boot cortando em +-127 (clip_127): flick perde movimento. Use Report Protocol se o mouse tiver, ou reduza o DPI."
            : "");
    }
    kbm_json_fmt(&j, "},\"cave\":{\"frame_hits\":%u,\"frame_hits_rate_hz_x10\":%d,"
                     "\"camtime_ms\":%u,\"camtime_valid\":%d,\"cave_last_time_ms\":%u,"
                     "\"hook_live\":%d,\"zoom_x_milli\":%d,\"zoom_y_milli\":%d,\"zoom_valid\":%d,"
                     "\"zoom_age_ms\":%d,\"zoom_usable\":%d,\"zoom_scale_x_milli\":%d,"
                     "\"zoom_scale_y_milli\":%d,\"zoom_user_pct\":%d,\"zoom_context\":\"%s\","
                     "\"zoom_source\":\"%s\",\"zoom_reason\":\"%s\"}",
                 s.cave.frame_hits, s.cave.frame_hits_rate_hz_x10,
                 s.cave.camtime_ms, s.cave.camtime_valid,
                 s.cave.cave_last_time_ms, s.cave.hook_live,
                 s.cave.zoom_x_milli, s.cave.zoom_y_milli, s.cave.zoom_valid,
                 s.cave.zoom_age_ms, s.cave.zoom_usable,
                 s.cave.zoom_scale_x_milli, s.cave.zoom_scale_y_milli,
                 s.cave.zoom_user_pct ? s.cave.zoom_user_pct : 100,
                 s.cave.zoom_context[0] ? s.cave.zoom_context : "hip",
                 s.cave.zoom_source[0] ? s.cave.zoom_source : "fallback",
                 s.cave.zoom_reason[0] ? s.cave.zoom_reason : "no_sample");
    kbm_json_raw(&j, ",\"devices\":[");
    int first = 1;
    for (int i = 0; i < KBM_TEST_MAX_DEVICES; ++i) {
        const KbmTestDevice *d = &s.devices[i];
        if (!d->active) continue;
        if (!first) kbm_json_raw(&j, ",");
        first = 0;
        kbm_json_raw(&j, "{\"path\":"); kbm_json_str(&j, d->path);
        kbm_json_fmt(&j, ",\"vid\":\"%04x\",\"pid\":\"%04x\",\"keyboard_iface\":%d,\"keyboard_ep\":%d,"
                         "\"mouse_iface\":%d,\"mouse_ep\":%d,\"candidates\":%d,\"useful\":%d,\"ignored\":%d,"
                         "\"inventory_flags\":%d,\"keyboard_score\":%d,\"mouse_score\":%d}",
                     d->vid, d->pid, d->keyboard_iface, d->keyboard_ep, d->mouse_iface, d->mouse_ep,
                     d->candidate_count, d->useful_count, d->ignored_count, d->inventory_flags,
                     d->best_keyboard_score, d->best_mouse_score);
    }
    kbm_json_raw(&j, "]}");
    return j.overflow ? -1 : (int)j.len;
}

static int reply(char *out, size_t n, int ok, const char *msg, const char *extra_k, const char *extra_v) {
    KbmJson j; kbm_json_init(&j, out, n);
    kbm_json_fmt(&j, "{\"ok\":%s", ok ? "true" : "false");
    if (msg) { kbm_json_raw(&j, ok ? ",\"message\":" : ",\"error\":"); kbm_json_str(&j, msg); }
    if (extra_k && extra_v) { kbm_json_raw(&j, ",\""); kbm_json_raw(&j, extra_k); kbm_json_raw(&j, "\":"); kbm_json_str(&j, extra_v); }
    kbm_json_raw(&j, "}");
    return ok ? 200 : 400;
}

static int get_int(const KbmQuery *q, const char *k, int *v) {
    const char *s = kbm_query_get(q, k);
    if (!s || !*s) return 0;
    char *end; errno = 0; long x = strtol(s, &end, 10);
    if (*end || errno == ERANGE || x < -1000000L || x > 1000000L) return 0;
    *v = (int)x;
    return 1;
}

/* ---- v22 /api/hud_state --------------------------------------------------
 * Context legend for the /hud second screen. "layer" carries the context
 * name the page switches on (foot/car/moto/bike/air/passenger/ps_menu/
 * menu/f7); "layer_name" is the underlying vehicle layer and "layer_id"
 * its numeric id. Actions/remaps reflect the live profile binds, so a
 * remap in the settings page shows up here without a restart. */
static const char *hud_layer_name(int layer) { return kbm_layer_name(layer); }
static int hud_layer_id(const char *name, int fallback) {
    int l = kbm_layer_from_name(name);
    return l >= 0 && l != KBM_LAYER_BOTH ? l : fallback;
}
static int hud_ctx_match(const KbmAction *a, int ctx_layer) {
    /* Gate2: moto inherits the vehicle table (horn/lights/radio/...),
     * passenger inherits only both+passenger (never driver W/S).
     * No cross-context fallback: a foot-only RMB aim must never be
     * advertised in a car/passenger HUD where it is dead. */
    return a->layer == ctx_layer || a->layer == KBM_LAYER_BOTH ||
           ((ctx_layer == KBM_LAYER_MOTO || ctx_layer == KBM_LAYER_BOAT) &&
            a->layer == KBM_LAYER_VEHICLE);
}
static const KbmAction *hud_find_action(const KbmProfile *p, int ctx_layer,
                                        const char *const *ids, int n_ids) {
    if (!p) return NULL;
    for (int k = 0; k < n_ids; ++k)
        for (int i = 0; i < p->n; ++i) {
            const KbmAction *a = &p->a[i];
            if (strcmp(a->id, ids[k])) continue;
            if (!hud_ctx_match(a, ctx_layer)) continue;
            if (a->key[0] || a->key[1]) return a;
        }
    return NULL;
}
static const char *hud_first_key(const KbmAction *a) {
    if (!a) return NULL;
    uint8_t code = a->key[0] ? a->key[0] : a->key[1];
    return code ? kbm_key_name(code) : NULL;
}

int kbm_api_hud_state_json(KbmApi *api, char *buf, size_t n) {
    KbmJson j; kbm_json_init(&j, buf, n);
    if (!api || !api->rt || !api->cfg) {
        kbm_json_raw(&j, "{\"ok\":false,\"error\":\"hud state not available\"}");
        return j.overflow ? -1 : (int)j.len;
    }
    if (api->lock) api->lock(api->user);
    const KbmRuntime *r = api->rt;
    int layer_id = hud_layer_id(r->layer_name, r->layer);
    if (r->overlay) layer_id = hud_layer_id(r->layer_name, r->layer);
    const char *layer_name = r->overlay ? "ps_menu" : hud_layer_name(layer_id);
    int menu = r->menu_mode || r->gta6_in_menu == 1;
    const char *context = r->overlay ? "ps_menu" :
                          r->stick_mode ? "f7" :
                          r->pointer_mode ? "ps_menu" :
                          menu ? "menu" : layer_name;
    /* v32: detected menu shows the real map layer actions; ps_menu/f7
     * keep the foot legend. */
    int ctx_layer = !strcmp(context, "ps_menu") || !strcmp(context, "f7")
                        ? KBM_LAYER_FOOT
                    : !strcmp(context, "menu") ? KBM_LAYER_MAP : layer_id;
    const KbmProfile *prof = kbm_config_profile_c(api->cfg,
        !strcmp(r->profile, "ps_menu") && strcmp(context, "ps_menu") ? "gta6" : r->profile);
    if (!prof) prof = kbm_config_profile_c(api->cfg, "gta6");
    if (!prof && api->cfg->n_profiles > 0) prof = &api->cfg->p[0];

    kbm_json_raw(&j, "{\"ok\":true,\"version\":");
    kbm_json_str(&j, r->version ? r->version : "?");
    kbm_json_raw(&j, ",\"layer\":"); kbm_json_str(&j, context);
    kbm_json_raw(&j, ",\"context\":"); kbm_json_str(&j, context);
    kbm_json_raw(&j, ",\"layer_name\":"); kbm_json_str(&j, layer_name);
    kbm_json_fmt(&j, ",\"layer_id\":%d,\"manual_layer\":%d,\"manual\":%d,\"auto_layer\":%d,"
                     "\"in_vehicle\":%d,\"vehicle_class\":\"%08x\",\"aiming\":%d,\"ads_active\":%d,"
                     "\"in_vehicle_known\":%d,\"menu\":%d,\"menu_mode\":%d,\"gta6_in_menu\":%d,\"stick_mode\":%d,"
                     "\"pointer_mode\":%d,\"overlay\":%d,\"weapon_wheel\":%d,\"raw_active\":%d,",
                 layer_id, r->manual_layer, r->manual_layer, r->auto_layer,
                 r->gta6_vehicle == 1 ? 1 : 0, r->gta6_class, r->ads_active, r->ads_active,
                 r->gta6_vehicle >= 0 ? 1 : 0,
                 menu, r->menu_mode, r->gta6_in_menu, r->stick_mode,
                 r->pointer_mode, r->overlay, r->weapon_wheel, r->raw_active);
    kbm_json_raw(&j, "\"ctx_context\":"); kbm_json_str(&j, r->ctx_context[0] ? r->ctx_context : "unknown");
    kbm_json_raw(&j, ",\"ctx_source\":"); kbm_json_str(&j, r->ctx_source[0] ? r->ctx_source : "none");
    kbm_json_raw(&j, ",\"ctx_reason\":"); kbm_json_str(&j, r->ctx_reason[0] ? r->ctx_reason : "unknown");
    kbm_json_fmt(&j, ",\"ctx_confidence\":%d,\"ctx_pin_layer\":%d,\"ctx_transitions\":%u,\"ctx_flicker\":%u,",
                 r->ctx_confidence, r->ctx_pin_layer, r->ctx_transitions, r->ctx_flicker);
    kbm_json_raw(&j, "\"aim_mode\":");
    kbm_json_str(&j, r->aim_mode[0] ? r->aim_mode : "analog_raw_not_active");
    kbm_json_raw(&j, ",\"aim_reason\":");
    kbm_json_str(&j, r->aim_reason[0] ? r->aim_reason : "aguardando");
    kbm_json_raw(&j, ",\"aim_label\":");
    kbm_json_str(&j, r->aim_label[0] ? r->aim_label : "Mira 1:1 INATIVA");
    kbm_json_fmt(&j, ",\"paused\":%d,\"mouse_dpi\":%d,\"dpi_informed\":%d,"
                     "\"raw_cm360_x10\":%d,\"sens\":%d,\"analog_sat_cps\":%d",
                 r->paused, prof ? prof->mouse_dpi : 0, prof ? prof->mouse_dpi : 0,
                 prof ? prof->raw_cm360_x10 : 250, prof ? prof->sens : 16,
                 prof ? prof->analog_sat_cps : 3000);
    kbm_json_fmt(&j, ",\"ads_pct\":%d,\"scope_pct\":%d,\"vehicle_pct\":%d,\"yratio\":%d,"
                     "\"zoom_x_milli\":%d,\"zoom_y_milli\":%d,\"zoom_valid\":%d,\"zoom_usable\":%d,"
                     "\"zoom_scale_x_milli\":%d,\"zoom_scale_y_milli\":%d,\"zoom_user_pct\":%d,\"zoom_context\":",
                 prof ? prof->ads_pct : 100, prof ? prof->scope_pct : 100,
                 prof ? prof->vehicle_pct : 100, prof ? prof->yratio : 100,
                 r->zoom_x_milli, r->zoom_y_milli, r->zoom_valid, r->zoom_usable,
                 r->zoom_scale_x_milli, r->zoom_scale_y_milli,
                 r->zoom_user_pct ? r->zoom_user_pct : 100);
    kbm_json_str(&j, r->zoom_context[0] ? r->zoom_context : "hip");
    kbm_json_raw(&j, ",\"zoom_source\":"); kbm_json_str(&j, r->zoom_source[0] ? r->zoom_source : "fallback");
    kbm_json_raw(&j, ",\"zoom_reason\":"); kbm_json_str(&j, r->zoom_reason[0] ? r->zoom_reason : "no_sample");
    kbm_json_raw(&j, ",\"profile\":"); kbm_json_str(&j, prof ? prof->id : r->profile);
    kbm_json_raw(&j, ",\"title\":"); kbm_json_str(&j, r->title);
    kbm_json_raw(&j, ",\"detection_mode\":");
    kbm_json_str(&j, r->detection_mode[0] ? r->detection_mode : "unknown");
    kbm_json_raw(&j, ",\"layer_reason\":");
    kbm_json_str(&j, r->layer_reason[0] ? r->layer_reason : "unknown");

    /* Context actions with live keys (remaps included). */
    kbm_json_raw(&j, ",\"actions\":[");
    int first = 1, emitted = 0;
    if (prof) {
        for (int i = 0; i < prof->n && emitted < 64; ++i) {
            const KbmAction *a = &prof->a[i];
            if (!hud_ctx_match(a, ctx_layer)) continue;
            if ((ctx_layer == KBM_LAYER_MOTO || ctx_layer == KBM_LAYER_BOAT) &&
                a->layer == KBM_LAYER_VEHICLE) {
                int overridden = 0;
                for (int m = 0; m < prof->n && !overridden; ++m) {
                    const KbmAction *ma = &prof->a[m];
                    if (ma->layer != ctx_layer) continue;
                    for (int s3 = 0; s3 < 2; ++s3)
                        if (ma->key[s3] && (ma->key[s3] == a->key[0] || ma->key[s3] == a->key[1]))
                            overridden = 1;
                }
                if (overridden) continue;
            }
            if (!a->key[0] && !a->key[1]) continue;
            if (!first) kbm_json_raw(&j, ",");
            first = 0; ++emitted;
            kbm_json_raw(&j, "{\"id\":"); kbm_json_str(&j, a->id);
            kbm_json_raw(&j, ",\"action\":"); kbm_json_str(&j, a->id);
            kbm_json_raw(&j, ",\"label\":"); kbm_json_str(&j, a->label ? a->label : a->id);
            kbm_json_raw(&j, ",\"label_en\":"); kbm_json_str(&j, a->label_en ? a->label_en : a->id);
            kbm_json_fmt(&j, ",\"layer\":%d,\"mod\":%d,\"inherited\":%d,\"layer_name\":",
                         a->layer, a->mod,
                         a->layer != ctx_layer && a->layer != KBM_LAYER_BOTH ? 1 : 0);
            kbm_json_str(&j, a->layer == KBM_LAYER_BOTH ? "both" : hud_layer_name(a->layer));
            kbm_json_raw(&j, ",\"key\":");
            const char *fk = hud_first_key(a);
            if (fk && a->mod) {
                char kb[40];
                snprintf(kb, sizeof(kb), "%s+%s",
                         a->mod == KBM_MOD_CTRL ? "CTRL" : "SHIFT", fk);
                kbm_json_str(&j, kb);
            } else kbm_json_str(&j, fk ? fk : "");
            kbm_json_raw(&j, ",\"keys\":[");
            for (int s2 = 0; s2 < 2; ++s2) {
                if (s2) kbm_json_raw(&j, ",");
                const char *kn = a->key[s2] ? kbm_key_name(a->key[s2]) : NULL;
                kbm_json_str(&j, kn ? kn : "");
            }
            kbm_json_raw(&j, "]}");
        }
    }
    kbm_json_raw(&j, "]");

    /* Alias map the /hud page consumes (action -> key), resolved from the
     * same live binds; aliases with no bound action are omitted so the
     * page keeps its documented default instead of showing a wrong key. */
    static const struct { const char *alias; const char *ids[5]; } ALIASES[] = {
        {"sprint", {"run", "bike_sprint", "moto_sprint", NULL, NULL}},
        {"jump", {"jump", "bike_hop", "bike_jump", NULL, NULL}},
        {"interact", {"interact", "air_interact", NULL, NULL, NULL}},
        {"vehicle", {"vehicle", NULL, NULL, NULL, NULL}},
        {"fire", {"fire", "veh_fire", "bike_fire", "air_fire", "pass_fire"}},
        {"aim", {"aim", "pass_aim", "veh_aim", NULL, NULL}},
        {"wheel", {"holster", "veh_holster", "bike_holster", "air_holster", "moto_holster"}},
        {"scroll", {"weapon_next", NULL, NULL, NULL, NULL}},
        {"reload", {"reload", "pass_reload", NULL, NULL, NULL}},
        {"melee", {"melee", "veh_melee", "bike_melee", NULL, NULL}},
        {"crouch", {"crouch", "duck", "pass_duck", NULL, NULL}},
        {"duck", {"duck", "pass_duck", "crouch", NULL, NULL}},
        {"talk", {"talk", "veh_talk", NULL, NULL, NULL}},
        {"map", {"map", NULL, NULL, NULL, NULL}},
        {"dpad_right", {"dpad_right", NULL, NULL, NULL, NULL}},
        {"veh_accel", {"veh_accel", "moto_accel", "bike_pedal", "air_throttle", NULL}},
        {"veh_brake", {"veh_brake", "moto_brake", "bike_brake", "air_brake", NULL}},
        {"handbrake", {"veh_handbrake", "moto_handbrake", NULL, NULL, NULL}},
        {"veh_fire", {"veh_fire", "moto_fire", "bike_fire", "air_fire", "fire"}},
        {"veh_weapon", {"veh_weapon", "pass_weapon", "veh_melee", "reload", NULL}},
        {"horn", {"veh_horn", "moto_horn", "bike_bell", NULL, NULL}},
        {"lights", {"veh_lights", "moto_lights", NULL, NULL, NULL}},
        {"moto_lean_fwd", {"moto_lean_fwd", "moto_tuck", "moto_lean", NULL, NULL}},
        {"moto_lean_back", {"moto_lean_back", "bike_lean_back", NULL, NULL, NULL}},
        {"bike_pedal", {"bike_pedal", NULL, NULL, NULL, NULL}},
        {"bike_brake", {"bike_brake", NULL, NULL, NULL, NULL}},
        {"bike_sprint", {"bike_sprint", NULL, NULL, NULL, NULL}},
        {"bike_jump", {"bike_hop", "bike_jump", NULL, NULL, NULL}},
        {"air_throttle", {"air_throttle", NULL, NULL, NULL, NULL}},
        {"air_brake", {"air_brake", NULL, NULL, NULL, NULL}},
        {"air_fire", {"air_fire", "veh_fire", NULL, NULL, NULL}},
        {"confirm", {"accept", NULL, NULL, NULL, NULL}},
        {"back", {"back", NULL, NULL, NULL, NULL}},
        {"cover", {"cover", NULL, NULL, NULL, NULL}},
        {"swim_surface", {"swim_surface", NULL, NULL, NULL, NULL}},
        {"swim_dive", {"swim_dive", NULL, NULL, NULL, NULL}},
        {"para_deploy", {"para_deploy", NULL, NULL, NULL, NULL}},
        {"para_cut", {"para_cut", NULL, NULL, NULL, NULL}},
        {"boat_accel", {"boat_accel", NULL, NULL, NULL, NULL}},
        {"map_index", {"map_index", "map_nav_right", NULL, NULL, NULL}},
        {"map_waypoint", {"map_waypoint", NULL, NULL, NULL, NULL}},
        {"character_switch", {"character_switch", NULL, NULL, NULL, NULL}},
    };
    kbm_json_raw(&j, ",\"remaps\":{");
    first = 1;
    for (size_t k = 0; k < sizeof(ALIASES) / sizeof(ALIASES[0]); ++k) {
        int n_ids = 0;
        while (n_ids < 5 && ALIASES[k].ids[n_ids]) ++n_ids;
        const KbmAction *a = hud_find_action(prof, ctx_layer, ALIASES[k].ids, n_ids);
        const char *key = hud_first_key(a);
        if (!key) continue;
        if (!first) kbm_json_raw(&j, ",");
        first = 0;
        kbm_json_str(&j, ALIASES[k].alias);
        kbm_json_raw(&j, ":");
        kbm_json_str(&j, key);
    }
    /* Paired aliases: steering / radio / air yaw as "A / D" style values. */
    {
        static const struct { const char *alias, *l, *r; } PAIRS[] = {
            {"steer", "move_left", "move_right"},
            {"radio", "veh_radio_prev", "veh_radio_next"},
            {"air_yaw", "air_yaw_left", "air_yaw_right"},
            {"air_pitch", "air_pitch_down", "air_pitch_up"},
        };
        for (size_t k = 0; k < sizeof(PAIRS) / sizeof(PAIRS[0]); ++k) {
            const char *lids[1] = {PAIRS[k].l}, *rids[1] = {PAIRS[k].r};
            const char *lk = hud_first_key(hud_find_action(prof, ctx_layer, lids, 1));
            const char *rk = hud_first_key(hud_find_action(prof, ctx_layer, rids, 1));
            if (!lk && !rk) continue;
            char pair[64];
            snprintf(pair, sizeof(pair), "%s / %s", lk ? lk : "?", rk ? rk : "?");
            if (!first) kbm_json_raw(&j, ",");
            first = 0;
            kbm_json_str(&j, PAIRS[k].alias);
            kbm_json_raw(&j, ":");
            kbm_json_str(&j, pair);
        }
    }
    kbm_json_raw(&j, "}");

    /* In-game settings checklist (once, in the game's own menu; the save
     * is never edited). Mirrors the /hud page list. */
    /* Gate1 checklist split by aim state (video evidence: sens 14,
     * acceleration 0, Aggressive curve 4/4 = fallback nearly stops at
     * partial deflection and spins at the edge). Raw ignores game
     * sens/accel/curve; the analog fallback needs the opposite accel. */
    kbm_json_raw(&j, ",\"checklist\":["
        "{\"id\":\"control_scheme\",\"label\":\"Control Scheme\",\"value\":\"Default\"},"
        "{\"id\":\"targeting_mode\",\"label\":\"Targeting Mode\",\"value\":\"Free Aim\"},"
        "{\"id\":\"aim_assist\",\"label\":\"Aim Assist Strength\",\"value\":\"0\"},"
        "{\"id\":\"shooting_assist\",\"label\":\"Shooting Assist\",\"value\":\"Off\"},"
        "{\"id\":\"driveby_assist\",\"label\":\"Drive-By Assist\",\"value\":\"Off\"},"
        "{\"id\":\"aim_curve\",\"label\":\"Aim Response Curve\",\"value\":\"Linear (nunca Agressiva)\",\"raw_value\":\"Linear\",\"fallback_value\":\"Linear (nunca Agressiva)\"},"
        "{\"id\":\"look_accel\",\"label\":\"Look/Aim Acceleration\",\"value\":\"raw 0 / fallback maximo\",\"raw_value\":\"0\",\"fallback_value\":\"maximo\"},"
        "{\"id\":\"look_sens\",\"label\":\"Sensibilidade visao/mira H/V\",\"value\":\"raw nao usa / fallback maxima\",\"raw_value\":\"nao usa (25 cm/360)\",\"fallback_value\":\"maxima\"},"
        "{\"id\":\"deadzone\",\"label\":\"Right Stick Deadzone\",\"value\":\"minimo (sem drift)\"},"
        "{\"id\":\"motion_blur\",\"label\":\"Motion Blur\",\"value\":\"0\"},"
        "{\"id\":\"camera_shake\",\"label\":\"Camera Shake\",\"value\":\"Off\"}]");
    /* Exp1 toast icon (iconUri): no proven notification-icon API exists in
     * this codebase, so this stays fail-closed diagnostic only. Context
     * toasts use the existing text notify path. */
    kbm_json_raw(&j, ",\"toast_icon\":{\"supported\":0,\"icon_uri\":null,"
                     "\"reason\":\"iconUri nao provado no FW 14.23; toast de contexto usa notify de texto existente\"}");
    kbm_json_raw(&j, "}");
    if (api->lock) api->unlock(api->user);
    return j.overflow ? -1 : (int)j.len;
}


int kbm_api_prompt_icons_json(KbmApi *api, char *buf, size_t n) {
    if (!api || !api->cfg || !buf || n < 64) return -1;
    if (api->lock) api->lock(api->user);
    /* v24: wire the evidence the runtime really has (title, decoded
     * firmware, GTA hook state -> version by camera-code match). The v23
     * version filled only title_id and hardcoded the rest unknown while
     * the docs claimed automatic collection. Items no code collects stay
     * -1 and are reported as missing, with the reason, in summary_pt. */
    KbmPromptEvidence ev;
    kbm_prompt_icons_collect(&ev,
        api->rt ? api->rt->title : "",
        api->rt ? api->rt->firmware_major : 0,
        api->rt ? api->rt->firmware_minor : 0,
        api->rt ? api->rt->gta6 : "");
    /* v25: three evidence items are now real, with provenance:
     * user_approved = the persistent toggle itself; backup_verified =
     * Miguel's explicit confirmation in UI/API (attestation, the runtime
     * cannot verify a save); kill_switch_ready = OFF toggle + Ctrl+Alt+I
     * + reboot revert are implemented in this build. Prompt signal and
     * unique signature are still NOT collected (-1). */
    ev.user_approved = api->cfg->prompt_icons_enabled ? 1 : 0;
    ev.backup_verified = api->cfg->prompt_icons_backup_confirmed ? 1 : 0;
    ev.kill_switch_ready = 1;
    KbmV25Classification v25cls = kbm_v25_classify(ev.title_id, ev.game_version, ev.firmware);
    KbmV25GateInput v25in = { api->cfg->prompt_icons_enabled,
        api->cfg->prompt_icons_experimental, ev.prompt_signal_ok,
        ev.signature_unique, ev.backup_verified, ev.kill_switch_ready,
        0, /* renderer_ready: no proven in-game renderer yet */
        -1, -1, -1 /* stack_ok/expected_bytes_ok/writable_ok: not collected */ };
    char v25key[160];
    if (kbm_v25_profile_key(v25key, sizeof v25key, ev.firmware, ev.title_id,
                            ev.game_version, "", "") < 0)
        v25key[0] = 0;
    KbmV25Decision v25d = kbm_v25_decide(&v25cls, &v25in);
    size_t v25_profiles = 0; (void)kbm_v25_profiles(&v25_profiles);
    int mode=api->cfg->prompt_icons_mode, stage=api->cfg->prompt_icons_stage;
    KbmPromptDecision d=kbm_prompt_icons_decide((KbmPromptMode)mode,(KbmPromptStage)stage,&ev);
    KbmPromptCard card=kbm_prompt_icons_card((KbmPromptMode)mode,(KbmPromptStage)stage,&ev,0);
    char summary[512];
    if (kbm_prompt_icons_summary_pt(&ev, summary, sizeof summary) < 0)
        summary[0] = 0;
    char fw[16];
    if (ev.firmware)
        snprintf(fw, sizeof fw, "%d.%02d",
                 api->rt ? api->rt->firmware_major : 0,
                 api->rt ? api->rt->firmware_minor : 0);
    else
        snprintf(fw, sizeof fw, "unknown");
    size_t v24_actions=0; (void)kbm_v24_actions(&v24_actions);
    KbmV24Gate v24g={ev.title_id,ev.game_version,ev.firmware,ev.signature_unique,
      ev.prompt_signal_ok,ev.backup_verified,ev.user_approved,ev.kill_switch_ready,0}; /* rollback v23: arquivo preservado na VM, nao provado no console */
    KbmV24GateDecision v24d=kbm_v24_gate_decide(&v24g);
    /* v28: real collection session summary (coverage, wizard scene,
     * text_prot, resumed/persisted, shadow counters). would_show
     * stays keep until a tuple is proven on the console. */
    KbmExfProvenance exf = kbm_exf_provenance_default();
    KbmV28Summary exf_sum;
    memset(&exf_sum, 0, sizeof exf_sum);
    exf_sum.scene = KBM_EXF_SCENE_N;
    snprintf(exf_sum.text_prot, sizeof exf_sum.text_prot, "unknown");
    snprintf(exf_sum.shadow.last_reason,
             sizeof exf_sum.shadow.last_reason, "not_collected");
    snprintf(exf_sum.shadow.last_source,
             sizeof exf_sum.shadow.last_source, "none");
    if (api->exf_summary) api->exf_summary(api->user, &exf_sum);
    exf.coverage = exf_sum.coverage;
    exf.text_prot = exf_sum.text_prot;
    if (exf_sum.captures_accepted)
        exf.would_reason = exf_sum.shadow.last_reason;
    const char *exf_provenance = exf_sum.resumed
        ? "resumed_from_disk_collecting"
        : exf_sum.captures_accepted ? "collecting_on_console"
                                    : "not_collected_yet";
    /* No prompt signal collected yet: triangle stays ambiguous, no F claim. */
    const KbmV24Action *tri_f = ev.prompt_signal_ok == 1
        ? kbm_v24_resolve_prompt(KBM_V24_CTX_FOOT,"triangle","vehicle_enter_exit") : NULL;
    /* v31: full compatibility matrix + discrete firmware + coverage.
     * Classification display only; the v25 gate above still decides
     * activation, and v31 never loosens it (known = exact proven
     * combo, everything else collect-only). */
    KbmV31Classification v31cls =
        kbm_v31_classify(ev.title_id, ev.game_version, ev.firmware);
    size_t v31_rows = 0; (void)kbm_v31_matrix(&v31_rows);
    KbmV31Coverage v31cov = kbm_v31_action_coverage();
    char v31key[256]; int v31key_complete = 0;
    KbmV31GateInput v31in = { api->cfg->prompt_icons_enabled,
        api->cfg->prompt_icons_experimental, ev.prompt_signal_ok,
        ev.signature_unique, -1, -1, ev.backup_verified,
        ev.kill_switch_ready, 0 /* renderer_ready: not proven */ };
    if (kbm_v31_profile_key(v31key, sizeof v31key, ev.firmware,
                            ev.title_id, ev.game_version, "", "", "", "",
                            &v31key_complete) < 0)
        v31key[0] = 0;
    /* v31 decision is the authoritative write_allowed for icons. */
    KbmV31Decision v31d = kbm_v31_decide(&v31cls, v31key_complete, &v31in);
    int len=snprintf(buf,n,"{\"ok\":true,\"mode\":%d,\"stage\":%d,\"stage_name\":\"%s\","
      "\"ps_prompt\":\"%s\",\"pc_key\":\"%s\",\"action\":\"%s\",\"allowed\":%d,"
      "\"collect_only\":%d,\"reason\":\"%s\",\"missing\":\"%s\",\"missing_mask\":%u,"
      "\"title_id\":\"%s\",\"game_version\":\"%s\",\"version_source\":\"%s\","
      "\"firmware\":\"%s\",\"firmware_raw\":%u,\"gta_state\":\"%s\","
      "\"collected\":{\"title\":%d,\"version\":%d,\"firmware\":%d},"
      "\"not_collected\":{\"prompt_signal_ok\":%d,\"signature_unique\":%d,"
      "\"shellui_overlay_ok\":%d,\"toast_icon_ok\":%d,\"backup_verified\":%d,"
      "\"user_approved\":%d,\"kill_switch_ready\":%d},"
      "\"summary_pt\":\"%s\","
      "\"card\":{\"visible\":%d,\"icon_file\":\"%s\",\"x\":%d,\"y\":%d},"
      "\"v24\":{\"actions\":%zu,\"inject_allowed\":%d,\"collect_only\":%d,"
      "\"gate_reason\":\"%s\",\"gate_missing_pt\":\"%s\","
      "\"triangle_vehicle_key\":\"%s\",\"triangle_ambiguous_without_signal\":1,"
      "\"raw_mouse\":\"cave_raw_active_or_analog_fallback_with_reason\","
      "\"input_owner\":\"arbiter_module_not_wired_yet\",\"rollback\":\"v24_pkg_preserved_not_console_proven\"},"
      "\"v25\":{\"toggle_on\":%d,\"toggle_default\":\"off_safe\","
      "\"experimental_ack\":%d,\"backup_confirmed\":%d,"
      "\"backup_source\":\"user_attestation_not_runtime_verified\","
      "\"profile_class\":\"%s\",\"profile_id\":\"%s\",\"class_reason\":\"%s\","
      "\"profiles_in_table\":%zu,\"state\":\"%s\",\"write_allowed\":%d,"
      "\"collect_only\":%d,\"triangle_f\":%d,\"experimental\":%d,"
      "\"reason\":\"%s\",\"missing_pt\":\"%s\","
      "\"kill_switch\":\"toggle_off_or_ctrl_alt_i_or_reboot_immediate\","
      "\"kill_levels\":\"drain_restore_verify_journal\","
      "\"profile_key\":\"%s\","
      "\"stack\":{\"kstuff\":\"not_collected\",\"elfldr\":\"not_collected\"},"
      "\"aob\":\"unique_plus_expected_bytes_required\","
      "\"memory\":\"writable_proof_required_xo_retail_aborts_no_ptrace\","
      "\"renderer_ready\":0,"
      "\"known_profile\":\"PPSA38500 01.002.001 fw14.23 exact (v31 matrix)\","
      "\"compat\":\"other_version_edition_firmware_collect_only_experimental_strict_gate\","
      "\"unknown\":\"never_writes\"}"
      ",\"v31\":{\"matrix_rows\":%zu,\"profile_class\":\"%s\","
      "\"class_reason\":\"%s\",\"class_reason_pt\":\"%s\","
      "\"collect_only\":%d,\"write_may_be_gated\":%d,\"state\":\"%s\",\"write_allowed\":%d,\"decision_reason\":\"%s\","
      "\"firmware_listed\":%d,\"firmware_stack\":\"%s\","
      "\"profile_key\":\"%s\",\"profile_key_complete\":%d,"
      "\"known_exact\":\"PPSA38500 01.002.001 fw14.23\","
      "\"coverage\":{\"actions\":%zu,\"contexts\":%zu,"
      "\"thin_contexts\":%zu,\"ambiguous_prompts\":%zu,"
      "\"missing_contexts_pt\":\"%s\"}}"
      ",\"exf_collect\":{\"signal_source\":\"%s\","
      "\"signal_sources\":[\"token\",\"control_id\",\"caller\",\"button_only\",\"none\"],"
      "\"button_only_never_decides\":1,"
      "\"tuple_fields\":[\"generation\",\"prompt_count\",\"hold_ring\",\"combo_mask\"],"
      "\"scanner\":\"guarded_read_only_64kib_chunks_identity_revalidated\","
      "\"differential\":\"aba_n_e_f_v_m\","
      "\"wizard_scenes\":[\"N\",\"E\",\"F\",\"V\",\"M\"],"
      "\"wizard_next_scene\":\"%s\",\"wizard_instruction_pt\":\"%s\","
      "\"coverage\":{\"labelled_e\":%u,\"labelled_f\":%u,\"labelled_neg\":%u,"
      "\"target_e\":%u,\"target_f\":%u,\"target_neg\":%u,\"boots\":%u,"
      "\"divergences\":%u,\"permille\":%u,\"met\":%d},"
      "\"text_prot\":\"%s\",\"signature\":\"%s\","
      "\"would_show\":\"%s\",\"would_reason\":\"%s\","
      "\"resumed\":%d,\"persisted\":%d,\"history\":%u,"
      "\"captures_accepted\":%u,"
      "\"shadow\":{\"events\":%llu,\"keep\":%llu,\"show_e\":%llu,"
      "\"show_f\":%llu,\"draws_nothing\":1,\"alters_input\":0},"
      "\"renderer_ready\":0,\"collect_only\":1,"
      "\"provenance\":\"%s\"}}",
      mode,stage,kbm_prompt_stage_name((KbmPromptStage)stage),d.ps_prompt,d.pc_key,d.action_pt,
      d.allowed,d.collect_only,d.reason,d.missing,kbm_prompt_icons_missing_mask(&ev),ev.title_id,
      ev.game_version,
      ev.version_by_camera_match ? "camera_code_match" : "not_collected",
      fw, ev.firmware, ev.gta_state,
      ev.title_id[0] ? 1 : 0, ev.game_version[0] ? 1 : 0, ev.firmware ? 1 : 0,
      ev.prompt_signal_ok, ev.signature_unique, ev.shellui_overlay_ok,
      ev.toast_icon_ok, ev.backup_verified, ev.user_approved,
      ev.kill_switch_ready, summary,
      card.visible,card.icon_file,card.x_permille,card.y_permille,
      v24_actions,v24d.inject_allowed,v24d.collect_only,v24d.reason,
      v24d.missing_pt,tri_f?tri_f->pc_key:"",
      api->cfg->prompt_icons_enabled, api->cfg->prompt_icons_experimental,
      api->cfg->prompt_icons_backup_confirmed,
      kbm_v25_class_name(v25cls.cls),
      v25cls.profile ? v25cls.profile->profile_id : "",
      v25cls.reason, v25_profiles, kbm_v25_state_name(v25d.state),
      v25d.write_allowed, v25d.collect_only, v25d.triangle_f,
      v25d.experimental, v25d.reason, v25d.missing_pt, v25key,
      v31_rows, kbm_v31_class_name(v31cls.cls), v31cls.reason,
      v31cls.reason_pt, v31d.collect_only, v31cls.write_may_be_gated,
      v31d.state, v31d.write_allowed, v31d.reason,
      kbm_v31_fw_listed(ev.firmware), kbm_v31_fw_stack(ev.firmware),
      v31key, v31key_complete,
      v31cov.total_actions, v31cov.contexts_present,
      v31cov.thin_contexts, v31cov.ambiguous_prompts,
      kbm_v31_missing_contexts_pt(),
      kbm_exf_source_name(exf.signal_source),
      kbm_exf_scene_name(exf_sum.scene),
      kbm_exf_scene_instruction_pt(exf_sum.scene),
      exf.coverage.labelled_e, exf.coverage.labelled_f,
      exf.coverage.labelled_neg, KBM_EXF_TARGET_E, KBM_EXF_TARGET_F,
      KBM_EXF_TARGET_NEG, exf.coverage.boots, exf.coverage.divergences,
      kbm_exf_coverage_permille(&exf.coverage),
      kbm_exf_coverage_met(&exf.coverage),
      exf.text_prot, kbm_exf_signature_name(exf.signature),
      kbm_prompt_render_show_name(exf.would_show), exf.would_reason,
      exf_sum.resumed, exf_sum.persisted, exf_sum.history_count,
      exf_sum.captures_accepted,
      exf_sum.shadow.events, exf_sum.shadow.keep,
      exf_sum.shadow.show_e, exf_sum.shadow.show_f, exf_provenance);
    if (api->unlock) api->unlock(api->user);
    return (len<0||(size_t)len>=n)?-1:len;
}

int kbm_api_command(KbmApi *api, const char *path, const KbmQuery *q, char *out, size_t n) {
    KbmConfig *c = api->cfg;
    int code = 0;

    if (!strcmp(path, "/api/test_state")) {
        /* v13: live key/mouse state is session data, not LAN-public. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra o teste pelo app ou F10/F11", NULL, NULL);
        int n2 = kbm_api_test_state_json(api, out, n);
        return n2 < 0 ? 500 : 200;
    }
    if (!strcmp(path, "/api/prompt_icons_state") ||
        !strcmp(path, "/api/exf_collect_state")) {
        int n2 = kbm_api_prompt_icons_json(api, out, n);
        return n2 < 0 ? 500 : 200;
    }
    if (!strcmp(path, "/api/prompt_icons_toggle")) {
        /* v25 kill switch / toggle: same token rule as other mutations.
         * OFF is immediate rollback (write_allowed drops to 0 in the same
         * decision); the choice persists via config_changed -> INI. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        int v;
        if (api->lock) api->lock(api->user);
        if (get_int(q, "on", &v)) api->cfg->prompt_icons_enabled = v ? 1 : 0;
        if (get_int(q, "experimental", &v)) api->cfg->prompt_icons_experimental = v ? 1 : 0;
        if (get_int(q, "backup_confirmed", &v)) api->cfg->prompt_icons_backup_confirmed = v ? 1 : 0;
        if (api->config_changed) api->config_changed(api->user);
        if (api->unlock) api->unlock(api->user);
        int n2 = kbm_api_prompt_icons_json(api, out, n);
        return n2 < 0 ? 500 : 200;
    }
    if (!strcmp(path, "/api/exf_scan") || !strcmp(path, "/api/exf_export")) {
        /* v25 scanner: session data (hashes/candidates), token-gated
         * like other mutations; capture is read-only on the game. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        if (!api->exf_json) return reply(out, n, 0, "scanner E x F nao disponivel", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!strcmp(path, "/api/exf_scan") && action && strcmp(action, "status")) {
            if (!api->exf_command) return reply(out, n, 0, "scanner E x F nao disponivel", NULL, NULL);
            int boot = 1; get_int(q, "boot", &boot);
            char msg[256] = {0};
            int rc = api->exf_command(api->user, action,
                                      kbm_query_get(q, "scene"),
                                      boot > 0 ? (unsigned)boot : 1,
                                      msg, sizeof msg);
            if (rc != 0) return reply(out, n, 0, msg[0] ? msg : "falhou", NULL, NULL);
        }
        int n2 = api->exf_json(api->user, !strcmp(path, "/api/exf_export"), out, n);
        return n2 < 0 ? 500 : 200;
    }
    if (!strcmp(path, "/api/hud_state")) {
        /* Read-only context legend: no live keystrokes, not token-gated. */
        int n2 = kbm_api_hud_state_json(api, out, n);
        return n2 < 0 ? 500 : 200;
    }
    if (!strcmp(path, "/api/test_command")) {
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra o teste pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) return reply(out, n, 0, "ação ausente", NULL, NULL);
        if (!api->test_command) return reply(out, n, 0, "comando de teste não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->test_command(api->user, action, q, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }

    if (!strcmp(path, "/api/mouse_calibrate")) {
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->mouse_calibrate) return reply(out, n, 0, "calibração do mouse não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->mouse_calibrate(api->user, action, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/luna_calibrate")) {
        int apply = 0, dpi = 0, measured_cm = 0, measured_deg = 0, desired_cm = 0;
        get_int(q, "apply", &apply);
        get_int(q, "dpi", &dpi);
        get_int(q, "measured_cm_x100", &measured_cm);
        get_int(q, "measured_deg", &measured_deg);
        get_int(q, "desired_cm360_x100", &desired_cm);
        if (apply && api->test_token &&
            !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido para aplicar calibração", NULL, NULL);
        const char *pid0 = kbm_query_get(q, "profile");
        api->lock(api->user);
        KbmProfile *p = kbm_config_profile(c, pid0 ? pid0 : api->rt->profile);
        if (!p) { api->unlock(api->user); return reply(out, n, 0, "unknown profile", NULL, NULL); }
        int raw_path = (api->rt && api->rt->raw_active) || !strcmp(p->id, "gta6"); /* v21: GTA profile calibrates raw cm/360 even before the game opens */
        KbmLunaCalibrationInput in = {
            .current_sens = raw_path ? p->raw_sens : p->sens, .dpi = dpi,
            .measured_cm_x100 = measured_cm, .measured_deg = measured_deg,
            .desired_cm360_x100 = desired_cm, .ads_pct = p->ads_pct, .yratio = p->yratio,
        };
        KbmLunaCalibration cal;
        if (kbm_luna_calibrate(&in, &cal) != 0) {
            api->unlock(api->user);
            return reply(out, n, 0, "calibração inválida: confira DPI, cm medidos, graus e cm/360 desejado", NULL, NULL);
        }
        char profile_id[KBM_ID_LEN];
        snprintf(profile_id, sizeof(profile_id), "%s", p->id);
        if (apply) {
            if (raw_path) {
                p->raw_sens = cal.recommended_sens;
                if (desired_cm > 0) p->raw_cm360_x10 = (desired_cm + 5) / 10;
            } else p->sens = cal.recommended_sens;
            if (dpi >= 100 && dpi <= 32000) p->mouse_dpi = dpi;
            /* v21: never overwrite the user's ADS/Y from calibration defaults */
            if (!p->ads_pct) p->ads_pct = cal.recommended_ads_pct;
            if (!p->yratio) p->yratio = cal.recommended_yratio;
            kbm_profile_clamp(p);
            api->config_changed(api->user);
        }
        api->unlock(api->user);
        KbmJson j; kbm_json_init(&j, out, n);
        kbm_json_raw(&j, "{\"ok\":true,\"applied\":");
        kbm_json_fmt(&j, "%d,\"profile\":", apply ? 1 : 0);
        kbm_json_str(&j, profile_id);
        kbm_json_fmt(&j, ",\"current_cm360_x100\":%d,\"recommended_sens\":%d,"
                         "\"recommended_ads_pct\":%d,\"recommended_yratio\":%d,"
                         "\"scale_milli\":%d,\"counts_per_360\":%d,\"edpi\":%d,"
                         "\"clamped\":%d,\"code\":",
                     cal.current_cm360_x100, cal.recommended_sens,
                     cal.recommended_ads_pct, cal.recommended_yratio,
                     cal.scale_milli, cal.counts_per_360, cal.edpi, cal.clamped);
        kbm_json_str(&j, cal.code);
        kbm_json_raw(&j, ",\"aim_mode\":");
        kbm_json_str(&j, raw_path ? "raw_1_1" : "analog");
        kbm_json_raw(&j, "}");
        return j.overflow ? 500 : 200;
    }

    /* LUNA v5: every mutating endpoint needs the session token when one is
     * configured (always, on the console). Read-only state/profile/export and
     * calibration preview stay open on the LAN; changing anything requires
     * opening the UI from the app/F11, which carries the token. */
    {
        static const char *const mutating[] = {
            "/api/autostart", "/api/retake", "/api/activate", "/api/stop",
            "/api/profile", "/api/bind", "/api/capture", "/api/capture_cancel",
            "/api/title", "/api/global", "/api/layer", "/api/pointer",
            "/api/pause", "/api/stick", "/api/delete_profile", "/api/reset",
        };
        if (api->test_token) {
            for (size_t i = 0; i < sizeof(mutating) / sizeof(mutating[0]); ++i) {
                if (!strcmp(path, mutating[i]) &&
                    !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
                    return reply(out, n, 0,
                        "sessão somente leitura: abra os ajustes pelo app LUNA ou aperte F10/F11 no PS5 para alterar",
                        NULL, NULL);
            }
        }
    }

    if (!strcmp(path, "/api/autostart")) {
        int on = 0;
        char msg[160] = {0};
        get_int(q, "on", &on);
        if (!api->set_autostart || api->set_autostart(api->user, on ? 1 : 0, msg, sizeof(msg)) != 0)
            return reply(out, n, 0, msg[0] ? msg : "autostart not available", NULL, NULL);
        return reply(out, n, 1, NULL, NULL, NULL);
    }
    if (!strcmp(path, "/api/retake")) {
        if (!api->retake) return reply(out, n, 0, "not available", NULL, NULL);
        api->retake(api->user);
        return reply(out, n, 1, "reconnecting", NULL, NULL);
    }
    if (!strcmp(path, "/api/activate")) {
        if (!api->activate) return reply(out, n, 0, "not available", NULL, NULL);
        api->activate(api->user);
        return reply(out, n, 1, "activating", NULL, NULL);
    }
    if (!strcmp(path, "/api/stop")) {
        api->stop(api->user);
        return reply(out, n, 1, "stopping", NULL, NULL);
    }

    api->lock(api->user);
    const char *pid = kbm_query_get(q, "profile");
    if (!pid) pid = kbm_query_get(q, "id");

    if (!strcmp(path, "/api/profile_get")) {
        const KbmProfile *p = kbm_config_profile(c, pid);
        if (!p) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        if (kbm_profile_json(p, out, n) < 0) { code = 500; reply(out, n, 0, "too large", NULL, NULL); goto done; }
        code = 200;
    } else if (!strcmp(path, "/api/lookup")) {
        /* what the database says about a Title ID (for the "remembered games" list) */
        const char *tid = kbm_query_get(q, "tid");
        KbmResolved r; kbm_config_resolve(c, tid ? tid : "", &r);
        KbmJson j; kbm_json_init(&j, out, n);
        kbm_json_fmt(&j, "{\"ok\":true,\"known\":%d,\"name\":", r.info.known); kbm_json_str(&j, r.info.name);
        kbm_json_raw(&j, ",\"profile\":"); kbm_json_str(&j, r.p->id);
        kbm_json_raw(&j, ",\"source\":"); kbm_json_str(&j, r.source);
        kbm_json_fmt(&j, ",\"native\":%d,\"native_suggested\":%d}", r.native, r.native_suggested);
        code = 200;
    } else if (!strcmp(path, "/api/profile")) {
        KbmProfile *p = kbm_config_profile(c, pid);
        if (!p) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        const char *preset = kbm_query_get(q, "preset");
        if (preset && *preset) {
            KbmLunaSensPreset pr;
            if (kbm_luna_sens_preset(preset, &pr) != 0) {
                code = reply(out, n, 0, "preset inválido: suave, normal, rapida ou extrema", NULL, NULL);
                goto done;
            }
            p->sens = pr.sens; p->raw_sens = pr.raw_sens;
        }
        get_int(q, "sens", &p->sens);
        get_int(q, "raw_sens", &p->raw_sens);
        get_int(q, "raw_cm360_x10", &p->raw_cm360_x10);
        get_int(q, "shift_mode", &p->shift_mode);
        get_int(q, "analog_sat_cps", &p->analog_sat_cps);
        get_int(q, "mouse_dpi", &p->mouse_dpi);
        get_int(q, "yratio", &p->yratio);
        get_int(q, "smooth_ms", &p->smooth_ms);
        get_int(q, "deadzone", &p->deadzone);
        get_int(q, "curve", &p->curve);
        get_int(q, "invert_y", &p->invert_y);
        get_int(q, "ads_pct", &p->ads_pct);
        get_int(q, "scope_pct", &p->scope_pct);
        get_int(q, "vehicle_pct", &p->vehicle_pct);
        get_int(q, "anti_jitter", &p->anti_jitter);
        get_int(q, "y_stabilize", &p->y_stabilize);
        get_int(q, "mouse_bias_x_milli", &p->mouse_bias_x_milli);
        get_int(q, "mouse_bias_y_milli", &p->mouse_bias_y_milli);
        get_int(q, "mouse_noise_milli", &p->mouse_noise_milli);
        get_int(q, "pedal_accel_ms", &p->pedal_accel_ms);
        get_int(q, "pedal_brake_ms", &p->pedal_brake_ms);
        kbm_profile_clamp(p);
        kbm_profile_force_gta6_aim_ex(p, 0); /* v27: filtros forcados; sensibilidades persistidas valem */
        api->config_changed(api->user);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/bind")) {
        const char *act = kbm_query_get(q, "action"), *key = kbm_query_get(q, "key");
        int slot = 0; get_int(q, "slot", &slot);
        int k = kbm_key_from_name(key ? key : "");
        char moved[64];
        if (k < 0 || kbm_key_reserved((uint8_t)k)) { code = reply(out, n, 0, "invalid or reserved key", NULL, NULL); goto done; }
        if (kbm_config_bind(c, pid, act, slot, (uint8_t)k, moved, sizeof(moved)) != 0) {
            code = reply(out, n, 0, "unknown profile/action/slot", NULL, NULL); goto done;
        }
        api->config_changed(api->user);
        char shared[KBM_ID_LEN];
        if (!moved[0] && kbm_config_shadowed(c, pid, act, (uint8_t)k, shared, sizeof(shared)))
            code = reply(out, n, 1, NULL, "shared_with", shared);
        else
            code = reply(out, n, 1, NULL, moved[0] ? "moved_from" : NULL, moved[0] ? moved : NULL);
    } else if (!strcmp(path, "/api/capture")) {
        const char *act = kbm_query_get(q, "action");
        int slot = 0; get_int(q, "slot", &slot);
        KbmProfile *p = kbm_config_profile(c, pid);
        if (!kbm_profile_action(p, act) || slot < 0 || slot > 1) { code = reply(out, n, 0, "unknown profile/action/slot", NULL, NULL); goto done; }
        if (!api->rt->receiver) { code = reply(out, n, 0, "receiver not captured (native mode?)", NULL, NULL); goto done; }
        KbmRuntime *r = api->rt;
        snprintf(r->cap_profile, sizeof(r->cap_profile), "%s", p->id);
        snprintf(r->cap_action, sizeof(r->cap_action), "%s", act);
        r->cap_slot = slot;
        r->cap_result[0] = 0;
        r->capture_active = 1;
        api->capture_start(api->user);
        code = reply(out, n, 1, "press the new key/button now", NULL, NULL);
    } else if (!strcmp(path, "/api/capture_cancel")) {
        if (api->rt->capture_active) {
            api->rt->capture_active = 0;
            snprintf(api->rt->cap_result, sizeof(api->rt->cap_result), "cancelled");
            api->capture_cancel(api->user);
        }
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/title")) {
        const char *tid = kbm_query_get(q, "tid"), *target = kbm_query_get(q, "target");
        if (kbm_config_set_title(c, tid ? tid : "", target ? target : "") != 0) {
            code = reply(out, n, 0, "invalid title id or target", NULL, NULL); goto done;
        }
        api->config_changed(api->user);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/global")) {
        int v;
        if (get_int(q, "inject_hz", &v)) c->inject_hz = (v == 60 || v == 120 || v == 250) ? v : 0;
        if (get_int(q, "auto_activate", &v)) c->auto_activate = v ? 1 : 0;
        if (get_int(q, "release_on_exit", &v)) c->release_on_exit = v ? 1 : 0;
        if (get_int(q, "native_switch", &v)) c->native_switch = v ? 1 : 0;
        if (get_int(q, "auto_native", &v)) c->auto_native = v ? 1 : 0;
        if (get_int(q, "notify_mode", &v)) c->notify_mode = v ? 1 : 0;
        if (get_int(q, "game_hooks", &v)) c->game_hooks = v ? 1 : 0;
        if (get_int(q, "prompt_icons_enabled", &v)) c->prompt_icons_enabled = v ? 1 : 0;
        if (get_int(q, "prompt_icons_experimental", &v)) c->prompt_icons_experimental = v ? 1 : 0;
        if (get_int(q, "prompt_icons_backup_confirmed", &v)) c->prompt_icons_backup_confirmed = v ? 1 : 0;
        if (get_int(q, "f12_toggle", &v)) c->f12_toggle = v ? 1 : 0;
        if (get_int(q, "wheel_ffb", &v)) c->wheel_ffb = v ? 1 : 0;
        if (get_int(q, "wheel_spring", &v)) c->wheel_spring = v < 0 ? 0 : v > 100 ? 100 : v;
        if (get_int(q, "wheel_car", &v)) c->wheel_car = v < 40 ? 40 : v > 1080 ? 1080 : v;
        if (get_int(q, "wheel_bike", &v)) c->wheel_bike = v < 40 ? 40 : v > 1080 ? 1080 : v;
        if (get_int(q, "wheel_air", &v)) c->wheel_air = v < 40 ? 40 : v > 1080 ? 1080 : v;
        if (get_int(q, "wheel_adz", &v)) c->wheel_adz = v < 0 ? 0 : v > 50 ? 50 : v;
        if (get_int(q, "wheel_pedal_adz", &v)) c->wheel_pedal_adz = v < 0 ? 0 : v > 50 ? 50 : v;
        if (get_int(q, "wheel_reverse", &v)) c->wheel_reverse = v ? 1 : 0;
        if (get_int(q, "ds_auto_off", &v)) c->ds_auto_off = v ? 1 : 0;
        if (get_int(q, "lan_input", &v)) c->lan_input = v ? 1 : 0;
        const char *lg = kbm_query_get(q, "lang");
        if (lg) c->lang = kbm_lang_from_code(lg);
        const char *mh = kbm_query_get(q, "menu_hotkey");
        if (mh) c->menu_hotkey = kbm_menu_hotkey_from_code(mh);
        if (get_int(q, "idle_exit_min", &v)) c->idle_exit_min = v < 0 ? 0 : (v > 240 ? 240 : v);
        if (get_int(q, "open_settings_on_launch", &v)) c->open_settings_on_launch = v ? 1 : 0;
        if (get_int(q, "pointer_sens", &v)) c->pointer_sens = v < 1 ? 1 : (v > 50 ? 50 : v);
        const char *dp = kbm_query_get(q, "default_profile");
        if (dp && kbm_valid_profile_id(c, dp)) snprintf(c->default_profile, sizeof(c->default_profile), "%s", dp);
        api->config_changed(api->user);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/layer")) {
        int l = 0;
        get_int(q, "l", &l);
        if (!api->rt->has_layers) { code = reply(out, n, 0, "this profile has no vehicle mode", NULL, NULL); goto done; }
        if (l < 0 || l > 30 || (l != 0 && !(api->rt->has_layers & (1 << l)))) { code = reply(out, n, 0, "this profile has no such mode", NULL, NULL); goto done; }
        if (api->set_layer) api->set_layer(api->user, l);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/pointer")) {
        int on = 0;
        get_int(q, "on", &on);
        if (api->set_pointer) api->set_pointer(api->user, on ? 1 : 0);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/pause")) {
        int on = 0;
        get_int(q, "on", &on);
        if (api->set_paused) api->set_paused(api->user, on ? 1 : 0);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/stick")) {
        int on = 0;
        get_int(q, "on", &on);
        if (api->set_stick) api->set_stick(api->user, on ? 1 : 0);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else if (!strcmp(path, "/api/export")) {
        const KbmProfile *p = kbm_config_profile(c, pid);
        if (!p) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        if (kbm_profile_export(c, p, out, n) < 0) { code = 500; reply(out, n, 0, "too large", NULL, NULL); goto done; }
        code = 200;
    } else if (!strcmp(path, "/api/delete_profile")) {
        char id[KBM_ID_LEN];
        snprintf(id, sizeof(id), "%s", pid ? pid : "");
        if (kbm_custom_delete(c, id) != 0) { code = reply(out, n, 0, "not a custom profile", NULL, NULL); goto done; }
        if (api->profiles_dir) kbm_profile_file_delete(api->profiles_dir, id);
        api->config_changed(api->user);
        code = reply(out, n, 1, NULL, "id", id);
    } else if (!strcmp(path, "/api/reset")) {
        if (kbm_profile_reset(c, pid ? pid : "") != 0) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        api->config_changed(api->user);
        code = reply(out, n, 1, NULL, NULL, NULL);
    } else {
        code = 404;
        reply(out, n, 0, "unknown endpoint", NULL, NULL);
    }
done:
    api->unlock(api->user);
    return code;
}

int kbm_api_import(KbmApi *api, const char *body, size_t len, char *out, size_t n) {
    static char file[40 * 1024];
    char err[128], id[KBM_ID_LEN];
    api->lock(api->user);
    int idx = kbm_custom_load(api->cfg, body, len, err, sizeof(err));
    if (idx < 0) { api->unlock(api->user); return reply(out, n, 0, err, NULL, NULL); }
    const KbmProfile *p = &api->cfg->p[idx];
    snprintf(id, sizeof(id), "%s", p->id);
    int fl = kbm_profile_export(api->cfg, p, file, sizeof(file));
    int saved = !api->profiles_dir || (fl > 0 && kbm_profile_file_save(api->profiles_dir, id, file, (size_t)fl) == 0);
    api->config_changed(api->user);
    api->unlock(api->user);
    if (!saved) return reply(out, n, 1, "applied, but could not save the file (lost on restart)", "id", id);
    return reply(out, n, 1, NULL, "id", id);
}

int kbm_api_diag(KbmApi *api, char *buf, size_t n) {
    KbmJson j; kbm_json_init(&j, buf, n);
    api->lock(api->user);
    kbm_json_fmt(&j, "=== PS5 Control Hub diagnostics ===\nversion: %s%s\n"
                 "This report has no keystrokes. It has your settings, game Title IDs and the bridge log: look it over before posting it.\n\n--- runtime ---\n",
                 api->rt->version ? api->rt->version : "?", api->rt->diag ? " (diagnostics ELF)" : "");
    rt_json(&j, api->rt);
    kbm_json_raw(&j, "\n\n--- config.ini ---\n");
    if (!j.overflow) {
        int w = kbm_config_write(api->cfg, j.buf + j.len, j.n - j.len);
        if (w < 0) kbm_json_raw(&j, "(too large)\n"); else j.len += (size_t)w;
    }
    kbm_json_raw(&j, "\n--- custom profiles ---\n");
    int nc = 0;
    for (int i = 0; i < api->cfg->n_profiles; ++i) {
        const KbmProfile *p = &api->cfg->p[i];
        if (!p->custom) continue;
        ++nc;
        kbm_json_fmt(&j, "%s (%s, %d actions)", p->id, p->builtin >= 0 ? "replaces built-in" : "new", p->n);
        for (int t = 0; t < p->n_tids; ++t) kbm_json_fmt(&j, " %s", p->tids[t]);
        kbm_json_raw(&j, "\n");
    }
    if (!nc) kbm_json_raw(&j, "(none)\n");
    api->unlock(api->user);
    if (api->diag_extra && !j.overflow) {
        kbm_json_raw(&j, "\n");
        int w = api->diag_extra(api->user, j.buf + j.len, j.n - j.len);
        if (w > 0 && (size_t)w < j.n - j.len) { j.len += (size_t)w; j.buf[j.len] = 0; }
        else if (w != 0) j.overflow = 1;
    }
    if (j.len < n) j.buf[j.len] = 0;
    /* v13 fail-closed: an overflowing or unredactable diagnostic is never
     * returned raw (it could carry token/IP/log data past the redactor). */
    if (!j.overflow) {
        static char redacted[96 * 1024];
        int rn = kbm_luna_redact_diagnostic(j.buf, redacted, sizeof(redacted));
        if (rn > 0 && (size_t)rn < n) {
            memcpy(buf, redacted, (size_t)rn + 1);
            return rn;
        }
    }
    {
        const char *m = "diagnostic unavailable (too large to redact safely); "
                        "take a photo of the LUNA test screen instead\n";
        size_t ml = strlen(m);
        if (ml + 1 > n) ml = n ? n - 1 : 0;
        memcpy(buf, m, ml);
        if (n) buf[ml] = 0;
        return (int)ml;
    }
}

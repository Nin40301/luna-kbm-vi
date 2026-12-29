/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_api.h"
#include "kbm_keys.h"
#include "kbm_builtin_gen.h"
#include "kbm_profiles_io.h"
#include "kbm_luna.h"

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
                int fight = la == lb ||
                            (la == KBM_LAYER_BOTH && lb == KBM_LAYER_FOOT) ||
                            (lb == KBM_LAYER_BOTH && la == KBM_LAYER_FOOT);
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
        if (o == a || o->layer == a->layer) continue;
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
    kbm_json_fmt(j, ",\"raw_active\":%d,\"settings_open\":%d,\"focus_app\":%d,\"game_app\":%d",
                 r->raw_active, r->settings_open, r->focus_app, r->game_app);
    kbm_json_raw(j, ",\"mouse_jitter_state\":"); kbm_json_str(j, r->mouse_jitter_state[0] ? r->mouse_jitter_state : "stable");
    kbm_json_fmt(j, ",\"mouse_deadband_milli\":%d,\"mouse_noise_ema_milli\":%d,\"mouse_oscillations\":%u,\"mouse_calib_state\":",
                 r->mouse_deadband_milli, r->mouse_noise_ema_milli, r->mouse_oscillations);
    kbm_json_str(j, r->mouse_calib_state[0] ? r->mouse_calib_state : "idle");
    kbm_json_raw(j, ",\"layer_name\":"); kbm_json_str(j, r->layer_name[0] ? r->layer_name : "foot");
    kbm_json_fmt(j, ",\"auto_layer\":%d,\"move_x\":%d,\"move_y\":%d,\"lx\":%d,\"ly\":%d,\"rx\":%d,\"ry\":%d,\"buttons\":%u",
                 r->auto_layer, r->move_x, r->move_y, r->lx, r->ly, r->rx, r->ry, r->buttons);
    kbm_json_raw(j, ",\"layer_reason\":"); kbm_json_str(j, r->layer_reason[0] ? r->layer_reason : "unknown");
    kbm_json_fmt(j, ",\"layer_seq\":%u", r->layer_seq);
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
        kbm_json_fmt(&j, ",\"sens\":%d,\"raw_sens\":%d,\"raw_cm360_x10\":%d,\"shift_mode\":%d,\"analog_sat_cps\":%d,\"mouse_dpi\":%d,\"cm360_x100\":%d,\"ads_pct\":%d,\"yratio\":%d,\"aim_mode\":",
                     prof ? prof->sens : 0, prof ? prof->raw_sens : 0,
                     prof ? prof->raw_cm360_x10 : 0, prof ? prof->shift_mode : 1,
                     prof ? prof->analog_sat_cps : 3000, prof ? prof->mouse_dpi : 0,
                     prof ? prof->raw_cm360_x10 * 10 : 0,
                     prof ? prof->ads_pct : 0, prof ? prof->yratio : 0);
        kbm_json_str(&j, api->rt && api->rt->aim_mode[0] ? api->rt->aim_mode : "analog_raw_not_active");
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
    kbm_json_raw(&j, ",\"input_repair\":");
    kbm_json_str(&j, api->rt ? api->rt->input_repair : "");
    kbm_json_raw(&j, ",\"layer_reason\":");
    kbm_json_str(&j, api->rt && api->rt->layer_reason[0] ? api->rt->layer_reason : "unknown");
    kbm_json_fmt(&j, ",\"layer_seq\":%u", api->rt ? api->rt->layer_seq : 0);
    kbm_json_raw(&j, "}");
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
        get_int(q, "anti_jitter", &p->anti_jitter);
        get_int(q, "y_stabilize", &p->y_stabilize);
        get_int(q, "mouse_bias_x_milli", &p->mouse_bias_x_milli);
        get_int(q, "mouse_bias_y_milli", &p->mouse_bias_y_milli);
        get_int(q, "mouse_noise_milli", &p->mouse_noise_milli);
        kbm_profile_clamp(p);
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

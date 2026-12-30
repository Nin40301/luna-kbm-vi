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
#include "kbm_v34.h"
#include "kbm_v35.h"
#include "kbm_v36.h"
#include "kbm_v37.h"
#include "kbm_v38.h"
#include "kbm_v39.h"
#include "kbm_v40.h"
#include "kbm_v45.h"
#include "kbm_v51.h"
#include "kbm_v52.h"
#include "kbm_v53.h"
#include "kbm_v54.h"
#include "kbm_v55.h"
#include "kbm_v56.h"
#include "kbm_v57.h"
#include "kbm_v58.h"
#include "kbm_v59.h"
#include "kbm_v60.h"
#include "kbm_v61.h"
#include "kbm_v62.h"
#include "kbm_v63.h"
#include "kbm_v64.h"
#include "kbm_v65.h"
#include "kbm_v66.h"
#include "kbm_v67.h"
#include "kbm_v68.h"
#include "kbm_v69.h"
#include "kbm_v70.h"
#include "kbm_v71.h"
#include "kbm_v72.h"
#include "kbm_v73.h"
#include "kbm_v86.h"
#include "kbm_v87.h"
#include "kbm_v88.h"
#include "kbm_v89.h"
#include "kbm_v90.h"
#include "kbm_v91.h"
#include "kbm_v92.h"
#include "kbm_v93.h"
#include "kbm_v94.h"
#include "kbm_v74.h"
#include "kbm_v75.h"
#include "kbm_v76.h"
#include "kbm_v77.h"
#include "kbm_v78.h"
#ifndef KBM_LAYER_MOTO
#define KBM_LAYER_MOTO 5      /* v22 (engine header is the source of truth) */
#endif
#ifndef KBM_LAYER_PASSENGER
#define KBM_LAYER_PASSENGER 6 /* v22 */
#endif

/* v65: one-shot human ack/quarantine request, set by the
 * token-gated /api/combo_ack under the API lock and consumed
 * by the next prompt-icons evaluation under the same lock.
 * The code binds it to the exact state shown to the human;
 * kbm_v65 refuses it by name if that state moved. */
static int g_v65_pending_action;
static char g_v65_pending_code[16];
static char g_v65_last_verdict[44];
static char g_v65_last_pt[224];

static uint64_t v65_fingerprint(const void *data, size_t len) {
    const unsigned char *p = (const unsigned char *)data;
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < len; i++) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
    return h;
}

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
    kbm_v34_snapshot(p, "bind"); /* v34: every live edit is undoable */
    p->binding_preset[0] = 0;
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
                     "\"gap_us_p99\":%u,\"gap_us_max\":%u,\"max_batch\":%u,\"reports\":%u,"
                     "\"kb_keys_max\":%d,\"kb_last_count\":%d,"
                     "\"kb_over6_reports\":%u,\"kb_truncated_reports\":%u,"
                     "\"consumer_present\":%d,\"consumer_iface\":%d,"
                     "\"consumer_reports\":%u,\"consumer_last_count\":%d,"
                     "\"consumer_unknown\":%u,\"set_idle_ok\":%d,"
                     "\"set_idle_fail\":%d,"
                     "\"led_present\":%d,\"led_iface\":%d,"
                     "\"led_caps\":%d,\"led_num\":%d,\"led_scroll\":%d,"
                     "\"led_reports_ok\":%u,\"led_reports_fail\":%u",
                 s.hid.bits_x, s.hid.bits_y, s.hid.xy_bits, s.hid.xy_bits,
                 s.hid.b_interval, s.hid.b_interval_ms, s.hid.b_interval_ms, s.hid.usb_speed, s.hid.interval_us, s.hid.nominal_hz,
                 s.hid.max_packet, s.hid.req_len, s.hid.max_abs_dx, s.hid.max_abs_dy,
                 s.hid.max_abs_dx, s.hid.max_abs_dy, s.hid.clip_127_hits,
                 s.hid.clip_127_hits, s.hid.polling_hz, s.hid.polling_hz,
                 s.hid.gap_us_p50, s.hid.gap_us_p95, s.hid.gap_us_p99,
                 s.hid.gap_us_max,
                 s.hid.max_batch, s.hid.reports, s.hid.kb_keys_max,
                 s.hid.kb_last_count, s.hid.kb_over6_reports,
                 s.hid.kb_truncated_reports,
                 s.hid.consumer_present, s.hid.consumer_iface,
                 s.hid.consumer_reports, s.hid.consumer_last_count,
                 s.hid.consumer_unknown, s.hid.set_idle_ok,
                 s.hid.set_idle_fail, s.hid.led_present, s.hid.led_iface,
                 s.hid.led_caps, s.hid.led_num, s.hid.led_scroll,
                 s.hid.led_reports_ok, s.hid.led_reports_fail);
    /* Second hid fmt call: one call outgrew kbm_json_fmt's
     * 1024-byte scratch when gap_us_p99 landed (v47). */
    kbm_json_fmt(&j, ",\"resync_attempts\":%u,\"resync_ok\":%u,"
                     "\"resync_fail\":%u,\"resync_kb_age_ms\":%d,"
                     "\"resync_mouse_age_ms\":%d,"
                     "\"v46_escalations\":%u,\"v46_consec_stall\":%u,"
                     "\"v46_consec_other\":%u,\"v46_consec_start\":%u,"
                     "\"v46_cache_paths\":%zu,\"v46_cache_skipped\":%u,"
                     "\"v46_cache_reprobes\":%u,\"v46_debounce_hits\":%u,"
                     "\"fallback_reason\":",
                 s.hid.resync_attempts, s.hid.resync_ok, s.hid.resync_fail,
                 s.hid.resync_kb_age_ms, s.hid.resync_mouse_age_ms,
                 s.hid.v46.escalations, s.hid.v46.consec_stall,
                 s.hid.v46.consec_other, s.hid.v46.consec_start,
                 s.hid.v46.cache_paths, s.hid.v46.cache_skipped,
                 s.hid.v46.cache_reprobes, s.hid.v46.debounce_hits);
    kbm_json_str(&j, s.hid.fallback_reason);
    kbm_json_raw(&j, ",\"resync_last_reason\":");
    kbm_json_str(&j, s.hid.resync_last_reason[0]
                     ? s.hid.resync_last_reason : "none");
    kbm_json_raw(&j, ",\"v46_last_reason\":");
    kbm_json_str(&j, s.hid.v46.last_reason[0]
                     ? s.hid.v46.last_reason : "none");
    kbm_json_raw(&j, ",\"v47_verdict\":");
    kbm_json_str(&j, s.hid.v47.verdict[0]
                     ? s.hid.v47.verdict : "unknown_no_evidence");
    /* v47 numeric fields in their own fmt call: the hid fmt above
     * already fills kbm_json_fmt's 1024-byte scratch. */
    kbm_json_fmt(&j, ",\"v47_measured_hz\":%d,\"v47_window_hz\":%d,"
                     "\"v47_gap_hz\":%d,\"v47_class_hz\":%d,"
                     "\"v47_peak_class_hz\":%d,\"v47_nominal_hz\":%d,"
                     "\"v47_poll_timeout_ms\":%d,\"v47_hs_proven\":%d,"
                     "\"v47_sleep_mode\":%d,\"v47_max_batch\":%u,"
                     "\"v47_poll_late\":%u,\"v47_reports_window\":%u,"
                     "\"v47_gap_p50_us\":%u,\"v47_gap_p95_us\":%u,"
                     "\"v47_gap_p99_us\":%u,\"v47_gap_max_us\":%u,"
                     "\"v47_evidence_age_ms\":%d,"
                     "\"v47_drain_transitions\":%u,"
                     "\"v47_backlog_drains\":%u",
                 s.hid.v47.measured_hz, s.hid.v47.window_hz,
                 s.hid.v47.gap_hz, s.hid.v47.class_hz,
                 s.hid.v47.peak_class_hz, s.hid.v47.nominal_hz,
                 s.hid.v47.poll_timeout_ms, s.hid.v47.hs_proven,
                 s.hid.v47.sleep_mode, s.hid.v47.max_batch,
                 s.hid.v47.poll_late, s.hid.v47.reports_window,
                 s.hid.v47.gap_p50_us, s.hid.v47.gap_p95_us,
                 s.hid.v47.gap_p99_us, s.hid.v47.gap_max_us,
                 s.hid.v47.evidence_age_ms,
                 s.hid.v47.drain_transitions,
                 s.hid.v47.backlog_drains);
    /* v48 extended scan range: verdict string + numeric fields in
     * their own calls (same 1024-byte scratch rule as v47). */
    kbm_json_raw(&j, ",\"v48_verdict\":");
    kbm_json_str(&j, s.hid.v48.verdict[0]
                     ? s.hid.v48.verdict : "unknown_no_pass");
    kbm_json_fmt(&j, ",\"v48_passes\":%u,\"v48_slices\":%u,"
                     "\"v48_slice\":%u,\"v48_primary_paths\":%u,"
                     "\"v48_extended_paths\":%u,"
                     "\"v48_extended_per_pass\":%u,"
                     "\"v48_last_paths\":%u,\"v48_last_probes\":%u,"
                     "\"v48_last_skips\":%u,\"v48_last_finds\":%u,"
                     "\"v48_last_extended_finds\":%u,"
                     "\"v48_last_duration_ms\":%u,"
                     "\"v48_max_duration_ms\":%u,"
                     "\"v48_total_probes\":%u,\"v48_total_skips\":%u,"
                     "\"v48_total_finds\":%u,"
                     "\"v48_total_extended_finds\":%u,"
                     "\"v48_backoffs\":%u,\"v48_speedups\":%u",
                 s.hid.v48.passes, s.hid.v48.slices, s.hid.v48.slice,
                 s.hid.v48.primary_paths, s.hid.v48.extended_paths,
                 s.hid.v48.extended_per_pass, s.hid.v48.last_paths,
                 s.hid.v48.last_probes, s.hid.v48.last_skips,
                 s.hid.v48.last_finds, s.hid.v48.last_extended_finds,
                 s.hid.v48.last_duration_ms, s.hid.v48.max_duration_ms,
                 s.hid.v48.total_probes, s.hid.v48.total_skips,
                 s.hid.v48.total_finds, s.hid.v48.total_extended_finds,
                 s.hid.v48.backoffs, s.hid.v48.speedups);
    /* v49 absolute pointer: reason string + numeric fields. */
    kbm_json_raw(&j, ",\"v49_reason\":");
    kbm_json_str(&j, s.hid.v49.reason[0]
                     ? s.hid.v49.reason : "unknown_no_sample");
    kbm_json_fmt(&j, ",\"v49_reports\":%u,\"v49_emitted\":%u,"
                     "\"v49_rebases\":%u,\"v49_jumps\":%u,"
                     "\"v49_stale\":%u,\"v49_tip_releases\":%u,"
                     "\"v49_clamped\":%u,\"v49_relative_seen\":%u,"
                     "\"v49_last_dx\":%d,\"v49_last_dy\":%d,"
                     "\"v49_range_x\":%d,\"v49_range_y\":%d,"
                     "\"v49_active\":%d",
                 s.hid.v49.reports, s.hid.v49.emitted,
                 s.hid.v49.rebases, s.hid.v49.jumps,
                 s.hid.v49.stale, s.hid.v49.tip_releases,
                 s.hid.v49.clamped, s.hid.v49.relative_seen,
                 s.hid.v49.last_dx, s.hid.v49.last_dy,
                 s.hid.v49.range_x, s.hid.v49.range_y,
                 s.hid.v49.active);
    /* v50 large descriptor/report: verdict string + numeric fields. */
    kbm_json_raw(&j, ",\"v50_verdict\":");
    kbm_json_str(&j, s.hid.v50.verdict[0]
                     ? s.hid.v50.verdict : "unknown_no_descriptor");
    kbm_json_fmt(&j, ",\"v50_parsed\":%u,\"v50_large_ok\":%u,"
                     "\"v50_over_cap\":%u,\"v50_parse_fail\":%u,"
                     "\"v50_max_desc_len\":%u,\"v50_max_fields\":%u,"
                     "\"v50_max_report\":%u,\"v50_last_desc_len\":%u,"
                     "\"v50_last_fields\":%u,\"v50_last_report\":%u,"
                     "\"v50_cap_desc\":%u,\"v50_cap_fields\":%u,"
                     "\"v50_cap_report\":%u,\"v50_large_active\":%d",
                 s.hid.v50.parsed, s.hid.v50.large_ok,
                 s.hid.v50.over_cap, s.hid.v50.parse_fail,
                 s.hid.v50.max_desc_len, s.hid.v50.max_fields,
                 s.hid.v50.max_report, s.hid.v50.last_desc_len,
                 s.hid.v50.last_fields, s.hid.v50.last_report,
                 s.hid.v50.cap_desc, s.hid.v50.cap_fields,
                 s.hid.v50.cap_report, s.hid.v50.large_active);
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
    /* v35: binding-aware prompt resolution against the live GTA
     * profile. pc_key/card/shadow follow the key currently bound to
     * the action (preset/remap), never the factory table. Triangle
     * prompts still refuse without a proven E x F signal, toggle OFF
     * wins, and renderer_ready stays 0 (no icon swap is faked). */
    const KbmProfile *v35prof = kbm_config_profile_c(api->cfg, "gta6");
    if (!v35prof && api->rt)
        v35prof = kbm_config_profile_c(api->cfg, api->rt->profile);
    KbmV35Input v35in = { api->cfg->prompt_icons_enabled, 0,
        ev.prompt_signal_ok,
        api->rt ? kbm_layer_from_name(api->rt->layer_name) : -1,
        0 /* renderer_ready: not proven */ };
    KbmV35Summary v35sum = kbm_v35_summary(v35prof, &v35in);
    KbmV36Summary v36sum = kbm_v36_summary(v35prof, &v35in);
    /* v37: keycap legend follows the chosen keyboard layout. */
    int layout37 = api->cfg->keyboard_layout;
    KbmV37Summary v37sum = kbm_v37_summary(layout37, v35prof, &v35in);
    /* v38: extended combo/hold prompt coverage (52 more prompts,
     * ambiguity-audited); same gates, renderer still not proven. */
    KbmV38Summary v38sum = kbm_v38_summary(layout37, v35prof, &v35in);
    /* v39: reverse audit action -> prompt (161 inventory actions
     * classified, supplement prompts, named gaps). Structural
     * counts never move with toggle/kill; renderer still 0. */
    KbmV39Summary v39sum = kbm_v39_summary(layout37, v35prof, &v35in);
    KbmV40Summary v40sum = kbm_v40_summary(layout37, v35prof, &v35in);
    /* v45: layout mnemonics (positional default; letter = mnemonic
     * actions follow the printed letter, movement stays positional). */
    KbmV45Summary v45sum = kbm_v45_summary(
        layout37, api->cfg->layout_mnemonics, v35prof);
    uint8_t v45map = kbm_v45_effective_key(
        layout37, api->cfg->layout_mnemonics, v35prof, "map", 0);
    /* v46: endpoint-health escalations + scanner cache diagnostics
     * (own lock in the bridge; zeros when no provider, never faked). */
    KbmV46Diag v46diag;
    memset(&v46diag, 0, sizeof v46diag);
    snprintf(v46diag.last_reason, sizeof v46diag.last_reason, "none");
    if (api->v46_summary) api->v46_summary(api->user, &v46diag);
    /* v47: measured polling / bottleneck verdict / adaptive drain
     * (own lock in the bridge; zeros/unknown when no provider). */
    KbmV47Diag v47diag;
    memset(&v47diag, 0, sizeof v47diag);
    snprintf(v47diag.verdict, sizeof v47diag.verdict,
             "unknown_no_evidence");
    v47diag.poll_timeout_ms = 2;
    v47diag.evidence_age_ms = -1;
    if (api->v47_summary) api->v47_summary(api->user, &v47diag);
    /* v66: injector deadline grid / tick latency (own lock in the
     * bridge; honest not_collected when no provider). */
    KbmV66Diag v66diag;
    kbm_v66_diag(NULL, 0, &v66diag);
    if (api->v66_summary) api->v66_summary(api->user, &v66diag);
    /* v67: raw movement age at flush (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV67Diag v67diag;
    kbm_v67_diag(NULL, 0, &v67diag);
    if (api->v67_summary) api->v67_summary(api->user, &v67diag);
    /* v68: event-driven early wake (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV68Diag v68diag;
    kbm_v68_diag(NULL, 0, &v68diag);
    if (api->v68_summary) api->v68_summary(api->user, &v68diag);
    /* v69: measured DPI calibration (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV69Diag v69diag;
    kbm_v69_diag(NULL, 0, 0, &v69diag);
    if (api->v69_summary) api->v69_summary(api->user, &v69diag);
    /* v70: mouse acceleration linearity (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV70Diag v70diag;
    kbm_v70_diag(NULL, 0, &v70diag);
    if (api->v70_summary) api->v70_summary(api->user, &v70diag);
    /* v71: optional anti-judder (own lock in the bridge). */
    KbmV71Diag v71diag;
    kbm_v71_diag(NULL, 0, &v71diag);
    if (api->v71_summary) api->v71_summary(api->user, &v71diag);
    /* v72: adaptive anti-judder interval (own lock in bridge). */
    KbmV72Diag v72diag;
    kbm_v72_diag(NULL, 0, &v72diag);
    if (api->v72_summary) api->v72_summary(api->user, &v72diag);
    /* v73: anti-judder preference remembered across boots. */
    KbmV73Diag v73diag;
    kbm_v73_diag(NULL, 0, &v73diag);
    if (api->v73_summary) api->v73_summary(api->user, &v73diag);
    /* v86: TV-readable preference remembered across boots. */
    KbmV86Diag v86diag;
    kbm_v86_diag(NULL, 0, &v86diag);
    if (api->v86_summary) api->v86_summary(api->user, &v86diag);
    /* v87: toggle-aim preference + live latch. */
    KbmV87Diag v87diag;
    kbm_v87_diag(NULL, 0, 0, 0, 0, 0, &v87diag);
    if (api->v87_summary) api->v87_summary(api->user, &v87diag);
    /* v88: toggle-sprint preference + live latch. */
    KbmV88Diag v88diag;
    kbm_v88_diag(NULL, 0, 0, 0, 0, 0, &v88diag);
    if (api->v88_summary) api->v88_summary(api->user, &v88diag);
    /* v89: toggle-walk preference + live latch. */
    KbmV89Diag v89diag;
    kbm_v89_diag(NULL, 0, 0, 0, 0, 0, 0, &v89diag);
    if (api->v89_summary) api->v89_summary(api->user, &v89diag);
    /* v90: toggle-crouch preference + live latch. */
    KbmV90Diag v90diag;
    kbm_v90_diag(NULL, 0, 0, 0, 0, 0, 0, &v90diag);
    if (api->v90_summary) api->v90_summary(api->user, &v90diag);
    /* v91: toggle-weapon-wheel preference + live latch. */
    KbmV91Diag v91diag;
    kbm_v91_diag(NULL, 0, 0, 0, 0, 0, 0, &v91diag);
    if (api->v91_summary) api->v91_summary(api->user, &v91diag);
    /* v92: toggle-cruise preference + live latch. */
    KbmV92Diag v92diag;
    kbm_v92_diag(NULL, 0, 0, 0, 0, 0, 0, &v92diag);
    if (api->v92_summary) api->v92_summary(api->user, &v92diag);
    /* v93: accessibility preset over the v86-v92+v94 preferences. */
    KbmV93Diag v93diag;
    kbm_v93_diag(NULL, NULL, 0, &v93diag);
    if (api->v93_summary) api->v93_summary(api->user, &v93diag);
    /* v94: toggle-brake preference + live latch. */
    KbmV94Diag v94diag;
    kbm_v94_diag(NULL, 0, 0, 0, 0, 0, 0, &v94diag);
    if (api->v94_summary) api->v94_summary(api->user, &v94diag);
    /* v74: still-mouse jitter test (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV74Diag v74diag;
    kbm_v74_diag(NULL, 0, &v74diag);
    if (api->v74_summary) api->v74_summary(api->user, &v74diag);
    /* v75: click-health test (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV75Diag v75diag;
    kbm_v75_diag(NULL, 0, &v75diag);
    if (api->v75_summary) api->v75_summary(api->user, &v75diag);
    /* v76: scroll-wheel encoder-health test (own lock in the
     * bridge; honest not_collected when no provider). */
    KbmV76Diag v76diag;
    kbm_v76_diag(NULL, 0, &v76diag);
    if (api->v76_summary) api->v76_summary(api->user, &v76diag);
    /* v77: aim-button (right) health test (own lock in the
     * bridge; honest not_collected when no provider). */
    KbmV77Diag v77diag;
    kbm_v77_diag(NULL, 0, &v77diag);
    if (api->v77_summary) api->v77_summary(api->user, &v77diag);
    /* v78: fast-flick sensor test (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV78Diag v78diag;
    kbm_v78_diag(NULL, 0, &v78diag);
    if (api->v78_summary) api->v78_summary(api->user, &v78diag);
    /* v79: keyboard W health test (own lock in the bridge;
     * honest not_collected when no provider). */
    KbmV79Diag v79diag;
    kbm_v79_diag(NULL, 0, &v79diag);
    if (api->v79_summary) api->v79_summary(api->user, &v79diag);
    /* v80: consolidated PC-quality verdict over v66-v79
     * (read-only fold of the diags above; no new provider). */
    KbmV80Input v80in;
    v80in.verdict[KBM_V80_CHECK_TICK] = v66diag.verdict;
    v80in.verdict[KBM_V80_CHECK_RAW_AGE] = v67diag.verdict;
    v80in.verdict[KBM_V80_CHECK_DPI] = v69diag.verdict;
    v80in.verdict[KBM_V80_CHECK_ACCEL] = v70diag.verdict;
    v80in.verdict[KBM_V80_CHECK_JITTER] = v74diag.verdict;
    v80in.verdict[KBM_V80_CHECK_CLICK] = v75diag.verdict;
    v80in.verdict[KBM_V80_CHECK_SCROLL] = v76diag.verdict;
    v80in.verdict[KBM_V80_CHECK_AIM] = v77diag.verdict;
    v80in.verdict[KBM_V80_CHECK_FLICK] = v78diag.verdict;
    v80in.verdict[KBM_V80_CHECK_KEY] = v79diag.verdict;
    v80in.dpi_deviation_pct = v69diag.deviation_pct;
    KbmV80Diag v80diag;
    kbm_v80_evaluate(&v80in, &v80diag);
    /* v81: one-glance startup readiness (bridge provider
     * under this same API lock; honest not_collected when
     * no provider). Read-only, no gate loosened. */
    KbmV81Diag v81diag;
    kbm_v81_evaluate(NULL, &v81diag);
    if (api->v81_summary) api->v81_summary(api->user, &v81diag);
    /* v48: extended scan range / sliced cost diagnostics. */
    KbmV48Diag v48diag;
    kbm_v48_diag(NULL, &v48diag);
    if (api->v48_summary) api->v48_summary(api->user, &v48diag);
    /* v49: absolute-pointer diagnostics. */
    KbmV49Diag v49diag;
    kbm_v49_diag(NULL, &v49diag);
    if (api->v49_summary) api->v49_summary(api->user, &v49diag);
    /* v50: large descriptor/report diagnostics. */
    KbmV50Diag v50diag;
    kbm_v50_diag(NULL, &v50diag);
    if (api->v50_summary) api->v50_summary(api->user, &v50diag);
    /* v53: system-identity collector (bridge probes candidate
     * param.json paths for the running title). Default is honest
     * not_collected; only a v52-proven collection counts below. */
    KbmV53Diag v53diag;
    kbm_v53_diag_default(&v53diag);
    if (api->v53_summary) api->v53_summary(api->user, &v53diag);
    int v53_proven = v53diag.proven && v53diag.rung1_may_count &&
                     !strcmp(v53diag.title_id, ev.title_id);
    /* v54: AOB signature collection for rung 2. Only a finished
     * scan of THIS title feeds the ladder; xo/truncated/drift
     * stay unknown (-1), complete zero/not-unique is known -2. */
    KbmV54Diag v54diag;
    kbm_v54_diag_default(&v54diag);
    if (api->v54_summary) api->v54_summary(api->user, &v54diag);
    int v54_this_title = v54diag.collected &&
                         !strcmp(v54diag.title_id, ev.title_id);
    /* v55: site-context collection for rung 3. Only a finished
     * context verdict of THIS title feeds the ladder; unknown
     * context (nothing frozen yet) stays -1, a proven mismatch
     * is known 0, and rung 3 counts only on context_match. */
    KbmV55Diag v55diag;
    kbm_v55_diag_default(&v55diag);
    if (api->v55_summary) api->v55_summary(api->user, &v55diag);
    int v55_this_title = v55diag.collected &&
                         !strcmp(v55diag.title_id, ev.title_id);
    /* v56: cave/state cleanliness for rung 4. Only a finished
     * verdict of THIS title feeds the ladder; a candidate probe
     * on an unproven combo and XO/drift stay unknown (-1), a
     * proven foreign/corrupt cave/state is known 0. */
    KbmV56Diag v56diag;
    kbm_v56_diag_default(&v56diag);
    if (api->v56_summary) api->v56_summary(api->user, &v56diag);
    int v56_this_title = v56diag.collected &&
                         !strcmp(v56diag.title_id, ev.title_id);
    /* v57: writable proof for rung 5, journaled from the real
     * camera-hook installer. Only a journal of THIS title feeds
     * the ladder; found-ours/candidate/blocked stay unknown (-1),
     * a proven-layout write failure is known 0. */
    KbmV57Diag v57diag;
    kbm_v57_diag_default(&v57diag);
    if (api->v57_summary) api->v57_summary(api->user, &v57diag);
    int v57_this_title = v57diag.collected &&
                         !strcmp(v57diag.title_id, ev.title_id);
    /* v58: rollback rehearsal for rung 6, journaled from the staged
     * drain->restore->quiet->reinstall->resume machine. Only a
     * journal of THIS title feeds the ladder; timeouts/aborts stay
     * unknown (-1), a proven restore/reinstall failure is known 0. */
    KbmV58Diag v58diag;
    kbm_v58_diag_default(&v58diag);
    if (api->v58_summary) api->v58_summary(api->user, &v58diag);
    int v58_this_title = v58diag.collected &&
                         !strcmp(v58diag.title_id, ev.title_id);
    /* v59: console-proof bundle for rung 7, built from the rung
     * 1-6 evidence above for THIS title. On the host no collector
     * runs, so this stays not_collected; on the console the code
     * is issued for Miguel's photo, but readiness is not proof:
     * console_proof_for_ladder stays -1 until an external photo/
     * log check is frozen into a later release. Nothing is faked. */
    KbmV59Input v59in;
    memset(&v59in, 0, sizeof v59in);
    v59in.collected = ev.title_id[0] &&
        (v53diag.rounds > 0 || v54_this_title || v55_this_title ||
         v56_this_title || v57_this_title || v58_this_title);
    v59in.provenance = v59in.collected ? KBM_V59_PROV_CONSOLE
                                       : KBM_V59_PROV_NONE;
    snprintf(v59in.title_id, sizeof v59in.title_id, "%s", ev.title_id);
    snprintf(v59in.game_version, sizeof v59in.game_version, "%s",
             v53_proven && v53diag.game_version[0]
                 ? v53diag.game_version : ev.game_version);
    v59in.firmware = ev.firmware;
    v59in.identity_system = v53_proven ? 1 : -1;
    v59in.aob_one_hit = !v54_this_title ? -1
        : v54diag.aob_hits_for_ladder == 1 ? 1
        : v54diag.aob_hits_for_ladder == -2 ? 0 : -1;
    v59in.expected_bytes = v55_this_title
        ? v55diag.expected_bytes_for_ladder : -1;
    v59in.cave_clean = v56_this_title
        ? v56diag.cave_clean_for_ladder : -1;
    v59in.writable = v57_this_title
        ? v57diag.writable_for_ladder : -1;
    v59in.rollback = v58_this_title
        ? v58diag.rollback_for_ladder : -1;
    v59in.profile_key_complete = v31key_complete;
    v59in.context_hash = v55_this_title ? v55diag.context_hash : 0;
    v59in.cave_hash = v56_this_title ? v56diag.cave_hash : 0;
    v59in.state_hash = v56_this_title ? v56diag.state_hash : 0;
    v59in.pid_write = v57_this_title ? v57diag.pid : -1;
    v59in.pid_rollback = v58_this_title ? v58diag.pid : -1;
    /* external_photo_verified stays 0 in runtime: no self-proof. */
    KbmV59Diag v59diag;
    kbm_v59_evaluate(&v59in, &v59diag);
    /* v51: promotion ladder for this combo. Identity is the v53
     * system collection when proven, else camera_code_match
     * (circular) or not collected. Nothing is faked. */
    KbmV51Input v51in;
    memset(&v51in, 0, sizeof v51in);
    v51in.title_id = ev.title_id;
    v51in.game_version = ev.game_version;
    v51in.firmware = ev.firmware;
    if (v53_proven && v53diag.game_version[0])
        v51in.game_version = v53diag.game_version;
    v51in.identity_source = v53_proven
        ? KBM_V51_IDENTITY_SYSTEM
        : ev.version_by_camera_match
        ? KBM_V51_IDENTITY_CAMERA_MATCH : KBM_V51_IDENTITY_NONE;
    v51in.aob_hits = v54_this_title ? v54diag.aob_hits_for_ladder
                   : ev.signature_unique == 1 ? 1
                   : ev.signature_unique == 0 ? -2 : -1;
    v51in.expected_bytes_ok = v55_this_title
        ? v55diag.expected_bytes_for_ladder : -1;
    v51in.cave_clean = v56_this_title
        ? v56diag.cave_clean_for_ladder : -1;
    v51in.writable_ok = v57_this_title
        ? v57diag.writable_for_ladder : -1;
    v51in.rollback_rehearsed = v58_this_title
        ? v58diag.rollback_for_ladder : -1;
    v51in.console_proof = v59diag.console_proof_for_ladder;
    v51in.profile_key_complete = v31key_complete;
    KbmV51Diag v51diag;
    kbm_v51_diag(&v51in, &v51diag);
    /* v60: profile-key collection (install/model/kstuff/elfldr).
     * Until v59 the four parts were hardcoded empty, so the key
     * could never complete and the ladder/v59 bundle could never
     * close. Install comes from the v53 source path + v54 text
     * verdict; model/stack presence from the bridge probe.
     * Presence without version+hash stays incomplete, named. */
    KbmV60ProbeDiag v60probe;
    kbm_v60_probe_default(&v60probe);
    if (api->v60_summary) api->v60_summary(api->user, &v60probe);
    KbmV60Input v60in;
    memset(&v60in, 0, sizeof v60in);
    v60in.collected = ev.title_id[0] &&
        (v53diag.rounds > 0 || v54_this_title || v60probe.collected);
    v60in.firmware = ev.firmware;
    snprintf(v60in.title_id, sizeof v60in.title_id, "%s", ev.title_id);
    snprintf(v60in.game_version, sizeof v60in.game_version, "%s",
             v53_proven && v53diag.game_version[0]
                 ? v53diag.game_version : ev.game_version);
    if (v53_proven) {
        int text_state = !v54_this_title ? 0
            : !strcmp(v54diag.verdict, "xo_no_aob") ? 2
            : v54diag.text_readable > 0 ? 1 : 0;
        kbm_v60_install_from_source(v53diag.source_index, text_state,
            v60in.install.value, sizeof v60in.install.value);
        if (v60in.install.value[0])
            v60in.install.provenance = KBM_V60_PROV_OBSERVED;
    }
    if (v60probe.model_value[0]) {
        snprintf(v60in.model.value, sizeof v60in.model.value, "%s",
                 v60probe.model_value);
        v60in.model.provenance = KBM_V60_PROV_OBSERVED;
    }
    /* Stack comm names are presence only; copy token chars only
     * so a hostile comm can never break the key or the JSON. */
    {
        const char *srcs[2] = { v60probe.kstuff_comm,
                                v60probe.elfldr_comm };
        KbmV60Part *dsts[2] = { &v60in.kstuff, &v60in.elfldr };
        for (int i = 0; i < 2; ++i) {
            size_t o = 0;
            for (size_t k = 0; srcs[i][k] && o + 1 < sizeof dsts[i]->value; ++k) {
                char c = srcs[i][k];
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '.' || c == '_' ||
                    c == '-')
                    dsts[i]->value[o++] = c;
            }
            dsts[i]->value[o] = 0;
            if (o) dsts[i]->provenance = KBM_V60_PROV_OBSERVED;
        }
    }
    KbmV60Diag v60diag;
    kbm_v60_evaluate(&v60in, &v60diag);
    if (v60diag.complete_for_ladder != v31key_complete) {
        /* Re-feed the ladder, the v59 bundle and the v31 key/
         * decision with the collected completeness. */
        v31key_complete = v60diag.complete_for_ladder;
        if (kbm_v31_profile_key(v31key, sizeof v31key, ev.firmware,
                                ev.title_id, v60in.game_version,
                                v60diag.install, v60diag.model,
                                v60diag.kstuff, v60diag.elfldr,
                                &v31key_complete) < 0)
            v31key[0] = 0;
        v31d = kbm_v31_decide(&v31cls, v31key_complete, &v31in);
        v59in.profile_key_complete = v31key_complete;
        kbm_v59_evaluate(&v59in, &v59diag);
        v51in.profile_key_complete = v31key_complete;
        v51in.console_proof = v59diag.console_proof_for_ladder;
        kbm_v51_diag(&v51in, &v51diag);
    } else if (v60diag.proven_mask &
               (KBM_V60_BIT_INSTALL | KBM_V60_BIT_MODEL)) {
        /* Partial key: show proven install/model in the key
         * instead of "?" (completeness itself is unchanged). */
        int partial_complete = 0;
        if (kbm_v31_profile_key(v31key, sizeof v31key, ev.firmware,
                                ev.title_id, v60in.game_version,
                                v60diag.install, v60diag.model,
                                v60diag.kstuff, v60diag.elfldr,
                                &partial_complete) < 0)
            v31key[0] = 0;
    }
    /* v61: frozen-proof registry (profile table as data). The
     * built-in table is empty today (no console proof frozen
     * yet), so this honestly reports not_frozen and changes
     * nothing. When a row is frozen from Miguel's proof, it
     * closes rung 3 (context hash), the stack key parts (only
     * if this console saw that name) and rung 7 (photo code+
     * digest presented to kbm_v59_verify against the live
     * bundle) with no further code change. Order matters for
     * the bundle digest: stack, then context, then photo. */
    KbmV61Combo v61combo;
    memset(&v61combo, 0, sizeof v61combo);
    v61combo.firmware = ev.firmware;
    snprintf(v61combo.title_id, sizeof v61combo.title_id, "%s",
             ev.title_id);
    snprintf(v61combo.game_version, sizeof v61combo.game_version,
             "%s", v60in.game_version);
    snprintf(v61combo.install, sizeof v61combo.install, "%s",
             v60diag.install);
    snprintf(v61combo.model, sizeof v61combo.model, "%s",
             v60diag.model);
    KbmV61Diag v61diag;
    kbm_v61_lookup(kbm_v61_table_row(0), kbm_v61_table_count(),
                   &v61combo, &v61diag);
    {
        const char *frozen_k = kbm_v61_stack_part(
            &v61diag, 0, v60probe.kstuff_comm);
        const char *frozen_e = kbm_v61_stack_part(
            &v61diag, 1, v60probe.elfldr_comm);
        int stack_changed = 0;
        if (frozen_k[0] && strcmp(v60in.kstuff.value, frozen_k)) {
            snprintf(v60in.kstuff.value, sizeof v60in.kstuff.value,
                     "%s", frozen_k);
            v60in.kstuff.provenance = KBM_V60_PROV_FROZEN;
            stack_changed = 1;
        }
        if (frozen_e[0] && strcmp(v60in.elfldr.value, frozen_e)) {
            snprintf(v60in.elfldr.value, sizeof v60in.elfldr.value,
                     "%s", frozen_e);
            v60in.elfldr.provenance = KBM_V60_PROV_FROZEN;
            stack_changed = 1;
        }
        if (stack_changed) {
            kbm_v60_evaluate(&v60in, &v60diag);
            v31key_complete = v60diag.complete_for_ladder;
            if (kbm_v31_profile_key(v31key, sizeof v31key,
                                    ev.firmware, ev.title_id,
                                    v60in.game_version,
                                    v60diag.install, v60diag.model,
                                    v60diag.kstuff, v60diag.elfldr,
                                    &v31key_complete) < 0)
                v31key[0] = 0;
            v31d = kbm_v31_decide(&v31cls, v31key_complete, &v31in);
            v59in.profile_key_complete = v31key_complete;
            kbm_v59_evaluate(&v59in, &v59diag);
            v51in.profile_key_complete = v31key_complete;
            v51in.console_proof = v59diag.console_proof_for_ladder;
            kbm_v51_diag(&v51in, &v51diag);
        }
        int rung3 = kbm_v61_context_rung3(
            &v61diag, v55_this_title ? v55diag.verdict : "",
            v55diag.site_kind,
            v55_this_title ? v55diag.context_hash : 0,
            v51in.expected_bytes_ok);
        if (rung3 != v51in.expected_bytes_ok) {
            v51in.expected_bytes_ok = rung3;
            v59in.expected_bytes = rung3;
            kbm_v59_evaluate(&v59in, &v59diag);
            v51in.console_proof = v59diag.console_proof_for_ladder;
            kbm_v51_diag(&v51in, &v51diag);
        }
        if (v61diag.applies_mask & KBM_V61_BIT_PHOTO) {
            v59in.external_photo_verified = 1;
            snprintf(v59in.presented_code,
                     sizeof v59in.presented_code, "%s",
                     v61diag.photo_code);
            v59in.presented_digest = v61diag.photo_digest;
            kbm_v59_evaluate(&v59in, &v59diag);
            v51in.console_proof = v59diag.console_proof_for_ladder;
            kbm_v51_diag(&v51in, &v51diag);
        }
    }
    /* v62: freeze-readiness check over the live snapshot
     * above. Answers whether this console's evidence is
     * complete enough to freeze as one v61 row, naming every
     * missing piece and the single next action. Ready is not
     * proof and not frozen: proof_ref stays empty in runtime,
     * so no candidate row is ever self-issued here. */
    KbmV62Input v62in;
    memset(&v62in, 0, sizeof v62in);
    v62in.collected = v59in.collected || v60diag.collected ||
                      v61diag.collected;
    v62in.firmware = ev.firmware;
    snprintf(v62in.title_id, sizeof v62in.title_id, "%s",
             ev.title_id);
    snprintf(v62in.game_version, sizeof v62in.game_version,
             "%s", v60in.game_version);
    snprintf(v62in.install, sizeof v62in.install, "%s",
             v60diag.install);
    snprintf(v62in.model, sizeof v62in.model, "%s",
             v60diag.model);
    v62in.identity_system = v59in.identity_system;
    v62in.aob_one_hit = v59in.aob_one_hit;
    v62in.expected_bytes = v59in.expected_bytes;
    v62in.cave_clean = v59in.cave_clean;
    v62in.writable = v59in.writable;
    v62in.rollback = v59in.rollback;
    if (v55_this_title) {
        snprintf(v62in.context_verdict,
                 sizeof v62in.context_verdict, "%s",
                 v55diag.verdict);
        v62in.context_site_kind = v55diag.site_kind;
        v62in.context_hash = v55diag.context_hash;
    }
    snprintf(v62in.kstuff, sizeof v62in.kstuff, "%s",
             v60diag.kstuff);
    snprintf(v62in.elfldr, sizeof v62in.elfldr, "%s",
             v60diag.elfldr);
    v62in.profile_key_complete = v31key_complete;
    v62in.bundle_ready = v59diag.ready_for_photo;
    snprintf(v62in.photo_code, sizeof v62in.photo_code, "%s",
             v59diag.proof_code);
    v62in.photo_digest = v59diag.digest;
    v62in.bundle_pid = v59diag.pid;
    v62in.frozen_applies_mask = v61diag.applies_mask;
    /* proof_ref intentionally empty: external check pending. */
    KbmV62Diag v62diag;
    kbm_v62_evaluate(&v62in, &v62diag);
    /* v63+v64+v65: combo-change guard with a baseline that
     * persists across boots. The record is loaded once,
     * before anything is adopted, so a change made while the
     * console was off is detected like a change in one boot.
     * A changed/corrupt baseline is never overwritten
     * silently; the only exit is the v65 human ack/quarantine,
     * code-bound to the exact state shown (see kbm_v65.h). */
    static int v64_load_tried;
    static uint64_t v64_record_fingerprint;
    static int v64_load_status;
    static char v64_load_reason[64];
    static KbmV63Snapshot v64_baseline;
    static int v64_baseline_present;
    static int v64_baseline_from_disk;
    static int v64_baseline_persisted;
    static int v64_save_failed;
    static int v64_save_attempts;
    static uint32_t v64_baseline_seq;
    if (!v64_load_tried) {
        v64_load_tried = 1;
        if (!api->v64_baseline_load || !api->v64_baseline_save) {
            v64_load_status = KBM_V64_LOAD_NO_PROVIDER;
        } else {
            static char rec[KBM_V64_RECORD_MAX];
            size_t rec_len = 0;
            int st = api->v64_baseline_load(api->user, rec,
                                            sizeof rec, &rec_len);
            if (st == KBM_V64_LOAD_LOADED)
                v64_record_fingerprint =
                    v65_fingerprint(rec, rec_len);
            if (st == KBM_V64_LOAD_LOADED) {
                KbmV64Record parsed;
                if (kbm_v64_decode(rec, rec_len, &parsed,
                                   v64_load_reason,
                                   sizeof v64_load_reason) == 0) {
                    v64_load_status = KBM_V64_LOAD_LOADED;
                    v64_baseline = parsed.snapshot;
                    v64_baseline_present = 1;
                    v64_baseline_from_disk = 1;
                    v64_baseline_persisted = 1;
                    v64_baseline_seq = parsed.seq;
                } else {
                    v64_load_status = KBM_V64_LOAD_CORRUPT;
                }
            } else if (st == KBM_V64_LOAD_NOT_FOUND ||
                       st == KBM_V64_LOAD_CORRUPT ||
                       st == KBM_V64_LOAD_IO_ERROR ||
                       st == KBM_V64_LOAD_TOO_BIG) {
                v64_load_status = st;
            } else {
                v64_load_status = KBM_V64_LOAD_IO_ERROR;
                snprintf(v64_load_reason, sizeof v64_load_reason,
                         "bad_load_status");
            }
        }
    }
    KbmV64Input v64in;
    memset(&v64in, 0, sizeof v64in);
    v64in.load_status = v64_load_status;
    v64in.baseline_present = v64_baseline_present;
    v64in.baseline_from_disk = v64_baseline_from_disk;
    v64in.baseline = v64_baseline;
    v64in.baseline_seq = v64_baseline_seq;
    v64in.baseline_persisted = v64_baseline_persisted;
    v64in.save_failed = v64_save_failed && v64_save_attempts < 3;
    v64in.current.collected = v62in.collected;
    v64in.current.firmware = v62in.firmware;
    snprintf(v64in.current.title_id,
             sizeof v64in.current.title_id, "%s", v62in.title_id);
    snprintf(v64in.current.game_version,
             sizeof v64in.current.game_version, "%s",
             v62in.game_version);
    snprintf(v64in.current.install,
             sizeof v64in.current.install, "%s", v62in.install);
    snprintf(v64in.current.model,
             sizeof v64in.current.model, "%s", v62in.model);
    snprintf(v64in.current.kstuff,
             sizeof v64in.current.kstuff, "%s", v62in.kstuff);
    snprintf(v64in.current.elfldr,
             sizeof v64in.current.elfldr, "%s", v62in.elfldr);
    v64in.current.context_hash = v62in.context_hash;
    KbmV64Diag v64diag;
    kbm_v64_evaluate(&v64in, &v64diag);
    /* v65: human ack/quarantine, code-bound to this state. */
    if (!v64_record_fingerprint &&
        (v64_load_status == KBM_V64_LOAD_CORRUPT ||
         v64_load_status == KBM_V64_LOAD_TOO_BIG ||
         v64_load_status == KBM_V64_LOAD_IO_ERROR)) {
        char tmp[80];
        int tn = snprintf(tmp, sizeof tmp, "%d:%s",
                          v64_load_status, v64_load_reason);
        v64_record_fingerprint = v65_fingerprint(
            tmp, tn > 0 ? (size_t)tn : 0);
    }
    KbmV65Input v65in;
    memset(&v65in, 0, sizeof v65in);
    v65in.collected = v64diag.collected;
    v65in.load_status = v64_load_status;
    v65in.baseline_present = v64_baseline_present;
    v65in.baseline_seq = v64diag.baseline_seq;
    v65in.baseline_checksum = v64diag.baseline_checksum;
    v65in.record_fingerprint = v64_record_fingerprint;
    v65in.changed_mask = v64diag.guard.changed_mask;
    v65in.current_digest = v64diag.guard.current_digest;
    v65in.current_core_complete =
        kbm_v64_core_complete(&v64in.current);
    v65in.pending_action = g_v65_pending_action;
    snprintf(v65in.pending_code, sizeof v65in.pending_code,
             "%s", g_v65_pending_code);
    KbmV65Diag v65diag;
    kbm_v65_evaluate(&v65in, &v65diag);
    if (g_v65_pending_action) {
        g_v65_pending_action = KBM_V65_ACTION_NONE;
        g_v65_pending_code[0] = '\0';
        snprintf(g_v65_last_verdict, sizeof g_v65_last_verdict,
                 "%s", v65diag.verdict);
        snprintf(g_v65_last_pt, sizeof g_v65_last_pt, "%s",
                 v65diag.next_action_pt);
    }
    if (v65diag.quarantine_may_apply) {
        char qmsg[160] = {0};
        if (api->v65_baseline_quarantine &&
            api->v65_baseline_quarantine(api->user, qmsg,
                                         sizeof qmsg) == 0) {
            /* Record preserved aside; fresh reference may now
             * be adopted from the current combo below. */
            v64_load_status = KBM_V64_LOAD_NOT_FOUND;
            v64_load_reason[0] = '\0';
            v64_record_fingerprint = 0;
            v64_baseline_present = 0;
            v64_baseline_from_disk = 0;
            v64_baseline_persisted = 0;
            v64_baseline_seq = 0;
            v64_save_failed = 0;
            v64_save_attempts = 0;
            v64in.load_status = v64_load_status;
            v64in.baseline_present = 0;
            v64in.baseline_from_disk = 0;
            v64in.baseline_seq = 0;
            v64in.baseline_persisted = 0;
            v64in.save_failed = 0;
            memset(&v64in.baseline, 0, sizeof v64in.baseline);
            kbm_v64_evaluate(&v64in, &v64diag);
            if (qmsg[0])
                snprintf(g_v65_last_pt, sizeof g_v65_last_pt,
                         "%s", qmsg);
        } else {
            snprintf(v65diag.verdict, sizeof v65diag.verdict,
                     "%s", "quarantine_failed");
            snprintf(v65diag.next_action_pt,
                     sizeof v65diag.next_action_pt, "%s",
                     qmsg[0] ? qmsg :
                     "não foi possível guardar o registro de "
                     "lado; ele não foi apagado nem tocado");
            snprintf(g_v65_last_verdict,
                     sizeof g_v65_last_verdict, "%s",
                     v65diag.verdict);
            snprintf(g_v65_last_pt, sizeof g_v65_last_pt, "%s",
                     v65diag.next_action_pt);
        }
    } else if (v65diag.ack_may_apply) {
        v64in.ack_change = 1;
        kbm_v64_evaluate(&v64in, &v64diag);
    }
    if (v64diag.should_adopt_baseline) {
        v64_baseline = v64in.current;
        v64_baseline_present = 1;
        v64_baseline_from_disk = 0;
        v64_baseline_persisted = 0;
        v64_baseline_seq = v64diag.baseline_seq;
        v64_save_attempts = 0;
        v64_save_failed = 0;
    }
    if (v64diag.should_save_baseline &&
        api->v64_baseline_save && v64_save_attempts < 3) {
        char rec[KBM_V64_RECORD_MAX];
        int rec_len = kbm_v64_encode(&v64_baseline,
                                     v64_baseline_seq,
                                     rec, sizeof rec);
        v64_save_attempts++;
        if (rec_len > 0 &&
            api->v64_baseline_save(api->user, rec,
                                   (size_t)rec_len) == 0) {
            v64_baseline_persisted = 1;
            v64_save_failed = 0;
            v64diag.persisted = 1;
            if (v64_load_status == KBM_V64_LOAD_NOT_FOUND)
                v64_load_status = KBM_V64_LOAD_LOADED;
        } else {
            v64_save_failed = 1;
            v64diag.persisted = 0;
            if (v64_save_attempts >= 3)
                snprintf(v64diag.next_action_pt,
                         sizeof v64diag.next_action_pt,
                         "salvar a referência falhou 3 vezes; "
                         "mandar foto desta linha, a referência "
                         "vale só neste boot");
        }
    }
    KbmV63Diag v63diag = v64diag.guard;
    /* v82: one-button diagnostic (read-only fold of the
     * v81/v80/v63 diags above; renderer_ready stays 0 until
     * an in-game renderer is proven, never faked). */
    KbmV82Input v82in;
    memset(&v82in, 0, sizeof(v82in));
    v82in.startup_verdict = v81diag.verdict;
    v82in.startup_blocker = v81diag.blocker_id;
    v82in.startup_next_pt = v81diag.next_action_pt;
    v82in.startup_gates_ok = v81diag.gates_ok;
    v82in.startup_gates_total = v81diag.gates_total;
    v82in.ready_to_play = v81diag.ready_to_play;
    v82in.raw_ready = v81diag.raw_ready;
    v82in.quality_verdict = v80diag.verdict;
    v82in.quality_worst = v80diag.worst_id;
    v82in.quality_next_pt = v80diag.next_action_pt;
    v82in.quality_clean = v80diag.clean;
    v82in.quality_total = v80diag.total;
    v82in.combo_verdict = v63diag.verdict;
    v82in.combo_next_pt = v63diag.next_action_pt;
    v82in.renderer_ready = 0;
    KbmV82Diag v82diag;
    kbm_v82_evaluate(&v82in, &v82diag);
    /* v83: session stability sampler (read-only; fed by the
     * bridge uptime + v81 verdict on each API poll. A poll
     * gap > 120 s breaks the proven streak, never fakes
     * 30 min). Host without a bridge = not_collected. */
    static KbmV83State v83state;
    KbmV83Sample v83in;
    memset(&v83in, 0, sizeof(v83in));
    v83in.collected = v81diag.collected && api->rt != NULL;
    v83in.uptime_s = api->rt ? api->rt->uptime_s : 0;
    v83in.ready_raw = v81diag.raw_ready;
    v83in.ready_to_play = v81diag.ready_to_play;
    v83in.blocker_id = v81diag.blocker_id;
    v83in.startup_verdict = v81diag.verdict;
    KbmV83Diag v83diag;
    kbm_v83_sample(&v83state, &v83in, &v83diag);
    /* v84: recovery-time sampler (read-only; same feed as
     * v83, times each observed ready_raw loss until raw
     * aim returns. A poll gap voids the timing). */
    static KbmV84State v84state;
    KbmV84Sample v84in;
    memset(&v84in, 0, sizeof(v84in));
    v84in.collected = v81diag.collected && api->rt != NULL;
    v84in.uptime_s = api->rt ? api->rt->uptime_s : 0;
    v84in.ready_raw = v81diag.raw_ready;
    v84in.ready_to_play = v81diag.ready_to_play;
    v84in.blocker_id = v81diag.blocker_id;
    v84in.startup_verdict = v81diag.verdict;
    KbmV84Diag v84diag;
    kbm_v84_sample(&v84state, &v84in, &v84diag);
    /* v85: time-to-play sampler (read-only; same feed as
     * v83/v84, times first playable / first ready_raw from
     * the first observed sample and names the slowest
     * startup gate by dwell. Already-ready starts and poll
     * gaps stay unobserved). */
    static KbmV85State v85state;
    KbmV85Sample v85in;
    memset(&v85in, 0, sizeof(v85in));
    v85in.collected = v81diag.collected && api->rt != NULL;
    v85in.uptime_s = api->rt ? api->rt->uptime_s : 0;
    v85in.ready_raw = v81diag.raw_ready;
    v85in.ready_to_play = v81diag.ready_to_play;
    v85in.blocker_id = v81diag.blocker_id;
    v85in.startup_verdict = v81diag.verdict;
    KbmV85Diag v85diag;
    kbm_v85_sample(&v85state, &v85in, &v85diag);
    /* v52: system-identity evidence for rung 1, now fed by the
     * v53 bridge collector; without a proven collection this still
     * honestly reports not_collected/refused. */
    KbmV52Diag v52diag;
    kbm_v52_diag(NULL, &v52diag);
    if (v53diag.rounds > 0) {
        snprintf(v52diag.verdict, sizeof v52diag.verdict, "%s",
                 v53diag.verdict);
        snprintf(v52diag.cls, sizeof v52diag.cls, "%s", v53diag.cls);
        snprintf(v52diag.title_id, sizeof v52diag.title_id, "%s",
                 v53diag.title_id);
        snprintf(v52diag.game_version, sizeof v52diag.game_version,
                 "%s", v53diag.game_version);
        v52diag.fields_found = v53diag.fields_found;
        v52diag.rung1_may_count = v53_proven ? 1 : 0;
        v52diag.identity_system = v53_proven ? 1 : 0;
    }
    char v45map_label[16] = "";
    if (v45map && kbm_key_name(v45map))
        kbm_v37_layout_label(layout37, kbm_key_name(v45map),
                             v45map_label, sizeof v45map_label);
    const char *stage_prompt = kbm_v35_stage_prompt_id(stage);
    KbmV35Resolution stage_res;
    memset(&stage_res, 0, sizeof stage_res);
    if (stage_prompt)
        kbm_v35_resolve_id(v35prof, stage_prompt, &v35in, &stage_res);
    const char *stage_pc_key = stage_prompt
        ? stage_res.resolved_key : d.pc_key;
    char shadow_key[24]; const char *shadow_key_reason = "keep";
    kbm_v35_shadow_key(v35prof, (int)exf.would_show, &v35in,
                       shadow_key, sizeof shadow_key,
                       &shadow_key_reason);
    /* Per-prompt state for API/UI: action, context, current key,
     * source (binding/factory), refusal reason. */
    static char v35json[196608];
    {
        KbmJson vj; kbm_json_init(&vj, v35json, sizeof v35json);
        kbm_json_raw(&vj, "{\"profile\":");
        kbm_json_str(&vj, v35prof ? v35prof->id : "");
        kbm_json_raw(&vj, ",\"preset\":");
        kbm_json_str(&vj, v35prof ? v35prof->binding_preset : "");
        kbm_json_fmt(&vj, ",\"renderer_ready\":0,\"total\":%zu,"
            "\"resolved\":%zu,\"changed\":%zu,\"refused\":%zu,"
            "\"show_allowed\":%zu,\"prompts\":[",
            v35sum.total, v35sum.resolved, v35sum.changed,
            v35sum.refused, v35sum.show_allowed);
        size_t np = 0; const KbmV35PromptDef *defs = kbm_v35_prompts(&np);
        for (size_t i = 0; i < np; ++i) {
            KbmV35Resolution r;
            kbm_v35_resolve(v35prof, &defs[i], &v35in, &r);
            if (i) kbm_json_raw(&vj, ",");
            kbm_json_raw(&vj, "{\"id\":"); kbm_json_str(&vj, defs[i].id);
            kbm_json_raw(&vj, ",\"ps_prompt\":");
            kbm_json_str(&vj, defs[i].ps_prompt);
            kbm_json_raw(&vj, ",\"action\":");
            kbm_json_str(&vj, defs[i].action);
            kbm_json_raw(&vj, ",\"context\":");
            kbm_json_str(&vj, kbm_v34_context_name(defs[i].context_layer));
            kbm_json_raw(&vj, ",\"label_pt\":");
            kbm_json_str(&vj, defs[i].label_pt);
            kbm_json_raw(&vj, ",\"key\":");
            kbm_json_str(&vj, r.resolved_key);
            kbm_json_raw(&vj, ",\"alt_key\":");
            kbm_json_str(&vj, r.alt_key);
            kbm_json_raw(&vj, ",\"factory_key\":");
            kbm_json_str(&vj, r.factory_key);
            kbm_json_raw(&vj, ",\"source\":");
            kbm_json_str(&vj, r.source);
            kbm_json_fmt(&vj, ",\"changed\":%d,"
                "\"needs_exf_signal\":%d,\"in_current_context\":%d,"
                "\"show_allowed\":%d,\"draw_allowed\":%d,",
                r.changed, defs[i].needs_exf_signal,
                r.in_current_context, r.show_allowed, r.draw_allowed);
            kbm_json_raw(&vj, "\"would_show_key\":");
            kbm_json_str(&vj, r.would_show_key);
            kbm_json_raw(&vj, ",\"reason\":");
            kbm_json_str(&vj, r.reason);
            kbm_json_raw(&vj, ",\"reason_pt\":");
            kbm_json_str(&vj, r.reason_pt);
            kbm_json_raw(&vj, ",\"conflict_action\":");
            kbm_json_str(&vj, r.conflict_action);
            KbmV37Plan plan37;
            kbm_v37_plan(layout37, &r, &plan37);
            KbmV36Plan plan36 = plan37.plan;
            kbm_json_raw(&vj, ",\"keycap_label\":");
            kbm_json_str(&vj, plan36.display_label);
            kbm_json_raw(&vj, ",\"keycap_alt_label\":");
            kbm_json_str(&vj, plan36.alt_label);
            kbm_json_fmt(&vj, ",\"keycap_kind\":\"%s\","
                "\"keycap_gesture\":\"%s\",\"keycap_width\":%d,"
                "\"keycap_font_permille\":%d,\"keycap_fits\":%d,"
                "\"plan_allowed\":%d,\"plan_reason\":\"%s\"",
                plan36.kind, plan36.gesture, plan36.width_units,
                plan36.font_permille, plan36.label_fits,
                plan36.plan_allowed, plan36.reason);
            kbm_json_fmt(&vj, ",\"layout\":\"%s\",\"layout_relabeled\":%d,"
                "\"layout_alt_relabeled\":%d",
                kbm_layout_code(layout37), plan37.relabeled,
                plan37.alt_relabeled);
            kbm_json_raw(&vj, "}");
        }
        kbm_json_fmt(&vj, "],\"v36\":{\"planned\":%zu,\"hold\":%zu,"
            "\"mouse\":%zu,\"wheel\":%zu,\"chord\":%zu,"
            "\"labels_fit\":%zu,\"labels_total\":%zu,"
            "\"max_width_units\":%d,\"renderer_ready\":0}",
            v36sum.planned, v36sum.hold, v36sum.mouse, v36sum.wheel,
            v36sum.chord, v36sum.labels_fit, v36sum.labels_total,
            v36sum.max_width_units);
        kbm_json_fmt(&vj, ",\"v37\":{\"layout\":\"%s\",\"planned\":%zu,"
            "\"relabeled\":%zu,\"labels_fit\":%zu,\"labels_total\":%zu,"
            "\"max_width_units\":%d,\"renderer_ready\":0}",
            kbm_layout_code(layout37), v37sum.planned, v37sum.relabeled,
            v37sum.labels_fit, v37sum.labels_total,
            v37sum.max_width_units);
        kbm_json_fmt(&vj, ",\"v45\":{\"layout\":\"%s\",\"mode\":\"%s\","
            "\"movement_cluster\":\"%s\",\"mnemonic_bindings\":%zu,"
            "\"changed\":%zu,\"refused_conflict\":%zu,"
            "\"cluster_bindings\":%zu,\"map_position\":\"%s\","
            "\"map_label\":",
            kbm_layout_code(layout37),
            kbm_mnemonics_code(api->cfg->layout_mnemonics),
            v45sum.movement_cluster, v45sum.mnemonic_bindings,
            v45sum.changed, v45sum.refused_conflict,
            v45sum.cluster_bindings,
            v45map && kbm_key_name(v45map) ? kbm_key_name(v45map) : "");
        kbm_json_str(&vj, v45map_label);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v46\":{\"escalations\":%u,"
            "\"consec_stall\":%u,\"consec_other\":%u,"
            "\"consec_start\":%u,\"cache_paths\":%zu,"
            "\"cache_skipped\":%u,\"cache_reprobes\":%u,"
            "\"debounce_hits\":%u,\"last_reason\":",
            v46diag.escalations, v46diag.consec_stall,
            v46diag.consec_other, v46diag.consec_start,
            v46diag.cache_paths, v46diag.cache_skipped,
            v46diag.cache_reprobes, v46diag.debounce_hits);
        kbm_json_str(&vj, v46diag.last_reason[0]
                         ? v46diag.last_reason : "none");
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v47\":{\"measured_hz\":%d,"
            "\"window_hz\":%d,\"gap_hz\":%d,\"class_hz\":%d,"
            "\"peak_class_hz\":%d,\"nominal_hz\":%d,"
            "\"poll_timeout_ms\":%d,\"hs_proven\":%d,"
            "\"sleep_mode\":%d,\"max_batch\":%u,\"poll_late\":%u,"
            "\"reports_window\":%u,\"gap_p50_us\":%u,"
            "\"gap_p95_us\":%u,\"gap_p99_us\":%u,\"gap_max_us\":%u,"
            "\"evidence_age_ms\":%d,\"drain_transitions\":%u,"
            "\"backlog_drains\":%u,\"verdict\":",
            v47diag.measured_hz, v47diag.window_hz, v47diag.gap_hz,
            v47diag.class_hz, v47diag.peak_class_hz,
            v47diag.nominal_hz, v47diag.poll_timeout_ms,
            v47diag.hs_proven, v47diag.sleep_mode, v47diag.max_batch,
            v47diag.poll_late, v47diag.reports_window,
            v47diag.gap_p50_us, v47diag.gap_p95_us,
            v47diag.gap_p99_us, v47diag.gap_max_us,
            v47diag.evidence_age_ms, v47diag.drain_transitions,
            v47diag.backlog_drains);
        kbm_json_str(&vj, v47diag.verdict[0]
                         ? v47diag.verdict : "unknown_no_evidence");
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v48\":{\"passes\":%u,\"slices\":%u,"
            "\"slice\":%u,\"primary_paths\":%u,"
            "\"extended_paths\":%u,\"extended_per_pass\":%u,"
            "\"last_paths\":%u,\"last_probes\":%u,"
            "\"last_skips\":%u,\"last_finds\":%u,"
            "\"last_extended_finds\":%u,\"last_duration_ms\":%u,"
            "\"max_duration_ms\":%u,\"total_probes\":%u,"
            "\"total_skips\":%u,\"total_finds\":%u,"
            "\"total_extended_finds\":%u,\"backoffs\":%u,"
            "\"speedups\":%u,\"verdict\":",
            v48diag.passes, v48diag.slices, v48diag.slice,
            v48diag.primary_paths, v48diag.extended_paths,
            v48diag.extended_per_pass, v48diag.last_paths,
            v48diag.last_probes, v48diag.last_skips,
            v48diag.last_finds, v48diag.last_extended_finds,
            v48diag.last_duration_ms, v48diag.max_duration_ms,
            v48diag.total_probes, v48diag.total_skips,
            v48diag.total_finds, v48diag.total_extended_finds,
            v48diag.backoffs, v48diag.speedups);
        kbm_json_str(&vj, v48diag.verdict[0]
                         ? v48diag.verdict : "unknown_no_pass");
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v49\":{\"reports\":%u,\"emitted\":%u,"
            "\"rebases\":%u,\"jumps\":%u,\"stale\":%u,"
            "\"tip_releases\":%u,\"clamped\":%u,"
            "\"relative_seen\":%u,\"last_dx\":%d,\"last_dy\":%d,"
            "\"range_x\":%d,\"range_y\":%d,\"active\":%d,"
            "\"reason\":",
            v49diag.reports, v49diag.emitted, v49diag.rebases,
            v49diag.jumps, v49diag.stale, v49diag.tip_releases,
            v49diag.clamped, v49diag.relative_seen,
            v49diag.last_dx, v49diag.last_dy,
            v49diag.range_x, v49diag.range_y, v49diag.active);
        kbm_json_str(&vj, v49diag.reason[0]
                         ? v49diag.reason : "unknown_no_sample");
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v50\":{\"parsed\":%u,\"large_ok\":%u,"
            "\"over_cap\":%u,\"parse_fail\":%u,\"max_desc_len\":%u,"
            "\"max_fields\":%u,\"max_report\":%u,\"last_desc_len\":%u,"
            "\"last_fields\":%u,\"last_report\":%u,\"cap_desc\":%u,"
            "\"cap_fields\":%u,\"cap_report\":%u,\"large_active\":%d,"
            "\"verdict\":",
            v50diag.parsed, v50diag.large_ok, v50diag.over_cap,
            v50diag.parse_fail, v50diag.max_desc_len, v50diag.max_fields,
            v50diag.max_report, v50diag.last_desc_len, v50diag.last_fields,
            v50diag.last_report, v50diag.cap_desc, v50diag.cap_fields,
            v50diag.cap_report, v50diag.large_active);
        kbm_json_str(&vj, v50diag.verdict[0]
                         ? v50diag.verdict : "unknown_no_descriptor");
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v51\":{\"steps_done\":%u,"
            "\"steps_missing\":%u,\"steps_done_count\":%d,"
            "\"next_step\":%d,\"out_of_order\":%d,"
            "\"collect_only\":%d,\"write_may_be_gated\":%d,"
            "\"verdict\":",
            v51diag.steps_done, v51diag.steps_missing,
            v51diag.steps_done_count, v51diag.next_step,
            v51diag.out_of_order, v51diag.collect_only,
            v51diag.write_may_be_gated);
        kbm_json_str(&vj, v51diag.verdict);
        kbm_json_raw(&vj, ",\"cls\":");
        kbm_json_str(&vj, v51diag.cls);
        kbm_json_raw(&vj, ",\"next_step_name\":");
        kbm_json_str(&vj, v51diag.next_step_name);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v52\":{\"fields_found\":%u,"
            "\"rung1_may_count\":%d,\"identity_system\":%d,"
            "\"verdict\":",
            v52diag.fields_found, v52diag.rung1_may_count,
            v52diag.identity_system);
        kbm_json_str(&vj, v52diag.verdict);
        kbm_json_raw(&vj, ",\"cls\":");
        kbm_json_str(&vj, v52diag.cls);
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v52diag.title_id);
        kbm_json_raw(&vj, ",\"game_version\":");
        kbm_json_str(&vj, v52diag.game_version);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v53\":{\"proven\":%d,\"rounds\":%d,"
            "\"candidates_tried\":%d,\"source_index\":%d,"
            "\"rung1_may_count\":%d,\"identity_system\":%d,"
            "\"fields_found\":%u,\"verdict\":",
            v53diag.proven, v53diag.rounds,
            v53diag.candidates_tried, v53diag.source_index,
            v53_proven ? 1 : 0, v53_proven ? 1 : 0,
            v53diag.fields_found);
        kbm_json_str(&vj, v53diag.verdict);
        kbm_json_raw(&vj, ",\"cls\":");
        kbm_json_str(&vj, v53diag.cls);
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v53diag.title_id);
        kbm_json_raw(&vj, ",\"game_version\":");
        kbm_json_str(&vj, v53diag.game_version);
        kbm_json_raw(&vj, ",\"source_path\":");
        kbm_json_str(&vj, v53diag.source_path);
        kbm_json_raw(&vj, ",\"last_error\":");
        kbm_json_str(&vj, v53diag.last_error);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v54\":{\"collected\":%d,\"running\":%d,"
            "\"complete\":%d,\"identity_ok\":%d,\"truncated\":%d,"
            "\"read_errors\":%u,\"text_bytes\":%llu,"
            "\"text_readable\":%llu,\"text_xo\":%llu,"
            "\"bytes_scanned\":%llu,\"ranges_scanned\":%u,"
            "\"orig_hits\":%d,\"jump_hits\":%d,"
            "\"orig_first_rva\":%llu,\"orig_second_rva\":%llu,"
            "\"jump_first_rva\":%llu,\"rung2_may_count\":%d,"
            "\"aob_hits_for_ladder\":%d,\"verdict\":",
            v54diag.collected, v54diag.running, v54diag.complete,
            v54diag.identity_ok, v54diag.truncated,
            v54diag.read_errors,
            (unsigned long long)v54diag.text_bytes,
            (unsigned long long)v54diag.text_readable,
            (unsigned long long)v54diag.text_xo,
            (unsigned long long)v54diag.bytes_scanned,
            v54diag.ranges_scanned, v54diag.orig_hits,
            v54diag.jump_hits,
            (unsigned long long)v54diag.orig_first_rva,
            (unsigned long long)v54diag.orig_second_rva,
            (unsigned long long)v54diag.jump_first_rva,
            v54_this_title ? v54diag.rung2_may_count : 0,
            v54_this_title ? v54diag.aob_hits_for_ladder : -1);
        kbm_json_str(&vj, v54diag.verdict);
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v54diag.title_id);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v55\":{\"collected\":%d,\"running\":%d,"
            "\"rung3_may_count\":%d,\"expected_bytes_for_ladder\":%d,"
            "\"site_rva\":%llu,\"pre_len\":%zu,\"post_len\":%zu,"
            "\"site_match\":%d,\"context_match\":%d,"
            "\"mismatch_index\":%d,"
            "\"context_hash\":\"%016llx\",\"window_hash\":\"%016llx\","
            "\"verdict\":",
            v55diag.collected, v55diag.running,
            v55_this_title ? v55diag.rung3_may_count : 0,
            v55_this_title ? v55diag.expected_bytes_for_ladder : -1,
            (unsigned long long)v55diag.site_rva,
            v55diag.pre_len, v55diag.post_len,
            v55diag.site_match, v55diag.context_match,
            v55diag.mismatch_index,
            (unsigned long long)v55diag.context_hash,
            (unsigned long long)v55diag.window_hash);
        kbm_json_str(&vj, v55diag.verdict);
        kbm_json_raw(&vj, ",\"site_kind\":");
        kbm_json_str(&vj, kbm_v55_site_kind_name(v55diag.site_kind));
        kbm_json_raw(&vj, ",\"context_proof\":");
        kbm_json_str(&vj, v55diag.context_proof);
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v55diag.title_id);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v56\":{\"collected\":%d,\"running\":%d,"
            "\"rung4_may_count\":%d,\"cave_clean_for_ladder\":%d,"
            "\"cave_rva\":%llu,\"state_rva\":%llu,"
            "\"cave_nonzero\":%zu,\"state_nonzero\":%zu,"
            "\"cave_mismatch_index\":%d,\"state_magic_ok\":%d,"
            "\"state_enabled\":%d,"
            "\"cave_hash\":\"%016llx\",\"state_hash\":\"%016llx\","
            "\"verdict\":",
            v56diag.collected, v56diag.running,
            v56_this_title ? v56diag.rung4_may_count : 0,
            v56_this_title ? v56diag.cave_clean_for_ladder : -1,
            (unsigned long long)v56diag.cave_rva,
            (unsigned long long)v56diag.state_rva,
            v56diag.cave_nonzero, v56diag.state_nonzero,
            v56diag.cave_mismatch_index, v56diag.state_magic_ok,
            v56diag.state_enabled,
            (unsigned long long)v56diag.cave_hash,
            (unsigned long long)v56diag.state_hash);
        kbm_json_str(&vj, v56diag.verdict);
        kbm_json_raw(&vj, ",\"provenance\":");
        kbm_json_str(&vj, kbm_v56_provenance_name(v56diag.provenance));
        kbm_json_raw(&vj, ",\"cave_class\":");
        kbm_json_str(&vj, kbm_v56_class_name(v56diag.cave_class));
        kbm_json_raw(&vj, ",\"state_class\":");
        kbm_json_str(&vj, kbm_v56_class_name(v56diag.state_class));
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v56diag.title_id);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v57\":{\"collected\":%d,\"running\":%d,"
            "\"rung5_may_count\":%d,\"writable_for_ladder\":%d,"
            "\"attempts\":%u,\"successes\":%u,\"pid\":%d,"
            "\"pre_read_ok\":%d,\"clean_before_ok\":%d,"
            "\"state_write_ok\":%d,\"state_readback_ok\":%d,"
            "\"cave_write_ok\":%d,\"cave_readback_ok\":%d,"
            "\"jump_write_ok\":%d,\"jump_readback_ok\":%d,"
            "\"state_pa_ok\":%d,\"verdict\":",
            v57diag.collected, v57diag.running,
            v57_this_title ? v57diag.rung5_may_count : 0,
            v57_this_title ? v57diag.writable_for_ladder : -1,
            v57diag.attempts, v57diag.successes, v57diag.pid,
            v57diag.pre_read_ok, v57diag.clean_before_ok,
            v57diag.state_write_ok, v57diag.state_readback_ok,
            v57diag.cave_write_ok, v57diag.cave_readback_ok,
            v57diag.jump_write_ok, v57diag.jump_readback_ok,
            v57diag.state_pa_ok);
        kbm_json_str(&vj, v57diag.verdict);
        kbm_json_raw(&vj, ",\"provenance\":");
        kbm_json_str(&vj, kbm_v57_provenance_name(v57diag.provenance));
        kbm_json_raw(&vj, ",\"failure_stage\":");
        kbm_json_str(&vj, kbm_v57_stage_name(v57diag.failure_stage));
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v57diag.title_id);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v58\":{\"collected\":%d,\"running\":%d,"
            "\"rung6_may_count\":%d,\"rollback_for_ladder\":%d,"
            "\"attempts\":%u,\"successes\":%u,\"pid\":%d,"
            "\"drain_ok\":%d,\"restore_write_ok\":%d,"
            "\"restore_readback_ok\":%d,\"quiet_ok\":%d,"
            "\"reinstall_write_ok\":%d,\"reinstall_readback_ok\":%d,"
            "\"resume_ok\":%d,\"enabled_off_ok\":%d,\"verdict\":",
            v58diag.collected, v58diag.running,
            v58_this_title ? v58diag.rung6_may_count : 0,
            v58_this_title ? v58diag.rollback_for_ladder : -1,
            v58diag.attempts, v58diag.successes, v58diag.pid,
            v58diag.drain_ok, v58diag.restore_write_ok,
            v58diag.restore_readback_ok, v58diag.quiet_ok,
            v58diag.reinstall_write_ok, v58diag.reinstall_readback_ok,
            v58diag.resume_ok, v58diag.enabled_off_ok);
        kbm_json_str(&vj, v58diag.verdict);
        kbm_json_raw(&vj, ",\"provenance\":");
        kbm_json_str(&vj, kbm_v58_provenance_name(v58diag.provenance));
        kbm_json_raw(&vj, ",\"failure_stage\":");
        kbm_json_str(&vj, kbm_v58_stage_name(v58diag.failure_stage));
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v58diag.title_id);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v59\":{\"collected\":%d,"
            "\"rung7_may_count\":%d,\"console_proof_for_ladder\":%d,"
            "\"ready_for_photo\":%d,\"proven_mask\":%u,"
            "\"missing_mask\":%u,\"digest\":\"%016llx\","
            "\"pid\":%d,\"firmware\":%u,\"verdict\":",
            v59diag.collected, v59diag.rung7_may_count,
            v59diag.console_proof_for_ladder, v59diag.ready_for_photo,
            v59diag.proven_mask, v59diag.missing_mask,
            (unsigned long long)v59diag.digest, v59diag.pid,
            v59diag.firmware);
        kbm_json_str(&vj, v59diag.verdict);
        kbm_json_raw(&vj, ",\"provenance\":");
        kbm_json_str(&vj, kbm_v59_provenance_name(v59diag.provenance));
        kbm_json_raw(&vj, ",\"proof_code\":");
        kbm_json_str(&vj, v59diag.proof_code);
        kbm_json_raw(&vj, ",\"title_id\":");
        kbm_json_str(&vj, v59diag.title_id);
        kbm_json_raw(&vj, ",\"game_version\":");
        kbm_json_str(&vj, v59diag.game_version);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v60\":{\"collected\":%d,"
            "\"complete_for_ladder\":%d,\"proven_mask\":%u,"
            "\"present_mask\":%u,\"missing_mask\":%u,"
            "\"digest\":\"%016llx\",\"probe_rounds\":%d,"
            "\"proc_scanned\":%d,\"sysctl_tried\":%d,"
            "\"sysctl_answered\":%d,\"verdict\":",
            v60diag.collected, v60diag.complete_for_ladder,
            v60diag.proven_mask, v60diag.present_mask,
            v60diag.missing_mask,
            (unsigned long long)v60diag.digest, v60probe.rounds,
            v60probe.proc_scanned, v60probe.sysctl_tried,
            v60probe.sysctl_answered);
        kbm_json_str(&vj, v60diag.verdict);
        kbm_json_raw(&vj, ",\"install\":");
        kbm_json_str(&vj, v60diag.install);
        kbm_json_raw(&vj, ",\"model\":");
        kbm_json_str(&vj, v60diag.model);
        kbm_json_raw(&vj, ",\"kstuff_seen\":");
        kbm_json_str(&vj, v60diag.kstuff_seen);
        kbm_json_raw(&vj, ",\"elfldr_seen\":");
        kbm_json_str(&vj, v60diag.elfldr_seen);
        kbm_json_raw(&vj, ",\"model_sysctl\":");
        kbm_json_str(&vj, v60probe.model_sysctl);
        kbm_json_raw(&vj, ",\"model_raw\":");
        kbm_json_str(&vj, v60probe.model_raw);
        kbm_json_raw(&vj, ",\"missing_pt\":");
        kbm_json_str(&vj, v60diag.missing_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v61\":{\"collected\":%d,"
            "\"table_rows\":%d,\"row_index\":%d,"
            "\"applies_mask\":%u,\"context_hash\":\"%016llx\","
            "\"verdict\":",
            v61diag.collected, v61diag.table_rows,
            v61diag.row_index, v61diag.applies_mask,
            (unsigned long long)v61diag.context_hash);
        kbm_json_str(&vj, v61diag.verdict);
        kbm_json_raw(&vj, ",\"reason\":");
        kbm_json_str(&vj, v61diag.reason);
        kbm_json_raw(&vj, ",\"proof_ref\":");
        kbm_json_str(&vj, v61diag.proof_ref);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v62\":{\"collected\":%d,"
            "\"ready\":%d,\"ready_mask\":%u,\"missing_mask\":%u,"
            "\"verdict\":",
            v62diag.collected, v62diag.ready,
            v62diag.ready_mask, v62diag.missing_mask);
        kbm_json_str(&vj, v62diag.verdict);
        kbm_json_raw(&vj, ",\"missing_pt\":");
        kbm_json_str(&vj, v62diag.missing_pt);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v62diag.next_action_pt);
        kbm_json_raw(&vj, ",\"candidate_row\":");
        kbm_json_str(&vj, v62diag.candidate_row);
        kbm_json_raw(&vj, ",\"row_refusal\":");
        kbm_json_str(&vj, v62diag.row_refusal);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v63\":{\"collected\":%d,"
            "\"changed_mask\":%u,\"unknown_mask\":%u,"
            "\"proof_carryover_allowed\":%d,\"collect_only\":%d,"
            "\"current_digest\":\"%016llx\",\"verdict\":",
            v63diag.collected, v63diag.changed_mask,
            v63diag.unknown_mask, v63diag.proof_carryover_allowed,
            v63diag.collect_only,
            (unsigned long long)v63diag.current_digest);
        kbm_json_str(&vj, v63diag.verdict);
        kbm_json_raw(&vj, ",\"game_direction\":");
        kbm_json_str(&vj, v63diag.game_direction);
        kbm_json_raw(&vj, ",\"firmware_direction\":");
        kbm_json_str(&vj, v63diag.firmware_direction);
        kbm_json_raw(&vj, ",\"changed_pt\":");
        kbm_json_str(&vj, v63diag.changed_pt);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v63diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v64\":{\"collected\":%d,"
            "\"baseline_present\":%d,\"baseline_from_disk\":%d,"
            "\"persisted\":%d,\"baseline_seq\":%u,"
            "\"baseline_checksum\":\"%016llx\","
            "\"save_attempts\":%d,\"verdict\":",
            v64diag.collected, v64diag.baseline_present,
            v64diag.baseline_from_disk, v64diag.persisted,
            v64diag.baseline_seq,
            (unsigned long long)v64diag.baseline_checksum,
            v64_save_attempts);
        kbm_json_str(&vj, v64diag.verdict);
        kbm_json_raw(&vj, ",\"load_status\":");
        kbm_json_str(&vj, kbm_v64_load_status_name(v64_load_status));
        kbm_json_raw(&vj, ",\"load_reason\":");
        kbm_json_str(&vj, v64_load_reason);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v64diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v65\":{\"collected\":%d,"
            "\"ack_ready\":%d,\"quarantine_ready\":%d,\"code\":",
            v65diag.collected, v65diag.ack_ready,
            v65diag.quarantine_ready);
        kbm_json_str(&vj, v65diag.code);
        kbm_json_raw(&vj, ",\"verdict\":");
        kbm_json_str(&vj, v65diag.verdict);
        kbm_json_raw(&vj, ",\"last_verdict\":");
        kbm_json_str(&vj, g_v65_last_verdict);
        kbm_json_raw(&vj, ",\"last_pt\":");
        kbm_json_str(&vj, g_v65_last_pt);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v65diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v66\":{\"collected\":%d,\"hz\":%d,"
            "\"period_us\":%u,\"ticks\":%llu,\"window_ticks\":%u,"
            "\"late_pct\":%u,\"severe_ticks\":%u,"
            "\"skipped_deadlines\":%u,\"skipped_total\":%llu,"
            "\"lateness_p50_us\":%u,\"lateness_p95_us\":%u,"
            "\"lateness_max_us\":%u,\"work_p50_us\":%u,"
            "\"work_p95_us\":%u,\"work_max_us\":%u,"
            "\"interval_dev_max_us\":%u,\"reconfigurations\":%llu,"
            "\"verdict\":",
            v66diag.collected, v66diag.hz, v66diag.period_us,
            (unsigned long long)v66diag.ticks, v66diag.window_ticks,
            v66diag.late_pct, v66diag.severe_ticks,
            v66diag.skipped_deadlines,
            (unsigned long long)v66diag.skipped_total,
            v66diag.lateness_p50_us, v66diag.lateness_p95_us,
            v66diag.lateness_max_us, v66diag.work_p50_us,
            v66diag.work_p95_us, v66diag.work_max_us,
            v66diag.interval_dev_max_us,
            (unsigned long long)v66diag.reconfigurations);
        kbm_json_str(&vj, v66diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v66diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v67\":{\"collected\":%d,\"hz\":%d,"
            "\"period_us\":%u,\"flushes\":%llu,\"reports_total\":%llu,"
            "\"window_flushes\":%u,\"window_reports\":%u,"
            "\"reports_per_flush_x100\":%u,\"max_batch_reports\":%u,"
            "\"oldest_p50_us\":%u,\"oldest_p95_us\":%u,"
            "\"oldest_max_us\":%u,\"weighted_p50_us\":%u,"
            "\"weighted_p95_us\":%u,\"weighted_max_us\":%u,"
            "\"weighted_mean_us\":%u,\"newest_max_us\":%u,"
            "\"stale_reports\":%u,\"stale_total\":%llu,"
            "\"verdict\":",
            v67diag.collected, v67diag.hz, v67diag.period_us,
            (unsigned long long)v67diag.flushes,
            (unsigned long long)v67diag.reports_total,
            v67diag.window_flushes, v67diag.window_reports,
            v67diag.reports_per_flush_x100, v67diag.max_batch_reports,
            v67diag.oldest_p50_us, v67diag.oldest_p95_us,
            v67diag.oldest_max_us, v67diag.weighted_p50_us,
            v67diag.weighted_p95_us, v67diag.weighted_max_us,
            v67diag.weighted_mean_us, v67diag.newest_max_us,
            v67diag.stale_reports,
            (unsigned long long)v67diag.stale_total);
        kbm_json_str(&vj, v67diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v67diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v68\":{\"collected\":%d,\"hz\":%d,"
            "\"period_us\":%u,\"wakes_total\":%llu,"
            "\"window_wakes\":%u,\"window_suppressed_soon\":%u,"
            "\"window_suppressed_cap\":%u,\"saved_p50_us\":%u,"
            "\"saved_p95_us\":%u,\"saved_max_us\":%u,"
            "\"saved_mean_us\":%u,\"event_age_mean_us\":%u,"
            "\"event_age_max_us\":%u,\"verdict\":",
            v68diag.collected, v68diag.hz, v68diag.period_us,
            (unsigned long long)v68diag.wakes_total,
            v68diag.window_wakes, v68diag.window_suppressed_soon,
            v68diag.window_suppressed_cap, v68diag.saved_p50_us,
            v68diag.saved_p95_us, v68diag.saved_max_us,
            v68diag.saved_mean_us, v68diag.event_age_mean_us,
            v68diag.event_age_max_us);
        kbm_json_str(&vj, v68diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v68diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v69\":{\"collected\":%d,\"phase\":%d,"
            "\"distance_cm_x10\":%d,\"informed_dpi\":%d,"
            "\"counts_x\":%lld,\"reports\":%u,\"reversals\":%u,"
            "\"measured_dpi\":%d,\"suggested_dpi\":%d,"
            "\"deviation_pct\":%d,\"straight_pct\":%d,"
            "\"drift_pct\":%d,\"duration_ms\":%u,\"applied\":%d,"
            "\"verdict\":",
            v69diag.collected, v69diag.phase,
            v69diag.distance_cm_x10, v69diag.informed_dpi,
            (long long)v69diag.counts_x, v69diag.reports,
            v69diag.reversals, v69diag.measured_dpi,
            v69diag.suggested_dpi, v69diag.deviation_pct,
            v69diag.straight_pct, v69diag.drift_pct,
            v69diag.duration_ms, v69diag.applied);
        kbm_json_str(&vj, v69diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v69diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v70\":{\"collected\":%d,\"phase\":%d,"
            "\"distance_cm_x10\":%d,\"slow_counts\":%d,"
            "\"fast_counts\":%d,\"slow_ms\":%u,\"fast_ms\":%u,"
            "\"speed_ratio_x100\":%d,\"deviation_pct\":%d,"
            "\"straight_pct\":%d,\"drift_pct\":%d,\"reports\":%u,"
            "\"verdict\":",
            v70diag.collected, v70diag.phase,
            v70diag.distance_cm_x10, v70diag.slow_counts,
            v70diag.fast_counts, v70diag.slow_ms, v70diag.fast_ms,
            v70diag.speed_ratio_x100, v70diag.deviation_pct,
            v70diag.straight_pct, v70diag.drift_pct,
            v70diag.reports);
        kbm_json_str(&vj, v70diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v70diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v71\":{\"collected\":%d,\"enabled\":%d,"
            "\"hz\":%d,\"k\":%d,\"pending_x\":%lld,\"pending_y\":%lld,"
            "\"flushes\":%llu,\"smoothed_flushes\":%llu,"
            "\"bypass_flick\":%llu,\"reversal_flushes\":%llu,"
            "\"age_flushes\":%llu,\"input_counts\":%lld,"
            "\"output_counts\":%lld,\"max_pending\":%lld,"
            "\"verdict\":",
            v71diag.collected, v71diag.enabled, v71diag.hz, v71diag.k,
            (long long)v71diag.pending_x, (long long)v71diag.pending_y,
            (unsigned long long)v71diag.flushes,
            (unsigned long long)v71diag.smoothed_flushes,
            (unsigned long long)v71diag.bypass_flick,
            (unsigned long long)v71diag.reversal_flushes,
            (unsigned long long)v71diag.age_flushes,
            (long long)v71diag.input_counts,
            (long long)v71diag.output_counts,
            (long long)v71diag.max_pending);
        kbm_json_str(&vj, v71diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v71diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v72\":{\"collected\":%d,\"injector_hz\":%d,"
            "\"k\":%d,\"interval_us\":%u,\"candidate_us\":%u,"
            "\"holding\":%d,\"class_hz\":%d,\"gap_p50_us\":%u,"
            "\"evidence_age_ms\":%d,\"decisions\":%llu,"
            "\"measured_decisions\":%llu,\"assumed_decisions\":%llu,"
            "\"hold_decisions\":%llu,\"adoptions\":%llu,\"source\":",
            v72diag.collected, v72diag.injector_hz, v72diag.k,
            v72diag.interval_us, v72diag.candidate_us, v72diag.holding,
            v72diag.class_hz, v72diag.gap_p50_us,
            v72diag.evidence_age_ms,
            (unsigned long long)v72diag.decisions,
            (unsigned long long)v72diag.measured_decisions,
            (unsigned long long)v72diag.assumed_decisions,
            (unsigned long long)v72diag.hold_decisions,
            (unsigned long long)v72diag.adoptions);
        kbm_json_str(&vj, v72diag.source);
        kbm_json_raw(&vj, ",\"verdict\":");
        kbm_json_str(&vj, v72diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v72diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v73\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"toggles\":%llu,"
            "\"saves_ok\":%llu,\"saves_failed\":%llu,\"verdict\":",
            v73diag.collected, v73diag.saved, v73diag.live,
            v73diag.restored, v73diag.restored_on,
            v73diag.save_pending,
            (unsigned long long)v73diag.toggles,
            (unsigned long long)v73diag.saves_ok,
            (unsigned long long)v73diag.saves_failed);
        kbm_json_str(&vj, v73diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v73diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v74\":{\"collected\":%d,\"phase\":%d,"
            "\"duration_ms\":%u,\"total_counts\":%lld,"
            "\"net_dx\":%lld,\"net_dy\":%lld,\"net_counts\":%lld,"
            "\"net_ratio_pct\":%d,\"counts_per_sec_x10\":%d,"
            "\"reports\":%u,\"noisy_reports\":%u,"
            "\"max_single\":%d,\"reversals\":%d,\"verdict\":",
            v74diag.collected, v74diag.phase, v74diag.duration_ms,
            (long long)v74diag.total_counts,
            (long long)v74diag.net_dx, (long long)v74diag.net_dy,
            (long long)v74diag.net_counts, v74diag.net_ratio_pct,
            v74diag.counts_per_sec_x10, v74diag.reports,
            v74diag.noisy_reports, v74diag.max_single,
            v74diag.reversals);
        kbm_json_str(&vj, v74diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v74diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v75\":{\"collected\":%d,\"phase\":%d,"
            "\"clicks\":%d,\"clicks_target\":%d,"
            "\"bounce_events\":%d,\"dropouts\":%d,"
            "\"dropout_max_gap_ms\":%u,\"min_gap_ms\":%u,"
            "\"press_min_ms\":%u,\"press_max_ms\":%u,"
            "\"press_avg_ms\":%u,\"duration_ms\":%u,\"verdict\":",
            v75diag.collected, v75diag.phase, v75diag.clicks,
            v75diag.clicks_target, v75diag.bounce_events,
            v75diag.dropouts, v75diag.dropout_max_gap_ms,
            v75diag.min_gap_ms, v75diag.press_min_ms,
            v75diag.press_max_ms, v75diag.press_avg_ms,
            v75diag.duration_ms);
        kbm_json_str(&vj, v75diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v75diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v76\":{\"collected\":%d,\"phase\":%d,"
            "\"steps_leg1\":%d,\"steps_leg2\":%d,"
            "\"steps_target\":%d,\"direction1\":%d,"
            "\"reverse_events\":%d,\"burst_events\":%d,"
            "\"multi_reports\":%d,\"max_step\":%d,"
            "\"min_gap_ms\":%u,\"duration_ms\":%u,\"verdict\":",
            v76diag.collected, v76diag.phase, v76diag.steps_leg1,
            v76diag.steps_leg2, v76diag.steps_target,
            v76diag.direction1, v76diag.reverse_events,
            v76diag.burst_events, v76diag.multi_reports,
            v76diag.max_step, v76diag.min_gap_ms,
            v76diag.duration_ms);
        kbm_json_str(&vj, v76diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v76diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v77\":{\"collected\":%d,\"phase\":%d,"
            "\"clicks\":%d,\"clicks_target\":%d,"
            "\"bounce_events\":%d,\"dropouts\":%d,"
            "\"dropout_max_gap_ms\":%u,\"min_gap_ms\":%u,"
            "\"press_min_ms\":%u,\"press_max_ms\":%u,"
            "\"press_avg_ms\":%u,\"duration_ms\":%u,\"verdict\":",
            v77diag.collected, v77diag.phase, v77diag.clicks,
            v77diag.clicks_target, v77diag.bounce_events,
            v77diag.dropouts, v77diag.dropout_max_gap_ms,
            v77diag.min_gap_ms, v77diag.press_min_ms,
            v77diag.press_max_ms, v77diag.press_avg_ms,
            v77diag.duration_ms);
        kbm_json_str(&vj, v77diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v77diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v78\":{\"collected\":%d,\"phase\":%d,"
            "\"flicks\":%d,\"flicks_target\":%d,"
            "\"clip_reports\":%d,\"clip_flicks\":%d,"
            "\"reversal_events\":%d,\"slow_flicks\":%d,"
            "\"peak_report\":%d,\"best_cps\":%d,"
            "\"total_counts\":%lld,\"duration_ms\":%u,\"verdict\":",
            v78diag.collected, v78diag.phase, v78diag.flicks,
            v78diag.flicks_target, v78diag.clip_reports,
            v78diag.clip_flicks, v78diag.reversal_events,
            v78diag.slow_flicks, v78diag.peak_report,
            v78diag.best_cps, (long long)v78diag.total_counts,
            v78diag.duration_ms);
        kbm_json_str(&vj, v78diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v78diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v79\":{\"collected\":%d,\"phase\":%d,"
            "\"taps\":%d,\"taps_target\":%d,"
            "\"chatter_events\":%d,\"dropouts\":%d,"
            "\"dropout_max_gap_ms\":%u,\"min_gap_ms\":%u,"
            "\"press_min_ms\":%u,\"press_max_ms\":%u,"
            "\"press_avg_ms\":%u,\"duration_ms\":%u,\"verdict\":",
            v79diag.collected, v79diag.phase, v79diag.taps,
            v79diag.taps_target, v79diag.chatter_events,
            v79diag.dropouts, v79diag.dropout_max_gap_ms,
            v79diag.min_gap_ms, v79diag.press_min_ms,
            v79diag.press_max_ms, v79diag.press_avg_ms,
            v79diag.duration_ms);
        kbm_json_str(&vj, v79diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v79diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v80\":{\"collected\":%d,\"total\":%d,"
            "\"judged\":%d,\"clean\":%d,\"warn\":%d,\"fault\":%d,"
            "\"inconclusive\":%d,\"pending\":%d,\"checks\":{",
            v80diag.collected, v80diag.total, v80diag.judged,
            v80diag.clean, v80diag.warn, v80diag.fault,
            v80diag.inconclusive, v80diag.pending);
        for (int i80 = 0; i80 < KBM_V80_CHECKS; i80++) {
            if (i80) kbm_json_raw(&vj, ",");
            kbm_json_fmt(&vj, "\"%s\":\"%s\"",
                         kbm_v80_check_id(i80),
                         kbm_v80_state_name(v80diag.state[i80]));
        }
        kbm_json_raw(&vj, "},\"verdict\":");
        kbm_json_str(&vj, v80diag.verdict);
        kbm_json_raw(&vj, ",\"worst_id\":");
        kbm_json_str(&vj, v80diag.worst_id);
        kbm_json_raw(&vj, ",\"worst_state\":");
        kbm_json_str(&vj, kbm_v80_state_name(v80diag.worst_state));
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v80diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v81\":{\"collected\":%d,\"gates_total\":%d,"
            "\"gates_ok\":%d,\"ready_to_play\":%d,\"raw_ready\":%d,"
            "\"gates\":{",
            v81diag.collected, v81diag.gates_total,
            v81diag.gates_ok, v81diag.ready_to_play,
            v81diag.raw_ready);
        for (int i81 = 0; i81 < KBM_V81_GATES; i81++) {
            if (i81) kbm_json_raw(&vj, ",");
            kbm_json_fmt(&vj, "\"%s\":\"%s\"",
                         kbm_v81_gate_id(i81),
                         kbm_v81_state_name(v81diag.state[i81]));
        }
        kbm_json_raw(&vj, "},\"verdict\":");
        kbm_json_str(&vj, v81diag.verdict);
        kbm_json_raw(&vj, ",\"blocker_id\":");
        kbm_json_str(&vj, v81diag.blocker_id);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v81diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v82\":{\"collected\":%d,"
            "\"share_ready\":%d,\"renderer_ready\":%d,"
            "\"verdict\":",
            v82diag.collected, v82diag.share_ready,
            v82diag.renderer_ready);
        kbm_json_str(&vj, v82diag.verdict);
        kbm_json_raw(&vj, ",\"worst_id\":");
        kbm_json_str(&vj, v82diag.worst_id);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v82diag.next_action_pt);
        kbm_json_raw(&vj, ",\"share_text_pt\":");
        kbm_json_str(&vj, v82diag.share_text_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v83\":{\"collected\":%d,"
            "\"streak_s\":%u,\"longest_streak_s\":%u,"
            "\"total_ready_s\":%u,\"session_s\":%u,"
            "\"goal_s\":%u,\"goal_pct\":%d,"
            "\"interruptions\":%u,\"gaps\":%u,"
            "\"unobserved_s\":%u,\"restarts\":%u,"
            "\"samples\":%u,\"verdict\":",
            v83diag.collected, v83diag.streak_s,
            v83diag.longest_streak_s, v83diag.total_ready_s,
            v83diag.session_s, v83diag.goal_s, v83diag.goal_pct,
            v83diag.interruptions, v83diag.gaps,
            v83diag.unobserved_s, v83diag.restarts,
            v83diag.samples);
        kbm_json_str(&vj, v83diag.verdict);
        kbm_json_raw(&vj, ",\"last_interrupt_id\":");
        kbm_json_str(&vj, v83diag.last_interrupt_id);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v83diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v84\":{\"collected\":%d,"
            "\"down_now\":%d,\"current_down_s\":%u,"
            "\"episodes\":%u,\"recoveries\":%u,"
            "\"last_recovery_s\":%d,\"worst_recovery_s\":%u,"
            "\"total_down_s\":%u,\"unobserved_episodes\":%u,"
            "\"gaps\":%u,\"restarts\":%u,\"samples\":%u,"
            "\"verdict\":",
            v84diag.collected, v84diag.down_now,
            v84diag.current_down_s, v84diag.episodes,
            v84diag.recoveries, v84diag.last_recovery_s,
            v84diag.worst_recovery_s, v84diag.total_down_s,
            v84diag.unobserved_episodes, v84diag.gaps,
            v84diag.restarts, v84diag.samples);
        kbm_json_str(&vj, v84diag.verdict);
        kbm_json_raw(&vj, ",\"blocker_id\":");
        kbm_json_str(&vj, v84diag.blocker_id);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v84diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v85\":{\"collected\":%d,"
            "\"ready_raw_now\":%d,\"time_to_playable_s\":%d,"
            "\"time_to_ready_s\":%d,\"uptime_at_ready_s\":%d,"
            "\"waiting_observed_s\":%u,"
            "\"slowest_blocker_s\":%u,\"gaps\":%u,"
            "\"restarts\":%u,\"samples\":%u,\"verdict\":",
            v85diag.collected, v85diag.ready_raw_now,
            v85diag.time_to_playable_s, v85diag.time_to_ready_s,
            v85diag.uptime_at_ready_s,
            v85diag.waiting_observed_s,
            v85diag.slowest_blocker_s, v85diag.gaps,
            v85diag.restarts, v85diag.samples);
        kbm_json_str(&vj, v85diag.verdict);
        kbm_json_raw(&vj, ",\"slowest_blocker_id\":");
        kbm_json_str(&vj, v85diag.slowest_blocker_id);
        kbm_json_raw(&vj, ",\"current_blocker_id\":");
        kbm_json_str(&vj, v85diag.current_blocker_id);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v85diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v86\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"font_pct\":%d,"
            "\"high_contrast\":%d,\"toggles\":%llu,"
            "\"saves_ok\":%llu,\"saves_failed\":%llu,\"verdict\":",
            v86diag.collected, v86diag.saved, v86diag.live,
            v86diag.restored, v86diag.restored_on,
            v86diag.save_pending, v86diag.font_pct,
            v86diag.high_contrast,
            (unsigned long long)v86diag.toggles,
            (unsigned long long)v86diag.saves_ok,
            (unsigned long long)v86diag.saves_failed);
        kbm_json_str(&vj, v86diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v86diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v87\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"latch_active\":%d,"
            "\"physical_down\":%d,\"latch_presses\":%llu,"
            "\"latch_resets\":%llu,\"toggles\":%llu,"
            "\"saves_ok\":%llu,\"saves_failed\":%llu,\"verdict\":",
            v87diag.collected, v87diag.saved, v87diag.live,
            v87diag.restored, v87diag.restored_on,
            v87diag.save_pending, v87diag.latch_active,
            v87diag.physical_down,
            (unsigned long long)v87diag.latch_presses,
            (unsigned long long)v87diag.latch_resets,
            (unsigned long long)v87diag.toggles,
            (unsigned long long)v87diag.saves_ok,
            (unsigned long long)v87diag.saves_failed);
        kbm_json_str(&vj, v87diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v87diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v88\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"latch_active\":%d,"
            "\"physical_down\":%d,\"latch_presses\":%llu,"
            "\"latch_resets\":%llu,\"toggles\":%llu,"
            "\"saves_ok\":%llu,\"saves_failed\":%llu,\"verdict\":",
            v88diag.collected, v88diag.saved, v88diag.live,
            v88diag.restored, v88diag.restored_on,
            v88diag.save_pending, v88diag.latch_active,
            v88diag.physical_down,
            (unsigned long long)v88diag.latch_presses,
            (unsigned long long)v88diag.latch_resets,
            (unsigned long long)v88diag.toggles,
            (unsigned long long)v88diag.saves_ok,
            (unsigned long long)v88diag.saves_failed);
        kbm_json_str(&vj, v88diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v88diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v89\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"latch_active\":%d,"
            "\"physical_down\":%d,\"latch_presses\":%llu,"
            "\"latch_resets\":%llu,\"latch_cancels\":%llu,"
            "\"toggles\":%llu,\"saves_ok\":%llu,"
            "\"saves_failed\":%llu,\"verdict\":",
            v89diag.collected, v89diag.saved, v89diag.live,
            v89diag.restored, v89diag.restored_on,
            v89diag.save_pending, v89diag.latch_active,
            v89diag.physical_down,
            (unsigned long long)v89diag.latch_presses,
            (unsigned long long)v89diag.latch_resets,
            (unsigned long long)v89diag.latch_cancels,
            (unsigned long long)v89diag.toggles,
            (unsigned long long)v89diag.saves_ok,
            (unsigned long long)v89diag.saves_failed);
        kbm_json_str(&vj, v89diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v89diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v90\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"latch_active\":%d,"
            "\"physical_down\":%d,\"latch_presses\":%llu,"
            "\"latch_resets\":%llu,\"latch_cancels\":%llu,"
            "\"toggles\":%llu,\"saves_ok\":%llu,"
            "\"saves_failed\":%llu,\"verdict\":",
            v90diag.collected, v90diag.saved, v90diag.live,
            v90diag.restored, v90diag.restored_on,
            v90diag.save_pending, v90diag.latch_active,
            v90diag.physical_down,
            (unsigned long long)v90diag.latch_presses,
            (unsigned long long)v90diag.latch_resets,
            (unsigned long long)v90diag.latch_cancels,
            (unsigned long long)v90diag.toggles,
            (unsigned long long)v90diag.saves_ok,
            (unsigned long long)v90diag.saves_failed);
        kbm_json_str(&vj, v90diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v90diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v91\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"latch_active\":%d,"
            "\"physical_down\":%d,\"latch_presses\":%llu,"
            "\"latch_resets\":%llu,\"latch_cancels\":%llu,"
            "\"toggles\":%llu,\"saves_ok\":%llu,"
            "\"saves_failed\":%llu,\"verdict\":",
            v91diag.collected, v91diag.saved, v91diag.live,
            v91diag.restored, v91diag.restored_on,
            v91diag.save_pending, v91diag.latch_active,
            v91diag.physical_down,
            (unsigned long long)v91diag.latch_presses,
            (unsigned long long)v91diag.latch_resets,
            (unsigned long long)v91diag.latch_cancels,
            (unsigned long long)v91diag.toggles,
            (unsigned long long)v91diag.saves_ok,
            (unsigned long long)v91diag.saves_failed);
        kbm_json_str(&vj, v91diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v91diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v92\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"latch_active\":%d,"
            "\"physical_down\":%d,\"latch_presses\":%llu,"
            "\"latch_resets\":%llu,\"latch_cancels\":%llu,"
            "\"toggles\":%llu,\"saves_ok\":%llu,"
            "\"saves_failed\":%llu,\"verdict\":",
            v92diag.collected, v92diag.saved, v92diag.live,
            v92diag.restored, v92diag.restored_on,
            v92diag.save_pending, v92diag.latch_active,
            v92diag.physical_down,
            (unsigned long long)v92diag.latch_presses,
            (unsigned long long)v92diag.latch_resets,
            (unsigned long long)v92diag.latch_cancels,
            (unsigned long long)v92diag.toggles,
            (unsigned long long)v92diag.saves_ok,
            (unsigned long long)v92diag.saves_failed);
        kbm_json_str(&vj, v92diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v92diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v93\":{\"collected\":%d,\"on_count\":%d,"
            "\"saved_on_count\":%d,\"save_pending\":%d,"
            "\"live\":[%d,%d,%d,%d,%d,%d,%d,%d],"
            "\"saved\":[%d,%d,%d,%d,%d,%d,%d,%d],\"missing_pt\":",
            v93diag.collected, v93diag.on_count,
            v93diag.saved_on_count, v93diag.save_pending,
            v93diag.live[0], v93diag.live[1], v93diag.live[2],
            v93diag.live[3], v93diag.live[4], v93diag.live[5],
            v93diag.live[6], v93diag.live[7],
            v93diag.saved[0], v93diag.saved[1], v93diag.saved[2],
            v93diag.saved[3], v93diag.saved[4], v93diag.saved[5],
            v93diag.saved[6], v93diag.saved[7]);
        kbm_json_str(&vj, v93diag.missing_pt);
        kbm_json_raw(&vj, ",\"verdict\":");
        kbm_json_str(&vj, v93diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v93diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v94\":{\"collected\":%d,\"saved\":%d,"
            "\"live\":%d,\"restored\":%d,\"restored_on\":%d,"
            "\"save_pending\":%d,\"latch_active\":%d,"
            "\"physical_down\":%d,\"latch_presses\":%llu,"
            "\"latch_resets\":%llu,\"latch_cancels\":%llu,"
            "\"toggles\":%llu,\"saves_ok\":%llu,"
            "\"saves_failed\":%llu,\"verdict\":",
            v94diag.collected, v94diag.saved, v94diag.live,
            v94diag.restored, v94diag.restored_on,
            v94diag.save_pending, v94diag.latch_active,
            v94diag.physical_down,
            (unsigned long long)v94diag.latch_presses,
            (unsigned long long)v94diag.latch_resets,
            (unsigned long long)v94diag.latch_cancels,
            (unsigned long long)v94diag.toggles,
            (unsigned long long)v94diag.saves_ok,
            (unsigned long long)v94diag.saves_failed);
        kbm_json_str(&vj, v94diag.verdict);
        kbm_json_raw(&vj, ",\"next_action_pt\":");
        kbm_json_str(&vj, v94diag.next_action_pt);
        kbm_json_raw(&vj, "}");
        kbm_json_fmt(&vj, ",\"v38\":{\"total\":%zu,\"planned\":%zu,"
            "\"hold\":%zu,\"combo\":%zu,\"hold_combo\":%zu,"
            "\"gesture_distinguished\":%zu,\"ambiguous_refused\":%zu,"
            "\"labels_fit\":%zu,\"labels_total\":%zu,"
            "\"max_width_units\":%d,\"coverage_total\":%zu,"
            "\"coverage_planned\":%zu,\"renderer_ready\":0,"
            "\"prompts\":[",
            v38sum.total, v38sum.planned, v38sum.hold, v38sum.combo,
            v38sum.hold_combo, v38sum.gesture_distinguished,
            v38sum.ambiguous_refused, v38sum.labels_fit,
            v38sum.labels_total, v38sum.max_width_units,
            v38sum.coverage_total, v38sum.coverage_planned);
        size_t n38 = 0;
        const KbmV38PromptDef *defs38 = kbm_v38_prompts(&n38);
        for (size_t i = 0; i < n38; ++i) {
            KbmV38Resolution r38;
            kbm_v38_resolve(layout37, v35prof, &defs38[i], &v35in, &r38);
            if (i) kbm_json_raw(&vj, ",");
            kbm_json_raw(&vj, "{\"id\":");
            kbm_json_str(&vj, defs38[i].def.id);
            kbm_json_raw(&vj, ",\"ps_prompt\":");
            kbm_json_str(&vj, defs38[i].def.ps_prompt);
            kbm_json_raw(&vj, ",\"action\":");
            kbm_json_str(&vj, defs38[i].def.action);
            kbm_json_raw(&vj, ",\"context\":");
            kbm_json_str(&vj,
                         kbm_v34_context_name(defs38[i].def.context_layer));
            kbm_json_raw(&vj, ",\"label_pt\":");
            kbm_json_str(&vj, defs38[i].def.label_pt);
            kbm_json_raw(&vj, ",\"key\":");
            kbm_json_str(&vj, r38.res.resolved_key);
            kbm_json_raw(&vj, ",\"keycap_label\":");
            kbm_json_str(&vj, r38.plan.plan.display_label);
            kbm_json_fmt(&vj, ",\"gesture\":\"%s\",\"ambiguity\":\"%s\","
                "\"hold_ms\":%d,\"plan_allowed\":%d,\"draw_allowed\":%d,"
                "\"reason\":\"%s\"}",
                defs38[i].gesture, defs38[i].ambiguity,
                defs38[i].hold_ms, r38.plan_allowed, r38.draw_allowed,
                r38.reason);
        }
        kbm_json_raw(&vj, "]},\"v39\":{");
        kbm_json_fmt(&vj, "\"total_actions\":%zu,\"classified\":%zu,"
            "\"planned\":%zu,\"ambiguous\":%zu,\"ambiguous_button\":%zu,"
            "\"ambiguous_exf\":%zu,\"no_prompt\":%zu,\"no_prompt_stick\":%zu,"
            "\"no_prompt_axis\":%zu,\"no_prompt_macro\":%zu,"
            "\"no_prompt_outside\":%zu,\"missing\":%zu,"
            "\"supplement_total\":%zu,\"supplement_planned\":%zu,"
            "\"supplement_ambiguous\":%zu,\"coverage_total\":%zu,"
            "\"coverage_planned\":%zu,\"catalog_unanchored\":%zu,"
            "\"renderer_ready\":0,\"prompts\":[",
            v39sum.total_actions, v39sum.classified, v39sum.planned,
            v39sum.ambiguous, v39sum.ambiguous_button,
            v39sum.ambiguous_exf, v39sum.no_prompt,
            v39sum.no_prompt_stick, v39sum.no_prompt_axis,
            v39sum.no_prompt_macro, v39sum.no_prompt_outside,
            v39sum.missing, v39sum.supplement_total,
            v39sum.supplement_planned, v39sum.supplement_ambiguous,
            v39sum.coverage_total, v39sum.coverage_planned,
            v39sum.catalog_unanchored);
        size_t n39 = 0;
        const KbmV38PromptDef *defs39 = kbm_v39_prompts(&n39);
        for (size_t i = 0; i < n39; ++i) {
            KbmV38Resolution r39;
            kbm_v39_resolve(layout37, v35prof, &defs39[i], &v35in, &r39);
            if (i) kbm_json_raw(&vj, ",");
            kbm_json_raw(&vj, "{\"id\":");
            kbm_json_str(&vj, defs39[i].def.id);
            kbm_json_raw(&vj, ",\"ps_prompt\":");
            kbm_json_str(&vj, defs39[i].def.ps_prompt);
            kbm_json_raw(&vj, ",\"action\":");
            kbm_json_str(&vj, defs39[i].def.action);
            kbm_json_raw(&vj, ",\"context\":");
            kbm_json_str(&vj,
                         kbm_v34_context_name(defs39[i].def.context_layer));
            kbm_json_raw(&vj, ",\"label_pt\":");
            kbm_json_str(&vj, defs39[i].def.label_pt);
            kbm_json_raw(&vj, ",\"key\":");
            kbm_json_str(&vj, r39.res.resolved_key);
            kbm_json_raw(&vj, ",\"keycap_label\":");
            kbm_json_str(&vj, r39.plan.plan.display_label);
            kbm_json_fmt(&vj, ",\"gesture\":\"%s\",\"ambiguity\":\"%s\","
                "\"hold_ms\":%d,\"plan_allowed\":%d,\"draw_allowed\":%d,"
                "\"reason\":\"%s\"}",
                defs39[i].gesture, defs39[i].ambiguity,
                defs39[i].hold_ms, r39.plan_allowed, r39.draw_allowed,
                r39.reason);
        }
        kbm_json_raw(&vj, "],\"v40\":{");
        kbm_json_fmt(&vj, "\"total_actions\":%zu,\"classified\":%zu,"
            "\"planned\":%zu,\"ambiguous\":%zu,\"ambiguous_button\":%zu,"
            "\"ambiguous_exf\":%zu,\"no_prompt\":%zu,\"missing\":%zu,"
            "\"gaps_closed\":%zu,\"supplement_total\":%zu,"
            "\"supplement_planned\":%zu,\"supplement_ambiguous\":%zu,"
            "\"coverage_total\":%zu,\"coverage_planned\":%zu,"
            "\"catalog_unanchored\":%zu,\"renderer_ready\":0,\"prompts\":[",
            v40sum.total_actions, v40sum.classified, v40sum.planned,
            v40sum.ambiguous, v40sum.ambiguous_button,
            v40sum.ambiguous_exf, v40sum.no_prompt, v40sum.missing,
            v40sum.gaps_closed, v40sum.supplement_total,
            v40sum.supplement_planned, v40sum.supplement_ambiguous,
            v40sum.coverage_total, v40sum.coverage_planned,
            v40sum.catalog_unanchored);
        size_t n40 = 0;
        const KbmV38PromptDef *defs40 = kbm_v40_prompts(&n40);
        for (size_t i = 0; i < n40; ++i) {
            KbmV38Resolution r40;
            kbm_v40_resolve(layout37, v35prof, &defs40[i], &v35in, &r40);
            if (i) kbm_json_raw(&vj, ",");
            kbm_json_raw(&vj, "{\"id\":");
            kbm_json_str(&vj, defs40[i].def.id);
            kbm_json_raw(&vj, ",\"ps_prompt\":");
            kbm_json_str(&vj, defs40[i].def.ps_prompt);
            kbm_json_raw(&vj, ",\"action\":");
            kbm_json_str(&vj, defs40[i].def.action);
            kbm_json_raw(&vj, ",\"context\":");
            kbm_json_str(&vj,
                         kbm_v34_context_name(defs40[i].def.context_layer));
            kbm_json_raw(&vj, ",\"label_pt\":");
            kbm_json_str(&vj, defs40[i].def.label_pt);
            kbm_json_raw(&vj, ",\"key\":");
            kbm_json_str(&vj, r40.res.resolved_key);
            kbm_json_raw(&vj, ",\"keycap_label\":");
            kbm_json_str(&vj, r40.plan.plan.display_label);
            kbm_json_fmt(&vj, ",\"gesture\":\"%s\",\"ambiguity\":\"%s\","
                "\"hold_ms\":%d,\"plan_allowed\":%d,\"draw_allowed\":%d,"
                "\"reason\":\"%s\"}",
                defs40[i].gesture, defs40[i].ambiguity,
                defs40[i].hold_ms, r40.plan_allowed, r40.draw_allowed,
                r40.reason);
        }
        kbm_json_raw(&vj, "]},\"actions\":[");
        size_t nact = 0;
        (void)kbm_v24_actions(&nact);
        for (size_t i = 0; i < nact; ++i) {
            KbmV40Entry e39;
            kbm_v40_classify(i, &e39);
            if (i) kbm_json_raw(&vj, ",");
            kbm_json_raw(&vj, "{\"context\":");
            kbm_json_str(&vj, kbm_v24_context_name(e39.action->context));
            kbm_json_raw(&vj, ",\"action\":");
            kbm_json_str(&vj, e39.action->action_id);
            kbm_json_raw(&vj, ",\"ps_prompt\":");
            kbm_json_str(&vj, e39.action->ps_prompt);
            kbm_json_fmt(&vj, ",\"class\":\"%s\",\"reason\":\"%s\"",
                kbm_v39_class_name(e39.cls),
                kbm_v39_reason_name(e39.reason));
            kbm_json_raw(&vj, ",\"prompt_id\":");
            kbm_json_str(&vj, e39.prompt_id);
            kbm_json_raw(&vj, ",\"catalog\":");
            kbm_json_str(&vj, e39.catalog);
            kbm_json_raw(&vj, ",\"profile_action\":");
            kbm_json_str(&vj, e39.profile_action);
            kbm_json_raw(&vj, "}");
        }
        kbm_json_raw(&vj, "]}}");
        if (vj.overflow) snprintf(v35json, sizeof v35json, "{}");
    }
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
      "\"card\":{\"visible\":%d,\"icon_file\":\"%s\",\"pc_key\":\"%s\",\"x\":%d,\"y\":%d},"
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
      "\"stack\":{\"kstuff\":\"%s\",\"elfldr\":\"%s\"},"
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
      "\"would_show_key\":\"%s\",\"would_key_reason\":\"%s\","
      "\"resumed\":%d,\"persisted\":%d,\"history\":%u,"
      "\"captures_accepted\":%u,"
      "\"shadow\":{\"events\":%llu,\"keep\":%llu,\"show_e\":%llu,"
      "\"show_f\":%llu,\"draws_nothing\":1,\"alters_input\":0},"
      "\"renderer_ready\":0,\"collect_only\":1,"
      "\"provenance\":\"%s\"},\"v35\":%s}",
      mode,stage,kbm_prompt_stage_name((KbmPromptStage)stage),d.ps_prompt,stage_pc_key,d.action_pt,
      d.allowed,d.collect_only,d.reason,d.missing,kbm_prompt_icons_missing_mask(&ev),ev.title_id,
      ev.game_version,
      ev.version_by_camera_match ? "camera_code_match" : "not_collected",
      fw, ev.firmware, ev.gta_state,
      ev.title_id[0] ? 1 : 0, ev.game_version[0] ? 1 : 0, ev.firmware ? 1 : 0,
      ev.prompt_signal_ok, ev.signature_unique, ev.shellui_overlay_ok,
      ev.toast_icon_ok, ev.backup_verified, ev.user_approved,
      ev.kill_switch_ready, summary,
      card.visible,card.icon_file,stage_pc_key,card.x_permille,card.y_permille,
      v24_actions,v24d.inject_allowed,v24d.collect_only,v24d.reason,
      v24d.missing_pt,tri_f?tri_f->pc_key:"",
      api->cfg->prompt_icons_enabled, api->cfg->prompt_icons_experimental,
      api->cfg->prompt_icons_backup_confirmed,
      kbm_v25_class_name(v25cls.cls),
      v25cls.profile ? v25cls.profile->profile_id : "",
      v25cls.reason, v25_profiles, kbm_v25_state_name(v25d.state),
      v25d.write_allowed, v25d.collect_only, v25d.triangle_f,
      v25d.experimental, v25d.reason, v25d.missing_pt, v25key,
      v60diag.kstuff_seen[0] ? v60diag.kstuff_seen : "not_collected",
      v60diag.elfldr_seen[0] ? v60diag.elfldr_seen : "not_collected",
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
      shadow_key, shadow_key_reason,
      exf_sum.resumed, exf_sum.persisted, exf_sum.history_count,
      exf_sum.captures_accepted,
      exf_sum.shadow.events, exf_sum.shadow.keep,
      exf_sum.shadow.show_e, exf_sum.shadow.show_f, exf_provenance,
      v35json);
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
    if (!strcmp(path, "/api/combo_ack")) {
        /* v65 human ack/quarantine: token-gated like every
         * mutation. Sets the one-shot pending request; the
         * next prompt-icons evaluation applies it only if the
         * code still binds the exact displayed state. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        const char *code = kbm_query_get(q, "code");
        int act = 0;
        if (action && !strcmp(action, "ack_change"))
            act = KBM_V65_ACTION_ACK_CHANGE;
        else if (action && !strcmp(action, "quarantine"))
            act = KBM_V65_ACTION_QUARANTINE;
        if (!act || !code || !*code || strlen(code) >= sizeof g_v65_pending_code)
            return reply(out, n, 0, "ação ou código inválido; confirme na tela do teste", NULL, NULL);
        if (api->lock) api->lock(api->user);
        g_v65_pending_action = act;
        snprintf(g_v65_pending_code, sizeof g_v65_pending_code,
                 "%s", code);
        if (api->unlock) api->unlock(api->user);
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
        { const char *lay = kbm_query_get(q, "layout");
          if (lay && *lay) api->cfg->keyboard_layout = kbm_layout_from_code(lay); }
        { const char *mn = kbm_query_get(q, "mnemonics");
          if (mn && *mn) api->cfg->layout_mnemonics = kbm_mnemonics_from_code(mn); }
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
    if (!strcmp(path, "/api/dpi_calibrate")) {
        /* v69 measured DPI: token-gated like every mutation;
         * apply writes mouse_dpi only from a judged swipe. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v69_command) return reply(out, n, 0, "calibração de DPI medido não disponível", NULL, NULL);
        int dist = 0; get_int(q, "distance_cm_x10", &dist);
        char msg[256] = {0};
        int rc = api->v69_command(api->user, action, dist, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/accel_test")) {
        /* v70 acceleration linearity: token-gated, read-only. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v70_command) return reply(out, n, 0, "teste de aceleração não disponível", NULL, NULL);
        int dist = 0; get_int(q, "distance_cm_x10", &dist);
        char msg[256] = {0};
        int rc = api->v70_command(api->user, action, dist, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/jitter_test")) {
        /* v74 still-mouse jitter: token-gated, read-only. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v74_command) return reply(out, n, 0, "teste de tremor não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v74_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/click_test")) {
        /* v75 click health: token-gated, read-only. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v75_command) return reply(out, n, 0, "teste de clique não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v75_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/scroll_test")) {
        /* v76 scroll-wheel encoder health: token-gated, read-only. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v76_command) return reply(out, n, 0, "teste da roda não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v76_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/aim_test")) {
        /* v77 aim-button (right) health: token-gated, read-only. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v77_command) return reply(out, n, 0, "teste do botão de mirar não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v77_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/flick_test")) {
        /* v78 fast-flick sensor: token-gated, read-only. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v78_command) return reply(out, n, 0, "teste de flick rápido não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v78_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/key_test")) {
        /* v79 keyboard W health: token-gated, read-only. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v79_command) return reply(out, n, 0, "teste do teclado não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v79_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/anti_judder")) {
        /* v71 optional anti-judder: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v71_command) return reply(out, n, 0, "anti-judder não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v71_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/tv_readable")) {
        /* v86 TV-readable mode: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v86_command) return reply(out, n, 0, "modo TV legível não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v86_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/aim_toggle")) {
        /* v87 toggle aim: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v87_command) return reply(out, n, 0, "mirar por toque não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v87_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/sprint_toggle")) {
        /* v88 toggle sprint: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v88_command) return reply(out, n, 0, "correr por toque não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v88_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/walk_toggle")) {
        /* v89 toggle walk: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v89_command) return reply(out, n, 0, "andar por toque não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v89_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/crouch_toggle")) {
        /* v90 toggle crouch: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v90_command) return reply(out, n, 0, "agachar por toque não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v90_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/weapon_wheel_toggle")) {
        /* v91 toggle weapon wheel: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v91_command) return reply(out, n, 0, "roda de armas por toque não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v91_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/cruise_toggle")) {
        /* v92 toggle cruise: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v92_command) return reply(out, n, 0, "acelerar por toque não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v92_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/access_preset")) {
        /* v93 accessibility preset: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v93_command) return reply(out, n, 0, "preset de acessibilidade não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v93_command(api->user, action, 0, msg, sizeof(msg));
        return reply(out, n, rc == 0, msg[0] ? msg : (rc == 0 ? "ok" : "falhou"), NULL, NULL);
    }
    if (!strcmp(path, "/api/brake_toggle")) {
        /* v94 toggle brake: token-gated on/off/status. */
        if (api->test_token && !kbm_test_token_equal(api->test_token, kbm_query_get(q, "token")))
            return reply(out, n, 0, "token de sessão inválido; abra os ajustes pelo app ou F10/F11", NULL, NULL);
        const char *action = kbm_query_get(q, "action");
        if (!action || !*action) action = "status";
        if (!api->v94_command) return reply(out, n, 0, "freio por toque não disponível", NULL, NULL);
        char msg[256] = {0};
        int rc = api->v94_command(api->user, action, 0, msg, sizeof(msg));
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
            "/api/bindings_preset", "/api/bindings_backup",
            "/api/bindings_rollback",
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
    } else if (!strcmp(path, "/api/bindings_state")) {
        KbmProfile *p = kbm_config_profile(c, pid);
        if (!p) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        KbmV34Result vr; kbm_v34_conflicts(p, &vr);
        KbmJson j; kbm_json_init(&j, out, n);
        kbm_json_raw(&j, "{\"ok\":true,\"profile\":"); kbm_json_str(&j, p->id);
        kbm_json_raw(&j, ",\"preset\":"); kbm_json_str(&j, p->binding_preset);
        kbm_json_fmt(&j, ",\"backup_valid\":%d,\"backup_seq\":%d,\"backup_reason\":",
                     p->binding_backup_valid, p->binding_backup_seq);
        kbm_json_str(&j, p->binding_backup_reason);
        kbm_json_fmt(&j, ",\"conflicts\":%d,\"conflict_action\":", vr.conflicts);
        kbm_json_str(&j, vr.conflict_action);
        kbm_json_raw(&j, ",\"conflict_key\":"); kbm_json_str(&j, vr.conflict_key);
        kbm_json_raw(&j, "}");
        code = j.overflow ? 500 : 200;
    } else if (!strcmp(path, "/api/bindings_backup")) {
        KbmProfile *p = kbm_config_profile(c, pid);
        if (!p) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        int seq = kbm_v34_snapshot(p, "manual");
        api->config_changed(api->user);
        char seqs[24]; snprintf(seqs, sizeof(seqs), "%d", seq);
        code = reply(out, n, 1, "backup salvo", "backup_seq", seqs);
    } else if (!strcmp(path, "/api/bindings_rollback")) {
        KbmProfile *p = kbm_config_profile(c, pid);
        if (!p || kbm_v34_rollback(p) != 0) {
            code = reply(out, n, 0, "sem backup para rollback", NULL, NULL); goto done;
        }
        api->config_changed(api->user);
        code = reply(out, n, 1, "rollback aplicado", "preset", p->binding_preset);
    } else if (!strcmp(path, "/api/bindings_preset")) {
        KbmProfile *p = kbm_config_profile(c, pid);
        const char *preset = kbm_query_get(q, "preset");
        const char *context = kbm_query_get(q, "context");
        int layer = kbm_v34_context_from_name(context ? context : "all");
        if (!p || !preset || layer == -2) {
            code = reply(out, n, 0, "unknown profile/preset/context", NULL, NULL); goto done;
        }
        /* Preserve the previous backup if the preset is rejected. */
        static uint8_t old_backup[KBM_MAX_ACTIONS][2];
        int old_valid = p->binding_backup_valid, old_seq = p->binding_backup_seq;
        char old_reason[24], old_bpreset[24], old_preset[24];
        snprintf(old_reason, sizeof(old_reason), "%s", p->binding_backup_reason);
        snprintf(old_bpreset, sizeof(old_bpreset), "%s", p->binding_backup_preset);
        snprintf(old_preset, sizeof(old_preset), "%s", p->binding_preset);
        memcpy(old_backup, p->binding_backup_key, sizeof(old_backup));
        kbm_v34_snapshot(p, "preset");
        KbmV34Result vr;
        int rc = kbm_v34_apply_preset(p, preset, layer, &vr);
        if (rc != 0) {
            p->binding_backup_valid = old_valid;
            p->binding_backup_seq = old_seq;
            snprintf(p->binding_backup_reason, sizeof(p->binding_backup_reason), "%s", old_reason);
            snprintf(p->binding_backup_preset, sizeof(p->binding_backup_preset), "%s", old_bpreset);
            snprintf(p->binding_preset, sizeof(p->binding_preset), "%s", old_preset);
            memcpy(p->binding_backup_key, old_backup, sizeof(old_backup));
            char msg[160];
            if (rc == -2)
                snprintf(msg, sizeof(msg), "preset recusado: conflito %s em %s",
                         vr.conflict_key, vr.conflict_action);
            else
                snprintf(msg, sizeof(msg), "preset invalido: pc, compact, mouse ou left");
            code = reply(out, n, 0, msg, NULL, NULL); goto done;
        }
        api->config_changed(api->user);
        KbmJson j; kbm_json_init(&j, out, n);
        kbm_json_raw(&j, "{\"ok\":true,\"profile\":"); kbm_json_str(&j, p->id);
        kbm_json_raw(&j, ",\"preset\":"); kbm_json_str(&j, preset);
        kbm_json_raw(&j, ",\"context\":"); kbm_json_str(&j, kbm_v34_context_name(layer));
        kbm_json_fmt(&j, ",\"changed_slots\":%d,\"applied_actions\":%d,"
                         "\"skipped_actions\":%d,\"conflicts\":%d,\"backup_seq\":%d}",
                     vr.changed_slots, vr.applied_actions, vr.skipped_actions,
                     vr.conflicts, p->binding_backup_seq);
        code = j.overflow ? 500 : 200;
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
        KbmProfile *p = kbm_config_profile(c, pid);
        if (!p) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        kbm_v34_snapshot(p, "reset");
        if (kbm_profile_reset(c, pid ? pid : "") != 0) { code = reply(out, n, 0, "unknown profile", NULL, NULL); goto done; }
        snprintf(p->binding_preset, sizeof(p->binding_preset), "pc");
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
    /* v34: snapshot the profile being replaced, when it can be identified
     * before parsing. Rollback is attached only if action order is identical. */
    static KbmProfile before_import;
    int have_before = 0;
    {
        char want[KBM_ID_LEN] = {0};
        const char *hit = body ? strstr(body, "\"id\"") : NULL;
        const char *colon = hit ? strchr(hit, ':') : NULL;
        const char *q1 = colon ? strchr(colon, '"') : NULL;
        const char *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
        if (q1 && q2 && (size_t)(q2 - q1 - 1) < sizeof(want)) {
            memcpy(want, q1 + 1, (size_t)(q2 - q1 - 1));
            KbmProfile *oldp = kbm_config_profile(api->cfg, want);
            if (oldp) { before_import = *oldp; have_before = 1; }
        }
    }
    int idx = kbm_custom_load(api->cfg, body, len, err, sizeof(err));
    if (idx < 0) { api->unlock(api->user); return reply(out, n, 0, err, NULL, NULL); }
    KbmProfile *p = &api->cfg->p[idx];
    if (have_before && !strcmp(before_import.id, p->id) &&
        before_import.n == p->n) {
        int same_order = 1;
        for (int i = 0; i < p->n; ++i)
            if (strcmp(before_import.a[i].id, p->a[i].id)) same_order = 0;
        if (same_order) {
            for (int i = 0; i < p->n; ++i) {
                p->binding_backup_key[i][0] = before_import.a[i].key[0];
                p->binding_backup_key[i][1] = before_import.a[i].key[1];
            }
            p->binding_backup_valid = 1;
            p->binding_backup_seq = before_import.binding_backup_seq + 1;
            snprintf(p->binding_backup_reason,
                     sizeof(p->binding_backup_reason), "import");
            snprintf(p->binding_backup_preset,
                     sizeof(p->binding_backup_preset), "%s",
                     before_import.binding_preset);
        }
    }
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

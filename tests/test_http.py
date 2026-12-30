#!/usr/bin/env python3
"""Black-box test of the real HTTP/API code via tests/host_server."""
import json, subprocess, sys, time, urllib.request, os

PORT = int(os.environ.get("KBM_TEST_PORT", "18099"))
BASE = f"http://127.0.0.1:{PORT}"
here = os.path.dirname(os.path.abspath(__file__))
cfg_out = os.path.join(here, "host_config.ini")

def get(path):
    with urllib.request.urlopen(BASE + path, timeout=3) as r:
        return r.status, dict(r.headers), r.read()

def prof(pid):
    return api("/api/state?edit=" + pid)[1]["config"]["edit"]


def api(path, token=True):
    if token and "token=" not in path:
        path += ("&" if "?" in path else "?") + "token=host-test-token"
    try:
        s, h, b = get(path)
    except urllib.error.HTTPError as e:
        s, h, b = e.code, dict(e.headers), e.read()
    return s, json.loads(b)

import tempfile, shutil
pdir = tempfile.mkdtemp(prefix="kbm_profiles_")
env = dict(os.environ, KBM_PROFILES_DIR=pdir, KBM_FAKE_TEST_OK="1", KBM_FAKE_LAUNCH="success")

def post(path, body, token=True):
    if token and "token=" not in path:
        path += ("&" if "?" in path else "?") + "token=host-test-token"
    req = urllib.request.Request(BASE + path, data=body, method="POST", headers={"Content-Type": "text/plain"})
    try:
        with urllib.request.urlopen(req, timeout=3) as r:
            return r.status, json.loads(r.read())
    except urllib.error.HTTPError as e:
        b = e.read()
        try: return e.code, json.loads(b)
        except ValueError: return e.code, b

srv = subprocess.Popen([os.path.join(here, "host_server"), str(PORT), cfg_out], stdout=subprocess.PIPE, text=True, env=env)
try:
    assert "custom profiles loaded: 0" in srv.stdout.readline()
    assert "listening" in srv.stdout.readline()
    s, h, body = get("/")
    assert s == 200 and b"PS5 Control Hub" in body and "Access-Control-Allow-Origin" not in h and h.get("X-Content-Type-Options") == "nosniff"
    s, st = api("/api/state")
    assert s == 200 and st["runtime"]["title"] == "PPSA04289" and len(st["config"]["profiles"]) >= 7
    assert st["runtime"]["title_name"].lower() == "resident evil 2" and st["runtime"]["title_source"] == "game"
    assert st["runtime"]["auto_profile"] == "re2r" and st["config"]["edit"]["id"] == "re2r"
    assert all(set(p) >= {"id", "name", "kind", "conf", "mod"} and "actions" not in p for p in st["config"]["profiles"])
    assert "MOUSE1" in st["keys"] and "F12" not in st["keys"]
    assert st["runtime"]["profile"] == "re2r" and st["runtime"]["hz"] == 250
    assert st["runtime"]["pad"] == ""

    assert api("/api/profile?id=gta6&preset=rapida")[1]["ok"]
    gp = prof("gta6")
    assert gp["sens"] == 24 and gp["raw_sens"] == 12
    assert api("/api/profile?id=gta6&preset=normal&mouse_dpi=1000")[1]["ok"]
    gp = prof("gta6")
    assert gp["sens"] == 16 and gp["raw_sens"] == 8 and gp["mouse_dpi"] == 1000  # gate1: DPI informado persiste
    assert gp["anti_jitter"] == 0 and gp["y_stabilize"] == 0
    assert gp["raw_cm360_x10"] == 250 and gp["ads_pct"] == 100 and gp["pedal_accel_ms"] == 160 and gp["pedal_brake_ms"] == 110 and gp["shift_mode"] == 1 and gp["analog_sat_cps"] == 3000
    assert api("/api/profile?id=gta6&anti_jitter=2&y_stabilize=50")[1]["ok"]
    gp = prof("gta6")
    assert gp["anti_jitter"] == 0 and gp["y_stabilize"] == 0  # v22 forced, API cannot re-enable filters
    # v27: separate sens preferences persist via API (not forced back)
    assert api("/api/profile?id=gta6&ads_pct=85&scope_pct=60&vehicle_pct=130&yratio=90&raw_cm360_x10=320")[1]["ok"]
    gp = prof("gta6")
    assert gp["ads_pct"] == 85 and gp["scope_pct"] == 60 and gp["vehicle_pct"] == 130
    assert gp["yratio"] == 90 and gp["raw_cm360_x10"] == 320
    rt = api("/api/state")[1]["runtime"]
    assert rt["zoom_source"] in ("game_zoom", "fallback", "lock_zero") and "zoom_scale_x_milli" in rt
    acts = {a["id"]: a for a in gp["actions"]}
    assert acts["move_down"]["keys"][0] == "S" and acts["crouch"]["keys"] == ["LCTRL", ""] and acts["look_back"]["keys"][0] == "C", acts["crouch"]
    assert acts["weapon_next"]["keys"][0] == "WHEEL_UP" and acts["weapon_prev"]["keys"][0] == "WHEEL_DOWN"
    assert acts["weapon_slot1"]["keys"][0] == "1" and acts["holster"]["keys"][0] == "TAB"
    s, r = api("/api/bind?profile=gta6&action=aim&slot=0&key=S")
    assert r["ok"] is False, r  # movement key can never be stolen (S=L2 bug)
    gp = prof("gta6"); acts = {a["id"]: a for a in gp["actions"]}
    assert acts["move_down"]["keys"][0] == "S" and acts["aim"]["keys"][0] == "MOUSE2"
    s, ts = api("/api/test_state")
    assert s == 200 and "input" in ts and ts["input"]["layer_name"] in ("foot", "car", "moto", "bike", "air", "passenger", "ps_menu"), ts.get("input")
    assert "move_x" in ts["input"] and "move_y" in ts["input"] and "buttons" in ts["input"]
    assert isinstance(ts["mouse"]["vector_x_milli"], int)
    assert isinstance(ts["mouse"]["vector_y_milli"], int)
    assert ts["mouse"]["vector_window_ms"] == 120
    assert isinstance(ts["mouse"]["vector_seq"], int)
    assert isinstance(ts["input"]["layer_reason"], str) and isinstance(ts["input"]["layer_seq"], int)
    # v33 context arbiter fields
    for k in ("ctx_context", "ctx_source", "ctx_reason"):
        assert isinstance(ts["input"][k], str), k
    assert isinstance(ts["input"]["ctx_confidence"], int)
    assert isinstance(ts["input"]["ctx_pin_layer"], int)
    # v22 HID diagnostics + cave telemetry in test_state (stable fields)
    hid = ts["hid"]
    assert hid["present"] == 1 and hid["vid_pid"] == "046d:c534", hid
    assert hid["protocol"] == 1 and hid["protocol_name"] == "report"
    assert hid["bits_x"] == 16 and hid["bits_y"] == 16 and hid["xy_bits"] == 16
    assert hid["b_interval"] == 1 and hid["b_interval_ms"] == 1
    assert hid["max_packet"] == 8 and hid["req_len"] == 8
    assert hid["max_abs_dx"] == 500 and hid["max_abs_dy"] == 320
    assert hid["clip_127_hits"] == 0 and hid["polling_hz"] == 1000
    assert hid["gap_us_p50"] == 1000 and hid["gap_us_p95"] == 1100 and hid["gap_us_max"] == 2000
    assert hid["gap_us_p99"] == 1500, hid
    assert hid["max_batch"] == 2 and hid["reports"] == 12345 and hid["fallback_reason"] == ""
    # v41 NKRO + v42 consumer/set_idle fields must really be emitted
    for k in ("kb_keys_max","kb_last_count","kb_over6_reports",
              "kb_truncated_reports","consumer_present","consumer_iface",
              "consumer_reports","consumer_last_count","consumer_unknown",
              "set_idle_ok","set_idle_fail","led_present","led_iface",
              "led_caps","led_num","led_scroll","led_reports_ok",
              "led_reports_fail","resync_attempts","resync_ok",
              "resync_fail","resync_last_reason","resync_kb_age_ms",
              "resync_mouse_age_ms","v46_escalations","v46_last_reason",
              "v46_consec_stall","v46_consec_other","v46_consec_start",
              "v46_cache_paths","v46_cache_skipped","v46_cache_reprobes",
              "v46_debounce_hits","v47_measured_hz","v47_window_hz",
              "v47_gap_hz","v47_class_hz","v47_peak_class_hz",
              "v47_nominal_hz","v47_verdict","v47_poll_timeout_ms",
              "v47_hs_proven","v47_sleep_mode","v47_max_batch",
              "v47_poll_late","v47_reports_window","v47_gap_p50_us",
              "v47_gap_p95_us","v47_gap_p99_us","v47_gap_max_us",
              "v47_evidence_age_ms","v47_drain_transitions",
              "v47_backlog_drains","v48_verdict","v48_passes",
              "v48_slices","v48_slice","v48_primary_paths",
              "v48_extended_paths","v48_extended_per_pass",
              "v48_last_paths","v48_last_probes","v48_last_skips",
              "v48_last_finds","v48_last_extended_finds",
              "v48_last_duration_ms","v48_max_duration_ms",
              "v48_total_probes","v48_total_skips","v48_total_finds",
              "v48_total_extended_finds","v48_backoffs",
              "v48_speedups","v49_reason","v49_reports",
              "v49_emitted","v49_rebases","v49_jumps","v49_stale",
              "v49_tip_releases","v49_clamped","v49_relative_seen",
              "v49_last_dx","v49_last_dy","v49_range_x",
              "v49_range_y","v49_active","v50_verdict","v50_parsed",
              "v50_large_ok","v50_over_cap","v50_max_desc_len",
              "v50_max_fields","v50_max_report","v50_cap_desc",
              "v50_cap_fields","v50_cap_report","v50_large_active"):
        assert k in hid, (k, hid)
    # v44 resync diagnostics must carry the fake values, not placeholders
    assert hid["resync_attempts"] == 3 and hid["resync_ok"] == 2, hid
    assert hid["resync_fail"] == 1 and hid["resync_last_reason"] == "kb_released", hid
    assert hid["resync_kb_age_ms"] == 2500 and hid["resync_mouse_age_ms"] == 300, hid
    # v46 endpoint-health + scanner-cache diagnostics carry fake values
    assert hid["v46_escalations"] == 2 and hid["v46_last_reason"] == "stall_ep81", hid
    assert hid["v46_consec_stall"] == 5 and hid["v46_consec_other"] == 1, hid
    assert hid["v46_consec_start"] == 0 and hid["v46_cache_paths"] == 42, hid
    assert hid["v46_cache_skipped"] == 1234 and hid["v46_cache_reprobes"] == 7, hid
    assert hid["v46_debounce_hits"] == 3, hid
    # v47 measured-polling/verdict/drain diagnostics carry fake values
    assert hid["v47_measured_hz"] == 1000 and hid["v47_window_hz"] == 980, hid
    assert hid["v47_gap_hz"] == 1000 and hid["v47_class_hz"] == 1000, hid
    assert hid["v47_peak_class_hz"] == 1000 and hid["v47_nominal_hz"] == 0, hid
    assert hid["v47_verdict"] == "measured_ok", hid
    assert hid["v47_poll_timeout_ms"] == 1 and hid["v47_hs_proven"] == 0, hid
    assert hid["v47_max_batch"] == 2 and hid["v47_poll_late"] == 0, hid
    assert hid["v47_gap_p99_us"] == 1500 and hid["v47_evidence_age_ms"] == 120, hid
    assert hid["v47_drain_transitions"] == 3 and hid["v47_backlog_drains"] == 0, hid
    # v48 extended scan range diagnostics carry fake values
    assert hid["v48_verdict"] == "scan_cost_ok" and hid["v48_passes"] == 12, hid
    assert hid["v48_slices"] == 8 and hid["v48_primary_paths"] == 90, hid
    assert hid["v48_extended_paths"] == 158 and hid["v48_extended_per_pass"] == 20, hid
    assert hid["v48_last_paths"] == 110 and hid["v48_last_probes"] == 25, hid
    assert hid["v48_total_extended_finds"] == 1 and hid["v48_backoffs"] == 0, hid
    # v49 absolute-pointer diagnostics carry fake values
    assert hid["v49_reason"] == "absolute_active" and hid["v49_reports"] == 900, hid
    assert hid["v50_verdict"] == "large_accepted_v50" and hid["v50_large_ok"] == 1, hid
    assert hid["v50_max_desc_len"] == 5000 and hid["v50_max_fields"] == 520, hid
    assert hid["v50_max_report"] == 65 and hid["v50_cap_report"] == 128, hid
    assert hid["v49_emitted"] == 880 and hid["v49_rebases"] == 20, hid
    assert hid["v49_jumps"] == 3 and hid["v49_tip_releases"] == 15, hid
    assert hid["v49_last_dx"] == 64 and hid["v49_range_x"] == 32767, hid
    assert hid["v49_active"] == 1, hid
    cave = ts["cave"]
    assert cave["frame_hits"] == 424242 and cave["frame_hits_rate_hz_x10"] == 600, cave
    assert cave["camtime_ms"] == 987654 and cave["camtime_valid"] == 1 and cave["hook_live"] == 1
    assert ts["input"]["ads_active"] == 0 and ts["input"]["weapon_wheel"] == 0

    # v24 prompt-icon evidence: real firmware wired, version not faked
    s, pi = api("/api/prompt_icons_state")
    assert s == 200 and pi["ok"], pi
    assert pi["firmware"] == "14.23" and pi["firmware_raw"] == 0x1423, pi
    assert pi["collected"]["firmware"] == 1, pi
    assert pi["game_version"] == "" and pi["version_source"] == "not_collected", pi
    assert pi["collected"]["version"] == 0, pi
    # v25: signal/signature/overlay/toast still not collected (-1);
    # approval=toggle, backup=user attestation, kill switch implemented
    assert pi["not_collected"]["prompt_signal_ok"] == -1, pi
    assert pi["not_collected"]["signature_unique"] == -1, pi
    assert pi["not_collected"]["user_approved"] == 0, pi  # toggle OFF default
    assert pi["not_collected"]["backup_verified"] == 0, pi
    assert pi["not_collected"]["kill_switch_ready"] == 1, pi
    assert "FALTA" in pi["summary_pt"] and "14.23" in pi["summary_pt"], pi
    assert pi["allowed"] == 0 and pi["collect_only"] == 1, pi
    assert pi["v24"]["actions"] >= 90 and pi["v24"]["inject_allowed"] == 0, pi
    assert pi["v24"]["triangle_vehicle_key"] == "", pi  # no E/F signal collected yet
    assert pi["v24"]["rollback"].startswith("v24"), pi
    # v25 toggle: safe default OFF, unknown/compat never writes, kill switch
    v25 = pi["v25"]
    assert v25["toggle_on"] == 0 and v25["toggle_default"] == "off_safe", pi
    assert v25["state"] == "off" and v25["write_allowed"] == 0, pi
    assert v25["profiles_in_table"] >= 3 and v25["renderer_ready"] == 0, pi
    s, pi = api("/api/prompt_icons_toggle?on=1&experimental=1&backup_confirmed=1")
    assert pi["ok"] and pi["v25"]["toggle_on"] == 1, pi
    assert pi["v25"]["write_allowed"] == 0, pi  # unknown title/no signal/renderer
    assert pi["v25"]["profile_class"] == "unknown", pi  # host title PPSA04289
    assert pi["v25"]["reason"] == "unknown_never_writes", pi
    assert api("/api/state")[1]["config"]["prompt_icons_enabled"] == 1
    s, pi = api("/api/prompt_icons_toggle?on=0")
    assert pi["v25"]["toggle_on"] == 0 and pi["v25"]["state"] == "off", pi  # kill switch
    assert pi["v25"]["write_allowed"] == 0, pi
    # v31: full matrix, discrete FW, authoritative write_allowed=0
    v31 = pi["v31"]
    assert v31["matrix_rows"] == 15 and v31["write_allowed"] == 0, pi
    assert v31["collect_only"] == 1 and v31["profile_key_complete"] == 0, pi
    assert "install=?" in v31["profile_key"], pi
    assert "fw14.23" in pi["v25"]["known_profile"], pi
    assert "14.00-14.42" not in pi["v25"]["known_profile"], pi
    assert v31["coverage"]["actions"] >= 161, pi
    assert v31["coverage"]["contexts"] >= 18, pi
    # v25 pre-console E x F collection layer: honest defaults
    exf = pi["exf_collect"]
    assert exf["signal_source"] == "none" and exf["button_only_never_decides"] == 1, exf
    assert exf["wizard_scenes"] == ["N", "E", "F", "V", "M"], exf
    assert exf["coverage"]["target_e"] == 20 and exf["coverage"]["met"] == 0, exf
    assert exf["text_prot"] == "unknown" and exf["signature"] == "refused_not_collected", exf
    assert exf["would_show"] == "show_keep" and exf["renderer_ready"] == 0, exf
    s, pi2 = api("/api/exf_collect_state")
    assert s == 200 and pi2["exf_collect"]["collect_only"] == 1, pi2
    # v25 scanner backend: status/export token-gated, capture host-refused
    s, ex = api("/api/exf_scan?action=status")
    assert s == 200 and ex["backend"] == "ps5_guarded_scanner", ex
    assert ex["wizard"]["scene"] == "N" and ex["coverage"]["target_e"] == 20, ex
    assert ex["renderer_ready"] == 0 and ex["collect_only"] == 1, ex
    s, ex = api("/api/exf_export")
    assert s == 200 and ex["export"] == "hashes_and_candidates_only_no_dump", ex
    assert ex["candidates"] == [], ex
    s, ex = api("/api/exf_scan?action=capture&scene=N&boot=1")
    assert ex["ok"] is False, ex  # host: capture only on the PS5
    s, ex = api("/api/exf_scan?action=reset")
    assert s == 200 and ex["captures_accepted"] == 0, ex

    # v22 /hud page + /api/hud_state context legend
    s, h, body = get("/hud")
    assert s == 200 and b"hud_state" in body, body[:200]
    s, h, body = get("/hud.html")
    assert s == 200 and b"hud_state" in body
    assert api("/api/title?tid=PPSA04289&target=gta6")[1]["ok"]
    s, hud = api("/api/hud_state", token=False)
    assert s == 200 and hud["ok"] and hud["context"] == "foot" and hud["layer_name"] == "foot", hud
    assert hud["manual_layer"] == 0 and hud["in_vehicle"] == 0
    assert hud["aiming"] == 0 and hud["menu"] == 0 and hud["stick_mode"] == 0 and hud["pointer_mode"] == 0
    assert hud["actions"] and all("id" in a and "keys" in a for a in hud["actions"])
    assert hud["remaps"]["aim"] == "MOUSE2" and hud["remaps"]["fire"] == "MOUSE1", hud["remaps"]
    assert hud["remaps"]["steer"] == "A / D", hud["remaps"]
    assert any(c["id"] == "targeting_mode" and c["value"] == "Free Aim" for c in hud["checklist"])
    # gate1: aim_reason unico + checklist raw x fallback + DPI
    assert hud["aim_reason"] in ("ativa","menu_jogo","camera_idle","hook_stale","paused","dpad","calib","overlay","pointer","stick","wheel","unsupported","blocked","hooks_desligados","sem_gta6","aguardando"), hud
    assert hud["aim_label"].startswith("Mira 1:1"), hud["aim_label"]
    acc = [c for c in hud["checklist"] if c["id"] == "look_accel"][0]
    assert acc["raw_value"] == "0" and acc["fallback_value"] == "maximo", acc
    curve = [c for c in hud["checklist"] if c["id"] == "aim_curve"][0]
    assert "Linear" in curve["value"] and "Agressiva" in curve["value"], curve
    assert hud["dpi_informed"] == hud["mouse_dpi"] and hud["raw_cm360_x10"] == 320  # v27 persisted
    assert hud["scope_pct"] == 60 and hud["vehicle_pct"] == 130 and "zoom_source" in hud
    assert hud["toast_icon"]["supported"] == 0 and hud["toast_icon"]["icon_uri"] is None
    # remaps are reflected live, then restored
    assert api("/api/bind?profile=gta6&action=aim&slot=0&key=R")[1]["ok"]
    assert api("/api/hud_state", token=False)[1]["remaps"]["aim"] == "R"
    assert api("/api/bind?profile=gta6&action=aim&slot=0&key=MOUSE2")[1]["ok"]
    assert api("/api/bind?profile=gta6&action=reload&slot=0&key=R")[1]["ok"]
    # moto / passenger contexts via the layer endpoint
    assert api("/api/layer?l=5")[1]["ok"]
    hud = api("/api/hud_state", token=False)[1]
    assert hud["context"] == "moto" and hud["layer_name"] == "moto" and hud["layer_id"] == 5, hud
    assert hud["manual_layer"] == 1 and hud["in_vehicle"] == 1
    assert "moto_lean_fwd" in hud["remaps"] and "veh_accel" in hud["remaps"], hud["remaps"]
    # gate2 moto herda carro: E buzina, H farois, sem RMB morto anunciado
    assert hud["remaps"]["horn"] == "E" and hud["remaps"]["lights"] == "H", hud["remaps"]
    assert "aim" not in hud["remaps"] and "veh_aim" not in hud["remaps"], hud["remaps"]
    assert any(a["id"] == "veh_horn" and a["inherited"] == 1 for a in hud["actions"]), hud["actions"]
    assert api("/api/layer?l=6")[1]["ok"]
    hud = api("/api/hud_state", token=False)[1]
    assert hud["context"] == "passenger" and hud["layer_id"] == 6, hud
    assert hud["remaps"]["fire"] == "MOUSE1", hud["remaps"]
    assert "aim" not in hud["remaps"], hud["remaps"]  # RMB passageiro sem funcao
        # v32 real layers swim/parachute/boat/map via layer endpoint + HUD
    for lid, lname in ((7, "swim"), (8, "parachute"), (9, "boat"), (10, "map")):
        assert api(f"/api/layer?l={lid}")[1]["ok"]
        hud = api("/api/hud_state", token=False)[1]
        assert hud["context"] == lname and hud["layer_name"] == lname and hud["layer_id"] == lid, hud
    hud = api("/api/hud_state", token=False)[1]  # map: index/waypoint, no aim/fire
    assert hud["remaps"]["map_index"] == "RIGHT" and hud["remaps"]["map_waypoint"] == "ENTER", hud["remaps"]
    assert "aim" not in hud["remaps"] and "fire" not in hud["remaps"], hud["remaps"]
    assert api("/api/layer?l=9")[1]["ok"]
    hud = api("/api/hud_state", token=False)[1]  # boat inherits vehicle radio/horn
    assert hud["remaps"]["horn"] == "E" and hud["remaps"]["boat_accel"] == "W", hud["remaps"]
    assert any(a["id"] == "veh_radio_next" and a["inherited"] == 1 for a in hud["actions"]), hud["actions"]
    assert api("/api/layer?l=7")[1]["ok"]
    hud = api("/api/hud_state", token=False)[1]
    assert hud["remaps"]["swim_surface"] == "SPACE" and hud["remaps"]["swim_dive"] == "Q", hud["remaps"]
    g = prof("gta6")
    chord = [a for a in g["actions"] if a["id"] == "weapon_next_chord"][0]
    assert chord["mod"] == 1 and chord["layer_name"] == "both" and chord["keys"][0] == "TAB", chord
    swim = [a for a in g["actions"] if a["id"] == "swim_surface"][0]
    assert swim["layer_name"] == "swim" and swim["layer"] == 7, swim
    assert api("/api/layer?l=0")[1]["ok"]
    assert api("/api/hud_state", token=False)[1]["context"] == "foot"
    assert api("/api/mouse_calibrate?action=start")[1]["ok"]
    assert api("/api/mouse_calibrate?action=status")[1]["ok"]
    assert api("/api/profile?id=re2r&sens=14&invert_y=1&smooth_ms=999")[1]["ok"]
    p = prof("re2r")
    assert p["sens"] == 14 and p["invert_y"] == 1 and p["smooth_ms"] == 60

    # bind R (reload) onto aim slot 0 -> reload loses R
    s, r = api("/api/bind?profile=re2r&action=aim&slot=0&key=R")
    assert r["ok"] and r.get("moved_from") == "reload", r
    assert api("/api/bind?profile=re2r&action=aim&slot=0&key=F12")[1]["ok"] is False
    assert api("/api/bind?profile=nope&action=aim&slot=0&key=R")[1]["ok"] is False

    # capture flow (fake press of H)
    assert api("/api/capture?profile=requiem&action=heal&slot=1")[1]["ok"]
    for _ in range(30):
        cap = api("/api/state")[1]["runtime"]["capture"]
        if not cap["active"]: break
        time.sleep(0.1)
    assert cap["result"] == "H", cap
    heal = [a for a in prof("requiem")["actions"] if a["id"] == "heal"][0]
    assert heal["keys"] == ["Q", "H"], heal

    # title rules -> active profile switches
    assert api("/api/title?tid=PPSA04289&target=requiem")[1]["ok"]
    rt = api("/api/state")[1]["runtime"]
    assert rt["profile"] == "requiem" and rt["title_source"] == "rule" and rt["auto_profile"] == "re2r"
    assert api("/api/title?tid=PPSA04289&target=bogus")[1]["ok"] is False
    t = [x for x in api("/api/state")[1]["config"]["titles"] if x["tid"] == "PPSA04289"][0]
    assert t["name"].lower() == "resident evil 2" and t["target"] == "requiem"
    # lookup + profile_get
    lk = api("/api/lookup?tid=PPSA01923")[1]
    assert lk["known"] == 1 and lk["name"] == "Fortnite" and lk["native_suggested"] == 1 and lk["native"] == 0, lk
    assert api("/api/lookup?tid=CUSA04885")[1]["profile"] == "tps"
    g = api("/api/profile_get?id=elden_ring")[1]
    assert g["kind"] == "game" and g["conf"] == 3 and any(a["id"] == "ps" for a in g["actions"])
    assert api("/api/profile_get?id=nope")[1]["ok"] is False
    assert api("/api/global?auto_native=1")[1]["ok"] and api("/api/lookup?tid=PPSA01923")[1]["native"] == 1
    assert api("/api/global?auto_native=0")[1]["ok"]
    # language: system language (simulated es), override, back to auto
    st = api("/api/state")[1]
    assert st["config"]["lang"] == "auto" and st["runtime"]["sys_lang"] == "es" and st["runtime"]["lang"] == "es", st["runtime"]
    assert api("/api/global?lang=en")[1]["ok"]
    st = api("/api/state?edit=re2r")[1]
    assert st["config"]["lang"] == "en" and st["runtime"]["lang"] == "en"
    rl = [a for a in st["config"]["edit"]["actions"] if a["id"] == "reload"][0]
    assert rl["label"] == "Recargar" and rl["label_en"] == "Reload", rl
    assert [p for p in st["config"]["profiles"] if p["id"] == "generic"][0]["name_en"] == "Generic (all buttons)"
    # vehicle layers: a key only moves off actions that are active at the same time
    g = api("/api/state?edit=gta_trilogy_de")[1]["config"]["edit"]
    assert g["layers"] == 26 and {a["id"]: a["layer"] for a in g["actions"]}["accelerate"] == 1   # car|bike|air bits
    r = api("/api/bind?profile=gta_trilogy_de&action=car_fire&slot=1&key=Q")[1]
    assert r["ok"] and r.get("moved_from") == "look_left", r
    k = {a["id"]: a["keys"] for a in api("/api/state?edit=gta_trilogy_de")[1]["config"]["edit"]["actions"]}
    assert k["car_fire"] == ["MOUSE1", "Q"] and k["look_left"] == ["", ""] and k["swap_phone"][0] == "Q", k
    assert api("/api/reset?profile=gta_trilogy_de")[1]["ok"]
    # issue #6: an on-foot key still moves off the all-modes action, a vehicle key can share it
    r = api("/api/bind?profile=gta6&action=move_up&slot=1&key=MOUSE2")[1]
    assert r["ok"] and r.get("moved_from") == "aim", r
    assert api("/api/bind?profile=gta6&action=veh_holster&slot=1&key=")[1]["ok"]
    assert "veh_aim" not in {a["id"] for a in api("/api/state?edit=gta6")[1]["config"]["edit"]["actions"]}  # v21: RMB vehicle sends no L1 pulse
    r = api("/api/bind?profile=gta6&action=veh_accel&slot=1&key=MOUSE2")[1]
    assert r["ok"] and "moved_from" not in r and r.get("shared_with") == "move_up", r
    k = {a["id"]: a["keys"] for a in api("/api/state?edit=gta6")[1]["config"]["edit"]["actions"]}
    assert k["move_up"][1] == "MOUSE2" and k["veh_accel"][1] == "MOUSE2", k
    r = api("/api/bind?profile=gta6&action=veh_brake&slot=1&key=MOUSE2")[1]
    assert r["ok"] and r.get("moved_from") == "veh_accel", r          # same mode still competes
    assert api("/api/reset?profile=gta6")[1]["ok"]
    # v34 live binding editor: contexts, presets, backup/rollback
    gp = prof("gta6")
    layers = {a["layer_name"] for a in gp["actions"]}
    assert {"swim", "parachute", "boat", "map"} <= layers, layers
    assert gp["binding_editor"]["presets"] == ["pc", "compact", "mouse", "left"]
    assert "swim" in gp["binding_editor"]["contexts"]
    s, r = api("/api/bindings_preset?profile=gta6&preset=compact&context=all")
    assert r["ok"] and r["changed_slots"] > 0 and r["conflicts"] == 0, r
    acts = {a["id"]: a for a in prof("gta6")["actions"]}
    assert acts["phone"]["keys"][0] == "N" and acts["phone"]["changed"] == 1
    assert acts["map_index"]["keys"][0] == "L"
    s, bs = api("/api/bindings_state?profile=gta6")
    assert bs["ok"] and bs["preset"] == "compact" and bs["backup_valid"] == 1, bs
    assert api("/api/bindings_rollback?profile=gta6")[1]["ok"]
    acts = {a["id"]: a for a in prof("gta6")["actions"]}
    assert acts["phone"]["keys"][0] == "UP", acts["phone"]
    assert api("/api/bindings_rollback?profile=gta6")[1]["ok"]  # redo swap
    acts = {a["id"]: a for a in prof("gta6")["actions"]}
    assert acts["phone"]["keys"][0] == "N"
    # context-only PC preset restores map, leaves foot compact phone alone
    assert api("/api/bindings_preset?profile=gta6&preset=pc&context=map")[1]["ok"]
    acts = {a["id"]: a for a in prof("gta6")["actions"]}
    assert acts["map_index"]["keys"][0] == "RIGHT" and acts["phone"]["keys"][0] == "N"
    # manual backup + invalid preset preserves it
    assert api("/api/bindings_backup?profile=gta6")[1]["ok"]
    seq = api("/api/bindings_state?profile=gta6")[1]["backup_seq"]
    assert api("/api/bindings_preset?profile=gta6&preset=bogus&context=all")[1]["ok"] is False
    assert api("/api/bindings_state?profile=gta6")[1]["backup_seq"] == seq
    assert api("/api/bindings_preset?profile=gta6&preset=left&context=all")[1]["ok"]
    acts = {a["id"]: a for a in prof("gta6")["actions"]}
    assert acts["move_up"]["keys"][0] == "I" and acts["interact"]["keys"][0] == "O"
    assert api("/api/reset?profile=gta6")[1]["ok"]
    assert api("/api/bindings_rollback?profile=gta6")[1]["ok"]
    acts = {a["id"]: a for a in prof("gta6")["actions"]}
    assert acts["move_up"]["keys"][0] == "I"  # reset itself was undoable
    assert api("/api/reset?profile=gta6")[1]["ok"]
    # v35 binding-aware prompt resolver: keycap follows preset/remap
    assert api("/api/bindings_preset?profile=gta6&preset=left&context=all")[1]["ok"]
    s, pi = api("/api/prompt_icons_state")
    v35 = pi["v35"]; prompts = {x["id"]: x for x in v35["prompts"]}
    assert v35["total"] == 30 and v35["resolved"] == 30, v35
    assert v35["renderer_ready"] == 0 and v35["preset"] == "left", v35
    assert prompts["triangle_interact"]["key"] == "O", prompts["triangle_interact"]
    assert prompts["triangle_interact"]["factory_key"] == "E"
    assert prompts["triangle_interact"]["source"] == "binding"
    assert prompts["triangle_interact"]["context"] == "foot"
    assert prompts["triangle_vehicle"]["key"] == "P"
    assert pi["pc_key"] == "P" and pi["card"]["pc_key"] == "P", pi  # stage triangle_f follows binding, not factory F
    assert prompts["triangle_interact"]["reason"] == "toggle_off"  # kill/toggle wins
    assert prompts["triangle_interact"]["would_show_key"] == ""
    assert api("/api/prompt_icons_toggle?on=1")[1]["ok"]
    s, pi = api("/api/prompt_icons_state")
    prompts = {x["id"]: x for x in pi["v35"]["prompts"]}
    assert prompts["triangle_interact"]["reason"] == "no_exf_signal", prompts["triangle_interact"]
    assert prompts["triangle_interact"]["would_show_key"] == ""
    assert prompts["cross_jump"]["show_allowed"] == 1
    assert prompts["cross_jump"]["would_show_key"] == "SPACE"
    assert prompts["cross_jump"]["draw_allowed"] == 0  # renderer not proven
    # v36 structured keycap plan: human label/kind/gesture/size, gate inherited
    v36 = pi["v35"]["v36"]
    assert v36["labels_fit"] == v36["labels_total"] == 30, v36
    assert v36["planned"] == 26 and v36["hold"] == 8, v36  # 4 triangle prompts refuse without E x F signal
    assert prompts["cross_jump"]["keycap_label"] == "Espaço", prompts["cross_jump"]
    assert prompts["cross_jump"]["keycap_kind"] == "keyboard"
    assert prompts["cross_jump"]["keycap_gesture"] == "tap"
    assert prompts["cross_jump"]["keycap_fits"] == 1
    assert prompts["cross_jump"]["plan_allowed"] == 1
    assert prompts["l1_holster"]["keycap_gesture"] == "hold"
    assert prompts["triangle_interact"]["plan_allowed"] == 0
    assert prompts["triangle_interact"]["plan_reason"] == "no_exf_signal"
    assert pi["exf_collect"]["would_show_key"] == ""  # shadow keep, no fake key
    # v37 layout-aware keycap legend: default US, ABNT2/AZERTY relabel
    v37 = pi["v35"]["v37"]
    assert v37["layout"] == "us" and v37["relabeled"] == 0, v37
    assert v37["planned"] == 26 and v37["labels_fit"] == 30, v37
    assert prompts["cross_jump"]["layout"] == "us"
    assert api("/api/prompt_icons_toggle?layout=abnt2")[1]["ok"]
    s, pi = api("/api/prompt_icons_state")
    assert pi["v35"]["v37"]["layout"] == "abnt2", pi["v35"]["v37"]
    assert api("/api/state")[1]["config"]["keyboard_layout"] == "abnt2"
    assert api("/api/prompt_icons_toggle?layout=us")[1]["ok"]
    s, pi = api("/api/prompt_icons_state")
    assert pi["v35"]["v37"]["layout"] == "us"
    # v45 layout mnemonics: positional default, letter opt-in, cluster
    v45 = pi["v35"]["v45"]
    assert v45["mode"] == "positional" and v45["changed"] == 0, v45
    assert v45["movement_cluster"] == "WASD", v45
    # left preset is active here (map=COMMA, no WASD cluster left)
    assert v45["mnemonic_bindings"] > 20 and v45["cluster_bindings"] >= 0, v45
    assert api("/api/prompt_icons_toggle?layout=azerty&mnemonics=letter")[1]["ok"]
    s, pi = api("/api/prompt_icons_state")
    v45 = pi["v35"]["v45"]
    assert v45["layout"] == "azerty" and v45["mode"] == "letter", v45
    assert v45["movement_cluster"] == "ZQSD", v45
    assert api("/api/state")[1]["config"]["layout_mnemonics"] == "letter"
    assert api("/api/prompt_icons_toggle?layout=us&mnemonics=positional")[1]["ok"]
    s, pi = api("/api/prompt_icons_state")
    assert pi["v35"]["v45"]["mode"] == "positional"
    assert pi["v35"]["v45"]["movement_cluster"] == "WASD"
    # v46 state in prompt_icons_state mirrors the hid diagnostics
    v46 = pi["v35"]["v46"]
    assert v46["escalations"] == 2 and v46["last_reason"] == "stall_ep81", v46
    assert v46["consec_stall"] == 5 and v46["cache_paths"] == 42, v46
    assert v46["cache_skipped"] == 1234 and v46["debounce_hits"] == 3, v46
    # v47 state in prompt_icons_state mirrors the hid diagnostics
    v47 = pi["v35"]["v47"]
    assert v47["measured_hz"] == 1000 and v47["class_hz"] == 1000, v47
    assert v47["peak_class_hz"] == 1000 and v47["nominal_hz"] == 0, v47
    assert v47["verdict"] == "measured_ok", v47
    assert v47["poll_timeout_ms"] == 1 and v47["gap_p99_us"] == 1500, v47
    assert v47["evidence_age_ms"] == 120 and v47["drain_transitions"] == 3, v47
    # v48 state in prompt_icons_state mirrors the hid diagnostics
    v48 = pi["v35"]["v48"]
    assert v48["verdict"] == "scan_cost_ok" and v48["passes"] == 12, v48
    assert v48["slices"] == 8 and v48["extended_paths"] == 158, v48
    assert v48["last_duration_ms"] == 42 and v48["total_extended_finds"] == 1, v48
    # v49 state in prompt_icons_state mirrors the hid diagnostics
    v49 = pi["v35"]["v49"]
    assert v49["reason"] == "absolute_active" and v49["reports"] == 900, v49
    assert v49["emitted"] == 880 and v49["jumps"] == 3, v49
    assert v49["range_x"] == 32767 and v49["active"] == 1, v49
    # v51 promotion ladder: host has no system identity, so rung 1
    # is honestly next and the combo stays collect-only
    v51 = pi["v35"]["v51"]
    assert v51["collect_only"] == 1 and v51["write_may_be_gated"] == 0, v51
    assert v51["next_step"] == 1 and v51["next_step_name"] == "identity_system", v51
    assert v51["steps_done_count"] == 0 and v51["out_of_order"] == 0, v51
    # v52 system identity: no collector on host, rung 1 not proven
    v52 = pi["v35"]["v52"]
    assert v52["verdict"] == "not_collected", v52
    assert v52["rung1_may_count"] == 0 and v52["identity_system"] == 0, v52
    assert v52["fields_found"] == 0, v52
    # v53 identity collector: no bridge provider on host, honest
    # not_collected with zero rounds; nothing proven/invented
    v53 = pi["v35"]["v53"]
    assert v53["verdict"] == "not_collected", v53
    assert v53["proven"] == 0 and v53["rounds"] == 0, v53
    assert v53["rung1_may_count"] == 0 and v53["identity_system"] == 0, v53
    assert v53["source_index"] == -1 and v53["source_path"] == "", v53
    # v54 AOB collector: no bridge provider on host, honest
    # not_collected; rung 2 unknown, never invented
    v54 = pi["v35"]["v54"]
    assert v54["verdict"] == "not_collected", v54
    assert v54["collected"] == 0 and v54["rung2_may_count"] == 0, v54
    assert v54["orig_hits"] == -1 and v54["aob_hits_for_ladder"] == -1, v54
    # v55 site-context collector: no bridge provider on host,
    # honest not_collected; rung 3 unknown, never invented
    v55 = pi["v35"]["v55"]
    assert v55["verdict"] == "not_collected", v55
    assert v55["collected"] == 0 and v55["rung3_may_count"] == 0, v55
    assert v55["expected_bytes_for_ladder"] == -1, v55
    assert v55["context_hash"] == "0000000000000000", v55
    assert v55["site_kind"] == "none" and v55["context_proof"] == "none", v55
    # v56 cave/state collector: no bridge provider on host, honest
    # not_collected; rung 4 unknown, never invented
    v56 = pi["v35"]["v56"]
    assert v56["verdict"] == "not_collected", v56
    assert v56["collected"] == 0 and v56["rung4_may_count"] == 0, v56
    assert v56["cave_clean_for_ladder"] == -1, v56
    assert v56["cave_hash"] == "0000000000000000", v56
    assert v56["provenance"] == "none", v56
    assert v56["cave_class"] == "unknown" and v56["state_class"] == "unknown", v56
    # v57 writable-proof journal: no installer round on host, honest
    # not_collected; rung 5 unknown, never invented
    v57 = pi["v35"]["v57"]
    assert v57["verdict"] == "not_collected", v57
    assert v57["collected"] == 0 and v57["rung5_may_count"] == 0, v57
    assert v57["writable_for_ladder"] == -1, v57
    assert v57["provenance"] == "none" and v57["failure_stage"] == "none", v57
    assert v57["attempts"] == 0 and v57["successes"] == 0, v57
    # v58 rollback-rehearsal journal: no rehearsal on host, honest
    v58 = pi["v35"]["v58"]
    assert v58["verdict"] == "not_collected", v58
    assert v58["collected"] == 0 and v58["rung6_may_count"] == 0, v58
    assert v58["rollback_for_ladder"] == -1, v58
    assert v58["provenance"] == "none" and v58["failure_stage"] == "none", v58
    assert v58["attempts"] == 0 and v58["successes"] == 0, v58
    # v59 console-proof bundle: no collectors on host, honest
    # not_collected, no code issued, rung 7 never self-proves.
    v59 = pi["v35"]["v59"]
    assert v59["verdict"] == "not_collected", v59
    assert v59["collected"] == 0 and v59["rung7_may_count"] == 0, v59
    assert v59["console_proof_for_ladder"] == -1, v59
    assert v59["ready_for_photo"] == 0 and v59["proof_code"] == "", v59
    assert v59["digest"] == "0000000000000000", v59
    assert v59["provenance"] == "none" and v59["missing_mask"] == 127, v59
    # v60 profile-key collection: no probe on host, honest
    # not_collected, key never complete, stack not invented.
    v60 = pi["v35"]["v60"]
    assert v60["verdict"] == "not_collected", v60
    assert v60["collected"] == 0 and v60["complete_for_ladder"] == 0, v60
    assert v60["proven_mask"] == 0 and v60["missing_mask"] == 127, v60
    assert v60["install"] == "" and v60["model"] == "", v60
    assert v60["kstuff_seen"] == "" and v60["elfldr_seen"] == "", v60
    # v61 frozen-proof registry: built-in table empty, honest
    v61 = pi["v35"]["v61"]
    assert v61["verdict"] in ("not_collected", "not_frozen"), v61
    assert v61["table_rows"] == 0 and v61["applies_mask"] == 0, v61
    assert v61["row_index"] == -1 and v61["proof_ref"] == "", v61
    # v62 freeze-readiness: host has no evidence, honest
    # not_collected, never ready, no candidate row self-issued.
    v62 = pi["v35"]["v62"]
    assert v62["verdict"] == "not_collected", v62
    assert v62["collected"] == 0 and v62["ready"] == 0, v62
    assert v62["candidate_row"] == "", v62
    assert v62["row_refusal"] == "not_collected", v62
    # v63 combo-change guard: host has no combo, honest
    # not_collected, collect-only, no proof carry-over.
    v63 = pi["v35"]["v63"]
    assert v63["verdict"] == "not_collected", v63
    assert v63["collected"] == 0 and v63["collect_only"] == 1, v63
    assert v63["proof_carryover_allowed"] == 0, v63
    assert v63["changed_mask"] == 0, v63
    # v64 persistent baseline: no store on host, honest
    # not_collected, nothing persisted or invented.
    v64 = pi["v35"]["v64"]
    assert v64["verdict"] == "not_collected", v64
    assert v64["persisted"] == 0 and v64["baseline_present"] == 0, v64
    assert v64["load_status"] == "no_provider", v64
    assert v64["baseline_seq"] == 0 and v64["save_attempts"] == 0, v64
    # v65 human ack/quarantine: nothing ready on host, no code
    # issued; an ack with no known change is refused by name
    # and the baseline is untouched.
    v65 = pi["v35"]["v65"]
    assert v65["verdict"] == "not_collected", v65
    assert v65["ack_ready"] == 0 and v65["quarantine_ready"] == 0, v65
    assert v65["code"] == "" and v65["last_verdict"] == "", v65
    s, pi2 = api("/api/combo_ack?action=ack_change&code=0000-0000")
    assert s == 200, pi2
    v65 = pi2["v35"]["v65"]
    assert v65["last_verdict"] == "ack_refused_no_change", v65
    # v66 injector tick latency: no injector on host, honest
    # not_collected, no cadence claim invented.
    v66 = pi["v35"]["v66"]
    assert v66["verdict"] == "not_collected", v66
    assert v66["collected"] == 0 and v66["ticks"] == 0, v66
    assert v66["hz"] == 0 and v66["late_pct"] == 0, v66
    assert v66["skipped_total"] == 0, v66
    # v67 raw movement age: no raw flush on host, honest
    # not_collected, no age claim invented.
    v67 = pi["v35"]["v67"]
    assert v67["verdict"] == "not_collected", v67
    assert v67["collected"] == 0 and v67["flushes"] == 0, v67
    assert v67["hz"] == 0 and v67["window_reports"] == 0, v67
    assert v67["stale_total"] == 0, v67
    # v68 early wake: no injector on host, honest not_collected,
    # no saved-wait claim invented.
    v68 = pi["v35"]["v68"]
    assert v68["verdict"] == "not_collected", v68
    assert v68["collected"] == 0 and v68["wakes_total"] == 0, v68
    assert v68["hz"] == 0 and v68["window_wakes"] == 0, v68
    assert v68["saved_mean_us"] == 0, v68
    # v69 measured DPI: no mouse session on host, honest
    # not_collected, no measured DPI invented; endpoint refuses.
    v69 = pi["v35"]["v69"]
    assert v69["verdict"] == "not_collected", v69
    assert v69["collected"] == 0 and v69["measured_dpi"] == 0, v69
    assert v69["counts_x"] == 0 and v69["applied"] == 0, v69
    s, bad = api("/api/dpi_calibrate?action=start&distance_cm_x10=100")
    assert not bad["ok"], bad
    # v70 accel linearity: no mouse session on host, honest
    # not_collected, no deviation invented; endpoint refuses.
    v70 = pi["v35"]["v70"]
    assert v70["verdict"] == "not_collected", v70
    assert v70["collected"] == 0 and v70["slow_counts"] == 0, v70
    assert v70["fast_counts"] == 0 and v70["deviation_pct"] == 0, v70
    s, bad = api("/api/accel_test?action=start&distance_cm_x10=100")
    assert not bad["ok"], bad
    # v71 anti-judder: no injector on host, honest not_collected,
    # never enabled by default; endpoint refuses without provider.
    v71 = pi["v35"]["v71"]
    assert v71["verdict"] == "not_collected", v71
    assert v71["collected"] == 0 and v71["enabled"] == 0, v71
    assert v71["smoothed_flushes"] == 0 and v71["pending_x"] == 0, v71
    s, bad = api("/api/anti_judder?action=on")
    assert not bad["ok"], bad
    # v72 adaptive anti-judder: no injector on host, honest
    # not_collected, no measured interval invented.
    v72 = pi["v35"]["v72"]
    assert v72["verdict"] == "not_collected", v72
    assert v72["collected"] == 0 and v72["interval_us"] == 0, v72
    assert v72["source"] == "assumed_125" and v72["k"] == 1, v72
    assert v72["decisions"] == 0 and v72["adoptions"] == 0, v72
    # v73 remembered anti-judder: no injector on host, honest
    # not_collected, never restored-on by default.
    v73 = pi["v35"]["v73"]
    assert v73["verdict"] == "not_collected", v73
    assert v73["collected"] == 0 and v73["live"] == 0, v73
    assert v73["saved"] == 0 and v73["restored_on"] == 0, v73
    assert v73["save_pending"] == 0 and v73["toggles"] == 0, v73
    # v74 still-mouse jitter: no mouse session on host, honest
    # not_collected, no counts invented; endpoint refuses.
    v74 = pi["v35"]["v74"]
    assert v74["verdict"] == "not_collected", v74
    assert v74["collected"] == 0 and v74["total_counts"] == 0, v74
    assert v74["net_counts"] == 0 and v74["counts_per_sec_x10"] == 0, v74
    assert v74["duration_ms"] == 0 and v74["max_single"] == 0, v74
    s, bad = api("/api/jitter_test?action=start")
    assert not bad["ok"], bad
    # v75 click health: no mouse session on host, honest
    # not_collected, no clicks invented; endpoint refuses.
    v75 = pi["v35"]["v75"]
    assert v75["verdict"] == "not_collected", v75
    assert v75["collected"] == 0 and v75["clicks"] == 0, v75
    assert v75["clicks_target"] == 10 and v75["bounce_events"] == 0, v75
    assert v75["dropouts"] == 0 and v75["duration_ms"] == 0, v75
    s, bad = api("/api/click_test?action=start")
    assert not bad["ok"], bad
    # v76 scroll-wheel encoder health: no mouse session on host,
    # honest not_collected, no steps invented; endpoint refuses.
    v76 = pi["v35"]["v76"]
    assert v76["verdict"] == "not_collected", v76
    assert v76["collected"] == 0 and v76["steps_leg1"] == 0, v76
    assert v76["steps_leg2"] == 0 and v76["steps_target"] == 10, v76
    assert v76["reverse_events"] == 0 and v76["burst_events"] == 0, v76
    assert v76["multi_reports"] == 0 and v76["duration_ms"] == 0, v76
    s, bad = api("/api/scroll_test?action=start")
    assert not bad["ok"], bad
    # v77 aim-button (right) health: no mouse session on host,
    # honest not_collected, no clicks invented; endpoint refuses.
    v77 = pi["v35"]["v77"]
    assert v77["verdict"] == "not_collected", v77
    assert v77["collected"] == 0 and v77["clicks"] == 0, v77
    assert v77["clicks_target"] == 10 and v77["bounce_events"] == 0, v77
    assert v77["dropouts"] == 0 and v77["duration_ms"] == 0, v77
    # v78 fast-flick sensor: no mouse session on host,
    # honest not_collected, endpoint refuses.
    v78 = pi["v35"]["v78"]
    assert v78["verdict"] == "not_collected", v78
    assert v78["collected"] == 0 and v78["flicks"] == 0, v78
    assert v78["flicks_target"] == 5 and v78["clip_reports"] == 0, v78
    assert v78["reversal_events"] == 0 and v78["duration_ms"] == 0, v78
    s, bad = api("/api/aim_test?action=start")
    assert not bad["ok"], bad
    s, bad = api("/api/flick_test?action=start")
    assert not bad["ok"], bad
    # v79 keyboard W health: no keyboard session on host,
    # honest not_collected, no taps invented; endpoint refuses.
    v79 = pi["v35"]["v79"]
    assert v79["verdict"] == "not_collected", v79
    assert v79["collected"] == 0 and v79["taps"] == 0, v79
    assert v79["taps_target"] == 10 and v79["chatter_events"] == 0, v79
    assert v79["dropouts"] == 0 and v79["duration_ms"] == 0, v79
    s, bad = api("/api/key_test?action=start")
    assert not bad["ok"], bad
    # v80 consolidated PC quality: no providers on host, honest
    # not_collected, all ten checks pending, none invented clean.
    v80 = pi["v35"]["v80"]
    assert v80["verdict"] == "not_collected", v80
    assert v80["collected"] == 0 and v80["total"] == 10, v80
    assert v80["judged"] == 0 and v80["clean"] == 0, v80
    assert v80["pending"] == 10 and v80["fault"] == 0, v80
    assert v80["worst_id"] == "", v80
    assert set(v80["checks"].values()) == {"pending"}, v80
    assert set(v80["checks"]) == {"tick", "raw_age", "dpi",
        "accel", "jitter", "click", "scroll", "aim", "flick",
        "key"}, v80
    # v81 one-glance startup readiness: no provider on host,
    # honest not_collected, no gate invented ok.
    v81 = pi["v35"]["v81"]
    assert v81["verdict"] == "not_collected", v81
    assert v81["collected"] == 0 and v81["gates_total"] == 7, v81
    assert v81["gates_ok"] == 0 and v81["ready_to_play"] == 0, v81
    assert v81["raw_ready"] == 0 and v81["blocker_id"] == "", v81
    assert set(v81["gates"].values()) == {"waiting"}, v81
    assert set(v81["gates"]) == {"usb", "keyboard", "mouse",
        "virtual", "physical", "gta", "raw"}, v81
    # v82 one-button diagnostic: host parts not collected,
    # icons never claimed swapped (renderer_ready=0).
    v82 = pi["v35"]["v82"]
    assert v82["verdict"] == "not_collected", v82
    assert v82["collected"] == 0 and v82["share_ready"] == 0, v82
    assert v82["renderer_ready"] == 0, v82
    assert "not_collected" in v82["share_text_pt"], v82
    # v83 session stability: no bridge on host, never stable.
    v83 = pi["v35"]["v83"]
    assert v83["verdict"] == "not_collected", v83
    assert v83["collected"] == 0 and v83["streak_s"] == 0, v83
    assert v83["goal_s"] == 1800 and v83["goal_pct"] == 0, v83
    assert v83["interruptions"] == 0 and v83["samples"] == 0, v83
    # v84 recovery time: no bridge on host, nothing timed.
    v84 = pi["v35"]["v84"]
    assert v84["verdict"] == "not_collected", v84
    assert v84["collected"] == 0 and v84["down_now"] == 0, v84
    assert v84["episodes"] == 0 and v84["recoveries"] == 0, v84
    assert v84["last_recovery_s"] == -1 and v84["samples"] == 0, v84
    # v85 time to play: no bridge on host, no startup timed.
    v85 = pi["v35"]["v85"]
    assert v85["verdict"] == "not_collected", v85
    assert v85["collected"] == 0 and v85["ready_raw_now"] == 0, v85
    assert v85["time_to_ready_s"] == -1, v85
    assert v85["time_to_playable_s"] == -1, v85
    assert v85["slowest_blocker_s"] == 0 and v85["samples"] == 0, v85
    # v86 TV-readable: no bridge on host, honest not_collected,
    # never on by default; endpoint refuses without provider.
    v86 = pi["v35"]["v86"]
    assert v86["verdict"] == "not_collected", v86
    assert v86["collected"] == 0 and v86["live"] == 0, v86
    assert v86["saved"] == 0 and v86["restored_on"] == 0, v86
    assert v86["font_pct"] == 100 and v86["high_contrast"] == 0, v86
    assert v86["save_pending"] == 0 and v86["toggles"] == 0, v86
    s, bad = api("/api/tv_readable?action=on")
    assert not bad["ok"], bad
    # v87 toggle aim: no bridge on host, honest not_collected,
    # never on by default, latch never active; endpoint refuses.
    v87 = pi["v35"]["v87"]
    assert v87["verdict"] == "not_collected", v87
    assert v87["collected"] == 0 and v87["live"] == 0, v87
    assert v87["saved"] == 0 and v87["restored_on"] == 0, v87
    assert v87["latch_active"] == 0 and v87["physical_down"] == 0, v87
    assert v87["save_pending"] == 0 and v87["toggles"] == 0, v87
    assert v87["latch_presses"] == 0 and v87["latch_resets"] == 0, v87
    s, bad = api("/api/aim_toggle?action=on")
    assert not bad["ok"], bad
    # v88 toggle sprint: no bridge on host, honest not_collected,
    # never on by default, latch never active; endpoint refuses.
    v88 = pi["v35"]["v88"]
    assert v88["verdict"] == "not_collected", v88
    assert v88["collected"] == 0 and v88["live"] == 0, v88
    assert v88["saved"] == 0 and v88["restored_on"] == 0, v88
    assert v88["latch_active"] == 0 and v88["physical_down"] == 0, v88
    assert v88["save_pending"] == 0 and v88["toggles"] == 0, v88
    assert v88["latch_presses"] == 0 and v88["latch_resets"] == 0, v88
    s, bad = api("/api/sprint_toggle?action=on")
    assert not bad["ok"], bad
    # v89 toggle walk: no bridge on host, honest not_collected,
    # never on by default, latch never active; endpoint refuses.
    v89 = pi["v35"]["v89"]
    assert v89["verdict"] == "not_collected", v89
    assert v89["collected"] == 0 and v89["live"] == 0, v89
    assert v89["saved"] == 0 and v89["restored_on"] == 0, v89
    assert v89["latch_active"] == 0 and v89["physical_down"] == 0, v89
    assert v89["save_pending"] == 0 and v89["toggles"] == 0, v89
    assert v89["latch_presses"] == 0 and v89["latch_resets"] == 0, v89
    assert v89["latch_cancels"] == 0, v89
    s, bad = api("/api/walk_toggle?action=on")
    assert not bad["ok"], bad
    # v90 toggle crouch: no bridge on host, honest not_collected,
    # never on by default, latch never active; endpoint refuses.
    v90 = pi["v35"]["v90"]
    assert v90["verdict"] == "not_collected", v90
    assert v90["collected"] == 0 and v90["live"] == 0, v90
    assert v90["saved"] == 0 and v90["restored_on"] == 0, v90
    assert v90["latch_active"] == 0 and v90["physical_down"] == 0, v90
    assert v90["save_pending"] == 0 and v90["toggles"] == 0, v90
    assert v90["latch_presses"] == 0 and v90["latch_resets"] == 0, v90
    assert v90["latch_cancels"] == 0, v90
    s, bad = api("/api/crouch_toggle?action=on")
    assert not bad["ok"], bad
    # v91 toggle weapon wheel: no bridge on host, honest
    # not_collected, never on by default; endpoint refuses.
    v91 = pi["v35"]["v91"]
    assert v91["verdict"] == "not_collected", v91
    assert v91["collected"] == 0 and v91["live"] == 0, v91
    assert v91["saved"] == 0 and v91["restored_on"] == 0, v91
    assert v91["latch_active"] == 0 and v91["physical_down"] == 0, v91
    assert v91["save_pending"] == 0 and v91["toggles"] == 0, v91
    assert v91["latch_presses"] == 0 and v91["latch_resets"] == 0, v91
    assert v91["latch_cancels"] == 0, v91
    s, bad = api("/api/weapon_wheel_toggle?action=on")
    assert not bad["ok"], bad
    # v92 toggle cruise: no bridge on host, honest
    # not_collected, never on by default; endpoint refuses.
    v92 = pi["v35"]["v92"]
    assert v92["verdict"] == "not_collected", v92
    assert v92["collected"] == 0 and v92["live"] == 0, v92
    assert v92["saved"] == 0 and v92["restored_on"] == 0, v92
    assert v92["latch_active"] == 0 and v92["physical_down"] == 0, v92
    assert v92["save_pending"] == 0 and v92["toggles"] == 0, v92
    assert v92["latch_presses"] == 0 and v92["latch_resets"] == 0, v92
    assert v92["latch_cancels"] == 0, v92
    # v93 accessibility preset: no bridge on host, honest
    v93 = pi["v35"]["v93"]
    assert v93["verdict"] == "not_collected", v93
    assert v93["collected"] == 0 and v93["on_count"] == 0, v93
    assert v93["saved_on_count"] == 0 and v93["save_pending"] == 0, v93
    assert v93["live"] == [0]*8 and v93["saved"] == [0]*8, v93
    # v94 toggle brake: no bridge on host, honest
    # not_collected, never on by default; endpoint refuses.
    v94 = pi["v35"]["v94"]
    assert v94["verdict"] == "not_collected", v94
    assert v94["collected"] == 0 and v94["live"] == 0, v94
    assert v94["saved"] == 0 and v94["restored_on"] == 0, v94
    assert v94["latch_active"] == 0 and v94["physical_down"] == 0, v94
    assert v94["save_pending"] == 0 and v94["toggles"] == 0, v94
    assert v94["latch_presses"] == 0 and v94["latch_resets"] == 0, v94
    assert v94["latch_cancels"] == 0, v94
    s, bad = api("/api/brake_toggle?action=on")
    assert not bad["ok"], bad
    s, bad = api("/api/cruise_toggle?action=on")
    assert not bad["ok"], bad
    assert pi2["v35"]["v64"]["baseline_present"] == 0, pi2["v35"]["v64"]
    s, bad = api("/api/combo_ack?action=bogus&code=0000-0000")
    assert not bad["ok"], bad
    assert pi["v25"]["stack"] == {"kstuff": "not_collected",
                                  "elfldr": "not_collected"}, pi["v25"]
    assert pi["v31"]["profile_key_complete"] == 0, pi["v31"]
    # v38 extended combo/hold coverage: 52 more prompts, ambiguity audit
    v38 = pi["v35"]["v38"]
    assert v38["total"] == 52 and v38["planned"] == 35, v38
    assert v38["hold"] == 15 and v38["combo"] == 6 and v38["hold_combo"] == 1, v38
    assert v38["ambiguous_refused"] == 17 and v38["renderer_ready"] == 0, v38
    assert v38["coverage_total"] == 82 and v38["coverage_planned"] == 61, v38
    assert v38["labels_fit"] == v38["labels_total"] == 52, v38
    p38 = {x["id"]: x for x in v38["prompts"]}
    assert len(p38) == 52
    assert p38["l3r3_focus"]["gesture"] == "combo"
    # left preset still active: extended keycaps follow the binding
    assert p38["l3r3_focus"]["key"] == "BACKSLASH"
    assert p38["l3r3_focus"]["plan_allowed"] == 1
    assert p38["l3r3_focus"]["draw_allowed"] == 0
    assert p38["hold_l1r1_inventory"]["gesture"] == "hold_combo"
    assert p38["hold_dpad_right_partner"]["hold_ms"] == 350
    assert p38["hold_dpad_right_partner"]["ambiguity"] == "gesture"
    assert p38["square_melee"]["plan_allowed"] == 0
    assert p38["square_melee"]["reason"] == "ambiguous_button"
    # v39 reverse audit: every inventory action classified exactly once
    v39 = pi["v35"]["v39"]
    assert v39["total_actions"] == 161 and v39["classified"] == 146, v39
    assert v39["planned"] == 64 and v39["ambiguous"] == 26, v39
    assert v39["ambiguous_button"] == 16 and v39["ambiguous_exf"] == 10, v39
    assert v39["no_prompt"] == 56 and v39["missing"] == 15, v39
    assert v39["supplement_total"] == 10 and v39["renderer_ready"] == 0, v39
    assert v39["coverage_total"] == 92, v39
    assert v39["coverage_planned"] == v38["coverage_planned"] + v39["supplement_planned"], v39
    assert len(v39["actions"]) == 161 and len(v39["prompts"]) == 10
    from collections import Counter
    # v40: actions list is the v40 audit (161/161, gaps closed)
    v40 = v39["v40"]
    assert v40["total_actions"] == 161 and v40["classified"] == 161, v40
    assert v40["planned"] == 68 and v40["ambiguous"] == 37, v40
    assert v40["no_prompt"] == 56 and v40["missing"] == 0, v40
    assert v40["gaps_closed"] == 15 and v40["supplement_total"] == 15, v40
    assert v40["coverage_total"] == 107 and v40["renderer_ready"] == 0, v40
    assert len(v40["prompts"]) == 15
    p40 = {x["id"]: x for x in v40["prompts"]}
    assert p40["circle_dodge"]["plan_allowed"] == 1
    assert p40["dpad_up_phone_nav"]["plan_allowed"] == 0
    assert p40["dpad_up_phone_nav"]["reason"] == "ambiguous_button"
    assert p40["l3_pedal_hard_bike"]["plan_allowed"] == 0
    cls = Counter(x["class"] for x in v39["actions"])
    assert cls == {"prompt_planejado": 68, "prompt_ambiguo": 37,
                   "sem_prompt_por_desenho": 56}, cls
    p39 = {x["id"]: x for x in v39["prompts"]}
    assert p39["dpad_up_map_nav"]["plan_allowed"] == 0
    assert p39["dpad_up_map_nav"]["reason"] == "ambiguous_button"
    assert p39["r1_fire_vehicle"]["draw_allowed"] == 0
    assert p38["l3_horn_vehicle"]["keycap_label"] == "O"
    assert p38["hold_dpad_right_partner"]["keycap_label"] == "H"
    assert api("/api/prompt_icons_toggle?on=0")[1]["ok"]
    assert api("/api/reset?profile=gta6")[1]["ok"]
    s, pi = api("/api/prompt_icons_state")
    prompts = {x["id"]: x for x in pi["v35"]["prompts"]}
    assert prompts["triangle_interact"]["key"] == "E"
    assert prompts["triangle_interact"]["source"] == "factory"
    assert pi["pc_key"] == "F"
    # issue #1: Create (Share) can be bound in every profile
    for pid in ("generic", "gta6", "re2r"):
        acts = {a["id"]: a for a in api("/api/state?edit=" + pid)[1]["config"]["edit"]["actions"]}
        assert "create" in acts and acts["create"]["keys"] == ["", ""], (pid, acts.get("create"))
    assert api("/api/bind?profile=generic&action=create&slot=0&key=P")[1]["ok"]
    assert api("/api/reset?profile=generic")[1]["ok"]
    # manual mode switch only for profiles with a vehicle mode (current title: RE2 -> none)
    assert api("/api/layer?l=1")[1]["ok"] is False
    assert api("/api/global?notify_mode=1")[1]["ok"] and api("/api/state")[1]["config"]["notify_mode"] == 1
    g5 = api("/api/state?edit=gta5")[1]["config"]["edit"]
    assert g5["layers"] == 26 and any(a["id"] == "veh_fire" and a["out"] == "L1+R1" and a["layer"] == 1 for a in g5["actions"])
    assert api("/api/global?lang=bogus")[1]["ok"] and api("/api/state")[1]["config"]["lang"] == "auto"
    assert api("/api/global?inject_hz=120&auto_activate=0&default_profile=generic")[1]["ok"]
    c = api("/api/state")[1]["config"]
    assert c["inject_hz"] == 120 and c["effective_hz"] == 120 and c["auto_activate"] == 0 and c["default_profile"] == "generic"
    assert api("/api/global?idle_exit_min=30")[1]["ok"] and api("/api/state")[1]["config"]["idle_exit_min"] == 30
    assert api("/api/global?idle_exit_min=-5")[1]["ok"] and api("/api/state")[1]["config"]["idle_exit_min"] == 0
    assert api("/api/state")[1]["config"]["open_settings_on_launch"] == 1
    assert api("/api/global?open_settings_on_launch=0")[1]["ok"] and api("/api/state")[1]["config"]["open_settings_on_launch"] == 0
    assert api("/api/global?open_settings_on_launch=1")[1]["ok"]
    assert api("/api/profile?id=requiem&ads_pct=220&curve=40&deadzone=24")[1]["ok"]
    rq = prof("requiem")
    assert rq["curve"] == 40 and rq["deadzone"] == 24 and "zona muerta" in rq["tips"] and "dead zone" in rq["tips_en"], rq
    assert api("/api/profile?id=requiem&curve=500")[1]["ok"] and prof("requiem")["curve"] == 100
    assert api("/api/profile?id=requiem&curve=40")[1]["ok"]
    rq = prof("requiem")
    assert rq["ads_pct"] == 220
    assert prof("re2r")["ads_pct"] == 100
    assert api("/api/global?pointer_sens=99")[1]["ok"] and api("/api/state")[1]["config"]["pointer_sens"] == 50
    assert api("/api/pointer?on=1")[1]["ok"] and api("/api/state")[1]["runtime"]["pointer_mode"] == 1
    assert api("/api/pointer?on=0")[1]["ok"] and api("/api/state")[1]["runtime"]["pointer_mode"] == 0
    # GTA VI extras: setting, stick mode, runtime fields
    st = api("/api/state")[1]
    assert st["config"]["game_hooks"] == 1 and st["runtime"]["gta6"] in ("off", "active") and st["runtime"]["stick_mode"] == 0
    assert api("/api/global?game_hooks=0")[1]["ok"] and api("/api/state")[1]["config"]["game_hooks"] == 0
    assert api("/api/global?game_hooks=1")[1]["ok"] and api("/api/state")[1]["config"]["game_hooks"] == 1
    assert api("/api/stick?on=1")[1]["ok"] and api("/api/state")[1]["runtime"]["stick_mode"] == 1
    assert api("/api/stick?on=0")[1]["ok"] and api("/api/state")[1]["runtime"]["stick_mode"] == 0
    assert api("/api/pause?on=1")[1]["ok"] and api("/api/state")[1]["runtime"]["paused"] == 1
    assert api("/api/pause?on=0")[1]["ok"] and api("/api/state")[1]["runtime"]["paused"] == 0
    # v0.20 F12 toggle mode: setting, runtime fields, web activation
    st = api("/api/state")[1]
    assert st["config"]["f12_toggle"] == 0 and st["runtime"]["f12_toggle"] == 0 and st["runtime"]["launched_by"] == ""
    assert api("/api/global?f12_toggle=1")[1]["ok"] and api("/api/state")[1]["config"]["f12_toggle"] == 1
    assert api("/api/global?f12_toggle=0")[1]["ok"] and api("/api/state")[1]["config"]["f12_toggle"] == 0
    # issue #8: keyboard and mouse from a PC over a WebSocket
    import base64, socket as _s
    page = urllib.request.urlopen(BASE + "/play", timeout=3).read().decode()
    assert "ws://" in page and ":8100/" in page
    def ws_open():
        k = _s.create_connection(("127.0.0.1", PORT + 1000), timeout=3)
        k.sendall(b"GET / HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                  b"Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n")
        return k, k.recv(512).decode()
    k, hs = ws_open(); k.close()
    assert hs.startswith("HTTP/1.1 403"), hs                       # off by default
    assert api("/api/global?lan_input=1")[1]["ok"] and api("/api/state")[1]["config"]["lan_input"] == 1
    k, hs = ws_open()
    assert hs.startswith("HTTP/1.1 101") and "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=" in hs, hs
    def frame(p):
        m = b"\x01\x02\x03\x04"
        return bytes([0x82, 0x80 | len(p)]) + m + bytes(b ^ m[i % 4] for i, b in enumerate(p))
    k.sendall(frame(b"K\x02\x00\x1a\x00\x00\x00\x00\x00") + frame(b"M\x01\x05\x00\xfb\xff\x00") + frame(b"P"))
    for _ in range(50):
        r = api("/api/state")[1]["runtime"]
        if r["lan_reports"] >= 2: break
        time.sleep(0.05)
    assert r["lan_reports"] == 2 and r["lan_peer"] == "127.0.0.1", r
    k.sendall(bytes([0x88, 0x80]) + b"\0\0\0\0"); k.close()
    for _ in range(50):
        if api("/api/state")[1]["runtime"]["lan_peer"] == "": break
        time.sleep(0.05)
    assert api("/api/state")[1]["runtime"]["lan_peer"] == ""
    assert api("/api/global?lan_input=0")[1]["ok"]
    st = api("/api/state")[1]
    assert st["config"]["ds_auto_off"] == 0 and st["runtime"]["ds_seen"] == 0 and st["runtime"]["ds_off"] == 0
    assert api("/api/global?ds_auto_off=1")[1]["ok"] and api("/api/state")[1]["config"]["ds_auto_off"] == 1
    assert api("/api/global?ds_auto_off=0")[1]["ok"] and api("/api/state")[1]["config"]["ds_auto_off"] == 0
    assert api("/api/activate")[1]["ok"] and api("/api/state")[1]["runtime"]["status"] == "active"
    # steering wheel settings (clamped), runtime fields present
    c = api("/api/state")[1]["config"]
    assert c["wheel_ffb"] == 1 and c["wheel_spring"] == 40 and c["wheel_car"] == 720 and c["wheel_bike"] == 180 and c["wheel_adz"] == 25
    assert api("/api/global?wheel_car=2000&wheel_bike=10&wheel_adz=99&wheel_spring=70&wheel_ffb=0&wheel_reverse=0")[1]["ok"]
    c = api("/api/state")[1]["config"]
    assert c["wheel_car"] == 1080 and c["wheel_bike"] == 40 and c["wheel_adz"] == 50 and c["wheel_spring"] == 70 and c["wheel_ffb"] == 0 and c["wheel_reverse"] == 0
    assert api("/api/global?wheel_car=720&wheel_bike=180&wheel_adz=25&wheel_spring=40&wheel_ffb=1&wheel_reverse=1")[1]["ok"]
    assert api("/api/state")[1]["runtime"]["wheel"] == 0
    assert api("/api/bind?profile=re2r&action=aim&slot=1&key=F9")[1]["ok"] is False
    assert api("/api/bind?profile=re2r&action=aim&slot=1&key=F11")[1]["ok"] is False
    assert api("/api/bind?profile=re2r&action=aim&slot=1&key=F10")[1]["ok"] is False
    assert api("/api/autostart?on=1")[1]["ok"] and api("/api/state")[1]["runtime"]["autostart_on"] == 1
    assert api("/api/autostart?on=0")[1]["ok"] and api("/api/state")[1]["runtime"]["autostart_on"] == 0
    assert api("/api/reset?profile=re2r")[1]["ok"]
    assert prof("re2r")["sens"] == 8 and prof("re2r")["mod"] == 0
    assert api("/api/nothing")[0] == 404

    ini = open(cfg_out).read()
    assert "notify_mode=1" in ini and "curve=40" in ini and "deadzone=24" in ini
    assert "f12_toggle=0" in ini and "ds_auto_off=0" in ini and "lan_input=0" in ini
    assert "prompt_icons_enabled=0" in ini and "prompt_icons_experimental=1" in ini and "prompt_icons_backup_confirmed=1" in ini  # v25 toggle persisted, kill switch OFF
    assert "lang=auto" in ini and "idle_exit_min=0" in ini and "ads_pct=220" in ini and "pointer_sens=50" in ini and "game_hooks=1" in ini and "wheel_car=720" in ini
    assert "PPSA04289=requiem" in ini and "[profile.re2r]" in ini and "backup_key." in ini  # v34 rollback snapshot persists and "[profile.requiem]" in ini and "[profile.elden_ring]" not in ini and "key.heal=Q,H" in ini and "inject_hz=120" in ini

    # custom profiles: export a built-in, change it, import it back; import a new one; delete
    s, h, raw = get("/api/export?id=gta5")
    ex = json.loads(raw)
    assert s == 200 and ex["format"] == "ps5-kbm-profile" and ex["id"] == "gta5" and ex["no_auto_move"] is True
    assert any(a["ps5"] == "TRIANGLE+MODE_TOGGLE" and a["pc"][0] == "F" for a in ex["actions"]), ex["actions"]
    for pid in [p["id"] for p in api("/api/state")[1]["config"]["profiles"]]:
        s, h, raw = get("/api/export?id=" + pid)
        assert s == 200 and json.loads(raw)["id"] == pid
    ex["sens"] = 31
    ex["name"] = "GTA V (mío)"
    s, r = post("/api/import", json.dumps(ex, ensure_ascii=False).encode())
    assert s == 200 and r["ok"] and r["id"] == "gta5", r
    g = prof("gta5")
    assert g["sens"] == 31 and g["custom"] == 1 and g["overrides"] == 1 and g["mod"] == 0 and g["name"] == "GTA V (mío)"
    new = {"id": "my_game", "name": "Mi juego", "title_ids": ["PPSA04289"],
           "actions": [{"id": "jump", "label": "Saltar", "label_en": "Jump", "ps5": "CROSS", "pc": ["SPACE"]}]}
    s, r = post("/api/import", json.dumps(new).encode())
    assert r["ok"] and r["id"] == "my_game"
    assert api("/api/title?tid=PPSA04289&target=")[1]["ok"]          # drop the rule so the Title ID applies
    rt = api("/api/state")[1]["runtime"]
    assert rt["profile"] == "my_game" and rt["title_source"] == "custom", rt
    mg = prof("my_game")
    assert [a["id"] for a in mg["actions"]] == ["move_up", "move_down", "move_left", "move_right", "jump", "ps"] and mg["title_ids"] == ["PPSA04289"]
    assert sorted(os.listdir(pdir)) == ["gta5.json", "my_game.json"]
    assert json.load(open(os.path.join(pdir, "my_game.json")))["actions"][4]["label_en"] == "Jump"
    s, r = post("/api/import", b'{"id":"x","actions":[{"ps5":"CROSS","pc":["F10"]}]}')
    assert s == 400 and not r["ok"] and "reserved" in r["error"]
    s, r = post("/api/import", b"{" + b" " * 40000 + b"}")
    assert s == 413
    s, r = post("/api/state", b"{}")
    assert s == 404
    assert api("/api/delete_profile?id=re2r")[1]["ok"] is False      # built-in, not custom
    assert api("/api/delete_profile?id=gta5")[1]["ok"]
    g = prof("gta5")
    assert g["custom"] == 0 and g["sens"] != 31 and sorted(os.listdir(pdir)) == ["my_game.json"]
    assert api("/api/bind?profile=my_game&action=jump&slot=1&key=J")[1]["ok"]

    assert api("/api/retake")[1]["ok"]
    # v13: gearscan + test_state require the session token; ping is identity-only
    for path in ["/gearscan?do=start", "/gearscan", "/gearscan.bin"]:
        try:
            get(path); assert False, path + " without token must fail"
        except urllib.error.HTTPError as e:
            assert e.code == 403, (path, e.code)
    assert api("/api/test_state", **{"tok"+"en": False})[1]["ok"] is False
    assert api("/api/test_state?"+"tok"+"en=wrong", **{"tok"+"en": False})[1]["ok"] is False
    s, ping = api("/api/ping", **{"tok"+"en": False})
    assert s == 200 and ping["app"] == "luna-kbm-vi" and ping["proto"] == 1
    # v0.27 GTA VI gear finder page + download (with token)
    s, h, raw = get("/gearscan?do=start&token=host-test-token")
    assert s == 200 and b"url=/gearscan?token=host-test-token" in raw and b"<b>ON</b>" in raw and b"class 0a2df1d8" in raw
    s, h, raw = get("/gearscan?token=host-test-token")
    assert s == 200 and b"content='2;url=/gearscan?" in raw and b"snapshots: <b>7</b>" in raw
    s, h, raw = get("/gearscan.bin?token=host-test-token")
    assert s == 200 and raw == b"GSC1test" and "attachment" in h["Content-Disposition"]
    s, h, raw = get("/gearscan?do=stop&token=host-test-token")
    assert b"<b>off</b>" in raw
    os.remove("gearscan_host.bin")
    s, h, raw = get("/api/diag?token=host-test-token")
    rep = raw.decode()
    assert s == 200 and h["Content-Type"].startswith("text/plain") and rep.startswith("=== PS5 Control Hub diagnostics ===")
    assert "--- config.ini ---" in rep and "[global]" in rep and "my_game (new, 6 actions) PPSA04289" in rep and "firmware: host test" in rep
    # robustness: garbage requests must not kill the server
    import socket
    for junk in [b"\x00\xff\xfe\r\n\r\n", b"GET\r\n\r\n", b"POST / HTTP/1.1\r\n\r\n", b"GET /api/bind?" + b"a=" * 3000 + b" HTTP/1.0\r\n\r\n"]:
        k = socket.create_connection(("127.0.0.1", PORT), timeout=3); k.sendall(junk)
        try: k.recv(4096)
        except Exception: pass
        k.close()
    assert api("/api/state")[0] == 200

    # LUNA KBM VI guided test: page, read-only state, token-gated commands
    s, h, raw = get("/test?token=host-test-token")
    assert s == 200 and b"LUNA KBM VI" in raw and "Teclado &amp; Mouse para GTA VI".encode() in raw
    s, ts = api("/api/test_state")
    assert s == 200 and ts["ok"] and ts["selected_title"] == "PPSA38500" and len(ts["devices"]) == 2
    assert ts["devices"][0]["keyboard_ep"] == 0x81 and ts["devices"][1]["mouse_ep"] == 0x81
    assert "host-test-token" not in json.dumps(ts)
    assert api("/api/test_command?action=select_title&title=PPSA01547", token=False)[1]["ok"] is False
    assert api("/api/test_command?action=select_title&title=PPSA01547&token=host-test-token")[1]["ok"]
    assert api("/api/test_state")[1]["selected_title"] == "PPSA01547"
    assert api("/api/test_command?action=select_title&title=bogus&token=host-test-token")[1]["ok"] is False
    assert api("/api/test_command?action=select_title&title=PPSA38500&token=host-test-token")[1]["ok"]
    ts = api("/api/test_state")[1]
    assert ts["stage"] == "physical_off" and ts["gates"]["prephysical_ok"] == 1, ts
    assert ts["launch_auto_enabled"] == 1 and ts["physical_known"] == 1 and ts["physical_on_count"] == 0
    assert api("/api/test_command?action=confirm_physical_off", token=False)[1]["ok"] is False
    assert api("/api/test_command?action=confirm_physical_off&token=host-test-token")[1]["ok"]
    ts = api("/api/test_state")[1]
    assert ts["stage"] == "launched" and ts["launch_state"] == "launched", ts
    assert ts["current_title"] == "PPSA38500" and ts["launch"]["attempts"] == 1
    assert ts["launch"]["rc_hex"] == "0x00004016" and ts["launch"]["param_mode"] == "null"
    assert ts["autotest"]["category"] == "ok"
    assert [x["status"] for x in ts["autotest"]["steps"]] == ["ok"] * 6
    assert ts["compatibility"]["firmware"] == "14.23"
    assert ts["compatibility"]["firmware_status"] == "declared_range"
    assert ts["compatibility"]["raw_aim_status"] == "pending_version"
    assert ts["compatibility"]["kbm_fallback_allowed"] == 1
    assert ts["compatibility"]["raw_aim_hook_allowed"] == 0
    assert ts["compatibility"]["framegen_allowed"] == 0
    assert ts["compatibility"]["pkg_contract"] == "kstuff_fpkg_fake_signed"
    assert ts["compatibility"]["readiness_message"] == "FPKG patch installed successfully"
    assert ts["compatibility"]["loader_port"] == 9021
    assert ts["compatibility"]["technical_fallback"] == "folder_elf_technical"
    assert ts["menu"]["hotkey"] == "all" and ts["menu"]["language"] in ("pt", "en", "es")
    assert api("/api/global?lang=ru&menu_hotkey=ctrl_alt_m&token=host-test-token")[1]["ok"]
    ts = api("/api/test_state")[1]
    assert ts["menu"]["language"] == "ru" and ts["menu"]["hotkey"] == "ctrl_alt_m"
    assert api("/api/global?lang=pt&menu_hotkey=triple_touchpad&token=host-test-token")[1]["ok"]
    assert api("/api/test_state")[1]["menu"]["hotkey"] == "triple_touchpad"
    assert api("/api/global?lang=pt&menu_hotkey=all&token=host-test-token")[1]["ok"]
    assert api("/api/test_state")[1]["menu"]["hotkey"] == "all"
    # Duplicate launch is idempotent: no second attempt.
    assert api("/api/test_command?action=launch&token=host-test-token")[1]["ok"]
    assert api("/api/test_state")[1]["launch"]["attempts"] == 1
    assert api("/api/test_command?action=framegen_on&token=host-test-token")[1]["ok"] is False
    # LUNA v5: mutating endpoints, import and diag need the session token
    assert api("/api/global?inject_hz=60", token=False)[1]["ok"] is False
    assert api("/api/stop", token=False)[1]["ok"] is False
    assert api("/api/reset?id=re2r", token=False)[1]["ok"] is False
    assert post("/api/import", b"{}", token=False)[1]["ok"] is False
    try:
        get("/api/diag"); assert False, "diag without token must fail"
    except urllib.error.HTTPError as e:
        assert e.code == 400
    s, h, raw = get("/api/diag?token=host-test-token")
    assert s == 200
    # PT-BR settings dictionary shipped
    s, h, body = get("/")
    assert "Português (BR)".encode() in body and b"pt-BR" in body
    assert api("/api/test_state")[1]["framegen_enabled"] == 0

    assert api("/api/stop")[1]["ok"]
    srv.wait(timeout=5)
    assert "retakes=1" in srv.stdout.read()
    # restart: the custom profile file is loaded again
    srv = subprocess.Popen([os.path.join(here, "host_server"), str(PORT), "-", "PPSA04289"], stdout=subprocess.PIPE, text=True, env=env)
    assert "custom profiles loaded: 1" in srv.stdout.readline()
    assert "listening" in srv.stdout.readline()
    assert api("/api/state")[1]["runtime"]["profile"] == "my_game"
    assert api("/api/stop")[1]["ok"]
    srv.wait(timeout=5)
    print("PASS: HTTP API (state, profile, bind+move, capture, titles, global, idle, autostart, reset, custom profiles export/import/delete, 404, junk, stop, INI persisted)")
finally:
    if srv.poll() is None: srv.kill()
    shutil.rmtree(pdir, ignore_errors=True)

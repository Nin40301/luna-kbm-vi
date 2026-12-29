#!/usr/bin/env python3
"""v21 GTA6 profile collision/invariant checks (host only)."""
import json, pathlib, sys
root = pathlib.Path(__file__).resolve().parents[1]
p = json.loads((root / "data/profiles/gta6.json").read_text(encoding="utf-8"))
acts = p["actions"]; by = {a["id"]: a for a in acts}
errs = []
def chk(cond, msg):
    if not cond: errs.append(msg)
chk(len(by) == len(acts), "duplicate action ids")
chk(p["anti_jitter"] == 0 and p["y_stabilize"] == 0, "filters must default off")
chk(p["raw_cm360_x10"] == 71 and p["shift_mode"] == 1 and p["analog_sat_cps"] == 3000, "v21 params")
chk(by["interact"]["ps5"] == "TRIANGLE" and by["interact"]["pc"] == ["E", ""], "E pure triangle")
chk(by["vehicle"]["ps5"] == "TRIANGLE" and "MODE" not in by["vehicle"]["ps5"], "F triangle only")
for gone in ("veh_aim","bike_aim","air_aim","point","heavy_melee","dodge","zoom_in","zoom_out"):
    chk(gone not in by, f"{gone} must be removed")
for aid in ("weapon_hand","mod_menu","vip_freecam","vip_radio_next","vip_radio_prev","mod_menu_alt"):
    chk(all(not k for k in by[aid]["pc"]), f"{aid} must be unbound")
chk(by["talk"]["ps5"] == "L2" and by["talk"]["pc"][0] == "T", "T talk L2")
chk(by["reload"]["ps5"] == "SQUARE" and by["reload"]["pc"][0] == "R", "R square")
chk(by["melee"]["ps5"] == "SQUARE" and by["melee"]["pc"][0] == "V", "V square")
chk(by["crouch"]["ps5"] == "CIRCLE" and by["crouch"]["pc"][0] == "LCTRL", "Ctrl circle")
chk(by["partner"]["ps5"] == "HOLD_DPAD_RIGHT" and by["partner"]["pc"] == ["G", ""], "G hold only")
chk(by["veh_fire"]["ps5"] == "R1" and by["veh_fire"]["pc"][0] == "MOUSE1", "vehicle LMB R1")
chk(by["air_yaw_left"]["ps5"] == "SQUARE" and by["air_yaw_right"]["ps5"] == "CIRCLE", "air yaw")
chk(by["veh_radio_prev"]["pc"][0] == "COMMA" and by["veh_radio_prev"]["ps5"] == "DPAD_LEFT", "comma dpad left")
chk(by["veh_radio_next"]["pc"][0] == "PERIOD" and by["veh_radio_next"]["ps5"] == "DPAD_RIGHT", "period dpad right")
# No key bound to two different outputs in same effective layer (both counts everywhere),
# except documented intentional duplicates.
allowed = {
    ("foot","SPACE"),("foot","TAB"),("vehicle","TAB"),("bike","TAB"),("air","TAB"),
}
layers = ["foot","vehicle","bike","air"]
for layer in layers:
    seen = {}
    for a in acts:
        if a.get("layer","foot") not in (layer,"both"): continue
        for k in a.get("pc",[]):
            if not k: continue
            prev = seen.setdefault(k, (a["id"], a["ps5"]))
            if prev[1] != a["ps5"] and (layer,k) not in allowed:
                # movement auto actions are not in JSON; WASD in vehicle layers is intended
                if k in ("W","A","S","D") and layer != "foot": continue
                errs.append(f"collision {layer} {k}: {prev} vs {(a['id'],a['ps5'])}")
# WASD foot must not map to triggers
for a in acts:
    if a.get("layer","foot") in ("foot","both"):
        for k in a.get("pc",[]):
            if k in ("W","A","S","D"):
                chk(not any(x in a["ps5"] for x in ("L1","L2","R1","R2")), f"WASD foot trigger {a['id']}")
if errs:
    print("FAIL profile v21:"); [print(" -",e) for e in errs]; sys.exit(1)
print(f"PASS: gta6 profile v21 ({len(acts)} actions, collisions/invariants)")

#!/usr/bin/env python3
"""v22 GTA6 profile checks: forced aim defaults, RIGHT/dpad, moto vs
bicycle vs passenger layers, pedal ramp, zero collision per effective
layer (moto inherits vehicle, passenger inherits both only)."""
import json, pathlib, sys
root = pathlib.Path(__file__).resolve().parents[1]
p = json.loads((root / "data/profiles/gta6.json").read_text(encoding="utf-8"))
acts = p["actions"]; by = {a["id"]: a for a in acts}
errs = []
def chk(cond, msg):
    if not cond: errs.append(msg)

chk(len(by) == len(acts), "duplicate action ids")
chk(len(acts) + 6 <= 192, f"{len(acts)} actions + 6 auto > 192")  # v32 cap

# Forced aim defaults (also re-forced on every config load in C)
for k, v in dict(raw_cm360_x10=250, mouse_dpi=800, ads_pct=100, anti_jitter=0,
                 y_stabilize=0, curve=0, deadzone=0, smooth_ms=8, yratio=100,
                 sens=16, shift_mode=1, analog_sat_cps=3000,
                 pedal_accel_ms=160, pedal_brake_ms=110).items():
    chk(p.get(k) == v, f"{k}={p.get(k)} != {v}")

# RIGHT is D-pad right tap on foot; G hold is the only partner key
chk(by["dpad_right"]["ps5"] == "DPAD_RIGHT" and by["dpad_right"]["pc"] == ["RIGHT", ""]
    and by["dpad_right"]["layer"] == "foot", "dpad_right foot RIGHT")
for aid in ("partner", "veh_partner", "bike_partner", "pass_partner"):
    chk(by[aid]["ps5"] == "HOLD_DPAD_RIGHT" and by[aid]["pc"] == ["G", ""],
        f"{aid} G hold exclusive")
chk(all("RIGHT" not in a["pc"] for a in acts
        if a["id"] not in ("dpad_right", "air_roll_right", "map_index")),
    "RIGHT only dpad_right (foot) / air_roll_right (air) / map_index (map)")

# Vehicle legends: W Acelerar / S Frenar, never R2/L2 in the label
for aid in ("veh_accel", "moto_accel"):
    chk(by[aid]["label"] == "Acelerar" and by[aid]["pc"][0] == "W", f"{aid} W Acelerar")
for aid in ("veh_brake", "moto_brake"):
    chk(by[aid]["label"].startswith("Frenar") and by[aid]["pc"][0] == "S", f"{aid} S Frenar")
for a in acts:
    if a.get("layer") in ("vehicle", "moto", "bike", "air"):
        chk("R2" not in a["label"] and "L2" not in a["label"],
            f"label with trigger {a['id']}: {a['label']}")

# Moto: specific actions, lean; bicycle stays separate
chk(by["moto_lean_fwd"]["ps5"] == "LS_UP" and by["moto_lean_fwd"]["layer"] == "moto", "moto lean fwd")
chk(by["moto_lean_back"]["ps5"] == "LS_DOWN" and by["moto_lean_back"]["pc"][0] == "LCTRL", "moto lean back")
chk(by["mode_moto"]["ps5"] == "MODE_CYCLE" and by["mode_moto"]["pc"][0] == "B", "mode_moto B")
chk(by["bike_pedal"]["layer"] == "bike" and by["bike_hop"]["ps5"] == "CIRCLE", "bicycle separate")

# Passenger (spec 08): WASD NONE, LMB=R1, no RMB action, R/Q Square,
# Ctrl duck, Tab L1, F via both-layer vehicle action
for aid, k in (("pass_move_up", "W"), ("pass_move_down", "S"),
               ("pass_move_left", "A"), ("pass_move_right", "D")):
    chk(by[aid]["ps5"] == "NONE" and by[aid]["pc"][0] == k
        and by[aid]["layer"] == "passenger", f"{aid} NONE {k}")
chk(by["pass_fire"]["ps5"] == "R1" and by["pass_fire"]["pc"][0] == "MOUSE1", "pass LMB=R1")
chk(not any(a.get("layer") == "passenger" and "MOUSE2" in a["pc"] for a in acts),
    "passenger RMB inert (no action)")
chk(by["pass_reload"]["ps5"] == "SQUARE" and by["pass_weapon"]["ps5"] == "SQUARE", "pass R/Q Square")
chk(by["pass_duck"]["ps5"] == "CIRCLE" and by["pass_duck"]["pc"][0] == "LCTRL", "pass Ctrl duck")
chk(by["pass_holster"]["ps5"] == "L1" and by["pass_holster"]["pc"][0] == "TAB", "pass Tab L1")
chk(by["vehicle"]["ps5"] == "TRIANGLE" and by["vehicle"]["layer"] == "both"
    and by["vehicle"]["pc"][0] == "F", "F Triangle every layer")
chk(by["mode_passenger"]["ps5"] == "MODE_CYCLE", "mode_passenger B")

# WASD on foot / passenger never triggers
for a in acts:
    if a.get("layer", "foot") in ("foot", "both", "passenger", "swim", "parachute", "map"):
        for k in a.get("pc", []):
            if k in ("W", "A", "S", "D"):
                chk(not any(x in a["ps5"] for x in ("L1", "L2", "R1", "R2")),
                    f"WASD trigger {a['id']}")

# Zero collision per effective layer. Priority: both < vehicle < moto,
# both < passenger, both < foot/bike/air. Auto move_* (WASD/arrows)
# is overridden by specific layers and excluded here; NONE blockers too.
allowed = {("foot", "SPACE"), ("foot", "TAB")}
for layer, prio in (("foot", ("both", "foot")), ("vehicle", ("both", "vehicle")),
                    ("moto", ("both", "vehicle", "moto")),
                    ("passenger", ("both", "passenger")),
                    ("bike", ("both", "bike")), ("air", ("both", "air")),
                    ("boat", ("both", "vehicle", "boat")),
                    ("swim", ("both", "swim")), ("parachute", ("both", "parachute")),
                    ("map", ("both", "map"))):
    for level in prio:
        seen = {}
        for a in acts:
            if a.get("layer", "foot") != level or a["ps5"] == "NONE":
                continue
            for k in a.get("pc", []):
                if not k:
                    continue
                prev = seen.setdefault(k, (a["id"], a["ps5"]))
                if prev[1] != a["ps5"] and (layer, k) not in allowed:
                    errs.append(f"collision {layer}/{level} {k}: {prev} vs {(a['id'], a['ps5'])}")

# Gate2: E buzina / H farois separados; RMB veiculo sem acao (morto explicito)
chk(by["veh_horn"]["pc"][0] == "E" and by["veh_horn"]["ps5"] == "L3", "E buzina")
chk(by["veh_lights"]["pc"][0] == "H" and by["veh_lights"]["ps5"] == "CIRCLE", "H farois")
chk(not any(a.get("layer") in ("vehicle", "moto") and "MOUSE2" in a["pc"] for a in acts),
    "RMB vehicle/moto inert (no action)")
chk(by["interact"]["pc"][0] == "E" and by["vehicle"]["pc"][0] == "F", "E/F separados")

if errs:
    print("FAIL profile v22:"); [print(" -", e) for e in errs]; sys.exit(1)
print(f"PASS: gta6 profile v22 ({len(acts)} actions + 6 auto, forced aim, moto/passenger/bicycle, zero collisions)")

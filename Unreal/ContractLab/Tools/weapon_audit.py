"""Read-only audit of Operator recipes. Output is CSV. No Unreal dependencies."""
import ast
import csv
import math
import sys

from contract_study import TOOLS, shots, weapons


def load():
    guns = weapons()
    source = (TOOLS / "build_operator.py").read_text(encoding="utf-8-sig")
    for node in ast.walk(ast.parse(source)):
        if not isinstance(node, ast.Call) or getattr(node.func, "id", "") != "add":
            continue
        args = {k.arg: k.value for k in node.keywords}
        if "damage" not in args:
            continue
        name = ast.literal_eval(node.args[0])
        if name not in guns:
            continue
        gun = guns[name]
        for key in ("magazine", "run_speed", "reload_time", "equip_time", "spread_airborne"):
            gun[key] = ast.literal_eval(args[key])
        for key, default in (("automatic", True), ("spread_hip", 0.), ("pattern_reset", .38)):
            gun[key] = ast.literal_eval(args[key]) if key in args else default
        pattern = args["pattern"]
        scale = ast.literal_eval(pattern.args[0])
        if pattern.func.id == "one":
            gun["pitch5"] = scale*5
        elif pattern.func.id == "climb":
            if len(pattern.args) != 1 or any(k.arg == "first" for k in pattern.keywords):
                raise ValueError("Check the climb start")
            gun["pitch5"] = sum(scale*(.62+.38*i/4) for i in range(5))
        else:
            raise ValueError("Unexpected pattern")
    return guns


def one_tap(gun, helmet):
    raw = gun["damage"] * gun["head_scale"] * (gun["pierce"] if helmet else 1)
    if raw < 100:
        return "never"
    if raw*gun["falloff_scale"] >= 100:
        return "all"
    fraction = (1-100/raw)/(1-gun["falloff_scale"])
    return round((gun["falloff_start"] + fraction*(gun["falloff_end"]-gun["falloff_start"]))/100, 2)


def radius(angle, distance):
    return round(100*distance*math.tan(math.radians(angle)), 2)


def audit(guns):
    for name, gun in guns.items():
        interval = 60/gun["rounds_per_minute"]
        row = dict(gun=name, price=gun["price"], with_vest=gun["price"]+700,
                   full_armour=gun["price"]+1000, rpm=gun["rounds_per_minute"],
                   auto=int(gun["automatic"]), mag=gun["magazine"],
                   reload_s=gun["reload_time"], equip_s=gun["equip_time"], speed=gun["run_speed"],
                   head_limit_m=one_tap(gun, False), helmet_limit_m=one_tap(gun, True),
                   pitch5_deg=round(gun["pitch5"], 3),
                   reset_ms=round((1.6*interval+gun["pattern_reset"])*1000))
        for m in (10, 30, 50):
            body = shots(gun, m)
            row[f"vest_hits_{m}"] = body
            row[f"vest_ms_{m}"] = round(1000*interval*(body-1))
            row[f"helmet_hits_{m}"] = shots(gun, m, True)
        still = gun["spread_standing"]
        row["still_cm_30"] = radius(still, 30)
        row["hip_cm_30"] = radius(still+gun["spread_hip"], 30)
        row["running_hip_cm_10"] = radius(gun["spread_running"]+gun["spread_hip"], 10)
        row["fifth_cm_30"] = radius(still+4*gun["spread_per_shot"], 30)
        yield row


if __name__ == "__main__":
    data = list(audit(load()))
    writer = csv.DictWriter(sys.stdout, fieldnames=list(data[0]), lineterminator="\n")
    writer.writeheader()
    writer.writerows(data)

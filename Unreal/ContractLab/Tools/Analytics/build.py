"""Generate a self-contained, offline combat report from repository defaults."""
import argparse
import ast
import csv
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
SRC = PROJECT / "Source/ContractLab"
RATES = (60, 64, 128, 144, 240, 360)
sys.path.insert(0, str(PROJECT / "Tests"))
from portable_compiler import compiler


def defaults(path):
    return {name: float(value) for name, value in re.findall(
        r"\bfloat (\w+)\s*=\s*([\d.]+)f?;", path.read_text(encoding="utf8"))}


def catalogue():
    """Use the two actual pattern generators. Never import the editor script."""
    header = defaults(SRC / "Operator/OperatorWeaponData.h")
    source = ast.parse((HERE.parent / "build_operator.py").read_text(encoding="utf8"))
    body = next(n.body for n in source.body if isinstance(n, ast.FunctionDef) and n.name == "armoury")
    patterns = [n for n in body if (isinstance(n, ast.FunctionDef) and n.name == "climb")
                or (isinstance(n, ast.Assign) and isinstance(n.targets[0], ast.Name)
                    and n.targets[0].id == "one")]
    ns = {"V": lambda x, y: [round(x, 7), round(y, 7)]}
    exec(compile(ast.Module(body=patterns, type_ignores=[]), "build_operator.py", "exec"), ns)
    guns = {}
    fields = ("run_speed rounds_per_minute magazine damage head_scale pierce falloff_start "
              "falloff_end falloff_scale spread_standing spread_running spread_per_shot "
              "pattern_reset crouch_scale zoom spread_hip").split()
    for expr in body:
        if not isinstance(expr, ast.Expr) or not isinstance(expr.value, ast.Call):
            continue
        call = expr.value
        if not isinstance(call.func, ast.Name) or call.func.id != "add":
            continue
        key, name, price = map(ast.literal_eval, call.args[:3])
        if key == "Knife":
            continue
        kw = {a.arg: a.value for a in call.keywords}
        gun = dict(name=name, price=price)
        for field in fields:
            prop = field.title().replace("_", "")
            gun[field] = ast.literal_eval(kw[field]) if field in kw else header[prop]
        pattern = kw["pattern"]
        if not isinstance(pattern, ast.Call) or pattern.func.id not in ("one", "climb"):
            raise ValueError(f"Unsupported pattern for {key}")
        gun["pattern"] = ns[pattern.func.id](*map(ast.literal_eval, pattern.args),
                                             **{a.arg: ast.literal_eval(a.value) for a in pattern.keywords})
        guns[key] = gun
    if not guns or "AK" not in guns:
        raise ValueError("No reference AK in armoury")
    return guns


def profiles(path):
    movement = defaults(SRC / "Public/ContractMovement.h")
    base = dict(groundAccel=movement["GroundAccel"], friction=movement["GroundStopFriction"],
                airAccel=movement["StrafeAccel"], airProjection=movement["AirProjectionCap"],
                maxHop=movement["HopLimit"], startAccel=0)
    edits = json.loads(path.read_text(encoding="utf8"))
    if not isinstance(edits, dict) or edits.get("Baseline") != {}:
        raise ValueError('Include "Baseline": {} without overrides')
    result = {}
    for name, values in edits.items():
        if not name.strip() or not isinstance(values, dict) or values.keys() - base.keys():
            raise ValueError(f"Invalid profile {name}")
        for k, v in values.items():
            if type(v) not in (float, int) or not 0 < v <= (1000 if k == "airProjection" else 30):
                raise ValueError(f"Invalid {name} parameter {k}")
        result[name] = {**base, **values}
    return result


def simulate(guns, tunings):
    keys, rows = [], []
    for name, tuning in tunings.items():
        for gun, stats in guns.items():
            for hz in RATES:
                keys.append((name, gun, hz))
                values = (stats["run_speed"], stats["zoom"], hz, *tuning.values())
                rows.append(" ".join(map(str, values)))
    with tempfile.TemporaryDirectory() as tmp:
        binary = Path(tmp) / ("motor.exe" if os.name == "nt" else "motor")
        build, env = compiler()
        subprocess.run(build(HERE / "motor.cpp", binary), env=env, cwd=tmp, check=True)
        raw = subprocess.run([str(binary)], input="\n".join(rows)+"\n", stdout=subprocess.PIPE,
                             text=True, check=True).stdout.splitlines()
    if len(raw) != len(keys):
        raise RuntimeError("Incomplete motor output")
    runs = {}
    for (name, gun, hz), row in zip(keys, raw):
        runs.setdefault(name, {}).setdefault(gun, {})[hz] = json.loads(row)
    return runs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=PROJECT / "Saved/Combat")
    parser.add_argument("--profiles", type=Path, default=HERE / "profiles.json")
    args = parser.parse_args()
    guns, tunings = catalogue(), profiles(args.profiles)
    runs = simulate(guns, tunings)
    args.output.mkdir(parents=True, exist_ok=True)
    with (args.output / "movement.csv").open("w", newline="", encoding="utf8") as stream:
        writer = csv.writer(stream)
        writer.writerow(["profile", "gun", "hz", "action", "threshold_ms", "steady_ms",
                         "forward_cm", "start_99_ms", "air_path_cm", "landing_cm_s"])
        for profile, by_gun in runs.items():
            for gun, by_rate in by_gun.items():
                for hz, record in by_rate.items():
                    for mode in ("brake", "coast"):
                        r = record[mode]
                        writer.writerow([profile, gun, hz, mode, r["threshold"], r["steady"],
                                         r["travel"], r["top"], record["jump"]["arc"], record["jump"]["landing"]])
    data = dict(guns=guns, profiles=tunings, runs=runs, rates=RATES)
    html = (HERE / "dashboard.html").read_text(encoding="utf8")
    for filename in ("combat.js", "ui.js", "style.css"):
        html = html.replace("/*"+filename+"*/", (HERE / filename).read_text(encoding="utf8"))
    html = html.replace("/*data*/", json.dumps(data, separators=(",", ":"), allow_nan=False).replace("<", "\\u003c"))
    page = args.output / "CombatLab.html"
    page.write_text(html, encoding="utf8")
    print(f"{len(guns)} weapons, {len(tunings)} profiles, {len(RATES)} rates. Open {page}")


if __name__ == "__main__":
    main()

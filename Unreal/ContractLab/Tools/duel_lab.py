"""Build an offline duel study from Operator recipes. No editor, imports of build scripts or asset writes."""
import argparse
import ast
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from weapon_audit import load
from contract_study import TOOLS

FIELDS = ("price rounds_per_minute automatic magazine reserve reload_time reload_commit equip_time run_speed damage "
          "head_scale limb_scale pierce falloff_start falloff_end falloff_scale spread_standing spread_running "
          "spread_airborne spread_per_shot crouch_scale spread_hip zoom pattern_reset kick_speed recovery_speed").split()


def recipes():
    guns = load()
    source = ast.parse((TOOLS / "build_operator.py").read_text(encoding="utf-8-sig"))
    for call in ast.walk(source):
        if not isinstance(call, ast.Call) or getattr(call.func, "id", "") != "add":
            continue
        if not call.args or not isinstance(call.args[0], ast.Constant) or call.args[0].value not in guns:
            continue
        gun = guns[call.args[0].value]
        args = {k.arg: k.value for k in call.keywords}
        for key, default in dict(reserve=None, reload_commit=.72, limb_scale=.82, crouch_scale=.75,
                                 zoom=0, kick_speed=42, recovery_speed=8).items():
            gun[key] = ast.literal_eval(args[key]) if key in args else default
        pattern = args["pattern"]
        params = {kw.arg: ast.literal_eval(kw.value) for kw in pattern.keywords}
        if pattern.func.id == "climb" and params.keys() <= {"sway", "n"} and len(pattern.args)==1:
            gun["pattern"] = (1, ast.literal_eval(pattern.args[0]), params.get("sway", 1), params.get("n", 24))
        elif pattern.func.id == "one" and not params and 1 <= len(pattern.args) <= 2:
            gun["pattern"] = (0, ast.literal_eval(pattern.args[0]),
                              ast.literal_eval(pattern.args[1]) if len(pattern.args)==2 else .1, 6)
        else:
            raise ValueError("unsupported recoil recipe")
    return guns


def encode(guns):
    return "".join(name+" "+" ".join(str(float(x)) for x in [*(g[k] for k in FIELDS), *g["pattern"]])+"\n"
                   for name, g in guns.items())


def compile_lab(folder):
    src = TOOLS / "duel_lab.cpp"
    out = folder / "duels.exe"
    cxx = shutil.which("g++") or shutil.which("clang++")
    if cxx:
        cmd = [cxx, "-std=c++17", "-O2", "-Wall", "-Wextra", str(src), "-o", str(out)]
    elif shutil.which("cl"):
        cmd = ["cl", "/nologo", "/std:c++17", "/O2", "/EHsc", str(src), f"/Fe{out}"]
    else:
        raise SystemExit("Use a Visual Studio Developer PowerShell or put g++/clang++ on PATH.")
    subprocess.run(cmd, check=True, cwd=folder, stdout=sys.stderr)
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--trials", type=int, default=3000, help="pairs per distance, profile and scenario")
    p.add_argument("--seed", type=int, default=95)
    p.add_argument("--opponent", default="AK", help="one recipe name, e.g. AK, USP or M4")
    p.add_argument("--head-share", type=float, default=.4, help="fraction aiming at head centre, 0..1")
    p.add_argument("--out", type=Path, help="CSV output, defaults to stdout")
    args = p.parse_args()
    if not 1 <= args.trials <= 100000 or not 0 <= args.seed <= 2147483647:
        p.error("pick 1..100000 trials and a nonnegative signed 32-bit seed")
    guns = recipes()
    if args.opponent not in guns or not 0 <= args.head_share <= 1:
        p.error("head share must be in [0,1], opponent must be one of "+", ".join(guns))
    with tempfile.TemporaryDirectory() as tmp:
        data = subprocess.run([str(compile_lab(Path(tmp))), str(args.trials), str(args.seed),
                               args.opponent, str(args.head_share)],
                              input=encode(guns), text=True, stdout=subprocess.PIPE, check=True).stdout
    if not data.startswith("gun,metres,") or len(data.splitlines()) != 1+5*3*7*(len(guns)+1):
        raise RuntimeError("incomplete duel run")
    if args.out:
        args.out.write_text(data, encoding="utf-8")
    else:
        sys.stdout.write(data)


if __name__ == "__main__":
    main()

"""Capture one pistol, then run all three responses from that round boundary."""
import argparse
import codecs
from concurrent.futures import ThreadPoolExecutor
import csv
from datetime import datetime
from pathlib import Path
import re
import subprocess
import sys

from economy_rows import fields, rounds
from pistol_results import POLICIES, group, result

ROOT = Path(__file__).resolve().parents[1]
MAPS = ("Arena", "Customs", "Cala")


def read(path):
    raw = path.read_bytes()
    codec = "utf-16" if raw.startswith((codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE)) else "utf-8-sig"
    lines = raw.decode(codec, errors="replace").splitlines()
    if any(re.search(r"Fatal error|Ensure condition failed|Assertion failed|Invalid pistol opening", line) for line in lines):
        raise ValueError(f"Unreal error in {path}")
    return [line for line in lines if "OPERATOR_" in line]


def records(lines, name):
    marker = "OPERATOR_"+name+" "
    return [fields(line.split(marker, 1)[1]) for line in lines if marker in line]


def boundary(lines, arena, seed, loaded):
    found = records(lines, "PISTOL_BOUNDARY")
    if len(found) != 1:
        raise ValueError("expected one boundary record")
    row = found[0]
    if (row["map"], row["seed"], row["level"], row["loaded"]) != ("Operator_"+arena, seed, 2, int(loaded)):
        raise ValueError("wrong map, seed, difficulty or replay mode")
    token = row["state"]
    if not re.fullmatch(r"1(?:\.-?\d+){109}", str(token)):
        raise ValueError("invalid checkpoint format")
    return token


def indexed(items, keys, expected):
    table = {tuple(row[k] for k in keys): row for row in items}
    if len(items) != len(table) or set(table) != expected:
        raise ValueError(f"missing, duplicate or unexpected {keys}")
    return table


def opening(lines, team):
    """Round-two quantities that should not change when only our buy changes."""
    data = rounds(lines)
    if [r["n"] for r in data] != [2, 3, 4, 5, 6]:
        raise ValueError("expected rounds 2 through 6")
    game = data[0]
    seats = {(t, i) for t in range(2) for i in range(5)}
    def roster(items):
        return indexed(items, ("team", "seat"), seats)
    bought = roster(game["SEAT"])
    route = [r for r in records(lines, "ROUTE") if r["round"] == 2]
    if len(route) != 1:
        raise ValueError("expected one round-two route")
    return {
        "spawn": roster(records(lines, "REPLAY_SPAWN")),
        "routes": indexed(records(lines, "REPLAY_PLAN"), ("team", "bot"), seats),
        "attack": route[0],
        "starting banks": game["START"],
        "carried gear": roster(game["CARRY"]),
        "wallets": {key: row["open"] for key, row in bought.items()},
        "planning": {t: {k: v for k, v in shop.items() if k not in ("close", "held")}
                     for t, shop in game["SHOP"].items()},
        "opponent purchases": {key: row for key, row in bought.items() if key[0] != team},
    }


def compare(folder, arena, seed):
    first = read(folder/"capture.log")
    token = boundary(first, arena, seed, False)
    if [r["n"] for r in rounds(first)] != [1]:
        raise ValueError("expected only round one in capture")
    source = rounds(first)[0]
    values = [int(v) for v in token.split(".")]
    winner = values[3] & 1
    if values[1:3] != [seed, 2] or not source["END"][winner]["won"]:
        raise ValueError("checkpoint header differs from the pistol game")
    for t in (0, 1):
        if not source["END"][t]["carries"] or source["END"][t]["bank"] != values[4+53*t]:
            raise ValueError("checkpoint settlement differs from the pistol game")
    rows = []
    for policy in POLICIES:
        tail = read(folder/(policy+".log"))
        if boundary(tail, arena, seed, True) != token:
            raise ValueError(f"{policy} loaded a different checkpoint")
        row = result(first+tail)  # Also validates settlement, gear and the reserve across the join.
        if (row["policy"], row["map"], row["seed"], row["level"]) != (policy, "Operator_"+arena, seed, 2):
            raise ValueError("unexpected policy run")
        current = opening(tail, row["team"])
        if any(current["starting banks"][t]["streak"] != int(t != winner) for t in (0, 1)):
            raise ValueError("incorrect loss streak at replay start")
        if not rows:
            baseline = current
        else:
            different = [k for k in current if baseline[k] != current[k]]
            if different:
                raise ValueError(f"{policy} differs from reserve in {', '.join(different)}")
        rows.append(row)
    group(rows)
    if not all(r["same_opening_fields"] for r in rows):
        raise ValueError("pistol loser, planned spend or contracts differ")
    return rows


def run_case(folder, arena, seed, exe):
    folder.mkdir(parents=True, exist_ok=False)
    def launch(name, switch):
        log = folder/(name+".log")
        policy = "reserve" if name == "capture" else name
        subprocess.run([str(exe), str(ROOT/"ContractLab.uproject"), f"/Game/Operator/Maps/Operator_{arena}?Bots=2",
                        "-game", "-OperatorSim=6", f"-OperatorSeed={seed}", "-OperatorEconomy",
                        "-OperatorSimBudget", "-OperatorSimReserve", "-OperatorSimPistol="+policy, switch,
                        "-nullrhi", "-nosound", "-unattended", "-nosplash", "-BENCHMARK", "-UseFixedTimeStep",
                        "-FPS=60", "-LogCmds=LogTemp Verbose", "-abslog="+str(log)],
                       check=True, timeout=300, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        return log
    log = launch("capture", "-OperatorCapturePistol")
    token = boundary(read(log), arena, seed, False)
    for policy in POLICIES:
        launch(policy, "-OperatorReplayPistol="+token)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine", type=Path, default=Path.home()/"Epic Games/UE_5.9")
    parser.add_argument("--maps", nargs="+", choices=MAPS, default=["Arena"])
    parser.add_argument("--seeds", nargs="+", type=int, default=[9301])
    parser.add_argument("--jobs", type=int, choices=(1, 2), default=1)
    parser.add_argument("--check", type=Path, help="only recheck an existing batch directory with the same maps and seeds")
    args = parser.parse_args()
    cases = [(m, s) for m in args.maps for s in args.seeds]
    if len(cases) != len(set(cases)) or any(not 1 <= s <= 10000000 for _, s in cases):
        parser.error("use distinct maps and distinct seeds from 1 to 10000000")
    exe = args.engine/"Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    if not args.check and not exe.is_file():
        parser.error(f"engine not found at {exe}")
    out = args.check or ROOT/"Saved/PistolReplay"/datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    print(f"Batch {out}", file=sys.stderr, flush=True)
    def case(key):
        arena, seed = key
        folder = out/f"{arena}-{seed}"
        try:
            if not args.check:
                run_case(folder, arena, seed, exe)
            rows = compare(folder, arena, seed)
        except (KeyError, ValueError, OSError, subprocess.SubprocessError) as exc:
            raise SystemExit(f"Rejected {folder}: {exc}") from exc
        print(f"Validated {folder.name}, eligible={rows[0]['eligible']}", file=sys.stderr, flush=True)
        return rows
    # Smoke-test the first group before queuing any more Unreal processes.
    rows = case(cases[0])
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for other in pool.map(case, cases[1:]):
            rows.extend(other)
    writer = csv.DictWriter(sys.stdout, fieldnames=list(rows[0]), lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    for policy in POLICIES:
        chosen = [r for r in rows if r["policy"] == policy and r["eligible"]]
        n = len(chosen)
        print(policy, f"{n}/{len(cases)} eligible, wins R2-4 {sum(r['wins234'] for r in chosen)}/{3*n}, "
              f"R2-6 {sum(r['wins26'] for r in chosen)}/{5*n}, R3 saves {sum(r['delayed_save'] for r in chosen)}/{n}",
              file=sys.stderr)


if __name__ == "__main__":
    main()

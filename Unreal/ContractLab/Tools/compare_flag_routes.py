"""Run the same bot match schedule with each opening policy, then export one row per round."""
import argparse
import csv
import re
import subprocess
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def schedule(study="routes"):
    for flip in (0, 32):
        for job in (8, 13):
            if study == "next":
                modes = ("clock", "quick", "group") if job == 13 else ("clock", "quick")
            else:
                modes = ("old", "clock", "split") if job == 13 else ("old", "clock")
            for mode in modes:
                yield job + flip, mode


def read_game(path, job, setup, mode, rounds=12, study="routes"):
    flag = job in (13, 45)
    rows = []
    row = None
    complete = False
    with path.open(encoding="utf-8-sig", errors="replace") as log:
        for line in log:
            if "OPERATOR_ROUTE round=" in line:
                fields = dict(re.findall(r"(\w+)=([\d.-]+)", line.split("OPERATOR_ROUTE ")[1]))
                check = (len(rows)+1, job, setup, int(mode=="old"), int(mode=="split"))
                if row is not None or tuple(int(fields[k]) for k in ("round","job","setup","old","split")) != check:
                    raise ValueError(f"Unexpected simulation settings or round order in {path}")
                lane, target, skipped = (int(fields[k]) for k in ("lane","target","skipped"))
                if (lane in (0,1,2)) != flag or (mode=="split" and lane!=2*(1-target)):
                    raise ValueError(f"Unexpected decoy route in {path}")
                if mode!="old" and skipped:
                    raise ValueError(f"Bots skipped their opening posts with the clock fix in {path}")
                go = float(fields["go"])
                planned = float(fields.get("planned", go))
                original = int(fields.get("original", lane))
                if study == "next" and not {"quick","group","planned","original"} <= fields.keys():
                    raise ValueError(f"Missing timing data in {path}. Rebuild Development first.")
                switches = int(fields.get("quick", 0)), int(fields.get("group", 0))
                expected = 12+(planned-12)/2 if mode=="quick" and planned>12 else planned
                if switches != (int(mode=="quick"), int(mode=="group")) or abs(go-expected) > .001:
                    raise ValueError(f"Unexpected timing or group switch in {path}")
                if original!=lane and mode!="group":
                    raise ValueError(f"Unexpected opening lane change in {path}")
                row = dict(job=job, setup=setup, mode=mode, round=len(rows)+1, target=target,
                           lane=lane, skipped=skipped, go=go, planned=planned, changed=int(lane!=original),
                           losses15=0, losses_before_go=0, nearest_cm=None, fake_loss15=0,
                           early_drop=0,
                           dropped=0, recovered=0, started=0, fake=0, fake_first=0, real=0)
                plants = 0
            elif "OPERATOR_SIM rounds=" in line:
                complete = f"OPERATOR_SIM rounds={rounds} " in line
            elif row is not None:
                if "OPERATOR_LOSS " in line:
                    loss = re.search(r"OPERATOR_LOSS at=([\d.]+) fake=([01]) nearest=(-?\d+)", line)
                    if not loss:
                        raise ValueError(f"Malformed attacker loss in {path}")
                    when = float(loss[1])
                    row["losses15"] += int(when < 15)
                    row["losses_before_go"] += int(when < row["go"])
                    if loss[2]=="1" and row["nearest_cm"] is None:
                        row["nearest_cm"] = int(loss[3])
                        row["fake_loss15"] = int(when < 15)
                if "OPERATOR_PLANT at=" in line:
                    plants += 1
                    if not flag:
                        row["real"] = 1
                event = re.search(r"OPERATOR_DEVICE (\w+) (fake|real) at=([\d.]+)", line)
                if event:
                    action, device, when = event.groups()
                    if action=="planted":
                        if device=="fake" and not row["real"]:
                            row["fake_first"] = 1
                        row[device] = 1
                    elif device=="fake":
                        if action=="dropped":
                            row["dropped"] = 1
                            if float(when) < row["go"]-12:
                                row["early_drop"] = 1
                        elif action=="taken":
                            row["recovered"] = 1
                        elif action=="started":
                            row["started"] = 1
                end = re.search(r"OPERATOR_ROUND (\d+) winner=(-?\d+).*? attack=(\d+)", line)
                if end:
                    number, winner, attack = map(int, end.groups())
                    if number!=row["round"] or plants!=row["real"]+row["fake"] or row["fake"]>row["started"]:
                        raise ValueError(f"Inconsistent round or missing device events in {path} round {number}")
                    row.update(attack=attack, won=int(attack==winner), unfinished=row["started"]-row["fake"])
                    rows.append(row)
                    row = None
    if len(rows)!=rounds or row is not None or not complete:
        raise ValueError(f"Incomplete game or missing route logs in {path}. Rebuild Development first.")
    return rows


def run(args, job, mode):
    extra = f"-OperatorJob={job} -OperatorSetup={args.setup}"
    if mode=="old":
        extra += " -OperatorSimOldClock"
    if mode=="split":
        extra += " -OperatorFlagLanes"
    if mode=="quick":
        extra += " -OperatorSimQuick"
    if mode=="group":
        extra += " -OperatorSimGroup"
    # Only validated numeric/enum values enter this command. Use a relative
    # path so a space or apostrophe in the project directory is harmless.
    command = ("$ErrorActionPreference='Stop'; [Console]::OutputEncoding=[Text.Encoding]::UTF8; "
               f"./Tools/SimulateMatch.ps1 -Map {args.map} -Seed {args.seed} "
               f"-Games {args.games} -Rounds 12 -Extra '{extra}'")
    result = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", command], cwd=ROOT,
                            stdout=subprocess.PIPE, encoding="utf-8-sig", errors="replace", check=True)
    match = re.search(r"wall time \d+ s +logs (.+)", result.stdout)
    if not match:
        raise RuntimeError(result.stdout[-1000:])
    folder = Path(match[1].strip())
    print(folder, flush=True)
    rows = []
    for game in range(1,args.games+1):
        for row in read_game(folder / f"game{game}.log", job, args.setup, mode, study=args.study):
            rows.append(dict(map=args.map, seed=args.seed*100+game, **row, logs=str(folder)))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--map", choices=["Arena","Cala","Customs"], default="Arena")
    parser.add_argument("--setup", type=int, choices=[0,32], default=0)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--games", type=int, default=1, help="12-round games per group (10 groups)")
    parser.add_argument("--study", choices=["routes","next"], default="routes",
                        help="routes replays the original study. next compares timing and opening support.")
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()
    if not 1<=args.games<=128 or not 0<=args.seed<=20000000:
        parser.error("Use 1 to 128 games and seed 0 to 20000000")
    writer = None
    groups = list(schedule(args.study))
    print(f"{args.map}, setup {args.setup}, {12*len(groups)*args.games} rounds")
    if args.dry_run:
        print(groups)
        return
    folder = ROOT / "Saved" / "OperatorSim"
    folder.mkdir(parents=True, exist_ok=True)
    output = folder / f"routes-{args.map}-{datetime.now():%Y%m%d-%H%M%S}.csv"
    print(output, flush=True)
    with output.open("x", newline="", encoding="utf-8") as stream:
        for job, mode in groups:
            print(f"Job {job} {mode}", flush=True)
            rows = run(args, job, mode)
            if writer is None:
                writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
                writer.writeheader()
            writer.writerows(rows)
            stream.flush()
            keys = ["won","real"]
            if job in (13,45):
                keys += ["early_drop","dropped","recovered","started","unfinished","fake","fake_first"]
            if args.study == "next":
                keys += ["losses15","losses_before_go"]
                if job in (13,45):
                    keys += ["changed","fake_loss15"]
                    deaths = [r["nearest_cm"] for r in rows if r["nearest_cm"] is not None]
                    print(f"First decoy carrier deaths={len(deaths)} within 5m of help={sum(0<=d<=500 for d in deaths)} "
                          f"no eligible teammate={deaths.count(-1)}")
            totals = " ".join(f"{key}={sum(r[key] for r in rows)}" for key in keys)
            print(f"{len(rows)} rounds skipped={sum(r['skipped']>0 for r in rows)} {totals}", flush=True)


if __name__ == "__main__":
    main()

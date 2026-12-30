"""Summarise existing 5v5 server logs without exporting player information.

Use one source per match (server only). No filenames, usernames or raw lines
are printed. A survivor can be playing the objective. Survival is not intent.
"""
import argparse
from collections import Counter
from pathlib import Path
import re

WALLETS = re.compile(r"OPERATOR_WALLETS round=(\d+) team=([01]) bank=(-?\d+) each=([ \d]+)")
ROUND = re.compile(r"OPERATOR_ROUND (\d+) winner=([01]) .*?alive=(\d+)-(\d+) attack=([01]) goal=(\d+)")


def read(lines, totals):
    pending = {}
    last = None
    for line in lines:
        money = WALLETS.search(line)
        if money:
            rnd, team, bank = map(int, money.groups()[:3])
            amounts = list(map(int, money[4].split()))
            if pending and (pending.get("round") != rnd or team in pending):
                pending.clear()
                last = None
                totals["interrupted"] += 1
            pending["round"] = rnd
            pending[team] = bank if amounts == [max(0, bank)//5]*5 else None
            continue
        m = ROUND.search(line)
        if not m:
            continue
        rnd, won, blue, orange, attack, goal = map(int, m.groups())
        valid = (pending.get("round") == rnd and max(blue, orange) <= 5
                 and all(pending.get(t) is not None for t in (0, 1)))
        if not valid or not 1 <= rnd <= 12:
            totals["excluded"] += 1
            pending.clear()
            last = None
            continue
        totals["rounds"] += 1
        totals["attack"] += won == attack
        totals["objective"] += won == attack and goal > 0
        totals["alive"] += (blue, orange)[1-won] > 0
        if last and rnd == last[0]+1 and rnd != 7:
            prev = last[1]
            totals["pairs"] += 1
            totals["repeat"] += won == prev
            if rnd in (2, 8):
                totals["pistols"] += 1
                totals["convert"] += won == prev
            for team in (0, 1):
                label = "win" if team == prev else "loss"
                totals[label+"_bank"] += pending[team]
                totals[label+"_buy"] += pending[team] >= 18500
                totals[label+"_cap"] += pending[team] >= 40000
        last = rnd, won
        pending.clear()
    if pending:
        totals["interrupted"] += 1


def report(c):
    def rate(key, base):
        return f"{100*c[key]/c[base]:.1f}% ({c[key]}/{c[base]})" if c[base] else "n/a"

    print(f"5v5 regulation rows {c['rounds']}, excluded {c['excluded']}, incomplete {c['interrupted']}")
    print("Attack wins", rate("attack", "rounds"), "objective among attack wins", rate("objective", "attack"))
    print("Loser had survivors", rate("alive", "rounds"), "(intent unknown)")
    print("Repeat wins", rate("repeat", "pairs"), "pistol conversions", rate("convert", "pistols"))
    if c["pairs"]:
        for label in ("win", "loss"):
            print(f"After {label} at shop open, mean bank ${c[label+'_bank']/c['pairs']:,.0f},",
                  "cash covers five AKs + armour", rate(label+"_buy", "pairs"),
                  "at cap", rate(label+"_cap", "pairs"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    totals = Counter()
    files = set()
    for source in args.logs:
        files.update(source.rglob("*.log") if source.is_dir() else [source])
    if not files:
        parser.error("No log files")
    for path in sorted({p.resolve() for p in files}):
        with path.open("rb") as f:
            encoding = "utf-16" if f.read(2) in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig"
        with path.open(encoding=encoding, errors="replace") as f:
            read(f, totals)
    report(totals)
    if not totals["rounds"]:
        raise SystemExit("No matching 5v5 rounds. Check the server logs.")


if __name__ == "__main__":
    main()

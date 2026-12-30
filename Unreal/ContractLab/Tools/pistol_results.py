"""Compare fresh six-round halves. One CSV row per game from the pistol loser's perspective."""
import argparse
import codecs
import csv
from pathlib import Path
import sys

import check_buy_plans
import economy_rows

POLICIES = ("reserve", "force", "eco")
RIFLES = {"G36C", "AK-47", "M4A1", "FAL", "M249", "Scout"}


def result(lines):
    check_buy_plans.check(lines, 6, reserve=True)
    game = economy_rows.rounds(lines)
    tags = [economy_rows.fields(line.split("OPERATOR_PISTOL_TEST ", 1)[1])
            for line in lines if "OPERATOR_PISTOL_TEST " in line]
    if len(tags) != 1:
        raise ValueError("expected one pistol response per six-round game")
    tag = tags[0]
    policy, team, target = tag["policy"], tag["team"], tag["target"]
    if (policy not in POLICIES or team not in (0, 1) or game[0]["END"][team]["won"]
            or target not in (0, 3000, 3700) or tag["planned"] < 0):
        raise ValueError("invalid policy, team or proposed buy")
    decisions = [economy_rows.fields(line.split("OPERATOR_BUDGET ", 1)[1])
                 for line in lines if "OPERATOR_BUDGET " in line]
    buys = {b["round"]: b for b in decisions if b["team"] == team}
    reply = buys[2]
    if target:
        baseline = "light" if tag["planned"] else "eco"
        expected = baseline if policy == "reserve" else policy
        if (reply["mode"] != expected or reply.get("targetEach", 0) != (0 if policy == "force" else target)
                or (policy == "reserve" and reply["spent"] != tag["planned"])):
            raise ValueError("pistol policy was not applied")
    elif tag["planned"] or reply["mode"] not in ("force", "full"):
        raise ValueError("changed an ineligible buy")

    def rifles(rnd, who):
        return sum(s["main"] in RIFLES for s in game[rnd-1]["SEAT"] if s["team"] == who)

    wins = [r["END"][team]["won"] for r in game[1:]]
    return dict(map=tag["map"], seed=tag["seed"], level=tag["level"], policy=policy,
                team=team, attack=game[1]["START"][team]["attack"], job=tag["job"], setup=tag["setup"],
                bank=reply["bank"], debt=reply["debt"], eligible=int(target > 0), target=target,
                proposed=tag["planned"], response=reply["mode"], spent=reply["bank"]-game[1]["SHOP"][team]["close"],
                rifles2=rifles(2, team), opposing_rifles2=rifles(2, 1-team), next_mode=buys[3]["mode"],
                rifles3=rifles(3, team), delayed_save=int(buys[3]["mode"] in ("light", "eco")),
                won2=wins[0], won3=wins[1], won4=wins[2], wins234=sum(wins[:3]), wins26=sum(wins))


def group(rows):
    games = {}
    for row in rows:
        key = row["map"], row["level"], row["seed"]
        run = games.setdefault(key, {})
        if row["policy"] in run:
            raise ValueError(f"duplicate {key} {row['policy']}")
        run[row["policy"]] = row
    for key, run in games.items():
        if set(run) != set(POLICIES):
            raise ValueError(f"incomplete comparison {key}")
        # A matching seed alone does not guarantee identical opening conditions.
        fields = ("team", "attack", "job", "setup", "bank", "debt", "target", "proposed")
        same = len({tuple(row[k] for k in fields) for row in run.values()}) == 1
        for row in run.values():
            row["same_opening_fields"] = int(same)
    return games


def read_result(src):
    raw = src.read_bytes()
    enc = "utf-16" if raw.startswith((codecs.BOM_UTF16_LE, codecs.BOM_UTF16_BE)) else "utf-8-sig"
    lines = [line for line in raw.decode(enc, errors="replace").splitlines() if "OPERATOR_" in line]
    return result(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    rows = []
    for path in args.logs:
        files = sorted(path.rglob("*.log")) if path.is_dir() else [path]
        if not files:
            parser.error(f"no logs in {path}")
        for src in files:
            try:
                rows.append(read_result(src))
            except (OSError, ValueError, KeyError) as exc:
                parser.error(f"{src}: {exc}")
    try:
        games = group(rows)
    except ValueError as exc:
        parser.error(str(exc))
    writer = csv.DictWriter(sys.stdout, fieldnames=list(rows[0]), lineterminator="\n")
    writer.writeheader()
    for key in sorted(games):
        writer.writerows(games[key][p] for p in POLICIES)
    for label, sample in (("all", rows), ("same opening fields, eligible",
                                         [r for r in rows if r["same_opening_fields"] and r["eligible"]])):
        for policy in POLICIES:
            arm = [r for r in sample if r["policy"] == policy]
            n = len(arm)
            if n:
                print(f"{label} {policy} n={n} R2 {sum(r['won2'] for r in arm)}/{n} "
                      f"R2-4 {sum(r['wins234'] for r in arm)}/{3*n} "
                      f"R2-6 {sum(r['wins26'] for r in arm)}/{5*n} "
                      f"R3 saves {sum(r['delayed_save'] for r in arm)}/{n}", file=sys.stderr)


if __name__ == "__main__":
    main()

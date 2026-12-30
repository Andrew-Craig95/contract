"""Reads the OPERATOR_ECO rows a server writes with -OperatorEconomy. Checks that every dollar adds up, then reports.

Rows hold teams, seats and gear, no names. Give it server logs only. A saved gun is a fact here, the reason for it is not.
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import re
import statistics

ROW = re.compile(r"OPERATOR_ECO_(START|CARRY|SHOP|SEAT|TIMES|KEEP|END) (.*)")
PRICE = {"P250": 300, "Revolver": 600, "Deagle": 700, "MAC-10": 1050, "UMP-45": 1200, "MP5": 1400, "P90": 2350,
         "G36C": 2000, "AK-47": 2700, "M4A1": 2900, "FAL": 3100, "M249": 4000, "Scout": 1700}
CAP = 40000


def fields(text):
    return {k: int(v) if re.fullmatch(r"-?\d+", v) else float(v) if re.fullmatch(r"-?\d+\.\d+", v) else v
            for k, v in re.findall(r"(\w+)=(\S+)", text)}


def gear(row):
    """Everything a player holds that decides what they have to buy next."""
    return tuple(row[k] for k in ("main", "side", "armour", "helmet", "kit", "nades"))


def value(row):
    """Shop price of the guns, plus armour by what is left of it. The free pistols count for nothing."""
    return PRICE.get(row["main"], 0) + PRICE.get(row["side"], 0) + row["armour"]*7 + 300*row["helmet"]


def rounds(lines):
    """Whole rounds only: a round missing any row is dropped."""
    found, now = [], None
    for line in lines:
        m = ROW.search(line)
        if not m:
            continue
        kind, row = m[1], fields(m[2])
        if kind == "START" and (now is None or row["round"] != now["n"]):
            now = dict(n=row["round"], START={}, SHOP={}, END={}, CARRY=[], SEAT=[], KEEP=[], TIMES=None)
        if now is None or row["round"] != now["n"]:
            now = None
            continue
        if kind == "TIMES":
            now[kind] = row
        elif kind in ("START", "SHOP", "END"):
            now[kind][row["team"]] = row
            if kind == "END" and len(now[kind]) == 2:
                if len(now["START"]) == len(now["SHOP"]) == 2 and now["SEAT"] and now["TIMES"]:
                    found.append(now)
                now = None
        else:
            now[kind].append(row)
    return found


def problems(game):
    """Every way the money or the gear fails to add up."""
    bad, last = [], None
    for r in game:
        for t in (0, 1):
            start, shop, end = r["START"][t], r["SHOP"][t], r["END"][t]
            seats = [s for s in r["SEAT"] if s["team"] == t]
            spent = sum(s["gun"]+s["plate"]+s["utility"] for s in seats)
            if shop["open"]-shop["perk"]-spent != shop["close"]:
                bad.append(f"round {r['n']} team {t}: shop {shop['open']} - {shop['perk']} - {spent} is not {shop['close']}")
            if shop["services"] == 0 and start["bank"]-shop["org"] != shop["open"]:
                bad.append(f"round {r['n']} team {t}: planning {start['bank']} - {shop['org']} is not {shop['open']}")
            if min(CAP, shop["close"]+end["income"]+end["pay"])-end["owed"] != end["bank"]:
                bad.append(f"round {r['n']} team {t}: settlement does not reach {end['bank']}")
            if last and last["n"]+1 == r["n"] and last["END"][t]["carries"]:
                if last["END"][t]["bank"] != start["bank"] and start["bank"] != 20000:
                    bad.append(f"round {r['n']} team {t}: bank changed between rounds")
                kept = Counter(gear(k) for k in last["KEEP"] if k["team"] == t)
                have = Counter(gear(c) for c in r["CARRY"] if c["team"] == t)
                if kept-have:
                    bad.append(f"round {r['n']} team {t}: gear changed between rounds")
        last = r
    return bad


def report(games):
    every = [r for g in games for r in g]
    rate = lambda a, b: f"{100*a/b:.0f}% ({a}/{b})" if b else "n/a"
    mean = lambda v: f"${statistics.mean(v):,.0f}" if v else "n/a"
    print(f"{len(games)} games, {len(every)} rounds")
    for won, label in ((1, "Winners"), (0, "Losers")):
        sides = [(r, t) for r in every for t in (0, 1) if r["END"][t]["won"] == won and r["END"][t]["carries"]]
        keeps = [[k for k in r["KEEP"] if k["team"] == t] for r, t in sides]
        print(f"{label} carrying into another round: anyone alive {rate(sum(bool(k) for k in keeps), len(keeps))},",
              f"a main gun {rate(sum(any(x['main'] != '-' for x in k) for k in keeps), len(keeps))},",
              f"mean value {mean([sum(map(value, k)) for k in keeps])}")
    groups = defaultdict(list)
    for r in every:
        for t in (0, 1):
            shop, streak = r["SHOP"][t], r["START"][t]["streak"]
            name = "save rule fired" if shop["held"] else "poor after a loss, rule silent" if streak and shop["share"] < 1700 else "after a loss" if streak else "other"
            groups[name].append((r, t))
    print("What each team spent, and what it had left")
    for name, rows in sorted(groups.items()):
        seats = [[s for s in r["SEAT"] if s["team"] == t] for r, t in rows]
        total = lambda key: [sum(s[key] for s in x) for x in seats]
        cash = sum(max(0, r["SHOP"][t]["open"]-r["SHOP"][t]["perk"]) for r, t in rows)
        spent = [sum(v) for v in zip(total("gun"), total("plate"), total("utility"))]
        print(f"  {name:32}{len(rows):4}  guns {mean(total('gun'))}  armour {mean(total('plate'))}  utility {mean(total('utility'))}",
              f" left {mean([r['SHOP'][t]['close'] for r, t in rows])}  spent {100*sum(spent)/cash if cash else 0:.0f}% of the cash")
    print("Clauses that pay for time passing")
    for clause in ("Untouched", "Closed_Doors"):
        for side in (1, 0):
            rows = [(r, t) for r in every for t in (0, 1) if r["END"][t]["clause"] == clause and r["START"][t]["attack"] == side]
            if rows:
                print(f"  {'attack' if side else 'defence'} {clause}: paid {rate(sum(r['END'][t]['done'] for r, t in rows), len(rows))}")
    late = lambda key, limit: rate(sum(r["TIMES"][key] < 0 or r["TIMES"][key] > limit for r in every), len(every))
    print(f"First sighting after 12 s {late('contact', 12)}. First attacker on a site after 20 s or never {late('site', 20)}")
    for side, name in ((1, "attackers"), (0, "defenders")):
        def lost(r):
            return r["TIMES"][f"down{r['TIMES']['attack'] if side else 1-r['TIMES']['attack']}"]
        print(f"  {name} still whole at 12 s {rate(sum(lost(r) < 0 or lost(r) > 12 for r in every), len(every))}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    files = set()
    for source in parser.parse_args().logs:
        files.update(source.rglob("*.log") if source.is_dir() else [source])
    games, bad = [], []
    for path in sorted(files):
        with path.open(encoding="utf-8-sig", errors="replace") as f:
            game = rounds(f)
        if game:
            games.append(game)
            bad += problems(game)
    if not games:
        raise SystemExit("No economy rows. Run the server with -OperatorEconomy.")
    if bad:
        print(*bad[:20], sep="\n")
        raise SystemExit(f"{len(bad)} rows do not add up")
    print("Money and gear add up in every round")
    report(games)


if __name__ == "__main__":
    main()

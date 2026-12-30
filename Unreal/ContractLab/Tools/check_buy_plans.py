"""Check five-seat trial server logs from -OperatorSimBudget -OperatorEconomy."""
import argparse
from collections import Counter
from pathlib import Path

import economy_rows


def check(lines, rounds=12, reserve=False):
    floors, skipped = {}, {}
    decisions, telemetry = {}, []
    for line in lines:
        if "OPERATOR_ECO_" in line:
            telemetry.append(line)
        if "OPERATOR_RESERVE " in line:
            row = economy_rows.fields(line.split("OPERATOR_RESERVE ", 1)[1])
            key = row["round"], row["team"]
            if key in floors:
                raise ValueError(f"duplicate reserve {key}")
            floors[key] = row["floor"]
        if "OPERATOR_RESERVE_SKIP " in line:
            row = economy_rows.fields(line.split("OPERATOR_RESERVE_SKIP ", 1)[1])
            key = row["round"], row["team"], row["kind"]
            if key in skipped:
                raise ValueError(f"duplicate blocked expense {key}")
            skipped[key] = row
        if "OPERATOR_BUDGET " in line:
            row = economy_rows.fields(line.split("OPERATOR_BUDGET ", 1)[1])
            key = row["round"], row["team"]
            if key in decisions:
                raise ValueError(f"duplicate decision {key}")
            decisions[key] = row

    game = economy_rows.rounds(telemetry)
    if [r["n"] for r in game] != list(range(1, rounds+1)) or len(decisions) != 2*rounds:
        raise ValueError(f"expected {rounds} rounds, found {len(game)} and {len(decisions)} decisions")
    if (reserve or floors or skipped) and floors.keys() != decisions.keys():
        raise ValueError("missing or unexpected reserve records")
    problems = economy_rows.problems(game)
    if problems:
        raise ValueError(problems[0])

    counts = Counter()
    score, losses, previous = [0, 0], [0, 0], [False, False]
    for actual in game:
        rnd = actual["n"]
        if rnd == 7:
            losses = [0, 0]
        if sorted(actual["END"][t]["won"] for t in (0, 1)) != [0, 1]:
            raise ValueError("expected one round winner")
        for team in (0, 1):
            key = rnd, team
            fields = decisions[key]
            mode = fields["mode"]
            if mode not in ("full", "force", "light", "eco"):
                raise ValueError(f"unknown mode at {key}")
            protected = mode in ("light", "eco")
            shop = actual["SHOP"][team]
            end = actual["END"][team]
            seats = [s["seat"] for s in actual["SEAT"] if s["team"] == team and s["bot"]]
            if sorted(seats) != list(range(5)):
                raise ValueError(f"expected five bot seats at {key}")
            if fields["bank"] != shop["open"]-shop["perk"] or shop["held"] != 5*int(protected):
                raise ValueError(f"trial and economy logs disagree at {key}")
            if floors:
                last = decisions.get((rnd-1, team), {})
                target = 5*last.get("targetEach", 0) if previous[team] and losses[team] else 0
                if floors[key] != target or (target and fields["bank"] < target):
                    raise ValueError(f"wrong reserve or shortfall at {key}")
                start = actual["START"][team]["bank"]
                service = start-shop["open"]-shop["org"]
                if service < 0 or bool(service) != bool(shop["services"]):
                    raise ValueError(f"inconsistent service spend at {key}")
                for kind, before, paid in (("service", start, service),
                                           ("org", start-service, shop["org"]),
                                           ("perk", shop["open"], shop["perk"])):
                    block = skipped.pop((*key, kind), None)
                    if block is None:
                        continue
                    if (not target or paid or block["bank"] != before or
                            not 0 < block["price"] <= before or before-block["price"] >= target):
                        raise ValueError(f"invalid blocked {kind} at {key}")
                    counts[f"blocked_{kind}"] += 1
                if target:
                    counts["reserved"] += 1
                    counts["reserved_rifles"] += sum(
                        s["team"] == team and s["main"] in ("G36C", "AK-47", "M4A1", "FAL", "M249", "Scout")
                        for s in actual["SEAT"])
            if protected:
                if (previous[team] or rnd in (1, 6, 7, 12, rounds) or not losses[team]
                        or score[team] >= 7 or score[1-team] >= 6):
                    raise ValueError(f"bad save timing at {key}")
                spent = fields["spent"]
                income = min(13000, 9000+2000*losses[team])
                expected = max(0, min(40000, fields["bank"]-spent+income)-fields["debt"])//5
                if (spent != fields["planned"] or not 0 <= spent <= fields["limit"] <= fields["bank"]
                        or fields["refused"] or (spent == 0) != (mode == "eco")
                        or fields["nextEach"] != expected or expected < fields["targetEach"]
                        or fields["targetEach"] not in (3000, 3700)
                        or fields["bank"]-spent != shop["close"]):
                    raise ValueError(f"bad spending or projection at {key}")
                counts["protected"] += 1
                counts["protected_won"] += end["won"]
                if not end["won"]:
                    if end["owed"] != fields["debt"] or end["bank"] < 5*expected:
                        raise ValueError(f"settlement below projection at {key}")
                    following = game[rnd]["SHOP"][team]
                    available = following["open"]-following["perk"]
                    counts["protected_losses"] += 1
                    counts["lost_then_won"] += game[rnd]["END"][team]["won"]
                    counts["still_funded_after_planning"] += available >= 5*fields["targetEach"]
                    counts["ak_cash_after_planning"] += available >= 18500
                    counts["g36_cash_after_planning"] += available >= 15000
            previous[team] = protected
            counts[mode] += 1
            losses[team] = 0 if end["won"] else losses[team]+1
        for team in (0, 1):
            score[team] += actual["END"][team]["won"]
    if skipped:
        raise ValueError("unexpected blocked expense")
    return counts


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--rounds", type=int, choices=range(1, 13), default=12)
    parser.add_argument("--reserve", action="store_true", help="require -OperatorSimReserve on every game")
    args = parser.parse_args()
    files = set()
    for src in args.logs:
        files.update(src.rglob("*.log") if src.is_dir() else [src])
    if not files:
        parser.error("No server logs")
    total = Counter()
    for log in sorted({p.resolve() for p in files}):
        with log.open("rb") as f:
            encoding = "utf-16" if f.read(2) in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig"
        try:
            with log.open(encoding=encoding, errors="replace") as f:
                total.update(check(f, args.rounds, args.reserve))
        except (KeyError, ValueError) as exc:
            parser.error(f"{log.name} failed validation ({exc})")
    print("Validated decisions", dict(sorted(total.items())))
    if not total["protected"]:
        print("No protected buys exercised in these games.")

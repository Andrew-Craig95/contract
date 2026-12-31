"""Read the existing five-seat economy CSVs or compare clean bot-only server log directories."""
import argparse
import csv
from collections import Counter
from pathlib import Path

import economy_rows as eco

RIFLES = {"G36C", "AK-47", "M4A1", "FAL", "M249", "Scout"}


def gap(main, armour, helmet):
    """New money needed for a basic rifle and full armour under PriceFor and TryBotBudget."""
    return (0 if main in RIFLES else 2000) + (0 if int(armour) == 100 else 700) + (0 if int(helmet) else 300)


def rows(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        yield from csv.DictReader(stream)


def historical(folder, variant):
    outcomes = {(r["map"],r["seed"],int(r["round"])): r["why"]
                for r in rows(folder / (variant + "_rounds.csv"))}
    seats = {}
    for row in rows(folder / (variant + "_seat_rounds.csv")):
        key = row["map"], row["seed"], row["team"], int(row["round"]), int(row["seat"])
        if key in seats or row["variant"] != variant:
            raise ValueError("duplicate or mixed seats")
        seats[key] = row
    stats = [Counter(), Counter()]
    seen = set()
    for team in rows(folder / (variant + "_team_rounds.csv")):
        m, seed, t, n = team["map"], team["seed"], team["team"], int(team["round"])
        key = m, seed, t, n
        if key in seen or team["variant"] != variant:
            raise ValueError("duplicate or mixed teams")
        seen.add(key)
        if team["beyond_match"] != "0" or team["next_in_match"] != "1" or n % 6 == 0:
            continue
        kept = []
        for seat in range(5):
            here, after = seats[key + (seat,)], seats[m, seed, t, n+1, seat]
            if here["survived"] == "1":
                if any(here["kept_"+k] != after["carried_"+k] for k in ("main", "pistol", "armour", "helmet")):
                    raise ValueError(f"gear changed at {key}, seat {seat}")
                kept.append(here)
        mains = [s for s in kept if s["kept_main"] != "-"]
        if len(mains) != int(team["kept_mains"]) or len(kept) != int(team["survivors"]):
            raise ValueError(f"inconsistent survivors at {key}")
        rifle_count = sum(s["kept_main"] in RIFLES for s in kept)
        # Hold planning fixed. This is a pooled purchasing-power ceiling, not actual spending.
        budget = int(team["next_shop_cash"])
        due = 3000*(5-len(kept)) + sum(gap(s["kept_main"], s["kept_armour"], s["kept_helmet"]) for s in kept)
        bomb = outcomes[m,seed,n].endswith("blown up")
        stats[int(team["won"])].update(blasts=bomb, blast_survival=bomb and bool(kept), rounds=1, survive=bool(kept), main=bool(mains), rifles=rifle_count,
            rifle=bool(rifle_count), unlocked=due <= budget < 15000,
            rifle_decisive=due <= budget < due+2000*rifle_count, deficit=budget < due)
    if not seen or len(seats) != 5*len(seen):
        raise ValueError("expected five seats per team round")
    return stats


def post_plant_shop(stats, outcome, attack, kept, following):
    """Follow the winning team across the break. No halftime or post-match shops."""
    def seats(kind):
        rows = [s for s in following[kind] if s["team"] == attack]
        by_seat = {s["seat"]: s for s in rows}
        if len(rows) != 5 or set(by_seat) != set(range(5)):
            raise ValueError("expected five distinct attacker seats")
        return by_seat

    carry, bought = seats("CARRY"), seats("SEAT")
    if len({s["seat"] for s in kept}) != len(kept) or any(
            eco.gear(s) != eco.gear(carry[s["seat"]]) for s in kept):
        raise ValueError("attacker inventory changed before the next shop")
    stats[outcome] += 1
    stats[outcome+"_alive"] += len(kept)
    stats[outcome+"_mains"] += sum(s["main"] != "-" for s in kept)
    stats[outcome+"_offset"] += sum(3000-gap(s["main"],s["armour"],s["helmet"]) for s in kept)
    stats[outcome+"_bank"] += following["START"][attack]["bank"]
    stats[outcome+"_spend"] += sum(s["gun"]+s["plate"]+s["utility"] for s in bought.values())
    stats[outcome+"_rifles"] += sum(s["main"] in RIFLES for s in bought.values())
    stats[outcome+"_wins"] += following["END"][attack]["won"]


def read_game(path):
    lines = path.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    runs = [eco.fields(line.split("OPERATOR_RETREAT_RUN ", 1)[1]) for line in lines if "OPERATOR_RETREAT_RUN " in line]
    if len(runs) != 1 or runs[0]["active"] not in (0, 1):
        raise ValueError("expected one ordinary bomb experiment per log")
    active, total = runs[0]["active"], runs[0]["rounds"]
    rounds = eco.rounds(lines)
    if not 1 <= total <= 12 or [r["n"] for r in rounds] != list(range(1, total+1)) or eco.problems(rounds):
        raise ValueError("incomplete or inconsistent economy")
    if not any(f"OPERATOR_SIM rounds={total} " in line for line in lines):
        raise ValueError("missing simulation result")
    rules = runs[0].get("rules", 1)
    posts, stick = runs[0].get("posts", 0), runs[0].get("stick", 0)
    if posts not in (0,1) or stick not in (0,1) or active+posts+stick > 1 or (rules < 3 and (posts or stick)):
        raise ValueError("mixed post-plant trials")
    if rules not in (1, 2, 3):
        raise ValueError("unknown post-plant rules")
    opportunities, windows, blasts, secured = {}, {}, {}, {}
    plants, holds, assigned, reached = {}, Counter(), set(), set()
    for line in lines:
        if "OPERATOR_RETREAT_PLANT " in line:
            plant = eco.fields(line.split("OPERATOR_RETREAT_PLANT ", 1)[1])
            n = plant["round"]
            if (not 1 <= n <= total or n in plants or not 1 <= plant["attack"] <= 5
                    or not 1 <= plant["defence"] <= 5):
                raise ValueError("bad plant")
            plants[n] = plant
        for kind in ("HOLD", "POST", "POST_REACHED"):
            token = "OPERATOR_RETREAT_" + kind + " "
            if token not in line:
                continue
            row = eco.fields(line.split(token, 1)[1])
            key = n, seat = row["round"], row["seat"]
            if n not in plants or not 0 <= seat < 5:
                raise ValueError("action outside a plant")
            if kind == "HOLD":
                if row["viable"] not in (0,1):
                    raise ValueError("bad defuse timing")
                holds[n] += row["viable"]
            elif kind == "POST":
                if not posts or key in assigned or not 0 <= row["route"] <= 1600:
                    raise ValueError("bad guard assignment")
                assigned.add(key)
            elif key not in assigned:
                raise ValueError("unknown guard arrived")
            else:
                reached.add(key)
        if "OPERATOR_RETREAT_SECURED " in line:
            site = eco.fields(line.split("OPERATOR_RETREAT_SECURED ", 1)[1])
            n = site["round"]
            if (rules < 2 or n in secured or not 1 <= n <= total or site["site"] not in (0, 1)
                    or not 0 <= site["attack"] <= 5 or site["pay"] <= 0):
                raise ValueError("invalid secured site")
            secured[n] = site
        if "OPERATOR_RETREAT_BLAST " in line:
            blast = eco.fields(line.split("OPERATOR_RETREAT_BLAST ", 1)[1])
            if blast["round"] in blasts or not 1 <= blast["round"] <= total:
                raise ValueError("bad blast record")
            blasts[blast["round"]] = blast
        if "OPERATOR_RETREAT_WINDOW " in line:
            window = eco.fields(line.split("OPERATOR_RETREAT_WINDOW ", 1)[1])
            if window["round"] in windows or not 0 < window["round"] < total or window["round"] == 6:
                raise ValueError("bad window")
            windows[window["round"]] = window["defenders"]
        if "OPERATOR_RETREAT " not in line:
            continue
        event = eco.fields(line.split("OPERATOR_RETREAT ", 1)[1])
        n, t, seat = event["round"], event["team"], event["seat"]
        if not (0 < n < total and n != 6 and 0 <= seat < 5 and event["active"] == active
                and t == int(n <= 6) and 0 <= event["left"] <= 5 and event["inside"] in (0,1)
                and event["exit"] in (0,1) and seat not in opportunities.get(n, {})):
            raise ValueError("invalid or duplicate retreat observation")
        opportunities.setdefault(n, {})[seat] = event
    if any(n not in windows for n in opportunities) or any(len(opportunities.get(n, {})) != count for n,count in windows.items()):
        raise ValueError("missing defender observation")
    wins = [0, 0]
    stats = Counter(games=1, rules=rules, posts=posts, stick=stick, empty=sum(count == 0 for count in windows.values()))
    if rules == 3 and (set(secured) | set(blasts) | set(windows)) - set(plants):
        raise ValueError("plant missing from trace")
    for r in rounds:
        n = r["n"]
        if len(r["SEAT"]) != 10 or any(s["bot"] != 1 for s in r["SEAT"]):
            raise ValueError("expected ten bots")
        if sum(r["END"][t]["won"] for t in (0,1)) != 1:
            raise ValueError("missing round winner")
        winner = r["END"][1]["won"]
        if max(wins)<7:
            stats["rounds"] += 1
            stats["attack_wins"] += winner == int(n>6)
            if n in plants:
                defused = winner != int(n>6)
                if defused and not holds[n]:
                    raise ValueError("defuse without a viable hold")
                if not defused and n not in secured and n not in blasts:
                    raise ValueError("missing attacker plant result")
                stats.update(plants=1, initial_defenders=plants[n]["defence"], defused=defused,
                             attempted=n in holds, viable=holds[n]>0, starts=holds[n],
                             assigned=sum(i==n for i,_ in assigned), reached=sum(i==n for i,_ in reached),
                             plant_secured=n in secured, plant_blast=n in blasts)
        wins[winner] += 1
        if n < total and n != 6 and max(wins) < 7:
            following = rounds[n]
            stats.update(transitions=1, converted=following["END"][winner]["won"])
            for t in (0, 1):
                side = "winner" if t == winner else "loser"
                stats[side+"_ready"] += sum(s["main"] in RIFLES and s["armour"] == 100 and s["helmet"] == 1
                                            for s in following["SEAT"] if s["team"] == t)
        if n in windows and n not in blasts and n not in secured:
            raise ValueError("retreat window without a plant outcome")
        if n in secured or n in blasts:
            attack = int(n > 6)
            kept = [s for s in r["KEEP"] if s["team"] == attack]
            if winner != attack:
                raise ValueError("planted outcome without attacker win")
            if n in secured:
                if (n in blasts or len(kept) != len(r["KEEP"]) or len(kept) != secured[n]["attack"]
                        or r["END"][attack]["pay"] != secured[n]["pay"]):
                    raise ValueError("secured site disagrees with survivors, payout or blast")
            if n < total and n != 6 and max(wins) < 7:
                if not r["END"][attack]["carries"]:
                    raise ValueError("expected attack inventory to carry")
                post_plant_shop(stats, "secured" if n in secured else "exploded", attack, kept, rounds[n])
        if n in blasts and n < total and n != 6 and max(wins) < 7:
            stats["detonations"] += 1
            for side, team in (("attack", int(n>6)), ("defence", int(n<=6))):
                before = blasts[n][side]
                after = sum(s["team"] == team for s in r["KEEP"])
                if not 0 <= after <= before <= 5:
                    raise ValueError("inconsistent blast counts")
                stats[side+"_present"] += before
                stats[side+"_lost"] += before-after
        if n not in opportunities:
            continue
        defence = int(n <= 6)
        if max(wins)>=7 or winner == defence or not r["END"][defence]["carries"]:
            raise ValueError("retreat during a winnable or non-carrying round")
        def by_seat(items):
            return {s["seat"]: s for s in items if s["team"] == defence}
        keep, carry = by_seat(r["KEEP"]), by_seat(rounds[n]["CARRY"])
        if len(carry)!=5 or any(i not in opportunities[n] or eco.gear(s)!=eco.gear(carry[i]) for i,s in keep.items()):
            raise ValueError("survivors disagree with decisions or next loadout")
        stats.update(windows=1, next_wins=rounds[n]["END"][defence]["won"])
        for i, event in opportunities[n].items():
            group = "inside" if event["inside"] else "outside"
            stats[group] += 1
            stats["no_route"] += not event["exit"]
            stats[group+"_alive"] += i in keep
            stats["main_at_risk"] += event["main"] != "-"
            stats["same_main"] += i in keep and event["main"] != "-" and event["main"] == carry[i]["main"]
            if i in keep:
                s = carry[i]
                stats["offset"] += 3000-gap(s["main"],s["armour"],s["helmet"])
    return active, stats


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--csv", type=Path, help="claude/economy-data folder")
    group.add_argument("--logs", nargs="+", type=Path, help="SimulateMatch output directories")
    args = parser.parse_args()
    if args.csv:
        for variant in ("control", "trial", "reserve"):
            for label, s in zip(("loss","win"), historical(args.csv,variant)):
                print(f"{variant} {label}, {s['rounds']} transitions: survivor {s['survive']}, main {s['main']}, "
                      f"rifle {s['rifle']}, survived detonation {s['blast_survival']}/{s['blasts']}, basic buy unlocked by gear {s['unlocked']}, rifles needed for {s['rifle_decisive']}")
        return
    totals = {}
    seen = set()
    for folder in args.logs:
        files = sorted(folder.glob("game*.log"))
        if not files:
            parser.error(f"no simulation logs in {folder}")
        for path in files:
            if path.resolve() in seen:
                parser.error(f"repeated log {path}")
            seen.add(path.resolve())
            try:
                active, s = read_game(path)
            except (ValueError, KeyError, IndexError) as exc:
                parser.error(f"{path}: {exc}")
            trial = "posts" if s["posts"] else "stick" if s["stick"] else "retreat" if active else "control"
            totals.setdefault((s["rules"], trial), Counter()).update(s)
    for (rules, trial), s in sorted(totals.items()):
        label = f"v{rules} {trial}"
        print(f"{label} {s['games']} games, {s['windows']} opportunities in {s['rounds']} in-match rounds, {s['empty']} windows with nobody left")
        print(f"  attacker wins {s['attack_wins']}/{s['rounds']}, repeat winners {s['converted']}/{s['transitions']}, "
              f"next rifle + full armour seats per {5*s['transitions']}: winners {s['winner_ready']}, losers {s['loser_ready']}")
        if s["plants"]:
            print(f"  {s['plants']} plants, mean defenders alive {s['initial_defenders']/s['plants']:.1f}, "
                  f"secured {s['plant_secured']}, natural blasts {s['plant_blast']}, defused {s['defused']}")
            print(f"  attempted on {s['attempted']} plants, viable on {s['viable']} ({s['starts']} viable starts), "
                  f"guards reached {s['reached']}/{s['assigned']}")
        if s["detonations"]:
            print(f"  {s['detonations']} detonations with carry, lost at blast: "
                  f"attackers {s['attack_lost']}/{s['attack_present']}, defenders {s['defence_lost']}/{s['defence_present']}")
        for outcome in ("secured", "exploded"):
            count = s[outcome]
            if count:
                print(f"  {count} {outcome} with carry, attackers kept {s[outcome+'_mains']} mains across "
                      f"{s[outcome+'_alive']} survivors, basic kit offset ${s[outcome+'_offset']/count:.0f}/team. "
                      f"Next round: bank ${s[outcome+'_bank']/count:.0f}, player spend ${s[outcome+'_spend']/count:.0f}, "
                      f"{s[outcome+'_rifles']/count:.1f} rifles, wins {s[outcome+'_wins']}/{count}")
        if s["windows"]:
            print(f"  survived inside {s['inside_alive']}/{s['inside']}, outside {s['outside_alive']}/{s['outside']}, "
                  f"no route {s['no_route']}, same main carried {s['same_main']}/{s['main_at_risk']}, "
                  f"basic kit offset per opportunity ${s['offset']/s['windows']:.0f}, next wins {s['next_wins']}/{s['windows']}")


if __name__ == "__main__":
    main()

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"Tools"))
from check_buy_plans import check
from weapon_audit import audit, load
from economy_rows_test import AK, BARE, rows


def example():
    first = rows(1, end=(15500, 9500))
    second = rows(2, (15500, 9500), end=(27000, 18500), carry=AK)
    third = rows(3, (27000, 18500), end=(38500, 28000), carry=AK)
    for n, line in enumerate(second):
        if "team=1" in line:
            second[n] = (line.replace("plate=700", "plate=400").replace("held=0", "held=5")
                         .replace("close=6000", "close=7500").replace("pay=9000", "pay=11000"))
    third = [line.replace("pay=9000", "pay=13000") for line in third]
    lines = first+second+third
    for rnd, banks in enumerate(((4000, 4000), (15500, 9500), (27000, 18500)), 1):
        for team, bank in enumerate(banks):
            mode = "force"
            if rnd == 2 and team == 1:
                mode = "light limit=2000 planned=2000 spent=2000 targetEach=3700 nextEach=3700 refused=0"
            lines.append(f"OPERATOR_BUDGET round={rnd} team={team} bank={bank} debt=0 mode={mode}")
    return lines


def pistol_game(policy):
    """Six complete rounds. Team 1 loses each round in this fixture."""
    lines = []
    start = (4000, 4000)
    for rnd in range(1, 7):
        cost = ({"reserve": 400, "force": 1700, "eco": 0}[policy] if rnd == 2 else 700)
        pay = min(13000, 7000+2000*rnd)
        end = (min(40000, start[0]-3500+15000), min(40000, start[1]-cost*5+pay))
        held = rnd == 2 and policy != "force"
        for line in rows(rnd, start, end=end, **({"carry": AK} if rnd > 1 else {})):
            if "team=1" in line:
                line = (line.replace("plate=700", f"plate={cost}").replace("pay=9000", f"pay={pay}")
                        .replace(f"close={start[1]-3500}", f"close={start[1]-cost*5}")
                        .replace("held=0", f"held={5 if held else 0}"))
            lines.append(line)
        for team, bank in enumerate(start):
            floor = 18500 if rnd == 3 and team == 1 and policy != "force" else 0
            lines.append(f"OPERATOR_RESERVE round={rnd} team={team} floor={floor}")
            mode = "force"
            if team and held:
                mode = ("light" if cost else "eco")+f" limit={cost*5} planned={cost*5} spent={cost*5}"
                mode += f" targetEach=3700 nextEach={end[1]//5} refused=0"
            lines.append(f"OPERATOR_BUDGET round={rnd} team={team} bank={bank} debt=0 mode={mode}")
        start = end
    lines.append(f"OPERATOR_PISTOL_TEST map=Arena seed=9101 level=2 policy={policy} team=1 "
                 "target=3700 planned=2000 job=3 setup=4")
    return lines


class BuyTools(unittest.TestCase):
    def test_weapons(self):
        data = {r["gun"]: r for r in audit(load())}
        self.assertEqual(len(data), 15)
        self.assertEqual(data["UMP"]["with_vest"], 1900)
        self.assertEqual(data["UMP"]["vest_ms_30"], 621)
        self.assertEqual(data["AK"]["helmet_limit_m"], 42.61)
        self.assertEqual(data["M4"]["helmet_limit_m"], "never")
        self.assertEqual(data["FAL"]["helmet_limit_m"], "all")
        self.assertGreater(data["Scout"]["hip_cm_30"], data["Scout"]["still_cm_30"])

    def test_settlement_and_next_planning(self):
        lines = example()
        counts = check(lines, 3)
        self.assertEqual(counts["protected_losses"], 1)
        self.assertEqual(counts["still_funded_after_planning"], 1)
        proof = [f"OPERATOR_RESERVE round={r} team={t} floor={18500 if (r,t)==(3,1) else 0}"
                 for r in range(1, 4) for t in range(2)]
        self.assertEqual(check(lines+proof, 3, reserve=True)["reserved"], 1)
        # New team spending in the following shop consumes the reserve.
        for idx, line in enumerate(lines):
            if "round=3 team=1" in line:
                lines[idx] = (line.replace("open=18500 close=15000", "open=15500 close=12000")
                              .replace("org=0", "org=3000").replace("bank=28000", "bank=25000"))
                if "OPERATOR_BUDGET" in line:
                    lines[idx] = line.replace("bank=18500", "bank=15500")
        self.assertEqual(check(lines, 3)["still_funded_after_planning"], 0)
        with self.assertRaisesRegex(ValueError, "shortfall"):
            check(lines+proof, 3, reserve=True)

    def test_reserve(self):
        lines = example()
        with self.assertRaises(ValueError):
            check(lines, 3, reserve=True)
        for rnd in range(1, 4):
            for team in range(2):
                floor = 18500 if (rnd, team) == (3, 1) else 0
                lines.append(f"OPERATOR_RESERVE round={rnd} team={team} floor={floor}")
        for kind in ("service", "org", "perk"):
            lines.append(f"OPERATOR_RESERVE_SKIP round=3 team=1 kind={kind} bank=18500 price=3000")
        counts = check(lines, 3, reserve=True)
        self.assertEqual(counts["reserved"], 1)
        for kind in ("service", "org", "perk"):
            self.assertEqual(counts["blocked_"+kind], 1)
        for bad in (lines[:-4]+lines[-3:], lines+lines[-1:], lines+lines[-4:-3],
                    [x.replace("floor=18500", "floor=15000") for x in lines],
                    [x.replace("price=3000", "price=0") for x in lines],
                    [x.replace("kind=org", "kind=other") for x in lines]):
            with self.assertRaises(ValueError):
                check(bad, 3)

    def test_pistol_encodings(self):
        from tempfile import TemporaryDirectory
        from pistol_results import read_result
        with TemporaryDirectory() as folder:
            log = Path(folder)/"game.log"
            for enc in ("utf-16", "utf-8", "utf-8-sig"):
                log.write_text("\n".join(pistol_game("force")), encoding=enc)
                self.assertEqual(read_result(log)["response"], "force")

    def test_pistol_report(self):
        from pistol_results import group, result
        copies = [result(pistol_game(p)) for p in ("reserve", "force", "eco")]
        self.assertEqual([r["spent"] for r in copies], [2000, 8500, 0])
        self.assertEqual([r["response"] for r in copies], ["light", "force", "eco"])
        lines = pistol_game("reserve")
        tag = lines.pop()
        for bad in ([], [tag, tag], [tag.replace("reserve", "force")], [tag.replace("team=1", "team=0")]):
            with self.assertRaises(ValueError):
                result(lines+bad)
        self.assertEqual(len(group(copies)), 1)
        self.assertEqual(copies[0]["same_opening_fields"], 1)
        copies[1]["bank"] -= 500
        group(copies)
        self.assertEqual(copies[0]["same_opening_fields"], 0)
        for bad in (copies[:-1], copies+copies[:1]):
            with self.assertRaises(ValueError):
                group(bad)

    def test_opening_replay(self):
        from tempfile import TemporaryDirectory
        from replay_pistols import compare
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            vals = [1, 9101, 2, 0]
            for bank in (15500, 9500):
                vals += [bank, 0, 0, 8, 16, 24, 0, 3]+[255, 0, 0, 0, 0, 0, 0, 0, 0]*5
            state = ".".join(map(str, vals))
            tag = "OPERATOR_PISTOL_BOUNDARY map=Operator_Arena seed=9101 level=2 state="+state
            carry = []
            meta = [tag+" loaded=1", "OPERATOR_ROUTE round=2 job=3 setup=4"]
            for t in range(2):
                for i in range(5):
                    meta.append(f"OPERATOR_REPLAY_SPAWN team={t} seat={i} x={i}")
                    meta.append(f"OPERATOR_REPLAY_PLAN team={t} bot={i} lane=0")
                    if t or i:
                        carry.append(f"OPERATOR_ECO_CARRY round=2 team={t} seat={i} {BARE}")
            for policy in ("reserve", "force", "eco"):
                lines = [s.replace("map=Arena", "map=Operator_Arena") for s in pistol_game(policy)]
                lines = [s.replace("streak=0", "streak=1") if "START round=2 team=1" in s else s for s in lines]
                cut = next(i for i, line in enumerate(lines) if "round=2 " in line)
                (folder/"capture.log").write_text("\n".join(lines[:cut]+[tag+" loaded=0"]))
                (folder/(policy+".log")).write_text("\n".join(meta+lines[cut:cut+2]+carry+lines[cut+2:]))
            output = compare(folder, "Arena", 9101)
            self.assertEqual([row["response"] for row in output], ["light", "force", "eco"])
            log = folder/"force.log"
            original = log.read_text()
            for src, dst in (("x=1", "x=3"), ("lane=0", "lane=2"), ("state=1.9101", "state=1.9102"),
                             ("seat=3 bot=1 open=800 left=100", "seat=3 bot=1 open=800 left=500"),
                             ("seat=2 bot=1 open=800", "seat=2 bot=1 open=600"),
                             ("round=2 team=0 seat=1 main=-", "round=2 team=0 seat=1 main=G36C")):
                self.assertIn(src, original)
                log.write_text(original.replace(src, dst, 1))
                with self.assertRaises(ValueError):
                    compare(folder, "Arena", 9101)

    def test_rejection(self):
        lines = example()
        for bad in (lines[:-1], lines+lines, [x.replace("spent=2000", "spent=2001") for x in lines],
                    [x.replace("refused=0", "refused=1") for x in lines],
                    [x.replace("nextEach=3700", "nextEach=3800") for x in lines]):
            with self.assertRaises(ValueError):
                check(bad, 3)


if __name__ == "__main__":
    unittest.main()

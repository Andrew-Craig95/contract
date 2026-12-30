from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"Tools"))
from check_buy_plans import check
from weapon_audit import audit, load
from economy_rows_test import AK, rows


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
        # New team spending in the following shop consumes the reserve.
        for idx, line in enumerate(lines):
            if "round=3 team=1" in line:
                lines[idx] = (line.replace("open=18500 close=15000", "open=15500 close=12000")
                              .replace("org=0", "org=3000").replace("bank=28000", "bank=25000"))
                if "OPERATOR_BUDGET" in line:
                    lines[idx] = line.replace("bank=18500", "bank=15500")
        self.assertEqual(check(lines, 3)["still_funded_after_planning"], 0)

    def test_rejection(self):
        lines = example()
        for bad in (lines[:-1], lines+lines, [x.replace("spent=2000", "spent=2001") for x in lines],
                    [x.replace("refused=0", "refused=1") for x in lines],
                    [x.replace("nextEach=3700", "nextEach=3800") for x in lines]):
            with self.assertRaises(ValueError):
                check(bad, 3)


if __name__ == "__main__":
    unittest.main()

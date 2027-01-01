"""Flag balance changes that require refreshing the economy lab snapshots."""
from collections import Counter
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from contract_study import catalogue, weapons, SRC, TOOLS


class EconomySnapshot(unittest.TestCase):
    def test_prices(self):
        guns = weapons()
        expected = dict(P250=300, MAC10=1050, G36C=2000, AK=2700, M4=2900)
        self.assertEqual({k: guns[k]["price"] for k in expected}, expected)
        armory = (SRC / "OperatorArmory.h").read_text(encoding="utf-8")
        for key, value in (("VestPrice", 700), ("HelmetPrice", 300)):
            self.assertEqual(int(re.search(key+r"\s*=\s*(\d+)", armory)[1]), value)

    def test_rewards(self):
        attack, defence = catalogue()
        easy = Counter(int(g[0][2]) for g in attack.values())
        self.assertEqual(easy, {17000: 4, 18000: 16, 19000: 2})
        hard = sorted(int(g[1][2]) for g in attack.values())
        lab = (TOOLS / "economy_lab.cpp").read_text(encoding="utf-8")
        values = re.search(r"int hard\[\]=\{([0-9, ]+)\}", lab)[1]
        self.assertEqual(hard, [1000*int(x) for x in values.split(",")])
        self.assertEqual(Counter(int(g[1]) for g in defence), {16500: 17, 19000: 2, 21500: 5})
        contracts = (SRC / "OperatorContracts.h").read_text(encoding="utf-8")
        self.assertRegex(contracts, r"PlainWin\s*=\s*15000\b")
        self.assertRegex(contracts, r"LossSteps\s*=\s*3\b")


if __name__ == "__main__":
    unittest.main()

"""Synthetic server lines for economy_logs.py. No game process needed."""
from collections import Counter
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from economy_logs import read


def rows(rnd, winner=0, bank=18500, seats=5):
    cash = " ".join([str(max(0, bank)//seats)]*seats)
    return [
        f"[log] OPERATOR_WALLETS round={rnd} team={i} bank={bank} each= {cash}"
        for i in (0, 1)
    ] + [f"OPERATOR_ROUND {rnd} winner={winner} length=43.1 contact=-1.0 "
         "alive=2-0 attack=0 goal=1 job=Test setup=Example why=End"]


class ParserTests(unittest.TestCase):
    def test_pairs(self):
        c = Counter()
        read(rows(1)+rows(2)+rows(3, 1, 18499), c)
        self.assertEqual((c["rounds"], c["pairs"], c["repeat"]), (3, 2, 1))
        self.assertEqual((c["convert"], c["pistols"], c["alive"]), (1, 1, 1))
        self.assertEqual((c["win_buy"], c["loss_buy"], c["objective"]), (1, 1, 2))

    def test_gaps(self):
        c = Counter()
        read(rows(1)+rows(3)+rows(6)+rows(7)+rows(8, seats=3)+rows(9)+rows(13), c)
        read(rows(10), c)
        self.assertEqual((c["pairs"], c["excluded"]), (0, 2))

    def test_partial_and_negative(self):
        c = Counter()
        read(rows(1)+rows(2, bank=-100)+rows(3)[1:]+rows(4)+rows(5)[:1], c)
        self.assertEqual((c["pairs"], c["win_bank"], c["loss_buy"]), (1, -100, 0))
        self.assertEqual((c["interrupted"], c["excluded"]), (1, 1))


if __name__ == "__main__":
    unittest.main()

"""Made-up server rows for economy_rows.py. No game process needed."""
import contextlib
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from economy_rows import problems, report, rounds

BARE = "main=- side=Glock armour=0 helmet=0 kit=0 nades=0-0-0-0"
AK = "main=AK-47 side=Glock armour=40 helmet=1 kit=0 nades=0-1-0-0"


def rows(n, start=(4000, 4000), spent=700, end=(15300, 9300), keep=AK, carry=BARE):
    out = [f"OPERATOR_ECO_START round={n} team={t} attack={1-t} bank={start[t]} streak=0" for t in (0, 1)]
    out += [f"OPERATOR_ECO_CARRY round={n} team=0 seat=0 {carry}"]
    out += [f"OPERATOR_ECO_SHOP round={n} team={t} open={start[t]} close={start[t]-3500} services=0 org=0 deal=0 perk=0 share=800 held=0" for t in (0, 1)]
    out += [f"OPERATOR_ECO_SEAT round={n} team={t} seat={i} bot=1 open=800 left=100 gun=0 plate={spent} utility=0 {BARE}" for t in (0, 1) for i in range(5)]
    out += [f"OPERATOR_ECO_TIMES round={n} length=40.00 contact=6.10 down0=-1.00 down1=9.00 site=-1.00 attack=0",
            f"OPERATOR_ECO_KEEP round={n} team=0 seat=3 carries=1 {keep}"]
    return out+[f"OPERATOR_ECO_END round={n} team={t} won={1-t} clause=Untouched done=0 income=0 pay={(15000, 9000)[t]} capped=0 owed=0 bank={end[t]} carries=1" for t in (0, 1)]


class RowTests(unittest.TestCase):
    def test_adds_up(self):
        game = rounds(rows(1, end=(15500, 9500))+rows(2, (15500, 9500), end=(27000, 15000), carry=AK))
        self.assertEqual((len(game), problems(game)), (2, []))
        with contextlib.redirect_stdout(io.StringIO()) as said:
            report([game])
        self.assertIn("a main gun 100% (2/2)", said.getvalue())

    def test_catches_lost_money_and_gear(self):
        self.assertEqual(len(problems(rounds(rows(1)))), 2)                                        # Settlement, both teams.
        self.assertEqual(len(problems(rounds(rows(1, spent=600, end=(15500, 9500))))), 2)          # Shop, both teams.
        both = rounds(rows(1, end=(15500, 9500))+rows(2, (15500, 9500), end=(27000, 15000)))
        self.assertEqual([p.split(": ")[1] for p in problems(both)], ["gear changed between rounds"])

    def test_drops_part_rounds(self):
        self.assertEqual(rounds(rows(1)[:-1]+rows(2)[3:]), [])


if __name__ == "__main__":
    unittest.main()

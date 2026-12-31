"""Exercises the same reporter as the Unreal smoke test, with two synthetic rounds."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import retake_study as study


def game():
    lines = ["OPERATOR_RETREAT_RUN active=1 rounds=2"]
    gear = "main=G36C side=Glock armour=99 helmet=1 kit=1 nades=0-0-0-0"
    for n in (1, 2):
        for t in (0, 1):
            key = f"round={n} team={t}"
            lines.append(f"OPERATOR_ECO_START {key} bank=10000")
            lines.append(f"OPERATOR_ECO_SHOP {key} services=0 org=0 open=10000 perk=0 close=10000")
            for i in range(5):
                lines.append(f"OPERATOR_ECO_CARRY {key} seat={i} {gear}")
                lines.append(f"OPERATOR_ECO_SEAT {key} seat={i} bot=1 gun=0 plate=0 utility=0 {gear}")
        if n == 1:
            lines.append(f"OPERATOR_RETREAT round=1 team=1 seat=2 active=1 left=5.0000 inside=1 exit=1 {gear}")
            lines.append("OPERATOR_RETREAT_WINDOW round=1 defenders=1")
            lines.append("OPERATOR_RETREAT_BLAST round=1 attack=2 defence=1")
            lines.append(f"OPERATOR_ECO_KEEP round=1 team=1 seat=2 carries=1 {gear}")
        lines.append(f"OPERATOR_ECO_TIMES round={n}")
        for t in (0, 1):
            lines.append(f"OPERATOR_ECO_END round={n} team={t} won={int(t==n-1)} carries={2-n} "
                         "income=0 pay=0 owed=0 bank=10000")
    return "\n".join(lines + ["OPERATOR_SIM rounds=2 blue=1 orange=1"])


def secured():
    return (game().replace("rounds=2", "rounds=2 rules=2", 1)
            .replace("OPERATOR_RETREAT_BLAST round=1 attack=2 defence=1",
                     "OPERATOR_RETREAT_SECURED round=1 site=0 attack=1 pay=17000")
            .replace("team=1 seat=2 carries", "team=0 seat=2 carries")
            .replace("pay=0 owed=0 bank=10000", "pay=17000 owed=0 bank=27000", 1)
            .replace("round=2 team=0 bank=10000", "round=2 team=0 bank=27000")
            .replace("round=2 team=0 services=0 org=0 open=10000 perk=0 close=10000",
                     "round=2 team=0 services=0 org=0 open=27000 perk=0 close=27000")
            .replace("round=2 team=0 won=0 carries=0 income=0 pay=0 owed=0 bank=10000",
                     "round=2 team=0 won=0 carries=0 income=0 pay=0 owed=0 bank=27000"))


class Checks(unittest.TestCase):
    def read(self, text):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "game1.log"
            path.write_text(text, encoding="utf-8")
            return study.read_game(path)

    def test_prices(self):
        self.assertEqual(study.gap("G36C", 100, 1), 0)
        self.assertEqual(study.gap("AK-47", 99, 1), 700)
        self.assertEqual(study.gap("MP5", 100, 0), 2300)
        self.assertEqual(study.gap("-", 0, 0), 3000)

    def test_carry(self):
        active, stats = self.read(game())
        self.assertEqual(active, 1)
        for key in ("windows", "inside", "inside_alive", "same_main", "next_wins"):
            self.assertEqual(stats[key], 1)
        self.assertEqual(stats["offset"], 2300)
        self.assertEqual(stats["attack_lost"], 2)
        self.assertEqual(stats["defence_lost"], 0)
        self.assertEqual(self.read(game().replace("active=1", "active=0"))[0], 0)

    def test_secured_after_window(self):
        _, stats = self.read(secured())
        self.assertEqual(stats["rules"], 2)
        self.assertEqual(stats["secured"], 1)
        self.assertEqual(stats["detonations"], 0)
        self.assertEqual(stats["secured_alive"], 1)
        self.assertEqual(stats["secured_mains"], 1)
        self.assertEqual(stats["secured_offset"], 2300)
        self.assertEqual(stats["secured_rifles"], 5)
        self.assertEqual(stats["secured_bank"], 27000)
        self.assertEqual(stats["secured_wins"], 0)
        self.assertEqual(stats["attack_wins"], 1)
        self.assertEqual(stats["transitions"], 1)
        self.assertEqual(stats["converted"], 0)
        self.assertEqual(stats["winner_ready"], 0)
        self.assertEqual(stats["inside_alive"], 0)

    def test_secured_before_window(self):
        lines = [line for line in secured().splitlines()
                 if not line.startswith(("OPERATOR_RETREAT_WINDOW ", "OPERATOR_RETREAT "))]
        _, stats = self.read("\n".join(lines))
        self.assertEqual(stats["secured"], 1)
        self.assertEqual(stats["windows"], 0)

    def test_bad_site(self):
        for old, new in (("rules=2","rules=1"), ("attack=1 pay=17000","attack=1 pay=26000"),
                         ("attack=1 pay=", "attack=2 pay="), ("site=0","site=2"),
                         ("OPERATOR_RETREAT_SECURED", "OPERATOR_RETREAT_BLAST round=1 attack=1 defence=0\nOPERATOR_RETREAT_SECURED"),
                         ("team=0 seat=2 carries", "team=1 seat=2 carries"),
                         ("round=2 team=0 seat=2 main=G36C", "round=2 team=0 seat=2 main=-")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                self.read(secured().replace(old,new))

    def test_posts(self):
        text = (secured().replace("rules=2","rules=3 posts=1 stick=0")
                .replace("OPERATOR_RETREAT round=1",
                         "OPERATOR_RETREAT_PLANT round=1 attack=2 defence=2\n"
                         "OPERATOR_RETREAT_POST round=1 seat=3 route=1500\n"
                         "OPERATOR_RETREAT_POST_REACHED round=1 seat=3\n"
                         "OPERATOR_RETREAT_POST_REACHED round=1 seat=3\n"
                         "OPERATOR_RETREAT round=1").replace("active=1","active=0"))
        _, s = self.read(text)
        for key in ("plants", "plant_secured", "assigned", "reached", "posts"):
            self.assertEqual(s[key], 1)
        for old, new in (("stick=0","stick=1"), ("seat=3 route","seat=2 route"),
                         ("route=1500","route=1601"), ("defence=2","defence=0")):
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.read(text.replace(old, new))

    def test_hold(self):
        text = game().replace("active=1 rounds=2","active=0 rounds=2 rules=3 posts=0 stick=1")
        text = text.replace("OPERATOR_RETREAT round=1", "OPERATOR_RETREAT_PLANT round=1 attack=2 defence=2\nOPERATOR_RETREAT round=1")
        text = text.replace("active=1","active=0") + "\nOPERATOR_RETREAT_PLANT round=2 attack=1 defence=3\n"
        with self.assertRaises(ValueError):
            self.read(text)
        _, s = self.read(text + "OPERATOR_RETREAT_HOLD round=2 seat=1 viable=1\n"*2)
        self.assertEqual(s["defused"], 1)
        self.assertEqual(s["attempted"], 1)
        self.assertEqual(s["viable"], 1)
        self.assertEqual(s["starts"], 2)
        self.assertEqual(s["plant_blast"], 1)

    def test_reject(self):
        for old, new in (("5.0000","5.0010"), ("defenders=1","defenders=2"), ("bot=1","bot=0"), ("defence=1","defence=0"),
                         ("team=1 seat=2 carries", "team=1 seat=3 carries"),
                         ("OPERATOR_SIM ","incomplete "), ("won=1 carries=1","won=0 carries=1"),
                         ("team=1 seat=2 active", "team=0 seat=2 active"),
                         ("team=1 seat=2 active", "team=1 seat=2 active=0 inactive"),
                         ("round=2 team=1 seat=2 main=G36C","round=2 team=1 seat=2 main=-")):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                self.read(game().replace(old, new))


if __name__ == "__main__":
    unittest.main()

"""Check the exact input boundary between the recipe reader, Unreal inspector and native lab."""
from pathlib import Path
from types import SimpleNamespace
import unittest
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from check_weapon_assets import differences, expected_pattern
from duel_lab import FIELDS, encode, recipes
from contract_study import shots


class Study(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.guns = recipes()

    def test_inputs(self):
        self.assertEqual(len(self.guns), 15)
        for line in encode(self.guns).splitlines():
            name, *fields = line.split()
            self.assertEqual(len(fields), 30)
            gun = self.guns[name]
            self.assertEqual(float(fields[1]), gun["rounds_per_minute"])
            self.assertEqual(float(fields[12]), gun["pierce"])
            self.assertEqual(float(fields[-1]), len(expected_pattern(gun)))

    def test_boundaries(self):
        self.assertEqual(shots(self.guns["AK"], 42, True), 1)
        self.assertEqual(shots(self.guns["AK"], 43, True), 2)
        self.assertEqual(shots(self.guns["M4"], 10), 5)
        self.assertEqual(shots(dict(self.guns["M4"], pierce=.77), 10), 4)
        self.assertEqual(shots(self.guns["FAL"], 50), 3)

    def test_read_only_comparison(self):
        for name in self.guns:
            gun = self.guns[name]
            values = {key:gun[key] for key in FIELDS}
            values["pattern"] = [SimpleNamespace(x=x, y=y) for x,y in expected_pattern(gun)]
            asset = SimpleNamespace(get_editor_property=values.__getitem__)
            self.assertEqual(list(differences(asset, gun)), [])
            values["pierce"] += .001
            values["pattern"][0].x += .01
            self.assertEqual(len(list(differences(asset, gun))), 2)
            self.assertEqual(list(differences(None, gun)), ["missing asset"])


if __name__ == "__main__":
    unittest.main()

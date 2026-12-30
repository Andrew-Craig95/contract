"""Portable fixtures for Tools/compare_flag_routes.py. No Unreal process required."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
from compare_flag_routes import read_game, schedule


class FlagRoutes(unittest.TestCase):
    def parse(self, events, job=13, mode="clock", skipped=0, lane=2, complete=True):
        header = (f"OPERATOR_ROUTE round=1 job={job} setup=0 old={int(mode=='old')} "
                  f"split={int(mode=='split')} target=0 lane={lane} skipped={skipped} go=32.000")
        lines = [header]
        for event in events:
            lines.append("OPERATOR_DEVICE " + event + " site=-1 attackers=4 defenders=5")
            if event.startswith("planted"):
                lines.append("OPERATOR_PLANT at=32.1 fuse=45 attackers=4 defenders=5")
        lines.append("OPERATOR_ROUND 1 winner=0 length=50.0 contact=6.1 alive=4-0 attack=0 goal=1 job=Test")
        if complete:
            lines.append("OPERATOR_SIM rounds=1 blue=1 orange=0")
        with TemporaryDirectory() as d:
            log = Path(d) / "game1.log"
            log.write_text("".join(f"[123]LogTemp: Verbose: {s}\n" for s in lines))
            return read_game(log,job,0,mode,1)[0]

    def test_matrix(self):
        self.assertEqual(len(set(schedule())),10)
        for job,mode in schedule():
            row = self.parse([],job,mode,5 if mode=="old" else 0,2 if job in (13,45) else -1)
            self.assertEqual(row["won"],1)
            self.assertEqual(row["fake"],0)

    def test_both_orders(self):
        for first,second in (("fake","real"),("real","fake")):
            row = self.parse([f"started {first} at=25.0",f"planted {first} at=28.5",
                              f"started {second} at=30.0",f"planted {second} at=37.0"])
            self.assertEqual((row["real"],row["fake"],row["fake_first"]),(1,1,int(first=="fake")))

    def test_drop_and_retries_count_once(self):
        row = self.parse(["dropped fake at=8.2","taken fake at=14.0",
                          "started fake at=24.2","started fake at=28.0"])
        self.assertEqual([row[k] for k in ("early_drop","recovered","started","unfinished","fake")],
                         [1,1,1,1,0])

    def test_reject_bad_runs(self):
        for opts in (dict(skipped=5),dict(mode="split",lane=0),dict(complete=False)):
            with self.assertRaises(ValueError):
                self.parse([],**opts)
        with self.assertRaises(ValueError):
            self.parse(["planted fake at=28.0"])


if __name__ == "__main__":
    unittest.main()

"""Offline checks against the actual headers, generator and generated report."""
import csv
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

project = Path(__file__).resolve().parents[2]
tools = project / "Tools/Analytics"

with tempfile.TemporaryDirectory() as tmp:
    subprocess.run([sys.executable, "-B", str(tools / "build.py"), "--output", tmp], check=True)
    page = Path(tmp) / "CombatLab.html"
    html = page.read_text(encoding="utf8")
    assert "/*data*/" not in html and "src=" not in html
    data = json.loads(html.split("const data = ", 1)[1].split(";\n", 1)[0])
    assert len(data["guns"]) == 15
    assert data["guns"]["AK"]["run_speed"] == 540
    assert len(data["guns"]["M249"]["pattern"]) == 40
    for name, expected in {"AK": 140.625, "M4": 140.625, "FAL": 148.4375}.items():
        trials = data["runs"]["Baseline"][name]
        assert abs(trials["128"]["brake"]["steady"] - expected) < .01
        for rate, record in trials.items():
            b, c = record["brake"], record["coast"]
            assert 0 < b["threshold"] <= b["steady"] < c["steady"]
            assert 0 < b["travel"] < c["travel"]
            assert b["samples"][0][2] == 1 and b["samples"][-1][2] == 0
            assert all(0 <= s[2] <= 1 for s in b["samples"])
            assert record["jump"]["arc"] >= record["jump"]["straight"]
            assert record["jump"]["landing"] <= data["guns"][name]["run_speed"] * 1.14 + .01
    for gun, trials in data["runs"]["Launch only"].items():
        for rate, candidate in trials.items():
            normal = data["runs"]["Baseline"][gun][rate]
            for mode in ("brake", "coast"):
                a, b = candidate[mode], normal[mode]
                assert a["top"] < b["top"]
                assert all(a[k] == b[k] for k in ("threshold", "steady", "travel"))
                assert [s[:3] for s in a["samples"]] == [s[:3] for s in b["samples"]]
            assert candidate["jump"] == normal["jump"]
    base = data["runs"]["Baseline"]["AK"]["128"]
    assert data["runs"]["More friction"]["AK"]["128"]["brake"]["travel"] < base["brake"]["travel"]
    assert data["runs"]["Faster start"]["AK"]["128"]["brake"]["top"] < base["brake"]["top"]
    with (Path(tmp) / "movement.csv").open(encoding="utf8") as stream:
        assert len(list(csv.DictReader(stream))) == 5 * 15 * 6 * 2
    sys.path.insert(0, str(project / "Tests"))
    from portable_compiler import compiler
    build, env = compiler()
    test = Path(tmp) / "start_trial_test.exe"
    subprocess.run(build(Path(__file__).resolve().with_name("start_trial_test.cpp"), test),
                   env=env, cwd=tmp, check=True)
    subprocess.run([str(test)], check=True)
    print("COMBAT: generated report, solo trial and 900 movement trials passed", flush=True)
    node = shutil.which("node")
    if node:
        subprocess.run([node, str(Path(__file__).with_name("combat_test.js")), str(page)], check=True)
    else:
        print("Node unavailable. Skipped weapon and trace parser JS checks.")

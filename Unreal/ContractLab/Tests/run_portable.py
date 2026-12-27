"""Run source and gameplay tests outside Unreal with Python and a C++17 compiler."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

tests = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix="contract-") as output:
    for name in ("content", "visual_kit", "surfaces", "pressroom", "cala", "layout"):
        subprocess.run([sys.executable, str(tests / f"{name}_test.py")], check=True)
    sys.path.insert(0, str(tests.parent / "Tools"))
    from visual_kit import depot_art
    from cala import cala, SITES
    from layouts_v2 import TAKEOVER_SITES
    fields = []
    for build, sites in [(depot_art,TAKEOVER_SITES), (cala,SITES)]:
        boxes, spawns, *_ = build()
        field = Path(output) / (build.__name__ + ".txt")
        rows = [at[:2] for _,at,_ in sites] + [s["at"][:2] for s in spawns]
        gates = sorted((b["gate"], *b["at"][:2]) for b in boxes if "gate" in b)
        rows += [(len(gates),)] + [(x,y) for _,x,y in gates]
        rows += [(*b["at"],*b["size"]) for b in boxes if b["solid"]]
        field.write_text("".join(" ".join(map(str, row)) + "\n" for row in rows))
        fields.append(field)
    for name in ("breach", "bots", "lobby", "match", "trial", "motor", "weapon", "feedback"):
        binary = Path(output) / (name + (".exe" if os.name == "nt" else ""))
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra", "-O2",
                        str(tests / f"{name}_test.cpp"), "-o", str(binary)], check=True)
        for args in ([[str(m)] for m in fields] if name == "bots" else [[]]):
            subprocess.run([str(binary), *args], check=True)
print("Portable checks passed. Engine and network checks run separately.")

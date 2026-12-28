"""Run source and gameplay tests outside Unreal with Python and a C++17 compiler."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

tests = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix="contract-") as output:
    for name in ("content", "visual_kit", "surfaces", "pressroom", "layout", "operator_content"):
        subprocess.run([sys.executable, str(tests / f"{name}_test.py")], check=True)
    sys.path.insert(0, str(tests.parent / "Tools"))
    from visual_kit import depot_art
    depot = Path(output) / "Depot.txt"
    depot.write_text("".join(" ".join(map(str, (*b["at"], *b["size"]))) + "\n"
                             for b in depot_art()[0] if b["solid"]))
    for name in ("breach", "bots", "lobby", "match", "trial", "motor", "weapon", "feedback", "operator_rules", "operator_braking"):
        binary = Path(output) / (name + (".exe" if os.name == "nt" else ""))
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra", "-O2",
                        str(tests / f"{name}_test.cpp"), "-o", str(binary)], check=True)
        subprocess.run([str(binary)] + ([str(depot)] if name == "bots" else []), check=True)
print("Portable checks passed. Engine and network checks run separately.")

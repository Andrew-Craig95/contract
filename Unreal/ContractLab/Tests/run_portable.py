"""Run source and gameplay tests outside Unreal with Python and a C++17 compiler."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

tests = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix="contract-") as output:
    for name in ("content", "visual_kit", "surfaces", "pressroom", "layout"):
        subprocess.run([sys.executable, str(tests / f"{name}_test.py")], check=True)
    for name in ("lobby", "match", "trial", "motor", "weapon", "feedback"):
        binary = Path(output) / (name + (".exe" if os.name == "nt" else ""))
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra", "-O2",
                        str(tests / f"{name}_test.cpp"), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
print("Portable checks passed. Engine and network checks run separately.")

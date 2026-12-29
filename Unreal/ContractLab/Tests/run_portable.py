"""Engine-independent checks. Needs Python 3 and a C++17 compiler: CXX, g++, clang++, or the Visual Studio build tools."""
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import tempfile

from portable_compiler import compiler

tests = Path(__file__).resolve().parent


def run(command, **more):
    done = subprocess.run(command, capture_output=True, text=True, **more)
    print(done.stdout + done.stderr, end="", flush=True)
    if done.returncode:
        raise SystemExit(f"FAILED ({done.returncode}): {' '.join(map(str, command))}")


with tempfile.TemporaryDirectory(prefix="contract-") as output, ThreadPoolExecutor(4) as pool:
    sys.path.insert(0, str(tests.parent / "Tools"))
    from visual_kit import depot_art
    depot = Path(output) / "Depot.txt"
    depot.write_text("".join(" ".join(map(str, (*b["at"], *b["size"]))) + "\n"
                             for b in depot_art()[0] if b["solid"]))
    build, env = compiler()

    def native(name):
        binary = Path(output) / (name + (".exe" if os.name == "nt" else ""))
        run(build(tests / f"{name}_test.cpp", binary), env=env)
        run([str(binary)] + ([str(depot)] if name == "bots" else []))

    jobs = [pool.submit(run, [sys.executable, str(tests / f"{name}_test.py")])
            for name in ("content", "visual_kit", "surfaces", "pressroom", "layout", "operator_content", "Combat/analytics")]
    jobs += [pool.submit(native, name)
             for name in ("breach", "bots", "lobby", "match", "trial", "motor", "weapon", "feedback", "operator_rules", "operator_braking")]
    for job in jobs:
        job.result()
print("Portable checks passed. Engine and network checks run separately.")

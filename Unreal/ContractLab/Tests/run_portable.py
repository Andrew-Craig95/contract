"""Engine-independent checks. Needs Python 3 and a C++17 compiler: CXX, g++, clang++, or the Visual Studio build tools."""
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

tests = Path(__file__).resolve().parent


def compiler():
    """Returns a function that gives the command for one test, and the environment to run it in."""
    cxx = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
    if cxx:
        return lambda source, binary: [cxx, "-std=c++17", "-Wall", "-Wextra", "-O2", str(source), "-o", str(binary)], None
    vswhere = Path(os.environ.get("ProgramFiles(x86)", "")) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.exists():
        root = subprocess.run([str(vswhere), "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                               "-property", "installationPath"], capture_output=True, text=True).stdout.strip()
        setup = Path(root) / "VC/Auxiliary/Build/vcvars64.bat"
        if root and setup.exists():
            lines = subprocess.run(f'"{setup}" >nul && set', shell=True, capture_output=True, text=True, check=True).stdout.splitlines()
            env = dict(line.split("=", 1) for line in lines if "=" in line)
            cl = shutil.which("cl", path=env.get("PATH") or env.get("Path"))
            return lambda source, binary: [cl, "/nologo", "/std:c++17", "/EHsc", "/W3", "/O2", "/D_USE_MATH_DEFINES", str(source),
                                           f"/Fe{binary}", f"/Fo{binary}.obj"], env
    sys.exit("No C++17 compiler found. Set CXX, or install g++, clang++ or the Visual Studio C++ build tools.")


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
            for name in ("content", "visual_kit", "surfaces", "pressroom", "layout", "operator_content", "flag_routes",
                                                                             "economy_logs", "economy_catalogue", "economy_rows", "buy_tools", "retake_study", "duel_lab")]
    jobs += [pool.submit(native, name)
             for name in ("breach", "bots", "lobby", "match", "trial", "m4_trial", "motor", "weapon", "feedback", "operator_rules", "buy_plan", "buy_guide", "operator_braking", "retreat", "tower", "tower_floors")]
    for job in jobs:
        job.result()
print("Portable checks passed. Engine and network checks run separately.")

"""Compiler discovery shared by the portable suite and combat benchmarks."""
import os
from pathlib import Path
import shutil
import subprocess
import sys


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

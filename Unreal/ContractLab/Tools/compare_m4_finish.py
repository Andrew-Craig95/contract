"""Render stock and trial from the existing range cameras. Uses the UE editor on Windows."""
import argparse
from datetime import datetime
from pathlib import Path
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TOURS = {
    "Guns": ("own", "other"),
    "Bolts": ("shot", "empty", "side"),
    "Reloads": tuple(f"{view}-{i}" for view in ("own", "other") for i in range(7)),
}


def verify(folder, tour, trial):
    log = (folder / "guns.log").read_text(encoding="utf-8-sig", errors="replace")
    if ("OPERATOR_M4_FINISH applied slots=" in log) != trial:
        raise RuntimeError(f"Wrong finish or missing M4 in {folder}")
    for error in ("Error: OPERATOR_M4_FINISH", "Failed to compile Material", "Fatal error:"):
        if error in log:
            raise RuntimeError(f"{error} in {folder}/guns.log")
    paths = []
    for suffix in TOURS[tour]:
        matches = list(folder.glob(f"*-M4A1-{suffix}.png"))
        if len(matches) != 1:
            raise RuntimeError(f"Expected one M4A1-{suffix} in {folder}")
        path = matches[0]
        with path.open("rb") as image:
            head = image.read(24)
        if head[:8] != b"\x89PNG\r\n\x1a\n" or head[16:] != struct.pack(">II", 2560, 1440):
            raise RuntimeError(f"Missing 1440p PNG header in {path}")
        paths.append(path)
    return paths


def compare(editor, output):
    rows = []
    for tour in TOURS:
        pair = []
        for mode in ("Stock", "Finish"):
            folder = output / mode / tour
            folder.mkdir(parents=True)
            print("Rendering", folder, flush=True)
            args = [editor, ROOT / "ContractLab.uproject", "/Game/Operator/Maps/Operator_Range",
                    "-game", "-windowed", "-RenderOffscreen", "-ResX=2560", "-ResY=1440", "-ForceRes",
                    "-nosound", "-nosplash", "-unattended", "-benchmark", "-fps=120",
                    "-ExecCmds=r.ScreenPercentage 100", f"-Operator{tour}={folder}",
                    f"-abslog={folder / 'guns.log'}"]
            if tour == "Reloads":
                args.append("-OperatorPick=9")
            if mode == "Finish":
                args.append("-OperatorM4Finish")
            subprocess.run(args, check=True, timeout=300)
            pair.append(verify(folder, tour, mode == "Finish"))
        for suffix, stock, finish in zip(TOURS[tour], *pair):
            if suffix == "own" and stock.read_bytes() == finish.read_bytes():
                raise RuntimeError("Identical first-person idle captures. Check the material overrides.")
            label = f"{tour} / {suffix}"
            a, b = (p.relative_to(output).as_posix() for p in (stock, finish))
            rows.append(f'<h2>{label}</h2><div><img loading="lazy" src="{a}" alt="Stock {label}">'
                        f'<img loading="lazy" src="{b}" alt="Finish {label}"></div>')
    page = output / "compare.html"
    page.write_text("""<!doctype html><meta charset="utf-8"><title>Contract | M4 finish</title>
<style>body{background:#15191d;color:#eaf0f6;font:16px system-ui;margin:0 auto;max-width:1600px}
header{position:sticky;top:0;background:#15191d;padding:16px 0;z-index:2}
h2{font-size:16px;margin:24px 0 8px}div{display:grid}img{width:100%;grid-area:1/1}
img+img{clip-path:inset(0 0 0 var(--split,50%))}input{width:70%;vertical-align:middle}</style>
<header>Stock <input type="range" aria-label="Stock fraction" value="50"
oninput="document.body.style.setProperty('--split',this.value+'%')"> Graphite</header>
Slide to compare. Third-person views are controls. Check for changes after swapping weapons.
""" + "\n".join(rows), encoding="utf-8")
    print(page)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine", type=Path, default=Path.home() / "Epic Games/UE_5.9")
    args = parser.parse_args()
    compare(args.engine / "Engine/Binaries/Win64/UnrealEditor.exe",
            ROOT / "Saved/M4Finish" / datetime.now().strftime("%Y%m%d-%H%M%S"))

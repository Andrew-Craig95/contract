"""Run with Unreal Editor Python inside ContractLab. Read the 15 assets without saving anything."""
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from duel_lab import FIELDS, recipes


def expected_pattern(gun):
    climb, up, side, count = gun["pattern"]
    if not climb:
        return [(x*side, up) for x in (0, 1, -1.2, 1.4, -.8, .6)]
    return [(side*up*.36*math.sin(max(0, i-2)*.42)*min(1, i/6),
             up*(.62+.38*min(1, i/4) if i < 8 else .47)) for i in range(count)]


def differences(asset, gun):
    if asset is None:
        yield "missing asset"
        return
    for key in FIELDS:
        want = gun[key]
        actual = asset.get_editor_property(key)
        if not math.isclose(actual, want, abs_tol=1.e-5, rel_tol=1.e-6):
            yield f"{key} recipe={want} asset={actual}"
    actual = asset.get_editor_property("pattern")
    want = expected_pattern(gun)
    if len(actual) != len(want):
        yield f"pattern length recipe={len(want)} asset={len(actual)}"
    for i, (v, (x,y)) in enumerate(zip(actual, want)):
        if not math.isclose(v.x, x, abs_tol=1.e-5) or not math.isclose(v.y, y, abs_tol=1.e-5):
            yield f"pattern[{i}] recipe=({x},{y}) asset=({v.x},{v.y})"


def check():
    import unreal
    guns = recipes()
    failures = []
    for name, gun in guns.items():
        asset = unreal.EditorAssetLibrary.load_asset("/Game/Operator/Weapons/DA_"+name)
        failures.extend(name+" "+msg for msg in differences(asset,gun))
    for line in failures:
        unreal.log_error("OPERATOR_WEAPON_AUDIT "+line)
    if failures:
        raise RuntimeError(f"OPERATOR_WEAPON_AUDIT differences={len(failures)}")
    unreal.log(f"OPERATOR_WEAPON_AUDIT matched={len(guns)} fields={len(FIELDS)} plus patterns")


if __name__ == "__main__":
    check()

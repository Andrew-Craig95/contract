"""Exercise the real Cala dependency pass without loading UE or writing the map."""
import ast
import math
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace

project = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(project / "Tools"))
import cala_match

def test_committed_cala():
    source = (project / "Tools/build_operator.py").read_text(encoding="utf8")
    module = ast.parse(source)
    module.body = [f for f in module.body if isinstance(f, ast.FunctionDef) and f.name in ("open_map", "cala_town", "calm")
                   or isinstance(f, ast.Assign) and getattr(f.targets[0], "id", "") == "CALM"]
    packages = {"/Game/Operator/Maps/Operator_Cala"}
    imported = []
    base = "/Game/Operator/Scenery"
    groups = {"SM_Cala_" + name.replace(" ", "_"): parts for (name, _), parts in cala_match.architecture().items()}

    def put(path):
        packages.add(path)
        return path

    def need(path):
        assert path in packages, path
        return path

    def mesh(_file, name, folder, _type):
        imported.append(name)
        put(folder + "/" + name)
        parts = groups[name]
        axes = list(zip(*(pt for points in parts.values() for pt in points)))
        bounds = SimpleNamespace(min=SimpleNamespace(**dict(zip("xyz", map(min, axes)))),
                                 max=SimpleNamespace(**dict(zip("xyz", map(max, axes)))))
        ignore = lambda *args: None
        settings = SimpleNamespace(set_editor_property=ignore)
        return SimpleNamespace(get_editor_property=lambda *_: settings, set_editor_property=ignore,
                               get_num_triangles=lambda _: 0, get_bounding_box=lambda: bounds,
                               static_materials=[SimpleNamespace(material_slot_name=k) for k in parts],
                               set_material=ignore)

    expected = {m.decode() for m in re.findall(rb"/Game/Operator/Scenery/[A-Za-z0-9_/]+",
                (project / "Content/Operator/Maps/Operator_Cala.umap").read_bytes())}
    assert len(expected) >= 28
    with TemporaryDirectory() as tmp:
        # No actor or level mutation APIs are exposed to this branch.
        api = SimpleNamespace(MaterialProperty=None, StaticMesh=None, log=lambda *_: None,
                              CollisionTraceFlag=SimpleNamespace(CTF_USE_COMPLEX_AS_SIMPLE=None))
        env = dict(math=math, ROOT=Path(tmp), BASE="/Game/Operator", SCENE=base, REBUILD=set(), u=api,
                   lib=SimpleNamespace(does_asset_exist=packages.__contains__, save_loaded_asset=lambda *_: None),
                   coated=lambda name,*a,**kw: put(base+"/Materials/"+name),
                   material=lambda name,*a: put("/Game/Operator/Materials/"+name), imported=mesh, need=need)
        exec(compile(module, "build_operator.py", "exec"), env)
        env["cala_town"]()
        assert expected <= packages, expected - packages
        assert len(imported) == len(groups)
        imported.clear()
        packages.remove(base+"/Materials/M_Cala_Pavers")
        env["cala_town"]()
        assert not imported and expected <= packages
        packages.remove(base+"/Cala/SM_Cala_Arcades")
        env["cala_town"]()
        assert imported == ["SM_Cala_Arcades"] and expected <= packages
        print("CALA: clean and partial installs resolved", len(expected), "scenery references without actor changes")

def test_routes_and_catalogue():
    def read(path):
        return (project / path).read_text(encoding="utf8")

    engine = read("Config/DefaultEngine.ini")
    packaging = read("Config/DefaultGame.ini")
    release = read("Tools/BuildRelease.ps1")
    private = read("Tools/RunPrivate.ps1")
    menu = read("Source/ContractLab/Private/ContractFrontEnd.cpp")
    for name in ("Customs", "Cala", "Arena", "Range"):
        path = "/Game/Operator/Maps/Operator_" + name
        assert path in release and path in packaging and path in menu, name
    assert "ServerDefaultMap=/Game/Operator/Maps/Operator_Customs" in engine
    assert 'Map="/Game/Operator/Maps/Operator_Customs"' in private
    assert "?Lobby=1" in menu and "?Lobby=1" in private
    assert release.index("SetupOperator.ps1") < release.index("BuildCookRun")
    for launcher in ("PlayMatch.cmd", "PlayOperator.cmd"):
        assert "SetupOperator.ps1" in read(launcher)

    catalogue = read("Source/ContractLab/Operator/OperatorContracts.cpp")
    jobs = re.findall(r'^\s*\{TEXT\("[^"]+"\),\{(?:Kill|Stay|Bomb|Power|Take)\(', catalogue, re.M)
    setups = re.findall(r'^\s*Pair\(TEXT\(', catalogue, re.M)
    assert (len(jobs), len(setups)) == (21, 24)
    assert f"{len(jobs)} attack jobs and {len(setups)} defence setups" in read("OPERATOR.md")
    print("OPERATOR: map routes, release order and 21/24 contract catalogue passed")


if __name__ == "__main__":
    test_committed_cala()
    test_routes_and_catalogue()

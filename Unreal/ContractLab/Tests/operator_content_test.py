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
    module.body = [f for f in module.body if isinstance(f, ast.FunctionDef) and f.name in ("open_map", "cala_town")]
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

if __name__ == "__main__":
    test_committed_cala()

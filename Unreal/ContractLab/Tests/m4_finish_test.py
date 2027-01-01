"""Portable checks for the optional M4 material import and comparison workflow."""
from pathlib import Path
import struct
import sys
import tempfile
from types import SimpleNamespace as Obj
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Tools"))
import compare_m4_finish as photos
import m4_finish as finish


def materials():
    u = Mock()
    lib = u.EditorAssetLibrary
    edit = u.MaterialEditingLibrary
    slots = [Mock(), Mock()]
    for i, slot in enumerate(slots):
        slot.get_name.return_value = f"MI_S{i}"
        slot.get_path_name.return_value = f"{finish.SOURCE}/MI_S{i}.MI_S{i}"
    saved = {}
    lib.does_asset_exist.side_effect = saved.__contains__
    def create(key, folder, *_):
        assert folder == finish.DEST
        saved[folder+"/"+key] = Mock()
        return saved[folder+"/"+key]
    u.AssetToolsHelpers.get_asset_tools.return_value.create_asset.side_effect = create

    def need(path):
        if path in saved:
            return saved[path]
        names = (0, 1) if path.endswith("SM_M4") else (0,)
        return Obj(static_materials=[Obj(material_interface=slots[i]) for i in names])

    textured = Mock()
    finish.build(u, need, textured)
    finish.build(u, need, textured)
    assert len(saved) == 2 and textured.call_args.kwargs["finish"]
    assert edit.set_material_instance_parent.call_count == 4
    assert edit.set_material_instance_texture_parameter_value.call_count == 12
    for call in lib.save_loaded_asset.call_args_list:
        assert call.args[0] in saved.values()
    slots[1].get_path_name.return_value = "/Game/Fallback"
    try:
        finish.build(u, need, textured)
    except RuntimeError as exc:
        assert "detailed M4" in str(exc)
    else:
        raise AssertionError("Fallback mesh accepted")
    assert lib.save_loaded_asset.call_count == 4


def comparison():
    def render(args, **kwargs):
        folder = Path(next(a.split("=", 1)[1] for a in args if str(a).startswith("-abslog="))).parent
        trial = "-OperatorM4Finish" in args
        assert trial == (folder.parent.name == "Finish")
        assert "-RenderOffscreen" in args and "-fps=120" in args
        assert kwargs["check"] and kwargs["timeout"] > 0
        (folder/"guns.log").write_text("OPERATOR_M4_FINISH applied slots=4" if trial else "")
        # Only the PNG header is consumed by the runner.
        for suffix in photos.TOURS[folder.name]:
            (folder/f"11-M4A1-{suffix}.png").write_bytes(
                b"\x89PNG\r\n\x1a\n"+bytes(8)+struct.pack(">II", 2560, 1440)+bytes([trial]))
    with tempfile.TemporaryDirectory() as temp, patch.object(photos.subprocess, "run", side_effect=render) as run:
        root = Path(temp)
        photos.compare("Editor", root)
        assert run.call_count == 6
        assert (root/"compare.html").read_text().count("<h2>") == 19
        folder = root/"Finish/Guns"
        for name, data in (("guns.log", b""), ("11-M4A1-own.png", b"bad")):
            file = folder/name
            original = file.read_bytes()
            file.write_bytes(data)
            try:
                photos.verify(folder, "Guns", True)
            except RuntimeError:
                pass
            else:
                raise AssertionError(f"Accepted broken {file}")
            file.write_bytes(original)


if __name__ == "__main__":
    materials()
    comparison()
    print("M4 finish import and comparison checks passed")

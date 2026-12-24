"""Exercise the importer graph with a small stand-in for Unreal's material editor.

Checks how the generator wires nodes and handles unavailable nodes. Shader
compilation and the visual result still require Unreal.
"""
from pathlib import Path
import sys
from types import SimpleNamespace

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "Tools"))
from contract_surfaces import build_surface_graph
from visual_kit import SURFACES


class Node:
    def __init__(self, kind):
        self.kind = kind
        self.inputs = {}
        self.properties = {}

    def set_editor_property(self, key, value):
        self.properties[key] = value


class Editor:
    def __init__(self, fault):
        self.fault = fault
        self.nodes = []
        self.outputs = {}

    def create_material_expression(self, material, kind, x, y):
        node = Node(kind)
        self.nodes.append(node)
        return node

    def delete_material_expression(self, material, node):
        self.nodes.remove(node)

    def connect_material_expressions(self, src, channel, dest, pin):
        if self.fault == "bad link" and dest.kind == "Transform":
            return False
        assert pin not in dest.inputs
        dest.inputs[pin] = (src, channel)
        return True

    def connect_material_property(self, src, channel, prop):
        if self.fault == "bad normal" and prop == "normal":
            return False
        self.outputs[prop] = src
        return True


def run(surface, fault=None):
    name, source, cm, metal, tint = surface
    editor = Editor(fault)
    unreal = SimpleNamespace(
        MaterialEditingLibrary=editor,
        LinearColor=lambda *rgba: rgba,
        MaterialVectorCoordTransform=SimpleNamespace(TRANSFORM_TANGENT="tangent"),
        MaterialVectorCoordTransformSource=SimpleNamespace(TRANSFORMSOURCE_WORLD="world"),
        MaterialSamplerType=SimpleNamespace(SAMPLERTYPE_NORMAL="normal", SAMPLERTYPE_COLOR="color",
                                            SAMPLERTYPE_LINEAR_COLOR="linear"),
        MaterialProperty=SimpleNamespace(MP_BASE_COLOR="color", MP_NORMAL="normal",
                                         MP_ROUGHNESS="rough", MP_METALLIC="metal"))
    for kind in ("WorldPosition", "VectorParameter", "Divide", "Transform", "ComponentMask",
                 "TextureCoordinate", "TextureSampleParameter2D", "ScalarParameter", "Multiply"):
        if fault != "missing transform" or kind != "Transform":
            setattr(unreal, "MaterialExpression" + kind, kind)
    channels = {k: source + "_" + v for k, v in (("color", "diff"), ("normal", "nor"), ("rough", "rough"))}
    logs = []
    build_surface_graph(unreal, object(), name, channels, cm, metal, tint, logs.append)
    out = editor.outputs
    assert set(out) == {"color", "normal", "rough", "metal"}
    assert out["metal"].properties["default_value"] == metal
    assert out["color"].inputs["B"][0].properties["default_value"] == (*tint, 1)
    assert out["rough"].inputs["A"][1] == "R"
    samples = [out["color"].inputs["A"][0], out["normal"], out["rough"].inputs["A"][0]]
    assert [s.properties["texture"] for s in samples] == list(channels.values())
    assert [s.properties["sampler_type"] for s in samples] == ["color", "normal", "linear"]
    uv = samples[0].inputs[""][0]
    assert all(s.inputs[""][0] is uv for s in samples)
    if fault:
        assert len(logs) == 1 and name in logs[0]
        assert uv.kind == "TextureCoordinate"
        assert uv.properties["u_tiling"] == uv.properties["v_tiling"] == 4
        assert not any(n.kind in ("WorldPosition", "Divide", "Transform", "ComponentMask") for n in editor.nodes)
    else:
        assert not logs and uv.kind == "ComponentMask"
        assert uv.properties == dict(r=True, g=True, b=False, a=False)
        transform = uv.inputs[""][0]
        assert transform.properties == dict(transform_source_type="world", transform_type="tangent")
        div = transform.inputs[""][0]
        assert div.kind == "Divide" and div.inputs["A"][0].kind == "WorldPosition"
        assert div.inputs["B"][0].properties["default_value"] == (cm, cm, cm, 1)


for surface in SURFACES:
    for mode in (None, "missing transform", "bad link"):
        run(surface, mode)
try:
    run(SURFACES[0], "bad normal")
except RuntimeError as error:
    assert "Concrete" in str(error) and "normal" in str(error)
else:
    raise AssertionError("A disconnected normal channel must fail the import")
print(f"SURFACES: {len(SURFACES)} sets x 3 projection paths and disconnected normal rejection passed")

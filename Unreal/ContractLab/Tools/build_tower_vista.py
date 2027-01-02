"""Build only the unlit city material. Run through SetupTowerVista.ps1."""
import unreal as u

folder = "/Game/Operator/Materials"
name = "M_TowerVista"
path = f"{folder}/{name}"
library = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary

# World-aligned lit office strips use the floor offset to follow their buildings.
# Fade fine lines as they approach the pixel grid. No time, animation or flicker.
code = """
float3 p = World.xyz + float3(0,0,Rise);
float3 n = abs(cross(ddx(p),ddy(p)));
n /= max(0.00001,n.x+n.y+n.z);
float shade = 0.81 + 0.19*n.x + 0.31*n.z;
float2 cell = float2(n.x>n.y ? p.y : p.x, p.z) / float2(295,360);
float2 aa = clamp(fwidth(cell),0.002,0.5);
float2 f = abs(frac(cell)-0.5);
float2 pane = 1-smoothstep(float2(.4,.28)-aa,float2(.4,.28)+aa,f);
float2 index = floor(cell);
float seed = frac(dot(frac(index*float2(.1031,.13787)),float2(27.3,29.7)));
float detail = Windows*(1-n.z)*saturate(1-2*max(aa.x,aa.y));
float3 office = lerp(Tint.rgb*1.22,float3(.91,.76,.50),step(.87,seed));
return lerp(Tint.rgb*shade,lerp(Tint.rgb*.76,office,pane.x*pane.y),detail);
"""

if library.does_asset_exist(path):
    mat = library.load_asset(path)
    if not isinstance(mat, u.Material):
        raise RuntimeError(f"Unexpected asset at {path}")
    edit.delete_all_material_expressions(mat)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, u.Material, u.MaterialFactoryNew())
mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("used_with_instanced_static_meshes", True)
node = edit.create_material_expression(mat, u.MaterialExpressionCustom, -450, 0)
inputs = []
sources = []
for i, (key, kind) in enumerate([
    ("World", u.MaterialExpressionWorldPosition),
    ("Tint", u.MaterialExpressionVectorParameter),
    ("Rise", u.MaterialExpressionScalarParameter),
    ("Windows", u.MaterialExpressionScalarParameter),
]):
    pin = u.CustomInput()
    pin.set_editor_property("input_name", key)
    inputs.append(pin)
    src = edit.create_material_expression(mat, kind, -850, i * 220)
    if key != "World":
        src.set_editor_property("parameter_name", key)
    if key == "Tint":
        src.set_editor_property("default_value", u.LinearColor(.25, .35, .43, 1))
    sources.append((src, key))
node.set_editor_property("inputs", inputs)
node.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
node.set_editor_property("code", code)
for src, key in sources:
    if not edit.connect_material_expressions(src, "", node, key):
        raise RuntimeError(f"Missing {key} input")
if not edit.connect_material_property(node, "", u.MaterialProperty.MP_EMISSIVE_COLOR):
    raise RuntimeError("Missing emissive output")
edit.recompile_material(mat)
if not library.save_loaded_asset(mat, only_if_is_dirty=False):
    raise RuntimeError(f"Could not save {path}")
u.log("TOWER vista ready")

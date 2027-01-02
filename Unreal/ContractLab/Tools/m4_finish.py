"""Optional M4 material graph. Only built by SetupOperator.ps1 -Rebuild m4finish.

Keep the glTF channels used by M_Person. The receiver and the furniture
can share a UV atlas, so separate them by the actual metal mask per pixel.
"""
SOURCE = "/Game/Operator/Guns/M4"
DEST = "/Game/Operator/M4Finish"

# All colour operations are in linear space. Give the darkest blued metal
# a cool graphite shoulder, fading out on paint, markings and exposed metal.
ALBEDO = """
float3 base = saturate(Albedo.rgb * Dye.rgb);
float value = dot(base, float3(.2126, .7152, .0722));
float dark = 1.0 - smoothstep(.055, .28, value);
float3 tone = lerp(float3(.86, .99, 1.16), float3(.78, .98, 1.28), Alloy);
float3 low = lerp(float3(.005,.006,.008), float3(.014,.019,.026), Alloy);
return saturate(lerp(base, base * tone * 1.15 + low, dark));
"""
# Keep variation across the source maps. Cap mirror-like highlights on
# dark steel and leave the polymer visibly more diffuse.
ROUGH = """
float r = saturate(Packed.g * Factor);
return lerp(.33 + .60*r, .17 + .60*r, Alloy);
"""
METAL = "return saturate(Packed.b * Factor);"

# A broad overhead reflection and a side bounce follow the existing normal
# map as the rifle turns. The bounce sits well below the horizon: the
# player looks down at the upright receiver wall, so that is what it reflects
# at idle. No new maps, lights, outlines or time noise.
FILL = """
float sky = smoothstep(-.4, .85, UV.z);
float side = saturate(1.0 - abs(UV.z + .5) * 1.4);
float grazing = saturate(Edge);
float3 fill = Paint * (.17 + sky * .45);
float3 sheen = float3(.70, .88, 1.10) * (.012 + .026 * Alloy);
return fill + sheen * (.58 * sky * sky + .80 * side * side + .22 * grazing);
"""


def surface(u, material, texture, scalar, tint, albedo, hlsl, custom, to):
    prop = u.MaterialProperty
    packed = texture("Rough", "R", u.MaterialSamplerType.SAMPLERTYPE_MASKS, 800)
    normal = texture("Normal", "N", u.MaterialSamplerType.SAMPLERTYPE_NORMAL, 500)
    alloy = hlsl(material, METAL, 1, Packed=packed, Factor=scalar("Metal", 0, 1200))
    rough = hlsl(material, ROUGH, 1, Packed=packed, Factor=scalar("Roughness", 1, 1100), Alloy=alloy)
    paint = hlsl(material, ALBEDO, 3, Albedo=albedo, Dye=tint, Alloy=alloy)
    edge = u.MaterialEditingLibrary.create_material_expression(material, u.MaterialExpressionFresnel, -900, 1400)
    fill = custom(material, FILL, 3, u.MaterialExpressionReflectionVectorWS, Paint=paint, Alloy=alloy, Edge=edge)
    for node, channel in ((paint, prop.MP_BASE_COLOR), (normal, prop.MP_NORMAL),
                          (alloy, prop.MP_METALLIC), (rough, prop.MP_ROUGHNESS),
                          (fill, prop.MP_EMISSIVE_COLOR)):
        to(node, channel)


def build(u, need, textured):
    """Read the imported M4. Only the trial folder and its own master are writable."""
    lib = u.EditorAssetLibrary
    edit = u.MaterialEditingLibrary
    inputs = {}
    for name in ("SM_M4", "SM_M4_Mag", "SM_M4_Bolt"):
        mesh = need("/Game/Operator/Guns/" + name)
        for slot in mesh.static_materials:
            instance = slot.material_interface
            if not instance or not instance.get_path_name().startswith(SOURCE + "/MI_"):
                raise RuntimeError(f"{name} needs the detailed M4 material kit")
            key = instance.get_name()
            if key in inputs:
                continue
            maps = {k: edit.get_material_instance_texture_parameter_value(instance, param)
                    for k, param in (("C", "Color"), ("R", "Rough"), ("N", "Normal"))}
            if not all(maps.values()):
                raise RuntimeError(f"{key} lacks a colour, packed or normal texture")
            tint = edit.get_material_instance_vector_parameter_value(instance, "Tint")
            scalars = {p: edit.get_material_instance_scalar_parameter_value(instance, p)
                       for p in ("Metal", "Roughness")}
            inputs[key] = maps, tint, scalars
    if not inputs:
        raise RuntimeError("No M4 material slots")
    master = textured(next(iter(inputs.values()))[0], finish=True)
    for key, (maps, tint, scalars) in inputs.items():
        path = DEST + "/" + key
        instance = need(path) if lib.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(
            key, DEST, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
        edit.set_material_instance_parent(instance, master)
        for kind, param in (("C", "Color"), ("R", "Rough"), ("N", "Normal")):
            edit.set_material_instance_texture_parameter_value(instance, param, maps[kind])
        edit.set_material_instance_vector_parameter_value(instance, "Tint", tint)
        for param, value in scalars.items():
            edit.set_material_instance_scalar_parameter_value(instance, param, value)
        edit.update_material_instance(instance)
        if not lib.save_loaded_asset(instance, False):
            raise RuntimeError(f"Could not save {path}")
        u.log(f"OPERATOR_M4_FINISH built {path} {scalars}")

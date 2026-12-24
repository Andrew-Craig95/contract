"""Material graphs for the static, planar architecture in ContractLab."""


def surface_coordinates(u, material, name, cm, log, tiles=4):
    """Project scaled world position onto a flat face's tangent and bitangent.

    Share the two coordinates across all texture channels. The normal map
    stays in tangent space. No engine Content assets or named function pins
    are needed. Only call this for a newly created architectural material.
    """
    edit = u.MaterialEditingLibrary
    created = []

    def node(cls, x, y, **properties):
        expr = edit.create_material_expression(material, cls, x, y)
        if not expr:
            raise RuntimeError(f"Could not create {cls} for {name}")
        created.append(expr)
        for key, value in properties.items():
            expr.set_editor_property(key, value)
        return expr

    def link(src, dst, pin=""):
        if not edit.connect_material_expressions(src, "", dst, pin):
            raise RuntimeError(f"Could not connect {src} to {dst} input {pin}")

    try:
        position = node(u.MaterialExpressionWorldPosition, -2050, -420)
        size = node(u.MaterialExpressionVectorParameter, -2050, -200,
                    parameter_name="Repeat size cm", default_value=u.LinearColor(cm, cm, cm, 1))
        scaled = node(u.MaterialExpressionDivide, -1730, -410)
        link(position, scaled, "A")
        link(size, scaled, "B")
        tangent = node(u.MaterialExpressionTransform, -1510, -410,
                       transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                       transform_type=u.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
        link(scaled, tangent)
        uv = node(u.MaterialExpressionComponentMask, -1250, -410, r=True, g=True, b=False, a=False)
        link(tangent, uv)
        return uv
    except Exception as exc:
        # Remove only this attempt's nodes, never existing material or level content.
        for expr in reversed(created):
            edit.delete_material_expression(material, expr)
        log(f"{name}: using mesh UVs ({tiles} repeats). World projection unavailable: {exc}")
        return node(u.MaterialExpressionTextureCoordinate, -1250, -410,
                    u_tiling=float(tiles), v_tiling=float(tiles))


def build_surface_graph(u, material, name, textures, cm, metal, tint, log):
    edit = u.MaterialEditingLibrary
    uv = surface_coordinates(u, material, name, cm, log)
    sampler = u.MaterialSamplerType
    outputs = u.MaterialProperty

    def parameter(cls, label, value, x, y):
        expr = edit.create_material_expression(material, cls, x, y)
        expr.set_editor_property("parameter_name", label)
        expr.set_editor_property("default_value", value)
        return expr

    def sample(kind, mode, y):
        expr = edit.create_material_expression(material, u.MaterialExpressionTextureSampleParameter2D, -960, y)
        expr.set_editor_property("parameter_name", kind.title() + " map")
        expr.set_editor_property("texture", textures[kind])
        expr.set_editor_property("sampler_type", mode)
        # The first input is the coordinate input, regardless of its display label.
        if not edit.connect_material_expressions(uv, "", expr, ""):
            raise RuntimeError(f"Missing texture coordinates for {name}/{kind}")
        return expr

    def multiply(src, channel, factor, y):
        expr = edit.create_material_expression(material, u.MaterialExpressionMultiply, -240, y)
        if not (edit.connect_material_expressions(src, channel, expr, "A")
                and edit.connect_material_expressions(factor, "", expr, "B")):
            raise RuntimeError(f"Missing multiply input for {name}")
        return expr

    color = sample("color", sampler.SAMPLERTYPE_COLOR, -530)
    normal = sample("normal", sampler.SAMPLERTYPE_NORMAL, -100)
    rough = sample("rough", sampler.SAMPLERTYPE_LINEAR_COLOR, 330)
    tone = parameter(u.MaterialExpressionVectorParameter, "Surface tint", u.LinearColor(*tint, 1), -530, -390)
    strength = parameter(u.MaterialExpressionScalarParameter, "Roughness multiplier", 1.0, -530, 490)
    metallic = parameter(u.MaterialExpressionScalarParameter, "Metallic", float(metal), -420, 680)
    for value, prop in (
        (multiply(color, "", tone, -500), outputs.MP_BASE_COLOR),
        (normal, outputs.MP_NORMAL),
        (multiply(rough, "R", strength, 330), outputs.MP_ROUGHNESS),
        (metallic, outputs.MP_METALLIC),
    ):
        if not edit.connect_material_property(value, "", prop):
            raise RuntimeError(f"Failed to connect {name} material output {prop}")

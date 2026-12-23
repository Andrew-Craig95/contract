extends RefCounted
## Cosmetic surface overrides. Never touch weapon proportions, animations or ballistics.
const MICRO := preload("res://assets/textures/exchange/satin_steel_nor.jpg")
static var _materials: Dictionary = {}

static func apply_to(instance: MeshInstance3D, weapon: String) -> void:
	if "--legacy" in OS.get_cmdline_user_args():
		return
	for i in instance.mesh.get_surface_count():
		var source := instance.mesh.surface_get_material(i) as StandardMaterial3D
		if not source:
			continue
		var key := [source.get_instance_id(), weapon]
		if not _materials.has(key):
			var finish := source.duplicate() as StandardMaterial3D
			finish.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC
			if not source.albedo_texture:
				var name := source.resource_name.to_lower()
				if "glass" in name:
					finish.albedo_color = Color("#34434a")
					finish.roughness = 0.24
				elif "dark" in name or "plastic" in name or "grip" in name:
					finish.albedo_color = Color("#252a2d")
					finish.roughness = 0.76
					finish.metallic = 0.06
				elif weapon != "Knife":
					finish.albedo_color = source.albedo_color.lerp(Color("#454d51"),0.48)
					finish.roughness = 0.49
					finish.metallic = 0.62
					finish.normal_enabled = true
					finish.normal_texture = MICRO
					finish.normal_scale = 0.28
			_materials[key] = finish
		instance.set_surface_override_material(i, _materials[key])

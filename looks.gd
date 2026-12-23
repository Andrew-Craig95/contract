extends RefCounted
## Shared surfaces, so nothing in the world is ever one flat colour

static var _made := {}
static var _wear: NoiseTexture2D
static var _camo: ImageTexture

## Soft blotches of dirt and fading, light enough to multiply over any colour
static func wear() -> NoiseTexture2D:
	if _wear == null:
		var noise := FastNoiseLite.new()
		noise.seed = 4
		noise.frequency = 0.02
		noise.fractal_octaves = 5
		var ramp := Gradient.new()
		ramp.offsets = PackedFloat32Array([0.0, 0.35, 0.6, 1.0])
		ramp.colors = PackedColorArray([Color(0.74, 0.72, 0.69), Color(0.88, 0.87, 0.86), Color(0.96, 0.96, 0.96), Color.WHITE])
		_wear = NoiseTexture2D.new()
		_wear.width = 512
		_wear.height = 512
		_wear.seamless = true
		_wear.generate_mipmaps = true
		_wear.noise = noise
		_wear.color_ramp = ramp
	return _wear

static func _base(key: Array, c: Color, normal: String, depth: float, tiling: float) -> StandardMaterial3D:
	if _made.has(key):
		return _made[key]
	var mat := StandardMaterial3D.new()
	mat.albedo_color = c
	mat.albedo_texture = wear()
	mat.normal_enabled = true
	mat.normal_scale = depth
	mat.normal_texture = load("res://assets/textures/%s_nor.jpg" % normal)
	mat.uv1_triplanar = true
	mat.uv1_world_triplanar = true
	mat.uv1_scale = Vector3.ONE * tiling
	_made[key] = mat
	return mat

## Painted plaster or stone
static func paint(c: Color, rough := 0.85) -> StandardMaterial3D:
	var mat := _base(["paint", c, rough], c, "grey_plaster_02", 0.5, 0.8)
	mat.roughness = rough
	return mat

## Stained timber: the grain comes from the floorboards
static func wood(c: Color) -> StandardMaterial3D:
	var mat := _base(["wood", c], c, "wood_floor_worn", 0.7, 1.1)
	mat.albedo_texture = load("res://assets/textures/wood_floor_worn_diff.jpg")
	mat.albedo_color = Color(c.r * 1.9, c.g * 2.8, c.b * 4.2)
	mat.roughness = 0.75
	return mat

static func cloth(c: Color) -> StandardMaterial3D:
	var mat := _base(["cloth", c], c, "cloth", 0.8, 3.0)
	mat.roughness = 1.0
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	return mat

static func metal(c: Color, rough := 0.4, shine := 0.75) -> StandardMaterial3D:
	var mat := _base(["metal", c, rough, shine], c, "metal", 0.35, 1.6)
	mat.metallic = shine
	mat.roughness = rough
	return mat

static func gold() -> StandardMaterial3D:
	var mat := _base(["gold"], Color(0.95, 0.56, 0.12), "metal", 0.1, 3.0)
	mat.metallic = 1.0
	mat.roughness = 0.32
	mat.emission_enabled = true   # still gold in the shade
	mat.emission = Color(0.07, 0.035, 0.0)
	return mat

## Grey blotches in four shades, tinted per team
static func camo() -> ImageTexture:
	if _camo == null:
		var a := FastNoiseLite.new()
		a.frequency = 0.02
		a.fractal_octaves = 3
		var img := Image.create(256, 256, false, Image.FORMAT_RGB8)
		for y in 256:
			for x in 256:
				# four copies blended across, so the edges meet
				var u := x / 256.0
				var v := y / 256.0
				var n := lerpf(lerpf(a.get_noise_2d(x, y), a.get_noise_2d(x - 256, y), u), lerpf(a.get_noise_2d(x, y - 256), a.get_noise_2d(x - 256, y - 256), u), v)
				var shade := 0.55 if n < -0.12 else 0.8 if n < 0.02 else 1.0 if n < 0.14 else 1.3
				img.set_pixel(x, y, Color(shade, shade, shade) / 1.3)
		img.generate_mipmaps()
		_camo = ImageTexture.create_from_image(img)
	return _camo

## A gold bar: narrower on top, like the real thing
static func bar(size: Vector3) -> Mesh:
	var tool := SurfaceTool.new()
	tool.begin(Mesh.PRIMITIVE_TRIANGLES)
	var h := size / 2.0
	var t := 0.76
	var low := [Vector3(-h.x, -h.y, -h.z), Vector3(h.x, -h.y, -h.z), Vector3(h.x, -h.y, h.z), Vector3(-h.x, -h.y, h.z)]
	var top := [Vector3(-h.x * t, h.y, -h.z * 0.92), Vector3(h.x * t, h.y, -h.z * 0.92), Vector3(h.x * t, h.y, h.z * 0.92), Vector3(-h.x * t, h.y, h.z * 0.92)]
	var quads := [top]
	for i in 4:
		var j := (i + 1) % 4
		quads.append([low[i], low[j], top[j], top[i]])
	for q in quads:
		for i in [0, 1, 2, 0, 2, 3]:
			tool.set_smooth_group(-1)
			tool.add_vertex(q[i])
	tool.generate_normals()
	return tool.commit()

## Models sold as low poly are shaded flat. This rounds them off (edges sharper than about 60 degrees stay sharp)
## and wraps cloth round the rest pose. Positions are untouched, so what you can hit does not change.
static func refine(mesh: ArrayMesh, units: float, per_metre: float) -> ArrayMesh:
	if _made.has(mesh):
		return _made[mesh]
	var out := ArrayMesh.new()
	var tiling := units * per_metre
	var near := {}   # corner -> face normals that meet there, across surfaces
	var all: Array = []
	for s in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(s)
		all.append(arrays)
		var v: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var idx: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
		for i in range(0, idx.size(), 3):
			var face := (v[idx[i + 2]] - v[idx[i]]).cross(v[idx[i + 1]] - v[idx[i]])
			for k in 3:
				var at := (v[idx[i + k]] * units * 5000.0).round()
				if not near.has(at):
					near[at] = []
				near[at].append(face)
	for s in all.size():
		var arrays: Array = all[s]
		var v: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var n: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
		var uv := PackedVector2Array()
		var tangents := PackedFloat32Array()
		for i in v.size():
			var was := n[i]
			var sum := Vector3.ZERO
			for face: Vector3 in near.get((v[i] * units * 5000.0).round(), []):
				if face.normalized().dot(was) > 0.45:
					sum += face
			n[i] = sum.normalized() if sum.length() > 0.0 else was
			var a := was.abs()   # box mapping by the old flat normal, so a face never straddles two sides
			var along := Vector3.RIGHT
			if a.x >= a.y and a.x >= a.z:
				uv.append(Vector2(v[i].z, v[i].y) * tiling)
				along = Vector3.BACK
			elif a.y >= a.z:
				uv.append(Vector2(v[i].x, v[i].z) * tiling)
			else:
				uv.append(Vector2(v[i].x, v[i].y) * tiling)
			along = (along - n[i] * along.dot(n[i])).normalized()
			tangents.append_array([along.x, along.y, along.z, 1.0])
		arrays[Mesh.ARRAY_NORMAL] = n
		arrays[Mesh.ARRAY_TEX_UV] = uv
		arrays[Mesh.ARRAY_TANGENT] = tangents
		out.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, mesh.surface_get_format(s) & Mesh.ARRAY_FLAG_USE_8_BONE_WEIGHTS)
		out.surface_set_material(s, mesh.surface_get_material(s))
	_made[mesh] = out
	return out

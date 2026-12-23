extends Node3D
## Builds the 5v5 arena in code, then spawns the player and the match.
## Your base is at +Z. Everything is placed for one half and rotated half a turn for the other,
## so neither side has an advantage.

const Player := preload("res://player.gd")
const BARRIER := preload("res://assets/models/props/concrete_road_barrier/concrete_road_barrier.gltf")
const CRATE := preload("res://assets/models/props/wooden_military_crate/wooden_military_crate.gltf")
const HALF := Vector2(34, 46)
const SURFACES := {
	"yellow": "yellow_plaster", "brick": "red_brick_03", "factory": "factory_brick",
	"cobble": "cobblestone_floor_04", "asphalt": "asphalt_02", "tiles": "clay_roof_tiles_02", "boards": "wood_floor_worn",
	"sheet": "corrugated_iron_02", "container": "container_side", "stone": "white_sandstone_bricks", "grey": "grey_plaster_02"}
const Bullet := preload("res://bullet.gd")
const STUFF := {"crate": "wood", "metal": "steel", "container": "steel"}  # what bullets can go through, see bullet.gd
const DOOR := 2.2        # door height
const ROOF := 3.2

var boxes: Array = []  # [centre, size] of every obstacle, for the minimap
var _materials := {}
var _dress: Node3D
const Dress := preload("res://dress.gd")

func _ready() -> void:
	_materials = {
		"floor": _material("floor", 0.35), "wall": _material("wall", 0.35),
		"crate": _material("crate", 0.7), "metal": _material("metal", 0.6)}
	for kind: String in SURFACES:
		_materials[kind] = _material(SURFACES[kind], 0.45)
	# Same textures, different paint
	_materials.container.albedo_color = Color(0.5, 0.75, 1.0)
	_materials.crate.albedo_color = Color(1.5, 1.15, 0.8)
	_materials.wall.albedo_color = Color(1.25, 1.25, 1.22)
	_materials["paving"] = _materials.floor.duplicate()
	_materials.paving.albedo_color = Color(2.0, 1.8, 1.5)
	_materials.plaster = _materials.grey.duplicate()
	_materials.plaster.albedo_color = Color(1.0, 0.88, 0.68)
	_materials["pink"] = _materials.grey.duplicate()
	_materials.pink.albedo_color = Color(0.95, 0.62, 0.5)
	_materials.grey.albedo_color = Color(0.85, 0.92, 0.95)
	_dress = Dress.new()
	_dress.arena = self
	add_child(_dress)
	_add_light()
	_box(Vector3(0, -0.5, 0), Vector3(HALF.x * 2, 1, HALF.y * 2), "floor")
	for s in [1, -1]:
		_box(Vector3(HALF.x + 0.5, 2.5, 0) * Vector3(s, 1, s), Vector3(1, 5, HALF.y * 2 + 2), "factory")
		_box(Vector3(0, 2.5, HALF.y + 0.5) * Vector3(s, 1, s), Vector3(HALF.x * 2, 5, 1), "factory")
		_half(s)
	_dress.build()
	_bake_navigation()

	var player := Player.new()
	add_child(player)
	var game := preload("res://match.gd").new()
	game.player = player
	game.arena = self
	player.game = game
	add_child(game)
	_smooth_textures()

## From base to the middle: base, walled yards (safe cash), roofed houses, then the three open sites.
## Doors never line up, so you only get a long view once you step onto a site.
func _half(s: int) -> void:
	_wall(s, true, 32, -34, 34, 3.5, [[-24.5, -21.5, "open"], [-1.5, 1.5, "open"], [21.5, 24.5, "open"]])
	for x in [-11, 11]:
		_wall(s, false, x, 20.25, 31.75, 3.5, [[24.5, 27, "open"]])   # yard to yard
		_wall(s, false, x, 9.25, 19.75, ROOF, [[15.5, 18, "door"]])   # house to house
	# Houses: way in from the yards, doors and windows onto the sites
	_wall(s, true, 20, -34, 34, ROOF, [[-31, -28.5, "door"], [-17, -14.5, "door"], [-8, -5.5, "door"],
		[5.5, 8, "door"], [14.5, 17, "door"], [28.5, 31, "door"]])
	_wall(s, true, 9, -34, 34, ROOF, [[-30, -27.5, "window"], [-26, -22.5, "door"], [-19.2, -16.7, "door"], [-13.4, -11.5, "door"],
		[-7, -4.8, "window"], [-2, 2, "door"], [4.8, 7, "window"],
		[11.5, 13.4, "door"], [16.7, 19.2, "door"], [22.5, 26, "door"], [27.5, 30, "window"]])
	for x in [-22.5, 0, 22.5]:
		_at(s, x, 14.2, Vector3(8.4, ROOF, 0.4), "wall")
		_at(s, x, 17.1, Vector3(0.4, ROOF, 5.4), "wall")  # two back rooms
		_lamp(s, x, 12)
		_lamp(s, x, 17)
	for x in [-21, 21, -8.4, 8.4]:
		_at(s, x, 10.3, Vector3(0.4, ROOF, 2.1), "wall")  # corners to hold
	for x in [-31.8, 31.8]:
		_at(s, x, 14.2, Vector3(4, ROOF, 0.4), "wall")
	for x in [-13.2, 13.2]:
		_at(s, x, 14.2, Vector3(3.6, ROOF, 0.4), "wall")
	_slab(s, 0, 14.5, Vector2(68, 11.5))
	# Connector between the middle and a side site, with a dogleg inside
	_wall(s, false, 10, -8.75, 8.75, ROOF, [[4, 6.4, "door"]])
	_wall(s, false, 14, -8.75, 8.75, ROOF, [[-6.4, -4, "door"]])
	_at(s, 11.2, 1.5, Vector3(1.9, ROOF, 0.4), "wall")
	_at(s, 12.8, -1.5, Vector3(1.9, ROOF, 0.4), "wall")
	_slab(s, 12, 0, Vector2(4.5, 17.5))
	_lamp(s, 12, 4)
	_lamp(s, 12, -4)
	# Middle site: the vault, open in the middle of each side
	for k in [-4, 4]:
		_at(s, k, 6, Vector3(4, 3, 0.6), "wall")
		_at(s, 6, k, Vector3(0.6, 3, 4.6), "wall")
	_at(s, 0, 3.2, Vector3(1.8, 1.2, 0.6), "metal")
	_at(s, 8.6, 1.2, Vector3(1.2, 1.2, 1.2), "crate")
	# Side sites: the same cover seen from both ends
	for k in [-1, 1]:
		_at(s, 24 + k * 5.5, k, Vector3(2.4, 2.6, 5), "metal")
		_at(s, 24 + k * 7.5, k * -6.4, Vector3(2, 1.3, 2), "crate")
		_prop(s, CRATE, 24 - k * 3.6, k * 5.6, 2.0, 0)
		_prop(s, BARRIER, 24 + k * 2.4, k * 2.8, 1.3, 0)
	# Yards and base
	for x in [-14.5, 14.5, -7, 7]:
		_at(s, x, 25.6 if absf(x) > 10 else 24.5, Vector3(1, 2.6, 4), "metal")  # no looking from yard to yard
	for x in [-23, 0, 23]:
		_at(s, x, 35.5, Vector3(5, 3, 0.6), "wall")  # nor through the base exits
	for x in [-1, 1]:
		_at(s, x * 25.5, 23, Vector3(5, 2.6, 2.4), "metal")
		_prop(s, CRATE, x * 13, 29.8, 2.0, 90)
		_prop(s, CRATE, x * 9, 36, 2.0, 90)
	_prop(s, BARRIER, 0, 21.8, 1.3, 0)

## A wall along x (or z) with gaps: [from, to, "open" / "door" / "window"]
func _wall(s: int, along_x: bool, at: float, from: float, to: float, height: float, gaps: Array) -> void:
	var start := from
	for g in gaps:
		_piece(s, along_x, at, start, g[0], 0.0, height)
		var mid: float = (g[0] + g[1]) / 2.0
		var hole := Vector3(mid if along_x else at, 0, at if along_x else mid) * Vector3(s, 1, s)
		if g[2] != "open":
			_dress.frame(hole, along_x, g[1] - g[0], 0.0 if g[2] == "door" else 0.95, DOOR if g[2] == "door" else 1.8, absf(hole.x) > 11.5)
		if g[2] == "door":
			_piece(s, along_x, at, g[0], g[1], DOOR, height)
		elif g[2] == "window":
			_piece(s, along_x, at, g[0], g[1], 0.0, 0.95)
			_piece(s, along_x, at, g[0], g[1], 1.8, height)
		start = g[1]
	_piece(s, along_x, at, start, to, 0.0, height)

func _piece(s: int, along_x: bool, at: float, from: float, to: float, low: float, high: float) -> void:
	var mid := (from + to) / 2.0
	var pos := Vector3(mid if along_x else at, (low + high) / 2.0, at if along_x else mid)
	var size := Vector3(to - from if along_x else 0.5, high - low, 0.5 if along_x else to - from)
	pos *= Vector3(s, 1, s)
	_box(pos, size, _skin(pos), low == 0.0)
	if low == 0.0 and high > 2.0:
		_dress.skirting(pos, size, high > ROOF)

## What a wall is made of depends on where it stands: market, bank or depot, and plaster round the yards
func _skin(pos: Vector3) -> String:
	if absf(pos.z) > 20.5:
		return "plaster"
	return "yellow" if pos.x < -10.5 else "stone" if pos.x < 10.5 else "wall"  # never red: enemies wear red

func _slab(s: int, x: float, z: float, size: Vector2) -> void:
	_box(Vector3(x * s, ROOF + 0.1, z * s), Vector3(size.x, 0.2, size.y), "floor")

func _lamp(s: int, x: float, z: float) -> void:
	var l := OmniLight3D.new()
	l.position = Vector3(x * s, 2.8, z * s)
	l.omni_range = 9.0
	l.light_energy = 0.8
	l.light_color = Color(1, 0.9, 0.75)
	add_child(l)

func _at(s: int, x: float, z: float, size: Vector3, kind: String) -> void:
	var pos := Vector3(x * s, size.y / 2.0, z * s)
	if kind == "wall":
		kind = _skin(pos)
	elif kind == "metal" and size.y > 2.0:
		var yard := absf(z) > 9.0
		kind = "container" if pos.x > 0.0 else "grey" if yard else "crate"
		if yard:
			_dress.yard_block(pos, size)
	elif kind == "crate":
		_dress.crate(pos, size)
	_box(pos, size, kind)

func _collider(pos: Vector3, size: Vector3) -> StaticBody3D:
	var body := StaticBody3D.new()
	body.position = pos
	var col := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	col.shape = shape
	body.add_child(col)
	add_child(body)
	return body

func _box(pos: Vector3, size: Vector3, kind: String, on_map := true) -> void:
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	mesh.material_override = _materials[kind]
	var body := _collider(pos, size)
	body.add_child(mesh)
	if STUFF.has(kind):
		Bullet.made_of(body, STUFF[kind])
	if kind != "floor" and on_map:
		boxes.append([pos, size])

## A detailed model with a box to collide with
func _prop(s: int, scene: PackedScene, x: float, z: float, size: float, turn: float) -> void:
	var model: Node3D = scene.instantiate()
	add_child(model)
	var box := AABB()
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var a := m.global_transform * m.get_aabb()
		box = a if box.size == Vector3.ZERO else box.merge(a)
	var basis := Basis(Vector3.UP, deg_to_rad(turn)).scaled(Vector3.ONE * size)
	var extent := (basis * box.size).abs()
	var centre := basis * box.get_center()
	model.transform = Transform3D(basis, Vector3(x * s - centre.x, -box.position.y * size, z * s - centre.z))
	var pos := Vector3(x * s, extent.y / 2.0, z * s)
	Bullet.made_of(_collider(pos, extent), "wood" if scene == CRATE else "stone", model)
	boxes.append([pos, extent])

func _material(kind: String, tiling: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = load("res://assets/textures/%s_diff.jpg" % kind)
	mat.normal_enabled = true
	mat.normal_scale = 0.6   # calm surfaces, so people stand out against them
	mat.normal_texture = load("res://assets/textures/%s_nor.jpg" % kind)
	mat.roughness_texture = load("res://assets/textures/%s_rough.jpg" % kind)
	mat.uv1_triplanar = true
	mat.uv1_world_triplanar = true
	mat.uv1_scale = Vector3.ONE * tiling
	return mat

## Keeps textures clean at a distance and at shallow angles instead of sparkling as you move
func _smooth_textures() -> void:
	for m: MeshInstance3D in find_children("*", "MeshInstance3D", true, false):
		if m.mesh == null:
			continue
		var used: Array = [m.material_override]
		for i in m.mesh.get_surface_count():
			used.append(m.mesh.surface_get_material(i))
			used.append(m.get_surface_override_material(i))
		for mat in used:
			if mat is BaseMaterial3D and mat.texture_filter == BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS:
				mat.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC

## Walkable map for the bots, built from the same boxes the player collides with
func _bake_navigation() -> void:
	var nav := NavigationMesh.new()
	nav.geometry_parsed_geometry_type = NavigationMesh.PARSED_GEOMETRY_STATIC_COLLIDERS
	nav.agent_radius = 0.5
	nav.agent_height = 1.5
	nav.agent_max_climb = 0.25
	var source := NavigationMeshSourceGeometryData3D.new()
	NavigationServer3D.parse_source_geometry_data(nav, source, self)
	NavigationServer3D.bake_from_source_geometry_data(nav, source)
	var region := NavigationRegion3D.new()
	region.navigation_mesh = nav
	add_child(region)

func _add_light() -> void:
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-46, 38, 0)
	sun.light_color = Color(1, 0.93, 0.82)
	sun.light_energy = 1.25
	sun.directional_shadow_max_distance = 70.0
	sun.shadow_enabled = true
	add_child(sun)
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	var sky := PanoramaSkyMaterial.new()
	sky.panorama = load("res://assets/textures/sky.hdr")
	env.sky.sky_material = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.7, 0.7, 0.75)
	env.ambient_light_energy = 0.6
	env.ssao_enabled = true
	env.glow_enabled = true
	env.glow_intensity = 0.35
	env.adjustment_enabled = true
	env.adjustment_saturation = 1.08
	env.adjustment_contrast = 1.04
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	var world := WorldEnvironment.new()
	world.environment = env
	add_child(world)

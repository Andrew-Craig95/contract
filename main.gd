extends Node3D
## Builds the 5v5 arena in code, then spawns the player and the match.
## Your base is at +Z. Everything is placed for one half and rotated half a turn for the other,
## so neither side has an advantage.

const Player := preload("res://player.gd")
const BARRIER := preload("res://assets/models/props/concrete_road_barrier/concrete_road_barrier.gltf")
const CRATE := preload("res://assets/models/props/wooden_military_crate/wooden_military_crate.gltf")
const HALF := Vector2(28, 42)

var boxes: Array = []  # [centre, size] of every obstacle, for the minimap
var _materials := {}

func _ready() -> void:
	_materials = {
		"floor": _material("floor", 0.35), "wall": _material("wall", 0.35),
		"crate": _material("crate", 0.7), "metal": _material("metal", 0.6)}
	_add_light()
	_box(Vector3(0, -0.5, 0), Vector3(HALF.x * 2, 1, HALF.y * 2), "floor")
	for s in [1, -1]:
		_box(Vector3(HALF.x + 0.5, 2.5, 0) * Vector3(s, 1, s), Vector3(1, 5, HALF.y * 2 + 2), "wall")
		_box(Vector3(0, 2.5, HALF.y + 0.5) * Vector3(s, 1, s), Vector3(HALF.x * 2, 5, 1), "wall")
		_half(s)
	_bake_navigation()

	var player := Player.new()
	add_child(player)
	var game := preload("res://match.gd").new()
	game.player = player
	game.arena = self
	player.game = game
	add_child(game)

func _half(s: int) -> void:
	# Base front wall with three exits
	for w in [[-22, 12], [-6.5, 7], [6.5, 7], [22, 12]]:
		_at(s, w[0], 28, Vector3(w[1], 3.5, 0.6), "wall")
	# Lane walls
	for x in [-10, 10]:
		_at(s, x, 15, Vector3(1, 3.5, 12), "wall")
	# The vault: four corners, open in the middle of each side
	for k in [-4, 4]:
		_at(s, k, 6, Vector3(4, 3.5, 0.6), "wall")
		_at(s, 6, k, Vector3(0.6, 3.5, 4.6), "wall")
	# Containers and long-lane blockers
	_at(s, 18, 4, Vector3(2.6, 2.6, 6), "metal")
	_at(s, -18.5, 14, Vector3(6, 2.6, 2.6), "metal")
	_at(s, 0, 13, Vector3(4, 2.2, 1), "metal")
	# Jump-up boxes
	_at(s, -13, 10.5, Vector3(2, 1.3, 2), "crate")
	_at(s, -15, 10.5, Vector3(2, 0.8, 2), "crate")
	_at(s, 14.5, 12, Vector3(2.4, 1.2, 2.4), "crate")
	# Low cover
	for p in [[20.5, 14, 0], [22.6, 14, 0], [-24, 7, 0], [-3, 9.5, 0], [12.5, 1.5, 90], [-7.5, 24, 0], [8, 23.5, 0]]:
		_prop(s, BARRIER, p[0], p[1], 1.3, p[2])
	for p in [[-24.5, 17, 90], [25.5, 18, 90], [-11.8, 3, 0], [8, 33, 0], [-9, 34, 90]]:
		_prop(s, CRATE, p[0], p[1], 2.0, p[2])

func _at(s: int, x: float, z: float, size: Vector3, kind: String) -> void:
	_box(Vector3(x * s, size.y / 2.0, z * s), size, kind)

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

func _box(pos: Vector3, size: Vector3, kind: String) -> void:
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	mesh.material_override = _materials[kind]
	_collider(pos, size).add_child(mesh)
	if kind != "floor":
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
	_collider(pos, extent)
	boxes.append([pos, extent])

func _material(kind: String, tiling: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = load("res://assets/textures/%s_diff.jpg" % kind)
	mat.normal_enabled = true
	mat.normal_texture = load("res://assets/textures/%s_nor.jpg" % kind)
	mat.roughness_texture = load("res://assets/textures/%s_rough.jpg" % kind)
	mat.uv1_triplanar = true
	mat.uv1_world_triplanar = true
	mat.uv1_scale = Vector3.ONE * tiling
	return mat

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
	sun.rotation_degrees = Vector3(-55, 30, 0)
	sun.shadow_enabled = true
	add_child(sun)
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	env.sky.sky_material = ProceduralSkyMaterial.new()
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.7, 0.7, 0.75)
	env.ambient_light_energy = 0.6
	env.ssao_enabled = true
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	var world := WorldEnvironment.new()
	world.environment = env
	add_child(world)

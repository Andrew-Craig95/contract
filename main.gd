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
# Real buildings scaled to these people, who stand 1.37 m tall
const DOOR := 1.85       # door height
const ROOF := 2.55
const YARD := 2.0        # street walls: nobody sees over them standing, not even with a jump
const LOW := 0.95        # stand to shoot over, crouch to hide
const BLOCK := 2.0       # containers and sheds: climb a crate, then the top
const EDGE := 3.2
const Cash := preload("res://cash.gd")
const Match := preload("res://match.gd")
const EconomicMatch := preload("res://economic_match.gd")
const NetConfig := preload("res://net_config.gd")
const NetSession := preload("res://network_session.gd")

const Lanes := preload("res://lanes.gd")
const Foundry := preload("res://foundry.gd")
const Exchange := preload("res://exchange.gd")
const District := preload("res://district.gd")
const DistrictMatch := preload("res://district_match.gd")
const MAPS := ["District", "Foundry", "Exchange", "Lanes", "Houses"]
var exchange: RefCounted = null

var map_name := "District"
var lanes: RefCounted = null
var boxes: Array = []  # [centre, size] of every obstacle, for the minimap
var machines := {}     # where you stand to use it -> the cash machine
var _materials := {}
var _dress: Node3D
var environment: Environment
const Dress := preload("res://dress.gd")

func _ready() -> void:
	NetConfig.from_args()
	map_name = _chosen_map()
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
	_materials["boards_solid"] = _materials.boards
	_dress = Dress.new()
	_dress.arena = self
	add_child(_dress)
	_add_light()
	if map_name in ["Exchange", "Foundry", "District"]:
		exchange = District.new() if map_name == "District" else Foundry.new() if map_name == "Foundry" else Exchange.new()
		exchange.a = self
		_materials.floor.albedo_color = Color(0.83,0.87,0.89)
		_materials.floor.normal_scale = 0.25
		if map_name == "Exchange":
			_materials.factory = _materials.grey.duplicate()
			_materials.factory.albedo_color = Color("#aeb8b9")
	elif map_name == "Lanes":
		lanes = Lanes.new()
		lanes.a = self
		_dress.lanes = true
	_box(Vector3(0, -0.5, 0), Vector3(HALF.x * 2, 1, HALF.y * 2), "floor")
	for s in [1, -1]:
		_box(Vector3(HALF.x + 0.5, EDGE / 2.0, 0) * Vector3(s, 1, s), Vector3(1, EDGE, HALF.y * 2 + 2), "factory")
		_box(Vector3(0, EDGE / 2.0, HALF.y + 0.5) * Vector3(s, 1, s), Vector3(HALF.x * 2, EDGE, 1), "factory")
		if not exchange:
			if lanes:
				lanes.half(s)
			else:
				_half(s)
			_machines(s)
		# Rooftops and the world beyond the walls are scenery: people stop, bullets and grenades do not
		if not exchange:
			_clip(Vector3(0, 6.5, 14.5 * s), Vector3(68, 7.4, 11.6))
			_clip(Vector3(12 * s, 6.5, 0), Vector3(4.8, 7.4, 18))
		_clip(Vector3((HALF.x + 0.5) * s, 7, 0), Vector3(1, 14, HALF.y * 2 + 2))
		_clip(Vector3(0, 7, (HALF.y + 0.5) * s), Vector3(HALF.x * 2, 14, 1))
	if exchange:
		exchange.build()
		environment.adjustment_saturation = 0.93
		environment.adjustment_contrast = 1.01
		environment.ambient_light_energy = 0.82
		environment.ambient_light_color = Color("#dce2e7")
		environment.sdfgi_energy = 0.8
		environment.ssao_intensity = 0.75
		environment.ssao_radius = 0.6
		environment.fog_enabled = false
	else:
		if lanes:
			lanes.middle()
		_machine(Vector3.ZERO, Vector3.ZERO, 0.0, true)
		_dress.build()
	_bake_navigation()

	if NetConfig.mode != "practice":   # one set of rules for everybody who is connected
		preload("res://movement.gd").use(preload("res://movement.gd").ONLINE)
	var player := Player.new()
	var game: Node = Match.new() if "--legacy" in OS.get_cmdline_user_args() else DistrictMatch.new() if map_name == "District" else EconomicMatch.new()
	game.player = player
	game.arena = self
	player.game = game
	var net: Node
	if NetConfig.mode != "practice" and game.is_economic():
		net = NetSession.new()
		net.name = "Network"
		net.game = game
		net.is_client = NetConfig.mode == "join"
		game.network = net
	add_child(player)
	add_child(game)
	if net:
		add_child(net)
	_smooth_textures()

## Set in the menu. Tests can ask for one with -- --map=Houses
func _chosen_map() -> String:
	if NetConfig.mode != "practice" and not "--legacy" in OS.get_cmdline_user_args():
		return "Foundry"
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--map="):
			var selected := arg.trim_prefix("--map=")
			return selected if selected in MAPS and not ("--legacy" in OS.get_cmdline_user_args() and selected in ["District", "Foundry", "Exchange"]) else "Lanes"
	if "--legacy" in OS.get_cmdline_user_args():
		return "Lanes"
	var file := ConfigFile.new()
	if file.load("user://settings.cfg") == OK:
		var selected: String = file.get_value("settings", "map_v24", "District")
		return selected if selected in MAPS else "District"
	return "District"

func drift_spots() -> Array:
	return Lanes.DRIFT if lanes else Match.DRIFT_SPOTS

## A slope up to a platform that starts at z = from.z and runs away from the middle
func _ramp(from: Vector3, to: Vector3, wide: float, run: float, s: int) -> void:
	var tilt := atan2(to.y, run)
	var long := Vector2(run, to.y).length()
	var turn := Basis(Vector3.RIGHT, tilt * s)
	var body := _collider(Vector3(from.x, to.y / 2.0, from.z + run / 2.0 * s) - turn.y * 0.1, Vector3(wide, 0.2, long))
	body.basis = turn
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = Vector3(wide, 0.2, long)
	mesh.mesh = box
	mesh.material_override = _materials.boards
	body.add_child(mesh)

## From base to the middle: base, walled yards (safe cash), roofed houses, then the three open sites.
## Doors never line up, so you only get a long view once you step onto a site.
func _half(s: int) -> void:
	_wall(s, true, 32, -34, 34, YARD, [[-24.5, -21.5, "open"], [-17, -14, "low"], [-1.5, 1.5, "open"], [14, 17, "low"], [21.5, 24.5, "open"]])
	for x in [-11, 11]:
		_wall(s, false, x, 20.25, 31.75, YARD, [[21.2, 23.4, "low"], [24.5, 27, "open"], [28.4, 30.8, "low"]])   # yard to yard
		_wall(s, false, x, 9.25, 19.75, ROOF, [[15.5, 18, "door"]])   # house to house
	# Houses: way in from the yards, doors and windows onto the sites
	_wall(s, true, 20, -34, 34, ROOF, [[-31, -28.5, "door"], [-21.4, -19.4, "window"], [-17, -14.5, "door"], [-8, -5.5, "door"], [-4.4, -2.6, "window"],
		[2.6, 4.4, "window"], [5.5, 8, "door"], [14.5, 17, "door"], [19.4, 21.4, "window"], [28.5, 31, "door"]])
	_wall(s, true, 9, -34, 34, ROOF, [[-33.2, -31.4, "window"], [-30, -27.5, "window"], [-26, -22.5, "door"], [-19.7, -17.3, "door"], [-13.4, -11.5, "door"],
		[-7, -4.8, "window"], [-2, 2, "door"], [4.8, 7, "window"],
		[11.5, 13.4, "door"], [17.3, 19.7, "door"], [22.5, 26, "door"], [27.5, 30, "window"], [31.4, 33.2, "window"]])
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
	_wall(s, false, 10, -8.75, 8.75, ROOF, [[-3.6, -1.6, "window"], [4, 6.4, "door"]])
	_wall(s, false, 14, -8.75, 8.75, ROOF, [[-6.4, -4, "door"], [1.6, 3.6, "window"]])
	_at(s, 11.2, 1.5, Vector3(1.9, ROOF, 0.4), "wall")
	_at(s, 12.8, -1.5, Vector3(1.9, ROOF, 0.4), "wall")
	_slab(s, 12, 0, Vector2(4.5, 17.5))
	_lamp(s, 12, 4)
	_lamp(s, 12, -4)
	# Middle site: a pavilion. Four pillars hold a roof you can see from anywhere, with a counter to shoot over
	# on one half of each side and a wall to hide behind on the other
	for k in [-1, 1]:
		_at(s, k * 5.8, 5.8, Vector3(1.0, 3.3, 1.0), "wall")
	_at(s, -3.7, 6, Vector3(3.0, LOW, 0.5), "wall")
	_at(s, 3.9, 6, Vector3(2.6, 1.9, 0.5), "wall")
	_at(s, 6, -3.7, Vector3(0.5, LOW, 3.0), "wall")
	_at(s, 6, 3.9, Vector3(0.5, 1.9, 2.6), "wall")
	_at(s, -2.2, 2.6, Vector3(1.6, LOW, 0.5), "wall")
	_at(s, 8.7, 1.2, Vector3(1.0, 1.0, 1.0), "crate")
	_at(s, 8.6, -7.4, Vector3(1.0, LOW, 1.0), "crate")
	# Side sites: the same cover seen from both ends
	for k in [-1, 1]:
		_at(s, 24 + k * 5.5, k, Vector3(2.4, BLOCK, 5), "metal")
		_at(s, 24 + k * 5.0, k * 4.15, Vector3(1.2, 1.0, 1.2), "crate")      # the step up onto it
		_at(s, 24 + k * 7.8, k * -6.4, Vector3(1.6, LOW, 1.6), "crate")
		_at(s, 24 - k * 0.9, k * 7.0, Vector3(2.6, LOW, 0.4), "wall")        # splits the view from door to door
		_at(s, 24 - k * 7.6, k * 0.4, Vector3(0.4, LOW, 2.6), "wall")
		_prop(s, CRATE, 24 - k * 3.6, k * 5.6, 1.6, 0)
		_prop(s, BARRIER, 24 + k * 2.4, k * 2.8, 1.0, 0)
	# Yards and base
	for x in [-14.5, 14.5, -7, 7]:
		_at(s, x, 25.6 if absf(x) > 10 else 24.5, Vector3(1, BLOCK, 4), "metal")  # no looking from yard to yard
	for x in [-23, 0, 23]:
		_at(s, x, 35.5, Vector3(5, YARD, 0.6), "wall")  # nor through the base exits
	for x in [-1, 1]:
		_at(s, x * 25.5, 23, Vector3(5, BLOCK, 2.4), "metal")
		_at(s, x * 22.3, 23.6, Vector3(1.2, 1.0, 1.2), "crate")
		_prop(s, CRATE, x * 13, 29.8, 1.6, 90)
		_prop(s, CRATE, x * 9, 36, 1.6, 90)
	_prop(s, BARRIER, 0, 24.0, 1.0, 0)

## Every cash machine is there from the start; the match decides which ones hold money
func _machines(s: int) -> void:
	for at: Vector3 in Match.SAFE_BAGS:
		var turn: float = Match.FACING[at]
		_machine(at * s, (at - Vector3(sin(turn), 0, cos(turn)) * 0.85) * s, turn + (PI if s < 0 else 0.0), false)
	if s > 0:
		for at: Vector3 in Match.FACING:
			if not at in Match.SAFE_BAGS:
				var turn: float = Match.FACING[at]
				_machine(at, at - Vector3(sin(turn), 0, cos(turn)) * 0.85, turn, false)

func _machine(stand: Vector3, at: Vector3, turn: float, big: bool) -> void:
	var m := Cash.new()
	m.big = big
	m.position = at
	m.rotation.y = turn
	add_child(m)
	m.build(self)
	machines[stand] = m

## Stops players only (layer 2)
func _clip(pos: Vector3, size: Vector3) -> void:
	_collider(pos, size).collision_layer = 2

## What is underfoot, for footsteps
func ground(pos: Vector3) -> String:
	if exchange and exchange.has_method("ground"):
		return exchange.ground(pos)
	if exchange:
		return "stone" if pos.y < 0.4 else "metal"
	if lanes and pos.y < 0.4 and absf(pos.z) > 9.0 and absf(pos.z) < 20.0 and pos.x > -7.25:
		return "stone"   # garage and depot have hard floors
	if pos.y > 0.4:  # on top of something
		return "metal" if pos.x > 0.0 and pos.y > 1.2 else "wood"
	var z := absf(pos.z)
	if z > 9.0 and z < 20.0 or absf(pos.x) > 10.0 and absf(pos.x) < 14.0 and z < 9.0:
		return "wood"
	return "cobble" if z >= 20.0 and z < 32.0 or z <= 9.0 and pos.x < -14.0 else "stone"

## A wall along x (or z) with gaps: [from, to, "open" / "door" / "window"]
func _wall(s: int, along_x: bool, at: float, from: float, to: float, height: float, gaps: Array) -> void:
	var start := from
	for g in gaps:
		_piece(s, along_x, at, start, g[0], 0.0, height)
		var mid: float = (g[0] + g[1]) / 2.0
		var hole := Vector3(mid if along_x else at, 0, at if along_x else mid) * Vector3(s, 1, s)
		if g[2] in ["door", "window"]:
			_dress.frame(hole, along_x, g[1] - g[0], 0.0 if g[2] == "door" else 0.85, DOOR if g[2] == "door" else 1.75, absf(hole.x) > 11.5)
		if g[2] == "door":
			_piece(s, along_x, at, g[0], g[1], DOOR, height)
		elif g[2] == "window":
			_piece(s, along_x, at, g[0], g[1], 0.0, 0.85)
			_piece(s, along_x, at, g[0], g[1], 1.75, height)
		elif g[2] == "loft":   # high up, for someone standing on the platform behind it
			_piece(s, along_x, at, g[0], g[1], 0.0, 1.42)
			_piece(s, along_x, at, g[0], g[1], 2.3, height)
			_dress.frame(hole, along_x, g[1] - g[0], 1.42, 2.3, true)
		elif g[2] == "low":
			_piece(s, along_x, at, g[0], g[1], 0.0, LOW)
			_dress.sill(hole + Vector3.UP * LOW, along_x, g[1] - g[0])
		start = g[1]
	_piece(s, along_x, at, start, to, 0.0, height)

func _piece(s: int, along_x: bool, at: float, from: float, to: float, low: float, high: float) -> void:
	var mid := (from + to) / 2.0
	var pos := Vector3(mid if along_x else at, (low + high) / 2.0, at if along_x else mid)
	var size := Vector3(to - from if along_x else 0.5, high - low, 0.5 if along_x else to - from)
	pos *= Vector3(s, 1, s)
	_box(pos, size, _skin(pos), low == 0.0)
	if low == 0.0 and high >= YARD:
		_dress.skirting(pos, size, high == YARD)

## What a wall is made of depends on where it stands: market, bank or depot, and plaster round the yards
func _skin(pos: Vector3) -> String:
	if absf(pos.z) > 20.5:
		return "plaster"
	return "yellow" if pos.x < -10.5 else "stone" if pos.x < 10.5 else "wall"  # never red: enemies wear red

func _slab(s: int, x: float, z: float, size: Vector2) -> void:
	_box(Vector3(x * s, ROOF + 0.1, z * s), Vector3(size.x, 0.2, size.y), "floor")

func _lamp(s: int, x: float, z: float) -> void:
	var l := OmniLight3D.new()
	l.position = Vector3(x * s, ROOF - 0.35, z * s)
	l.omni_range = 11.0
	l.omni_attenuation = 0.7
	l.light_energy = 2.9
	l.light_color = Color(1, 0.9, 0.75)
	add_child(l)

func _at(s: int, x: float, z: float, size: Vector3, kind: String) -> void:
	var pos := Vector3(x * s, size.y / 2.0, z * s)
	if kind == "wall":
		kind = _skin(pos)
	elif kind == "metal" and size.y >= BLOCK:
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

func _box(pos: Vector3, size: Vector3, kind: String, on_map := true) -> StaticBody3D:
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
	return body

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

var nav_region: NavigationRegion3D
var nav_bakes := 0                 # finished background bakes
var nav_busy := false
var _nav_source: NavigationMeshSourceGeometryData3D   # everything that never changes, read once
var _nav_again := false

func _nav_mesh() -> NavigationMesh:
	var nav := NavigationMesh.new()
	nav.geometry_parsed_geometry_type = NavigationMesh.PARSED_GEOMETRY_STATIC_COLLIDERS
	nav.agent_radius = 0.5
	nav.agent_height = 1.5
	nav.agent_max_climb = 0.25
	return nav

## Walkable map for the bots, built from the same boxes the player collides with
func _bake_navigation() -> void:
	var nav := _nav_mesh()
	_nav_source = NavigationMeshSourceGeometryData3D.new()
	var shut: Array = []
	if map_name == "District":
		nav.geometry_collision_mask = 1   # not the clips that only stop people
		for it in exchange.bank.shutters:   # these come and go, so they are added per bake
			shut.append(it.body)
			remove_child(it.body)
	NavigationServer3D.parse_source_geometry_data(nav, _nav_source, self)
	for body in shut:
		add_child(body)
	if map_name == "District":
		_gate_navigation()
	NavigationServer3D.bake_from_source_geometry_data(nav, _nav_now())
	nav_region = NavigationRegion3D.new()
	nav_region.navigation_mesh = nav
	add_child(nav_region)

## The base gates are cut out of the walkable map and bridged by links that only lead out, so no bot walks into a base
func _gate_navigation() -> void:
	for b in boxes:   # a solid house is hollow to the baker, which would put a floor inside it
		if b[1].x > 1.3 and b[1].z > 1.3 and b[1].y >= 1.5 and b[0].y - b[1].y / 2.0 < 0.1:
			var h: Vector3 = b[1] / 2.0
			_nav_source.add_projected_obstruction(PackedVector3Array([b[0] + Vector3(-h.x, 0, -h.z), b[0] + Vector3(h.x, 0, -h.z),
				b[0] + Vector3(h.x, 0, h.z), b[0] + Vector3(-h.x, 0, h.z)]), -0.5, b[1].y, true)
	for s in [1, -1]:
		for g in exchange.GATES:
			var z: float = exchange.BASE_Z * s
			_nav_source.add_projected_obstruction(PackedVector3Array([Vector3(g[0] * s, 0, z - 0.3), Vector3(g[1] * s, 0, z - 0.3),
				Vector3(g[1] * s, 0, z + 0.3), Vector3(g[0] * s, 0, z + 0.3)]), -0.5, 3.0, true)
			for k in [0.3, 0.7]:
				var link := NavigationLink3D.new()
				link.bidirectional = false
				link.start_position = Vector3(lerpf(g[0], g[1], k) * s, 0.1, z + 0.8 * s)
				link.end_position = Vector3(lerpf(g[0], g[1], k) * s, 0.1, z - 0.8 * s)
				add_child(link)

## The map as it stands: what never changes, plus whichever doors are shut
func _nav_now() -> NavigationMeshSourceGeometryData3D:
	if map_name != "District":
		return _nav_source
	var now := NavigationMeshSourceGeometryData3D.new()
	now.merge(_nav_source)
	for it in exchange.bank.closed():
		var box := BoxMesh.new()
		box.size = it[1]
		now.add_faces(box.get_faces(), Transform3D(Basis.IDENTITY, it[0]))
	return now

## Same region, new mesh, worked out on another thread. The old one stays in use until the new one is ready
func rebake_navigation() -> void:
	if nav_busy:
		_nav_again = true
		return
	nav_busy = true
	var nav := _nav_mesh()
	NavigationServer3D.bake_from_source_geometry_data_async(nav, _nav_now(), _nav_ready.bind(nav))

func _nav_ready(nav: NavigationMesh) -> void:
	nav_region.navigation_mesh = nav
	nav_bakes += 1
	nav_busy = false
	if _nav_again:
		_nav_again = false
		rebake_navigation()

func _add_light() -> void:
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-46, 38, 0)
	sun.light_color = Color(1, 0.93, 0.82)
	sun.light_energy = 1.1
	sun.directional_shadow_max_distance = 70.0
	sun.shadow_enabled = true
	add_child(sun)
	for way in [Vector3(-12, 215, 0), Vector3(-12, 125, 0), Vector3(25, 305, 0)]:  # faint, no shadows: nobody hides in a black corner
		var fill := DirectionalLight3D.new()
		fill.rotation_degrees = way
		fill.light_color = Color(0.8, 0.87, 1)
		fill.light_energy = 0.42
		fill.light_specular = 0.0
		fill.sky_mode = DirectionalLight3D.SKY_MODE_LIGHT_ONLY
		add_child(fill)
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = Sky.new()
	var sky := PanoramaSkyMaterial.new()
	sky.panorama = load("res://assets/textures/sky.hdr")
	env.sky.sky_material = sky
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR   # a floor under the bounced light, so no corner is black
	env.ambient_light_color = Color(0.72, 0.76, 0.85)
	env.ambient_light_energy = 0.62
	env.sdfgi_enabled = true   # sun and sky light bouncing off the walls
	env.sdfgi_use_occlusion = false   # it blackens rooms behind thin walls
	env.sdfgi_min_cell_size = 0.2
	env.sdfgi_cascades = 4
	env.sdfgi_energy = 1.3
	env.ssao_enabled = true
	env.ssao_radius = 0.7
	env.ssao_intensity = 1.0
	env.fog_enabled = true     # a little haze between here and the rooftops
	env.fog_light_color = Color(0.75, 0.82, 0.92)
	env.fog_density = 0.0012
	env.fog_sky_affect = 0.0
	env.glow_enabled = true
	env.glow_intensity = 0.2
	env.adjustment_enabled = true
	env.adjustment_saturation = 1.22
	env.adjustment_contrast = 1.0
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	env.tonemap_exposure = 1.05
	var world := WorldEnvironment.new()
	environment = env
	world.environment = env
	add_child(world)

func _unhandled_input(ev: InputEvent) -> void:
	if NetConfig.mode == "practice" and ev is InputEventKey and ev.pressed and not ev.echo and ev.physical_keycode == KEY_F12:
		get_tree().change_scene_to_file.call_deferred("res://boot.tscn")

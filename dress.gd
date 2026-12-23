extends Node3D
## Turns the plain arena into a place: a market street on the left, a stone bank in the middle and a brick
## depot on the right. Anything solid is placed for both teams, turned half way round, so it stays fair.

const PROPS := "res://assets/models/props/%s/%s.gltf"
const Bullet := preload("res://bullet.gd")
# What solid props are made of for bullets; the rest is wood
const STUFF := {"covered_car": "machine", "utility_box_02": "machine", "metal_trash_can": "light", "Barrel_01": "machine", "barrel_03": "machine",
	"street_lamp_01": "machine", "planter_box_01": "stone", "outdoor_table_chair_set_01": "light", "Sofa_01": "light",
	"steel_frame_shelves_01": "light", "worn_metal_rack": "light", "metal_office_desk": "light"}
const REAL := 0.765      # the world is built around a 1.37 m tall player, so real props shrink to match
const CLOTH := [Color(0.72, 0.16, 0.12), Color(0.13, 0.35, 0.42), Color(0.82, 0.58, 0.16), Color(0.2, 0.38, 0.2)]

var arena: Node3D
var _boxes := {}         # bounds per model, measured once
var _flat := {}          # plain colour materials
var _merged := {}

func build() -> void:
	_ground()
	for s in [1, -1]:
		_base(s)
		_yards(s)
		_houses(s)
		_sites(s)
		_facades(s)
	_roofs()
	_signs()
	_skyline()
	_merge()

# --- building blocks -----------------------------------------------------------------------

## A model standing on the floor (or at height y), turned in degrees. Solid ones get a box to collide with
func _put(s: int, model: String, x: float, z: float, turn := 0.0, solid := true, y := 0.0, size := REAL) -> void:
	var scene := Node3D.new()   # the model keeps its own scale inside this
	scene.add_child(load(PROPS % [model, model]).instantiate())
	add_child(scene)
	if not _boxes.has(model):
		var box := AABB()
		for m: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
			var a := m.global_transform * m.get_aabb()
			box = a if box.size == Vector3.ZERO else box.merge(a)
		_boxes[model] = box
	var bounds: AABB = _boxes[model]
	if model == "steel_frame_shelves_01":
		size *= 0.1   # this file is ten times life size
	var basis := Basis(Vector3.UP, deg_to_rad(turn + (180.0 if s < 0 else 0.0))).scaled(Vector3.ONE * size)
	var centre := basis * bounds.get_center()
	scene.transform = Transform3D(basis, Vector3(x * s - centre.x, y - bounds.position.y * size, z * s - centre.z))
	var small := maxf(maxf(bounds.size.x, bounds.size.y), bounds.size.z) * size < 0.6
	for m: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
		m.visibility_range_end = 25.0 if small else 60.0
		if small:
			m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	if solid:
		var turned := Basis(Vector3.UP, deg_to_rad(turn)) * bounds.size
		var extent := Vector3(absf(turned.x), bounds.size.y, absf(turned.z)) * size
		if int(turn) % 90 != 0:  # box around a prop standing at an angle
			extent.x = maxf(bounds.size.x, bounds.size.z) * size * 0.85
			extent.z = extent.x
		var pos := Vector3(x * s, y + extent.y / 2.0, z * s)
		Bullet.made_of(arena._collider(pos, extent), STUFF.get(model, "wood"), scene)
		arena.boxes.append([pos, extent])

func _colour(c: Color, rough := 0.85) -> StandardMaterial3D:
	if not _flat.has(c):
		var mat := StandardMaterial3D.new()
		mat.albedo_color = c
		mat.roughness = rough
		_flat[c] = mat
	return _flat[c]

## Decoration only: nothing collides with it
func _trim(pos: Vector3, size: Vector3, mat: Material, tilt := Vector3.ZERO) -> void:
	var box := BoxMesh.new()
	box.size = size
	_add(box, Transform3D(Basis.from_euler(tilt), pos), mat)

## All trim is merged into one mesh per material and area, or thousands of tiny boxes would eat the frame rate
func _add(mesh: Mesh, at: Transform3D, mat: Material) -> void:
	var key := [mat, floori(at.origin.x / 24.0), floori(at.origin.z / 24.0)]
	if not _merged.has(key):
		_merged[key] = SurfaceTool.new()
	_merged[key].append_from(mesh, 0, at)

func _merge() -> void:
	for key in _merged:
		var m := MeshInstance3D.new()
		m.mesh = _merged[key].commit()
		m.material_override = key[0]
		add_child(m)
	_merged.clear()

func _mat(kind: String) -> Material:
	return arena._materials[kind]

## Striped cloth awning on a wall facing +z or -z (face)
func _awning(x: float, z: float, face: float, width: float, y: float, tint: Color) -> void:
	var stripes := maxi(int(width / 0.4), 3)
	for i in stripes:
		var w := width / stripes
		_trim(Vector3(x - width / 2.0 + w * (i + 0.5), y, z + face * 0.5), Vector3(w, 0.03, 1.1),
			_colour(tint if i % 2 == 0 else Color(0.86, 0.82, 0.72)), Vector3(face * 0.42, 0, 0))

## A sagging line with little flags
func _bunting(a: Vector3, b: Vector3, flags: bool) -> void:
	var steps := maxi(int(a.distance_to(b) / 0.7), 4)
	var last := a
	for i in range(1, steps + 1):
		var t := float(i) / steps
		var p := a.lerp(b, t) + Vector3.DOWN * sin(t * PI) * a.distance_to(b) * 0.06
		var tilt := Basis.looking_at(p - last).get_euler()
		_trim((last + p) / 2.0, Vector3(0.015, 0.015, last.distance_to(p)), _colour(Color(0.08, 0.08, 0.08)), tilt)
		if flags and i < steps:
			_trim(p + Vector3.DOWN * 0.12, Vector3(0.02, 0.22, 0.2), _colour(CLOTH[i % CLOTH.size()]), tilt)
		last = p

# --- floors --------------------------------------------------------------------------------

func _ground() -> void:
	var top := 0.012
	for s in [1, -1]:
		_trim(Vector3(0, 0, 39.2 * s), Vector3(68, top, 13.6), _mat("asphalt"))
		_trim(Vector3(0, 0, 26 * s), Vector3(68, top, 12), _mat("cobble"))
		_trim(Vector3(0, 0, 14.5 * s), Vector3(68, top, 11), _mat("boards"))
		_trim(Vector3(12 * s, 0, 0), Vector3(4, top, 18), _mat("boards"))
	_trim(Vector3(-24, 0, 0), Vector3(20, top, 18), _mat("cobble"))
	_trim(Vector3(0, 0, 0), Vector3(20, top, 18), _mat("paving"))
	for i in 11:  # slab joints
		_trim(Vector3(-10 + i * 2, 0.002, 0), Vector3(0.05, 0.015, 18), _colour(Color(0.3, 0.28, 0.25)))
	for i in 10:
		_trim(Vector3(0, 0.002, -9 + i * 2), Vector3(20, 0.015, 0.05), _colour(Color(0.3, 0.28, 0.25)))
	_trim(Vector3(24, 0, 0), Vector3(20, top, 18), _mat("asphalt"))
	# Painted bays in the depot
	for i in 5:
		_trim(Vector3(17 + i * 3.4, 0.004, 0), Vector3(0.1, 0.018, 4.5), _colour(Color(0.75, 0.62, 0.15)))
	for s in [1, -1]:  # kerbs and lane lines in the bases
		for i in 8:
			_trim(Vector3(-28 + i * 8, 0.004, 37.6 * s), Vector3(2.2, 0.018, 0.14), _colour(Color(0.7, 0.7, 0.66)))
		_put(s, "water_manhole_cover", 6, 38.5, 0, false, -0.03)
		_put(s, "water_manhole_cover", -14, 23, 0, false, -0.03)

# --- areas ---------------------------------------------------------------------------------

func _base(s: int) -> void:
	_put(s, "covered_car", -29, 39.5, 0)
	_put(s, "covered_car", 26, 43.6, 90)
	_put(s, "covered_car", 14.5, 38.2, 0)
	_put(s, "utility_box_02", -8.5, 45.4, 180)
	_put(s, "metal_trash_can", 33.3, 36, 90)
	_put(s, "trashbag", 33.2, 37.6, 20, false)
	_put(s, "trashbag", 32.6, 34.6, 70, false)
	_put(s, "old_tyre", -33, 44, 0, false)
	_put(s, "Barrel_01", -32.8, 33.2, 0)
	_put(s, "barrel_03", -32.1, 33.0, 40, true)
	for x in [-18, 18]:
		_put(s, "street_lamp_01", x, 45.3, 180)
		_put(s, "planter_box_01", x * 0.72, 45.5, 0)
	for x in [-26, -10, 10, 27]:
		_put(s, "rollershutter_window_02", x, 32.42, 0, false, 0.9)

func _yards(s: int) -> void:
	for x in [-1, 1]:
		_put(s, "street_lamp_01", x * 18.2, 31.3, 180)
		_put(s, "outdoor_table_chair_set_01", x * 27.4, 31.1, 90)
		_put(s, "utility_box_02", x * 33.4, 24.4, 90)
		_put(s, "Barrel_01", x * 12.0, 20.9, 0)
		_put(s, "barrel_03", x * 12.6, 21.4, 30)
		_put(s, "cardboard_box_01", x * 33.2, 31.2, 15, false)
		_put(s, "cardboard_box_01", x * 32.7, 31.3, 50, false)
		_put(s, "cardboard_box_01", x * 33.1, 31.2, 70, false, 0.24)
		_put(s, "planter_box_01", x * 9.9, 31.3, 0)
		_put(s, "metal_trash_can", x * 4.6, 31.3, 0)
		_put(s, "hand_truck", x * 20.6, 20.8, 10, false)
		_put(s, "trashbag", x * 10.3, 20.9, 30, false)
		_put(s, "cement_bag", x * 22.1, 22.3, 0, false)
		_put(s, "cement_bag", x * 22.1, 22.35, 90, false, 0.12)
	# Lines from roof to roof
	_bunting(Vector3(-28, 3.4, 31.8) * Vector3(s, 1, s), Vector3(-24, 3.4, 20) * Vector3(s, 1, s), s > 0)
	_bunting(Vector3(-15, 3.4, 31.8) * Vector3(s, 1, s), Vector3(-19, 3.4, 20) * Vector3(s, 1, s), s > 0)
	_bunting(Vector3(28, 3.4, 31.8) * Vector3(s, 1, s), Vector3(20, 3.4, 20) * Vector3(s, 1, s), s < 0)
	_bunting(Vector3(-5, 3.4, 31.8) * Vector3(s, 1, s), Vector3(5, 3.4, 20) * Vector3(s, 1, s), false)

func _houses(s: int) -> void:
	for x in [-1, 1]:
		# Back rooms: somebody lives and works here
		_put(s, "Sofa_01", x * 24.4, 14.85, 0)
		_put(s, "wooden_bookshelf_worn", x * 25.4, 19.4, 180)
		_put(s, "metal_office_desk", x * 20, 14.85, 0)
		_put(s, "SchoolChair_01", x * 20.2, 15.6, 200, false)
		_put(s, "steel_frame_shelves_01", x * 20, 19.45, 180)
		_put(s, "steel_frame_shelves_01", x * 19, 19.45, 180)
		_put(s, "painted_wooden_cabinet", x * 33.3, 16.4, 90)
		_put(s, "Television_01", x * 33.3, 16.4, -90 * x, false, 0.93)
		_put(s, "cardboard_box_01", x * 33.2, 19.2, 25, false)
		_put(s, "cardboard_box_01", x * 32.7, 19.4, 60, false)
		# Front rooms, facing the site
		_put(s, "worn_metal_rack", x * 25.4, 13.75, 180)
		_put(s, "Shelf_01", x * 20.4, 13.85, 180)
		_put(s, "cardboard_box_01", x * 33.3, 9.8, 10, false)
		_put(s, "wooden_crate_02", x * 33.2, 13.7, 0)
		# The bank: counters in front, records behind
		_put(s, "metal_office_desk", x * 2.6, 13.65, 0)
		_put(s, "CashRegister_01", x * 2.6, 13.65, 180, false, 0.6)
		_put(s, "Sofa_01", x * 10.35, 12.2, 90)
		_put(s, "wooden_display_shelves_01", x * 0.5, 17, 90 * x)
		_put(s, "wooden_bookshelf_worn", x * 3.4, 19.4, 180)
		_put(s, "steel_frame_shelves_01", x * 9.6, 14.8, 0)
		_put(s, "Shelf_01", x * 2.0, 14.7, 0)
	_put(s, "modular_industrial_pipes_01", 13.6, 2.6, 270, false, 0.4)
	_put(s, "cardboard_box_01", 10.6, 0.2, 20, false)
	# Ceilings: pale plaster with beams, rather than bare slab
	_trim(Vector3(0, 3.19, 14.5 * s), Vector3(67.9, 0.02, 10.9), _mat("plaster"))
	for i in 27:
		_trim(Vector3(-32.5 + i * 2.5, 3.1, 14.5 * s), Vector3(0.18, 0.18, 10.9), _colour(Color(0.24, 0.16, 0.1)))
	# Rugs, pictures and notices
	for x in [-1, 1]:
		_rug(Vector3(x * 24.6 * s, 0, 16.4 * s), Vector2(2.6, 1.7), Color(0.45, 0.1, 0.1))
		_rug(Vector3(x * 30.5 * s, 0, 17 * s), Vector2(2.2, 3.0), Color(0.12, 0.25, 0.32))
		_rug(Vector3(x * 6 * s, 0, 17 * s), Vector2(3.4, 2.2), Color(0.42, 0.1, 0.12))
		_rug(Vector3(x * 5 * s, 0, 11.8 * s), Vector2(2.6, 1.6), Color(0.42, 0.1, 0.12))
		for p in [[24.4, 14.43], [20.6, 14.43], [6.2, 14.43], [3.0, 14.43]]:
			_picture(Vector3(x * p[0] * s, 1.75, p[1] * s), int(p[0]) + x)
		for p in [[24.6, 13.97], [6.6, 13.97], [1.2, 13.97]]:
			_picture(Vector3(x * p[0] * s, 1.75, p[1] * s), int(p[0]) - x)
		# Stock piled along the walls
		for p in [[18.8, 13.7, 0], [28.9, 19.4, 0], [16.3, 14.75, 0], [12.0, 19.3, 90]]:
			_put(s, "wooden_crate_02", x * p[0], p[1], p[2], false)
			_put(s, "cardboard_box_01", x * p[0] + 0.1, p[1], 12 + p[0], false, 0.37)
		_put(s, "cement_bag", x * 14.2, 19.4, 0, false)
		_put(s, "barrel_03", x * 11.6, 14.9, 0, false)
	# A hanging bulb over every lamp
	for x in [-22.5, 0, 22.5]:
		for z in [12, 17]:
			_trim(Vector3((x + (1.2 if z > 14 else 0.0)) * s, 3.05, z * s), Vector3(0.9, 0.06, 0.14), _glow())

func _rug(at: Vector3, size: Vector2, tint: Color) -> void:
	_trim(at, Vector3(size.x, 0.03, size.y), _colour(tint, 1.0))
	_trim(at, Vector3(size.x - 0.24, 0.034, size.y - 0.24), _colour(Color(0.75, 0.62, 0.4), 1.0))
	_trim(at, Vector3(size.x - 0.34, 0.038, size.y - 0.34), _colour(tint * 0.8, 1.0))

func _picture(at: Vector3, pick: int) -> void:
	var inks := [Color(0.3, 0.42, 0.45), Color(0.6, 0.45, 0.25), Color(0.28, 0.35, 0.22), Color(0.55, 0.25, 0.2)]
	_trim(at, Vector3(0.75, 0.55, 0.05), _colour(Color(0.2, 0.13, 0.08)))
	_trim(at, Vector3(0.63, 0.43, 0.07), _colour(Color(0.82, 0.78, 0.68)))
	_trim(at + Vector3.DOWN * 0.06, Vector3(0.5, 0.2, 0.08), _colour(inks[posmod(pick, inks.size())]))

func _glow() -> StandardMaterial3D:
	var mat := _colour(Color(1, 0.93, 0.78))
	mat.emission_enabled = true
	mat.emission = Color(1, 0.88, 0.65)
	mat.emission_energy_multiplier = 2.5
	return mat

func _sites(s: int) -> void:
	if s > 0:  # the camera consoles are solid; match.gd draws them
		for at in load("res://match.gd").CAMS:
			Bullet.made_of(arena._collider(at + Vector3.UP * 0.45, Vector3(0.4, 0.9, 0.6)), "machine")
	# Bank square
	var pale := _colour(Color(0.78, 0.73, 0.62))
	for k in [-1, 1]:
		for x in [2.15, 5.85]:  # columns and a cornice on the vault
			_trim(Vector3(k * x, 1.5, 6 * s), Vector3(0.36, 3.0, 0.76), pale)
			_trim(Vector3(6 * s, 1.5, k * (x + (0.25 if x > 5 else 0.0))), Vector3(0.76, 3.0, 0.36), pale)
		_trim(Vector3(k * 4, 3.08, 6 * s), Vector3(4.5, 0.22, 1.0), pale)
		_trim(Vector3(6 * s, 3.08, k * 4), Vector3(1.0, 0.22, 5.0), pale)
		_trim(Vector3(k * 4, 0.2, 6 * s), Vector3(4.3, 0.4, 0.8), pale)
		_trim(Vector3(6 * s, 0.2, k * 4), Vector3(0.8, 0.4, 4.8), pale)
		_trim(Vector3(k * 4, 1.75, 6.34 * s), Vector3(1.1, 1.9, 0.04), _colour(Color(0.42, 0.07, 0.09)))  # banners
		_trim(Vector3(k * 4, 2.1, 6.37 * s), Vector3(0.5, 0.5, 0.03), _colour(Color(0.85, 0.65, 0.2), 0.4), Vector3(0, 0, PI / 4))
		_put(s, "planter_box_01", k * 5.1, 5.35, 0)
		_put(s, "planter_box_01", k * 9.4, 8.4, 90, false)
	_put(s, "metal_trash_can", 7.6, -8.4, 0)
	_put(s, "street_lamp_01", -9.3, 7.2, 90)
	# Side sites keep the same solid shapes; what they are made of depends on the site
	for k in [-1, 1]:
		var x: float = 24.0 + k * 5.5
		if s > 0:
			_container(Vector3(x, 0, k))
		else:
			_kiosk(Vector3(-x, 0, -k))
	_put(s, "street_lamp_01", 33.4, 8.2, 270)
	_put(s, "street_lamp_01", 14.6, -8.2, 90)
	if s > 0:  # depot
		for p in [[33.3, -2.6], [32.7, -2.1], [33.3, -1.7]]:
			_put(s, "Barrel_01", p[0], p[1], 0, false)
		_put(s, "propane_tank", 14.7, 2.4, 0, false)
		_put(s, "propane_tank", 14.7, 2.0, 0, false)
		for i in 4:
			_put(s, "old_tyre", 14.8, 0.6, i * 40, false, i * 0.14)
		_put(s, "hand_truck", 33.4, 1.2, 270, false)
	else:  # market: crates of goods along the walls
		for p in [[33.4, -2.5], [33.4, -1.4], [14.6, 1.0], [14.6, 2.1]]:
			_put(s, "wooden_crate_02", p[0], p[1], 90, false)
			_goods(Vector3(-p[0], 0.4, -p[1]), int(absf(p[1]) * 10))

func _goods(at: Vector3, pick: int) -> void:
	var fruit := [Color(0.85, 0.35, 0.08), Color(0.7, 0.12, 0.08), Color(0.45, 0.6, 0.15), Color(0.9, 0.75, 0.2)]
	for i in 14:
		var ball := SphereMesh.new()
		ball.radius = 0.055
		ball.height = 0.11
		ball.radial_segments = 10
		ball.rings = 5
		_add(ball, Transform3D(Basis(), at + Vector3((i % 2) * 0.12 - 0.06, 0.02 + (0.06 if i % 3 == 0 else 0.0), (i / 2) * 0.11 - 0.34)),
			_colour(fruit[pick % fruit.size()], 0.5))

## Called for every wooden block: a frame and braces turn it into a big packing crate
func crate(at: Vector3, size: Vector3) -> void:
	var beam := _colour(Color(0.33, 0.23, 0.14))
	var h := size / 2.0
	for x in [-1, 1]:
		for z in [-1, 1]:
			_trim(at + Vector3(h.x * x, 0, h.z * z), Vector3(0.14, size.y + 0.02, 0.14), beam)
		for y in [-1, 1]:
			_trim(at + Vector3(h.x * x, (h.y - 0.06) * y, 0), Vector3(0.1, 0.13, size.z), beam)
			_trim(at + Vector3(0, (h.y - 0.06) * y, h.z * x), Vector3(size.x, 0.13, 0.1), beam)
		var lean := atan2(size.z, size.y)
		_trim(at + Vector3(h.x * x, 0, 0), Vector3(0.06, Vector2(size.y, size.z).length() - 0.2, 0.12), beam, Vector3(lean, 0, 0))
		lean = atan2(size.x, size.y)
		_trim(at + Vector3(0, 0, h.z * x), Vector3(0.12, Vector2(size.y, size.x).length() - 0.2, 0.06), beam, Vector3(0, 0, lean))

## Called for every tall block in a yard: a container on the depot side, a little shed with a roof on the other
func yard_block(at: Vector3, size: Vector3) -> void:
	var h := size / 2.0
	if at.x > 0.0:
		var frame := _colour(Color(0.2, 0.1, 0.07))
		for x in [-1, 1]:
			for z in [-1, 1]:
				_trim(at + Vector3(h.x * x, 0.01, h.z * z), Vector3(0.12, size.y, 0.12), frame)
			for y in [-1, 1]:
				_trim(at + Vector3(h.x * x, (h.y - 0.05) * y, 0), Vector3(0.1, 0.12, size.z), frame)
				_trim(at + Vector3(0, (h.y - 0.05) * y, h.z * x), Vector3(size.x, 0.12, 0.1), frame)
		return
	_trim(at + Vector3.UP * (h.y + 0.06), Vector3(size.x + 0.4, 0.14, size.z + 0.4), _mat("tiles"))
	_trim(Vector3(at.x, 0.14, at.z), Vector3(size.x + 0.06, 0.28, size.z + 0.06), _colour(Color(0.38, 0.36, 0.33)))
	var wide := size.x > size.z
	for f in [-1, 1]:  # painted doors on both long sides
		for k in [-1, 1]:
			var off: float = (1.3 if wide else 0.95) * k
			var spot := Vector3(off, -0.35, (h.z + 0.02) * f) if wide else Vector3((h.x + 0.02) * f, -0.35, off)
			_trim(at + spot, Vector3(1.0, 1.75, 0.05) if wide else Vector3(0.05, 1.75, 1.0), _colour(Color(0.16, 0.33, 0.36)))
			_trim(at + spot + Vector3.UP * 0.95, Vector3(1.2, 0.12, 0.12) if wide else Vector3(0.12, 0.12, 1.2), _colour(Color(0.24, 0.16, 0.1)))

## Dresses a 2.4 x 2.6 x 5 m block as a shipping container
func _container(at: Vector3) -> void:
	var frame := _colour(Color(0.2, 0.1, 0.07))
	for x in [-1.2, 1.2]:
		for z in [-2.5, 2.5]:
			_trim(at + Vector3(x, 1.3, z), Vector3(0.14, 2.64, 0.14), frame)
		for y in [0.07, 2.57]:
			_trim(at + Vector3(x, y, 0), Vector3(0.12, 0.14, 5.0), frame)
	for z in [-2.5, 2.5]:
		for y in [0.07, 2.57]:
			_trim(at + Vector3(0, y, z), Vector3(2.4, 0.14, 0.12), frame)
		for x in [-0.75, -0.25, 0.25, 0.75]:  # door bars
			_trim(at + Vector3(x, 1.3, z * 1.015), Vector3(0.05, 2.3, 0.05), _colour(Color(0.55, 0.55, 0.52), 0.5))

## Dresses the same block as a market kiosk with counters, goods and awnings
func _kiosk(at: Vector3) -> void:
	var wood := _colour(Color(0.32, 0.2, 0.12))
	for x in [-1.0, 1.0]:
		_trim(at + Vector3(x * 1.22, 1.45, 0), Vector3(0.04, 0.95, 4.2), _colour(Color(0.07, 0.06, 0.06)))
		_trim(at + Vector3(x * 1.3, 0.93, 0), Vector3(0.22, 0.07, 4.5), wood)
		for z in [-2.3, -0.8, 0.8, 2.3]:
			_trim(at + Vector3(x * 1.24, 1.3, z), Vector3(0.08, 2.6, 0.1), wood)
		for i in 11:
			_trim(at + Vector3(x * 1.55, 2.2, -2.25 + i * 0.45), Vector3(0.85, 0.03, 0.45),
				_colour(CLOTH[0] if i % 2 == 0 else Color(0.86, 0.82, 0.72)), Vector3(0, 0, -x * 0.42))
		for z in [-1.5, 0.0, 1.5]:
			_goods(at + Vector3(x * 1.31, 1.02, z), int(z * 2 + 4 + x))
	_trim(at + Vector3(0, 2.66, 0), Vector3(2.7, 0.12, 5.3), wood)

# --- walls ---------------------------------------------------------------------------------

## Shutters, lamps, awnings and hardware on the street sides of the houses
func _facades(s: int) -> void:
	for x in [-24.6, -20.6, -11.2, 11.2, 20.6, 24.6]:
		if absf(x) > 12:
			_put(s, "rollershutter_window_02", x, 20.42, 0, false, 0.75)
	for x in [-29.75, -15.75, -6.75, 6.75, 15.75, 29.75]:
		var world: float = x * s
		_awning(world, 20.3 * s, s, 2.9, 2.62, CLOTH[0] if world < -11 else CLOTH[1] if world < 11 else CLOTH[2])
		_put(s, "industrial_wall_lamp", x + 1.65, 20.32, 0, false, 1.9)
	for x in [-24.25, -17.95, 0, 17.95, 24.25]:  # over the doors onto the sites
		var world: float = x * s
		if absf(x) > 1:
			_awning(world, 8.7 * s, -s, 3.6 if absf(x) > 20 else 2.6, 2.66, CLOTH[3] if world < -11 else CLOTH[2])
		_put(s, "industrial_wall_lamp", x + 2.4, 8.68, 180, false, 2.0)
	for x in [-32.4, 32.4, 8.4]:
		_put(s, "exterior_aircon_unit", x, 8.6, 180, false, 2.3)
	_put(s, "security_camera_01", 2.6, 8.55, 180, false, 2.55)
	_put(s, "security_camera_01", -21.4, 20.5, 0, false, 2.7)
	_put(s, "modular_industrial_pipes_01", 20.7, 8.62, 180, false, 0.5)
	_put(s, "modular_industrial_pipes_01", -20.9, 8.62, 180, false, 0.5)

## Called for every door and window the arena cuts, so frames always match the openings
func frame(at: Vector3, along_x: bool, width: float, low: float, high: float, wood: bool) -> void:
	var mat := _colour(Color(0.24, 0.16, 0.1)) if wood else _colour(Color(0.5, 0.47, 0.42))
	var deep := 0.6
	for k in [-1, 1]:
		var side: float = (width / 2.0 + 0.06) * k
		_trim(at + (Vector3(side, (low + high) / 2.0, 0) if along_x else Vector3(0, (low + high) / 2.0, side)),
			Vector3(0.12, high - low, deep) if along_x else Vector3(deep, high - low, 0.12), mat)
	for y in ([low - 0.04, high + 0.06] if low > 0.1 else [high + 0.06]):
		_trim(at + Vector3.UP * y, Vector3(width + 0.36, 0.12, deep + 0.08) if along_x else Vector3(deep + 0.08, 0.12, width + 0.36), mat)

## Stone course at the foot and a cap on top
func skirting(at: Vector3, size: Vector3, cap: bool) -> void:
	_trim(Vector3(at.x, 0.14, at.z), Vector3(size.x + 0.05, 0.28, size.z + 0.05), _colour(Color(0.38, 0.36, 0.33)))
	if cap:
		_trim(Vector3(at.x, at.y + size.y / 2.0 + 0.05, at.z), Vector3(size.x + 0.02, 0.12, size.z + 0.16), _mat("tiles"))

# --- above the street ----------------------------------------------------------------------

func _roofs() -> void:
	for s in [1, -1]:
		for x in [-22.6, 22.6]:
			_gable(Vector3(x, 3.4, 14.5 * s), Vector3(23.2, 2.3 if x < 0 else 1.5, 12.4), "tiles" if x < 0 else "sheet")
		# The bank has a second floor
		_solid(Vector3(0, 4.95, 15.2 * s), Vector3(20.6, 3.1, 9.2), "stone")
		_trim(Vector3(0, 6.6, 15.2 * s), Vector3(21.2, 0.25, 9.8), _colour(Color(0.55, 0.52, 0.46)))
		_trim(Vector3(0, 3.5, 14.5 * s), Vector3(21.6, 0.22, 12.0), _colour(Color(0.55, 0.52, 0.46)))
		for face in [-1, 1]:
			for i in 6:
				_window(Vector3(-8.5 + i * 3.4, 5.0, (15.2 + face * 4.62) * s), 0.0)
	for x in [-12, 12]:
		_solid(Vector3(x, 3.55, 0), Vector3(4.7, 0.3, 17.4), "tiles" if x < 0 else "sheet")

func _solid(at: Vector3, size: Vector3, kind: String) -> void:
	_trim(at, size, _mat(kind))
	arena._collider(at, size)

## Pitched roof, ridge along x
func _gable(at: Vector3, size: Vector3, kind: String) -> void:
	var m := MeshInstance3D.new()
	var prism := PrismMesh.new()
	prism.size = Vector3(size.z, size.y, size.x)
	m.mesh = prism
	m.material_override = _mat(kind)
	m.position = at + Vector3.UP * size.y / 2.0
	m.rotation.y = PI / 2.0
	add_child(m)
	var body: StaticBody3D = arena._collider(m.position, Vector3.ONE)
	body.rotation.y = PI / 2.0
	(body.get_child(0) as CollisionShape3D).shape = prism.create_convex_shape()

func _window(at: Vector3, turn: float) -> void:
	var tilt := Vector3(0, turn, 0)
	_trim(at, Vector3(1.0, 1.5, 0.06), _colour(Color(0.09, 0.12, 0.15), 0.15), tilt)
	_trim(at, Vector3(0.06, 1.5, 0.1), _colour(Color(0.8, 0.77, 0.7)), tilt)
	_trim(at, Vector3(1.0, 0.06, 0.1), _colour(Color(0.8, 0.77, 0.7)), tilt)
	_trim(at + Vector3.DOWN * 0.82, Vector3(1.25, 0.12, 0.24), _colour(Color(0.55, 0.52, 0.46)), tilt)

func _signs() -> void:
	for s in [1, -1]:
		for side in [[-22.6, "MERCATO", Color(0.95, 0.85, 0.6)], [0.0, "BANCA CENTRALE", Color(0.92, 0.88, 0.75)], [22.6, "DEPOT 7", Color(0.95, 0.75, 0.3)]]:
			for face in [[8.68, PI], [20.32, 0.0]]:
				var l := Label3D.new()
				l.text = side[1]
				l.font_size = 96
				l.outline_size = 0
				l.pixel_size = 0.0052
				l.modulate = side[2]
				l.shaded = true
				l.position = Vector3(side[0], 2.88, face[0] * s)
				if face[0] < 10 and side[0] != 0.0:
					l.position.x = 20.95 * signf(side[0])   # clear of the awnings
				if side[0] == 0.0:
					l.position.y = 3.52
					l.position.z = (8.4 if face[0] < 10 else 20.6) * s
				l.rotation.y = face[1] + (PI if s < 0 else 0.0)
				_trim(l.position - Basis(Vector3.UP, l.rotation.y).z * 0.03, Vector3(side[1].length() * 0.36 + 0.4, 0.56, 0.05),
					_colour(Color(0.13, 0.12, 0.12)), Vector3(0, l.rotation.y, 0))
				add_child(l)

## A town beyond the walls, so the world does not stop at the edge
func _skyline() -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 11
	var panes: Array[Transform3D] = []
	var kinds := ["plaster", "yellow", "brick", "pink", "stone", "grey"]
	for edge in 4:
		var along := 34.0 if edge < 2 else 46.0
		var at := -along - 4.0
		while at < along + 4.0:
			var w := rng.randf_range(7, 12)
			var h := rng.randf_range(7.5, 14)
			var deep := 8.0
			var out := (46.0 if edge < 2 else 34.0) + 1.6 + deep / 2.0
			var way := 1.0 if edge % 2 == 0 else -1.0
			var pos := Vector3(at + w / 2.0, h / 2.0, out * way) if edge < 2 else Vector3(out * way, h / 2.0, at + w / 2.0)
			var size := Vector3(w - 0.3, h, deep) if edge < 2 else Vector3(deep, h, w - 0.3)
			_trim(pos, size, _mat(kinds[rng.randi() % kinds.size()]))
			_trim(pos + Vector3.UP * (h / 2.0 + 0.15), size * Vector3(1, 0, 1) + Vector3(0.5, 0.35, 0.5), _mat("tiles"))
			var turn := (PI if way > 0 else 0.0) if edge < 2 else (-PI / 2.0 if way > 0 else PI / 2.0)
			var y := 6.3
			while y < h - 1.0:
				var n := int(w / 2.4)
				for i in n:
					var off := (i - (n - 1) / 2.0) * 2.3
					var face := pos + Vector3(off, 0, -way * (deep / 2.0 + 0.03)) if edge < 2 else pos + Vector3(-way * (deep / 2.0 + 0.03), 0, off)
					panes.append(Transform3D(Basis(Vector3.UP, turn), Vector3(face.x, y, face.z)))
				y += 2.6
			at += w
	for layer in [[Vector3(1.24, 1.74, 0.05), Color(0.72, 0.68, 0.6), 0.0], [Vector3(1.0, 1.5, 0.05), Color(0.1, 0.13, 0.17), 0.02]]:
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		var box := BoxMesh.new()
		box.size = layer[0]
		mm.mesh = box
		mm.instance_count = panes.size()
		for i in panes.size():
			mm.set_instance_transform(i, panes[i].translated_local(Vector3(0, 0, layer[2])))
		var node := MultiMeshInstance3D.new()
		node.multimesh = mm
		node.material_override = _colour(layer[1], 0.2)
		add_child(node)

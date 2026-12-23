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

const ROOF := 2.55            # as in main.gd
const SITE_PAINT := {"M": Color(0.95, 0.75, 0.2), "V": Color(0.93, 0.9, 0.82), "D": Color(0.3, 0.62, 0.95)}

var arena: Node3D
var lanes := false       # dressing for the structured map, see lanes.gd
var _boxes := {}         # bounds per model, measured once
const Looks := preload("res://looks.gd")
var _merged := {}

func build() -> void:
	_ground()
	for s in [1, -1]:
		_base(s)
		_yards(s)
		if lanes:
			_halls(s)
			_lane_sites(s)
		else:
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
	if c.v < 0.4 and c.s > 0.35 and c.h > 0.03 and c.h < 0.12:   # every dark brown here is timber
		return Looks.wood(c)
	return Looks.paint(c, rough)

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
			Looks.cloth(tint if i % 2 == 0 else Color(0.86, 0.82, 0.72)), Vector3(face * 0.42, 0, 0))
		_trim(Vector3(x - width / 2.0 + w * (i + 0.5), y - 0.31, z + face * 1.0), Vector3(w, 0.17 if i % 2 == 0 else 0.12, 0.02),
			Looks.cloth(tint if i % 2 == 0 else Color(0.86, 0.82, 0.72)))
	for k in [-1, 1]:  # the iron arms that hold it out
		_trim(Vector3(x + k * (width / 2.0 - 0.06), y - 0.2, z + face * 0.5), Vector3(0.025, 0.025, 1.0), Looks.metal(Color(0.12, 0.12, 0.13)))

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
	for x in [[-28, -24, s > 0], [-15, -19, s > 0], [28, 20, s < 0]]:
		_trim(Vector3(x[0] * s, 1.6, 31.6 * s), Vector3(0.07, 3.2, 0.07), _colour(Color(0.2, 0.16, 0.12)))
		_bunting(Vector3(x[0], 3.1, 31.6) * Vector3(s, 1, s), Vector3(x[1], 2.6, 20) * Vector3(s, 1, s), x[2])

func _houses(s: int) -> void:
	for x in [-1, 1]:
		# Back rooms: somebody lives and works here
		_put(s, "Sofa_01", x * 24.4, 14.85, 0)
		_put(s, "wooden_bookshelf_worn", x * 25.4, 19.4, 180)
		_put(s, "metal_office_desk", x * 20, 14.85, 0)
		_put(s, "SchoolChair_01", x * 20.2, 15.6, 200, false)
		_put(s, "steel_frame_shelves_01", x * 23.8, 19.45, 180)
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

		_put(s, "steel_frame_shelves_01", x * 9.6, 14.8, 0)
		_put(s, "Shelf_01", x * 2.0, 14.7, 0)
	_put(s, "modular_industrial_pipes_01", 13.6, 2.6, 270, false, 0.4)
	_put(s, "cardboard_box_01", 10.6, 0.2, 20, false)
	# Ceilings: pale plaster with beams, rather than bare slab
	_trim(Vector3(0, ROOF - 0.01, 14.5 * s), Vector3(67.9, 0.02, 10.9), Looks.paint(Color(0.74, 0.7, 0.62)))
	for i in 27:
		_trim(Vector3(-32.5 + i * 2.5, ROOF - 0.08, 14.5 * s), Vector3(0.14, 0.14, 10.9), _colour(Color(0.24, 0.16, 0.1)))
	# Rugs, and one picture over each sofa
	for x in [-1, 1]:
		_rug(Vector3(x * 24.6 * s, 0, 16.4 * s), Vector2(2.6, 1.7), Color(0.45, 0.1, 0.1))
		_rug(Vector3(x * 30.5 * s, 0, 17 * s), Vector2(2.2, 3.0), Color(0.12, 0.25, 0.32))
		_rug(Vector3(x * 6 * s, 0, 17 * s), Vector2(3.4, 2.2), Color(0.42, 0.1, 0.12))
		_rug(Vector3(x * 5 * s, 0, 11.8 * s), Vector2(2.6, 1.6), Color(0.42, 0.1, 0.12))
		_put(s, "fancy_picture_frame_01", x * 24.4, 14.43, 0, false, 1.15, 1.35)
		_put(s, "fancy_picture_frame_01", x * 10.72, 12.2, -90 * x, false, 1.15, 1.35)
		# Stock piled along the walls
		for p in [[18.8, 13.7, 0], [28.9, 19.4, 0], [16.3, 14.75, 0], [12.0, 19.3, 90]]:
			_put(s, "wooden_crate_02", x * p[0], p[1], p[2], false)
			_put(s, "cardboard_box_01", x * p[0] + 0.1, p[1], 12 + p[0], false, 0.37)
		_put(s, "cement_bag", x * 14.2, 19.4, 0, false)
		_put(s, "barrel_03", x * 11.6, 14.9, 0, false)
	# A hanging bulb over every lamp
	for x in [-22.5, 0, 22.5]:
		for z in [12, 17]:
			_trim(Vector3((x + (1.2 if z > 14 else 0.0)) * s, ROOF - 0.1, z * s), Vector3(1.0, 0.1, 0.24), Looks.metal(Color(0.75, 0.76, 0.76)))
			_trim(Vector3((x + (1.2 if z > 14 else 0.0)) * s, ROOF - 0.17, z * s), Vector3(0.92, 0.05, 0.14), _glow())

## Inside the structured map. x is the same on both halves, z is mirrored
func _halls(s: int) -> void:
	var put := func(model: String, x: float, z: float, turn: float, solid := true, y := 0.0) -> void:
		_put(s, model, x * s, z, turn, solid, y)
	# Market main: stock along the walls
	put.call("wooden_display_shelves_01", -28.9, 19.2, 0)
	put.call("Shelf_01", -24.0, 15.85, 0)
	put.call("worn_metal_rack", -25.6, 14.95, 180)
	put.call("wooden_crate_02", -33.2, 10.0, 0)
	put.call("wooden_crate_02", -33.2, 13.2, 0, false)
	put.call("hand_truck", -18.3, 18.9, 10, false)
	# Garage: a car up on its own, tools and tyres
	put.call("covered_car", 5.0, 14.4, 90)
	put.call("metal_tool_chest", 6.7, 19.2, 270, false)
	put.call("metal_office_desk", 2.0, 19.1, 180)
	put.call("steel_frame_shelves_01", -6.6, 13.2, 90)
	put.call("Barrel_01", -6.7, 19.2, 0, false)
	put.call("barrel_03", 0.2, 14.3, 40, false)
	for i in 3:
		put.call("old_tyre", 1.3, 15.4, i * 40, false, i * 0.14)
	# Depot main: racks, and boxes stacked under the ramp
	put.call("steel_frame_shelves_01", 25.0, 15.85, 0)
	put.call("worn_metal_rack", 24.6, 14.95, 180)
	put.call("utility_box_02", 22.6, 19.4, 180)
	put.call("portable_generator", 33.2, 10.2, 270, false)
	put.call("cardboard_box_01", 20.9, 12.3, 25, false, 0.8)
	put.call("cement_bag", 18.2, 19.4, 0, false)
	for x in [-1, 1]:
		put.call("cardboard_box_01", x * 28.7, 19.4, 20, false)
		put.call("cardboard_box_01", x * 28.2, 19.3, 65, false)
		put.call("industrial_wall_lamp", x * 24.2, 20.32, 0, false, 1.6)
		put.call("rollershutter_window_02", x * 14.4, 20.42, 0, false, 0.6)
	put.call("industrial_wall_lamp", -4.0, 8.68, 180, false, 2.0)
	put.call("security_camera_01", 6.6, 8.55, 180, false, 2.05)
	put.call("exterior_aircon_unit", 8.2, 8.6, 180, false, 1.8)
	for d in [[-20.1, CLOTH[0]], [-4.3, CLOTH[1]], [27.5, CLOTH[2]]]:
		_awning(d[0], 20.3 * s, s, 3.6, 2.22, d[1])
	_trim(Vector3(0, 0.003, 14.5 * s), Vector3(14.4, 0.014, 11), _mat("asphalt"))
	_trim(Vector3(23.8, 0.003, 14.5 * s), Vector3(12.0, 0.014, 11), _mat("floor"))
	# The tiled passage, and the loft's edge
	for i in 11:
		for j in 3:
			if (i + j) % 2 == 0:
				_trim(Vector3(7.7 + i * 1.0, 0.006, (16.4 + j * 0.8) * s), Vector3(1.0, 0.02, 0.8), _colour(Color(0.12, 0.13, 0.14), 0.4))
			else:
				_trim(Vector3(7.7 + i * 1.0, 0.006, (16.4 + j * 0.8) * s), Vector3(1.0, 0.02, 0.8), _colour(Color(0.85, 0.83, 0.78), 0.4))
	_trim(Vector3(21.62, 0.75, 11.0 * s), Vector3(0.06, 0.14, 3.44), Looks.paint(Color(0.9, 0.7, 0.1)))
	# Ceilings
	_trim(Vector3(0, ROOF - 0.01, 14.5 * s), Vector3(67.9, 0.02, 10.9), Looks.paint(Color(0.74, 0.7, 0.62)))
	for i in 27:
		_trim(Vector3(-32.5 + i * 2.5, ROOF - 0.08, 14.5 * s), Vector3(0.14, 0.14, 10.9), _colour(Color(0.24, 0.16, 0.1)))
	for x in [-24, 0, 24]:
		for z in [12.0, 17.6]:
			_trim(Vector3(x, ROOF - 0.12, z * s), Vector3(1.0, 0.1, 0.24), Looks.metal(Color(0.75, 0.76, 0.76)))
			_trim(Vector3(x, ROOF - 0.19, z * s), Vector3(0.92, 0.05, 0.14), _glow())

func _lane_sites(s: int) -> void:
	var pale := _colour(Color(0.78, 0.73, 0.62))
	if s > 0:
		for at in load("res://match.gd").CAMS:
			Bullet.made_of(arena._collider(at + Vector3.UP * 0.45, Vector3(0.4, 0.9, 0.6)), "machine")
		_container(Vector3(28.8, 0, 0))
		_kiosk(Vector3(-28.8, 0, 0))
		for x in [9.7, 14.3]:   # the vent's grille frame, bright so you find it
			for z in [-0.8, 0.8]:
				_trim(Vector3(x, 0.57, z), Vector3(0.08, 1.2, 0.1), Looks.paint(Color(0.9, 0.7, 0.1)))
			_trim(Vector3(x, 1.18, 0), Vector3(0.08, 0.1, 1.7), Looks.paint(Color(0.9, 0.7, 0.1)))
	for x in [-5.8, 5.8]:
		for y in [0.12, 3.12]:
			_trim(Vector3(x, y, 5.8 * s), Vector3(1.24, 0.24 if y < 1 else 0.3, 1.24), pale)
	for p in [[Vector3(3.2, 1.93, 5.9), Vector3(2.5, 0.08, 1.0)], [Vector3(-3.0, 0.98, 6.0), Vector3(1.9, 0.08, 0.7)], [Vector3(6.6, 0.98, 2.7), Vector3(0.7, 0.08, 2.3)],
			[Vector3(-20.0, 1.93, 6.0), Vector3(0.7, 0.08, 2.9)], [Vector3(-25.4, 0.98, 6.6), Vector3(2.5, 0.08, 0.7)], [Vector3(27.6, 1.93, 6.9), Vector3(0.7, 0.08, 2.5)]]:
		_trim(p[0] * Vector3(1, 1, s), p[1], pale)
	_put(s, "planter_box_01", -9.2 * s, 7.8, 90, false)
	for p in [[-33.4, 8.4, 270], [-14.7, 8.3, 90], [33.4, 8.4, 270], [14.7, 8.3, 90]]:
		_put(s, "street_lamp_01", p[0] * s, p[1], p[2])
	for z in [1.4, 5.0]:
		_put(s, "wooden_crate_02", -14.6 * s, z + 0.9, 90, false)
		_goods(Vector3(-14.6, 0.4, (z + 0.9) * s), int(z * 10))
	_put(s, "propane_tank", 14.7 * s, 1.6, 0, false)
	_put(s, "Barrel_01", 14.8 * s, 6.4, 0, false)
	for i in 3:
		_put(s, "old_tyre", 33.4 * s, 5.9, i * 40, false, i * 0.14)
	for x in [-31.4, -24.3, 25.9, 31.9]:
		_put(s, "industrial_wall_lamp", (x + 2.0) * s, 8.68, 180, false, 1.6)

func _rug(at: Vector3, size: Vector2, tint: Color) -> void:
	_trim(at, Vector3(size.x, 0.03, size.y), Looks.cloth(tint))
	_trim(at, Vector3(size.x - 0.24, 0.034, size.y - 0.24), Looks.cloth(Color(0.6, 0.48, 0.3)))
	_trim(at, Vector3(size.x - 0.34, 0.038, size.y - 0.34), Looks.cloth(tint * 0.8))


func _glow() -> StandardMaterial3D:
	var mat := Looks.paint(Color(1, 0.93, 0.78), 0.84)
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
		for y in [0.12, 3.12]:  # base and capital of each pillar
			_trim(Vector3(k * 5.8, y, 5.8 * s), Vector3(1.24, 0.24 if y < 1 else 0.3, 1.24), pale)
	for p in [[Vector3(-3.7, 0.97, 6), Vector3(3.1, 0.08, 0.7)], [Vector3(3.9, 1.93, 6), Vector3(2.7, 0.1, 0.7)], [Vector3(6, 0.97, -3.7), Vector3(0.7, 0.08, 3.1)],
			[Vector3(6, 1.93, 3.9), Vector3(0.7, 0.1, 2.7)], [Vector3(-2.2, 0.97, 2.6), Vector3(1.7, 0.08, 0.7)]]:
		_trim(p[0] * Vector3(s, 1, s), p[1], pale)
	_trim(Vector3(3.9, 1.1, 6.27 * s) * Vector3(s, 1, 1), Vector3(0.9, 1.4, 0.04), _colour(Color(0.42, 0.07, 0.09)))  # banner
	for k in [-1, 1]:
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
		_put(s, "propane_tank", 14.7, -0.6, 0, false)
		_put(s, "propane_tank", 14.7, -1.0, 0, false)
		for i in 4:
			_put(s, "old_tyre", 14.8, 0.6, i * 40, false, i * 0.14)
		_put(s, "hand_truck", 33.4, 1.2, 270, false)
		_put(s, "portable_generator", 33.2, 4.4, 270, false)
		_put(s, "metal_tool_chest", 14.8, 2.2, 90, false)
	else:  # market: crates of goods along the walls
		for p in [[33.4, -2.5], [33.4, -1.4], [14.6, 0.3], [14.6, -0.8]]:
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
		var frame := Looks.metal(Color(0.1, 0.24, 0.26), 0.55, 0.4)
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
			var spot := Vector3(off, -0.2, (h.z + 0.02) * f) if wide else Vector3((h.x + 0.02) * f, -0.2, off)
			_trim(at + spot, Vector3(0.85, 1.5, 0.05) if wide else Vector3(0.05, 1.5, 0.85), _colour(Color(0.16, 0.33, 0.36)))
			_trim(at + spot + Vector3.UP * 0.8, Vector3(1.05, 0.1, 0.12) if wide else Vector3(0.12, 0.1, 1.05), _colour(Color(0.24, 0.16, 0.1)))

## Dresses a 2.4 x 2 x 5 m block as a shipping container
func _container(at: Vector3) -> void:
	var frame := Looks.metal(Color(0.1, 0.24, 0.26), 0.55, 0.4)
	for x in [-1.2, 1.2]:
		for z in [-2.5, 2.5]:
			_trim(at + Vector3(x, 1.0, z), Vector3(0.14, 2.04, 0.14), frame)
		for y in [0.07, 1.96]:
			_trim(at + Vector3(x, y, 0), Vector3(0.12, 0.14, 5.0), frame)
	for z in [-2.5, 2.5]:
		for y in [0.07, 1.96]:
			_trim(at + Vector3(0, y, z), Vector3(2.4, 0.14, 0.12), frame)
		for x in [-0.75, -0.25, 0.25, 0.75]:  # door bars
			_trim(at + Vector3(x, 1.0, z * 1.015), Vector3(0.05, 1.75, 0.05), Looks.metal(Color(0.6, 0.6, 0.58)))

## Dresses the same block as a market kiosk with counters, goods and awnings
func _kiosk(at: Vector3) -> void:
	var wood := _colour(Color(0.32, 0.2, 0.12))
	for x in [-1.0, 1.0]:
		_trim(at + Vector3(x * 1.22, 1.28, 0), Vector3(0.04, 0.66, 4.2), _colour(Color(0.07, 0.06, 0.06)))
		_trim(at + Vector3(x * 1.3, 0.93, 0), Vector3(0.22, 0.07, 4.5), wood)
		for z in [-2.3, -0.8, 0.8, 2.3]:
			_trim(at + Vector3(x * 1.24, 1.0, z), Vector3(0.08, 2.0, 0.1), wood)
		for i in 11:
			_trim(at + Vector3(x * 1.55, 1.82, -2.25 + i * 0.45), Vector3(0.7, 0.03, 0.45),
				Looks.cloth(CLOTH[0] if i % 2 == 0 else Color(0.86, 0.82, 0.72)), Vector3(0, 0, -x * 0.42))
		for z in [-1.5, 0.0, 1.5]:
			_goods(at + Vector3(x * 1.31, 1.02, z), int(z * 2 + 4 + x))
	_trim(at + Vector3(0, 2.03, 0), Vector3(2.6, 0.08, 5.2), wood)

# --- walls ---------------------------------------------------------------------------------

## Shutters, lamps, awnings and hardware on the street sides of the houses
func _facades(s: int) -> void:
	for x in [-26.2, 26.2]:
		_put(s, "rollershutter_window_02", x, 20.42, 0, false, 0.6)
	for x in [-29.75, -15.75, -6.75, 6.75, 15.75, 29.75]:
		var world: float = x * s
		_awning(world, 20.3 * s, s, 2.9, 2.22, CLOTH[0] if world < -11 else CLOTH[1] if world < 11 else CLOTH[2])
		_put(s, "industrial_wall_lamp", x + 1.65, 20.32, 0, false, 1.6)
	for x in [-24.25, -18.5, 0, 18.5, 24.25]:  # over the doors onto the sites
		var world: float = x * s
		if absf(x) > 1:
			_awning(world, 8.7 * s, -s, 3.6 if absf(x) > 20 else 2.6, 2.24, CLOTH[3] if world < -11 else CLOTH[2])
		_put(s, "industrial_wall_lamp", x + 2.4, 8.68, 180, false, 1.6)
	_put(s, "exterior_aircon_unit", 8.6, 8.6, 180, false, 1.8)
	_put(s, "security_camera_01", 2.6, 8.55, 180, false, 2.05)
	_put(s, "security_camera_01", -22.4, 20.5, 0, false, 2.1)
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

## Stone cap on a wall low enough to shoot over
func sill(at: Vector3, along_x: bool, width: float) -> void:
	_trim(at + Vector3.UP * 0.02, Vector3(width, 0.08, 0.66) if along_x else Vector3(0.66, 0.08, width), _colour(Color(0.62, 0.58, 0.5)))

## Stone course at the foot and a cap on top
func skirting(at: Vector3, size: Vector3, cap: bool) -> void:
	_trim(Vector3(at.x, 0.14, at.z), Vector3(size.x + 0.05, 0.28, size.z + 0.05), _colour(Color(0.38, 0.36, 0.33)))
	if cap:
		_trim(Vector3(at.x, at.y + size.y / 2.0 + 0.05, at.z), Vector3(size.x + 0.02, 0.12, size.z + 0.16), _mat("tiles"))

# --- above the street ----------------------------------------------------------------------

func _roofs() -> void:
	for s in [1, -1]:
		for x in [-22.6, 22.6]:
			_gable(Vector3(x, ROOF + 0.2, 14.5 * s), Vector3(23.2, 1.3 if x < 0 else 0.8, 12.4), "tiles" if x < 0 else "sheet")
		# The bank keeps a flat roof with a parapet, so its pavilion shows over the top
		_trim(Vector3(0, ROOF + 0.3, 14.5 * s), Vector3(21.6, 0.2, 12.0), _colour(Color(0.55, 0.52, 0.46)))
	for x in [-12, 12]:
		_solid(Vector3(x, ROOF + 0.3, 0), Vector3(4.7, 0.2, 17.4), "tiles" if x < 0 else "sheet")
	_landmarks()

## One tall thing per site, each in its own colour, so you always know which way you are facing
func _landmarks() -> void:
	var stone := _colour(Color(0.78, 0.73, 0.62))
	# Vault: a copper roof with a gold tip
	_solid(Vector3(0, 3.42, 0), Vector3(13.2, 0.24, 13.2), "stone")
	for part in [[0.05, 9.4, 2.2, 4.64, Color(0.22, 0.48, 0.4)], [0.0, 0.7, 1.5, 6.3, Color(0.95, 0.72, 0.2)]]:
		var cone := CylinderMesh.new()
		cone.top_radius = part[0]
		cone.bottom_radius = part[1]
		cone.height = part[2]
		cone.radial_segments = 4
		cone.rings = 1
		_add(cone, Transform3D(Basis(Vector3.UP, PI / 4.0), Vector3(0, part[3], 0)), _colour(part[4], 0.5))
	# Market: a yellow bell tower
	var tower := Vector3(-36.5, 0, 0)
	_trim(tower + Vector3.UP * 6.0, Vector3(3.2, 12, 3.2), _mat("yellow"))
	for y in [7.6, 10.4, 12.1]:
		_trim(tower + Vector3.UP * y, Vector3(3.6, 0.3, 3.6), stone)
	for k in [-1, 1]:
		_trim(tower + Vector3(1.62, 9.0, 0), Vector3(0.05, 1.7, 1.7), _colour(Color(0.95, 0.92, 0.82)))  # clock
		_trim(tower + Vector3(1.66, 9.3, 0), Vector3(0.05, 0.75, 0.1), _colour(Color(0.08, 0.08, 0.08)))
		_trim(tower + Vector3(1.66, 9.0, 0.25), Vector3(0.05, 0.1, 0.55), _colour(Color(0.08, 0.08, 0.08)))
		for j in [-1, 1]:
			_trim(tower + Vector3(k * 1.35, 13.2, j * 1.35), Vector3(0.45, 2.2, 0.45), _mat("yellow"))
	var hat := CylinderMesh.new()
	hat.top_radius = 0.0
	hat.bottom_radius = 2.7
	hat.height = 2.0
	hat.radial_segments = 4
	_add(hat, Transform3D(Basis(Vector3.UP, PI / 4.0), tower + Vector3.UP * 15.3), _mat("tiles"))
	# Depot: a blue water tank on legs
	var tank := Vector3(37.0, 0, 0)
	var steel := Looks.metal(Color(0.2, 0.22, 0.24), 0.55)
	for k in [-1, 1]:
		for j in [-1, 1]:
			_trim(tank + Vector3(k * 1.5, 4.5, j * 1.5), Vector3(0.28, 9, 0.28), steel)
		for y in [4.6, 7.0]:
			_trim(tank + Vector3(k * 1.5, y, 0), Vector3(0.14, 0.14, 3.0), steel)
	for part in [[2.4, 2.4, 3.4, 10.6, Color(0.12, 0.4, 0.78)], [2.45, 2.45, 0.5, 10.6, Color(0.92, 0.93, 0.95)], [0.1, 2.6, 1.0, 12.8, Color(0.09, 0.28, 0.55)]]:
		var drum := CylinderMesh.new()
		drum.top_radius = part[0]
		drum.bottom_radius = part[1]
		drum.height = part[2]
		drum.radial_segments = 24
		_add(drum, Transform3D(Basis(), tank + Vector3.UP * part[3]), Looks.metal(part[4], 0.4, 0.3))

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

func _signs() -> void:
	for s in [1, -1]:
		for side in [[-22.6, "MERCATO", Color(0.95, 0.85, 0.6)], [0.0, "BANCA CENTRALE", Color(0.92, 0.88, 0.75)], [22.6, "DEPOT 7", Color(0.95, 0.75, 0.3)]]:
			for face in [[8.68, PI], [20.32, 0.0]]:
				var l := Label3D.new()
				l.text = side[1]
				l.font = preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
				l.font_size = 118
				l.outline_size = 0
				l.pixel_size = 0.0052
				l.modulate = side[2]
				l.shaded = true
				l.position = Vector3(side[0], 2.2, face[0] * s)
				if face[0] < 10 and side[0] != 0.0:
					l.position.x = (25.9 if side[0] > 0.0 else -24.3) if lanes else 20.95 * signf(side[0])   # clear of the awnings
				if side[0] == 0.0:
					l.position.y = ROOF + 0.12
					l.position.z = (8.4 if face[0] < 10 else 20.6) * s
				l.rotation.y = face[1] + (PI if s < 0 else 0.0)
				_trim(l.position - Basis(Vector3.UP, l.rotation.y).z * 0.03, Vector3(side[1].length() * 0.36 + 0.4, 0.56, 0.05),
					_colour(Color(0.13, 0.12, 0.12)), Vector3(0, l.rotation.y, 0))
				add_child(l)
		# The letter of the site each way out leads to, in its colour, as on the HUD
		for way in [[-23.0, "M"], [0.0, "V"], [23.0, "D"]]:
			for spot in [[way[0] + 2.4, 32.3, 0.0], [way[0] * 0.98 + (3.4 if way[0] == 0.0 else 0.0), 20.3, 0.0]]:
				var l := Label3D.new()
				l.text = way[1]
				l.font = preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
				l.font_size = 160
				l.outline_size = 0
				l.pixel_size = 0.006
				l.modulate = Color(0.06, 0.06, 0.07)
				l.position = Vector3(spot[0], 1.35, spot[1] * s)
				l.rotation.y = PI if s < 0 else 0.0
				_trim(l.position - Vector3(0, 0, 0.03 * s), Vector3(0.85, 0.85, 0.05), _colour(SITE_PAINT[way[1]]))
				l.position.z += 0.01 * s
				add_child(l)

## A town beyond the walls, so the world does not stop at the edge. Every front is put together from real modules:
## a wall of our own with holes in it, and windows, sills, ledges and cornices on top.
const TOWN := ["modular_urban_apartments_facade", "modular_factory_facade"]
const BAY := 3.0 * REAL      # one module
# Windows that go together: ground, middle floors, top floor
const STYLES := [
	[0, ["window_centered_double_01", "window_centered_double_02", "window_centered_double_03"]],
	[0, ["window_centered_large_01", "window_centered_large_02", "window_centered_large_03"]],
	[0, ["window_centered_small_01", "window_centered_small_02", "window_centered_small_03"]],
	[1, ["window_centered_large_01", "window_centered_large_01", "window_centered_large_02"]],
	[1, ["window_centered_double_01", "window_centered_double_02", "window_centered_double_02"]]]

var _modules := {}
var _town := {}    # [module, edge] -> transforms

func _module(set_no: int, part: String) -> Mesh:
	if _modules.is_empty():
		for i in 2:
			var scene: Node = load(PROPS % [TOWN[i], TOWN[i]]).instantiate()
			for m: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
				_modules["%d %s" % [i, m.name]] = m.mesh
			scene.free()
	return _modules["%d %s" % [set_no, part]]

func _raise(edge: int, set_no: int, part: String, at: Transform3D) -> void:
	var key := [set_no, part, edge]
	if not _town.has(key):
		_town[key] = []
	_town[key].append(at)

func _skyline() -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 11
	var kinds := ["plaster", "yellow", "brick", "pink", "stone", "grey"]
	var last := ""
	for edge in 4:
		var along := 34.0 if edge < 2 else 46.0
		var out := (46.0 if edge < 2 else 34.0) + 1.6
		# u runs along the street, facing the arena
		var facing := Basis(Vector3.UP, [PI, 0.0, -PI / 2.0, PI / 2.0][edge])
		var origin := facing * Vector3(0, 0, -out)
		var at := -along - 4.0
		while at < along + 4.0:
			var bays := rng.randi_range(3, 5)
			var floors := rng.randi_range(3, 5)
			var style: Array = STYLES[rng.randi() % STYLES.size()]
			var kind: String = kinds[rng.randi() % kinds.size()]
			if kind == last:
				kind = kinds[(kinds.find(kind) + 1) % kinds.size()]
			last = kind
			var wide := bays * BAY
			var high := floors * BAY + 0.4
			var stand := Transform3D(facing, origin)
			_trim(stand * Vector3(at + wide / 2.0, high / 2.0, -4.25), (facing * Vector3(wide, high, 7.7)).abs(), _mat(kind))
			_trim(stand * Vector3(at + wide / 2.0, high + 0.1, -4.2), (facing * Vector3(wide + 0.1, 0.25, 8.2)).abs(), _mat("tiles"))
			for bay in bays:
				for floor_no in range(1, floors):   # the bottom one is behind the wall
					var part: String = style[1][0 if floor_no == 1 else 2 if floor_no == floors - 1 else 1]
					var foot := Transform3D(facing.scaled(Vector3.ONE * REAL), stand * Vector3(at + (bay + 1) * BAY, floor_no * BAY, 0))
					_raise(edge, style[0], part, foot)
					_wall_round(foot, _module(style[0], part).get_aabb(), _mat(kind), 0.0 if not "double" in part else 0.2 if style[0] == 0 else 0.3)
				var top := Transform3D(facing.scaled(Vector3.ONE * REAL), stand * Vector3(at + (bay + 1) * BAY, 0, 0))
				_raise(edge, style[0], "crown_standard_standard_01", top.translated(Vector3.UP * (high - 0.55)))
				_raise(edge, 0, "cornice_standard_standard_01", top.translated(Vector3.UP * (BAY * 2.0 - 0.1)))
			_trim(stand * Vector3(at + wide / 2.0, high - 0.05, 0.0), (facing * Vector3(wide, 0.9, 0.06)).abs(), _mat(kind))
			at += wide + (0.0 if rng.randf() < 0.7 else 0.8)
	var glass := StandardMaterial3D.new()
	glass.albedo_color = Color(0.05, 0.07, 0.09)
	glass.metallic = 0.5
	glass.roughness = 0.06
	for key in _town:
		var mesh: Mesh = _module(key[0], key[1]).duplicate()
		for i in mesh.get_surface_count():
			if "glass" in mesh.surface_get_material(i).resource_name:
				mesh.surface_set_material(i, glass)
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.mesh = mesh
		mm.instance_count = _town[key].size()
		for i in mm.instance_count:
			mm.set_instance_transform(i, _town[key][i])
		var node := MultiMeshInstance3D.new()
		node.multimesh = mm
		add_child(node)
	_town.clear()

## One bay of wall with a hole for its window
func _wall_round(foot: Transform3D, window: AABB, mat: Material, between: float) -> void:
	var l := window.position.x + 0.14
	var r := window.end.x - 0.14
	var b := window.position.y + 0.12
	var t := window.end.y - 0.14
	var parts := [[-3.0, 0.0, l, 3.0], [r, 0.0, 0.0, 3.0], [l, 0.0, r, b], [l, t, r, 3.0]]
	if between > 0.0:
		parts.append([-1.5 - between, b, -1.5 + between, t])
	for part in parts:
		var size := Vector3(part[2] - part[0], part[3] - part[1], 0.3)
		if size.x > 0.0 and size.y > 0.0:
			var box := BoxMesh.new()
			box.size = size
			_add(box, foot * Transform3D(Basis(), Vector3((part[0] + part[2]) / 2.0, (part[1] + part[3]) / 2.0, -0.15)), mat)

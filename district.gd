extends RefCounted
## Three building plots with streets between them, 68 x 92 m. Everything is written once for blue's half (+Z) and
## turned half a turn for red's, so neither side has an advantage.
##
##   z 36..46  base, three gates that only let people out
##   z 26..36  yards behind the houses
##   z 14..28  blue plot (x -24..-8), alley, cafe (-4..5), long street (5..11), workshop (11..20), tenement (20..28)
##   z  6..14  south street, in front of the bank
##   z -6..6   bank (x -8..8), a street each side of it, an arcade each side of that, back alley, outer lane (|x| 28..34)
const Buildings := preload("res://buildings.gd")
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
const HOME := Vector3(0, 0, 41.5)
const EXTRACTION := HOME        # not used by this mode, but part of what a map offers
const SIDE_OPTIONS := []
const CASE_OPTIONS := []
const SITE_NAMES := ["BANK", "PLOT", "PLOT"]
const BASE_Z := 36.0
const ROOM := 2.9               # ceiling of the houses
const GATES := [[-27.5, -24.0], [-3.5, 0.0], [21.0, 24.5]]
# Where people come in: a spread, so a wave never lands on one spot
const SPAWNS := [Vector3(0, 0, 41), Vector3(-2.2, 0, 42.4), Vector3(2.2, 0, 42.4), Vector3(-4.6, 0, 41), Vector3(4.6, 0, 41),
	Vector3(-7.0, 0, 42.4), Vector3(7.0, 0, 42.4), Vector3(-9.4, 0, 41), Vector3(9.4, 0, 41), Vector3(0, 0, 43.8)]
# Posts for bots, blue's side: [where, what to look at]
const APPROACH := [[Vector3(-10.6, 0, 4.6), Vector3(-8, 0, -0.8)], [Vector3(-6.0, 0, 15.4), Vector3(-4.6, 0, 6)], [Vector3(-2.4, 0, 12.6), Vector3(3.4, 0, 6)],
	[Vector3(7.0, 0, 10.0), Vector3(12, 0, -4)], [Vector3(12.2, 0, 6.4), Vector3(8, 0, 0.8)]]
const INSIDE := [[Vector3(-1.2, 0, 1.2), Vector3(-1.6, 0, -4)], [Vector3(6.3, 0, 4.6), Vector3(8, 0, 0.8)], [Vector3(-4.6, 0, 3.6), Vector3(-8, 0, -0.8)],
	[Vector3(3.6, 0, -3.4), Vector3(8, 0, 0.8)], [Vector3(-3.7, 0, -4.6), Vector3(-8, 0, -0.8)]]
const OUTSIDE := [[Vector3(-12.6, 0, -6.6), Vector3(-10, 0, -24)], [Vector3(12.9, 0, 3.6), Vector3(11, 0, -20)], [Vector3(16.0, 0, 1.8), Vector3(8, 0, -4)],
	[Vector3(-16.0, 0, -2.6), Vector3(-10, 0, -14)], [Vector3(1.6, 0, 16.6), Vector3(0, 0, 6)]]
# Where grenades help somebody coming in from blue's side: smoke outside on the far streets, the rest through the
# windows and doors into the lobby
const AIMS := {"Smoke": [Vector3(-10.4, 0.1, -3.6), Vector3(10.6, 0.1, -2.6)], "Flash": [Vector3(-5.4, 1.2, 3.2), Vector3(3.6, 1.2, 4.4)],
	"HE": [Vector3(4.0, 0.5, 4.2), Vector3(-6.0, 0.5, 3.4), Vector3(5.6, 0.3, 0.6)], "Fire": [Vector3(-6.4, 0.1, 3.4), Vector3(4.2, 0.1, 4.2), Vector3(6.0, 0.1, 0.8)]}

var a: Node3D
var bank: RefCounted

func build() -> void:
	_materials()
	bank = Buildings.new()
	bank.d = self
	bank.a = a
	_ground()
	bank.build()
	for s in [1, -1]:
		_base(s)
		_yards(s)
		_cafe(s)
		_workshop(s)
		_tenements(s)
		_streets(s)
		_arcade(s)
		_outer_lane(s)
	a._dress._skyline()
	a._dress._merge()

func _paint(name: String, from: String, tint: Color) -> void:
	a._materials[name] = a._materials[from].duplicate()
	a._materials[name].albedo_color = tint

func _plain(name: String, tint: Color, rough := 0.8, metal := 0.0) -> void:
	var mat := StandardMaterial3D.new()
	mat.albedo_color = tint
	mat.roughness = rough
	mat.metallic = metal
	a._materials[name] = mat

func _materials() -> void:
	for m in [["bank_stone", "honed_stone", 0.45, Color(1.0, 0.95, 0.84)], ["bank_floor", "terrazzo", 0.5, Color(0.95, 0.94, 0.9)], ["vault_steel", "satin_steel", 0.6, Color(0.95, 0.84, 0.72)], ["pavement", "cast_concrete", 0.5, Color(0.86, 0.85, 0.82)]]:
		a._materials[m[0]] = a._material("exchange/" + m[1], m[2])
		a._materials[m[0]].albedo_color = m[3]
		a._materials[m[0]].normal_scale = 0.3
	_paint("deposit", "vault_steel", Color(0.95, 0.8, 0.5))
	_paint("bank_wood", "boards", Color(0.95, 0.72, 0.5))
	_paint("counter", "boards", Color(0.75, 0.55, 0.4))
	_paint("slab", "floor", Color(1.25, 1.22, 1.15))
	_paint("footing", "wall", Color(1.35, 1.3, 1.2))
	_paint("blocks", "stone", Color(0.95, 0.93, 0.9))
	_paint("hoarding", "sheet", Color(0.95, 0.85, 0.45))
	_paint("cabin", "sheet", Color(0.95, 0.95, 0.9))
	_paint("shutter", "sheet", Color(0.75, 0.78, 0.8))
	_paint("cafe", "yellow", Color(1.05, 1.0, 0.9))
	_paint("works", "grey", Color(0.75, 0.95, 0.98))
	_paint("arcade", "plaster", Color(0.88, 0.8, 1.0))
	_paint("tenement", "pink", Color(1.0, 0.78, 0.62))
	_paint("base_wall", "wall", Color(1.3, 1.28, 1.2))
	_plain("bank_trim", Color(0.72, 0.6, 0.36), 0.45, 0.35)
	_plain("sign_dark", Color(0.06, 0.07, 0.09), 0.7)
	_plain("hazard", Color(0.95, 0.62, 0.08))
	_plain("ceiling", Color(0.8, 0.77, 0.7), 0.95)
	_plain("rust", Color(0.55, 0.32, 0.2))
	_plain("white_line", Color(0.85, 0.85, 0.8))
	_plain("screen", Color(0.05, 0.05, 0.07), 0.3)

# --- tools ---------------------------------------------------------------------------------
# Numbers are blue's half. s = -1 turns the same thing round for red

## A box you can bump into, looking exactly as big as it is. The meshes are merged per material and area: every one of
## them on its own would be drawn five times over, once per shadow
func solid(pos: Vector3, size: Vector3, kind: String, on_map := true) -> void:
	var body: StaticBody3D = a._collider(pos, size)
	if a.STUFF.has(kind):
		a.Bullet.made_of(body, a.STUFF[kind])
	if on_map:
		a.boxes.append([pos, size])
	var box := BoxMesh.new()
	box.size = size
	a._dress._add(box, Transform3D(Basis(), pos), a._materials[kind])

func block(s: int, x0: float, x1: float, z0: float, z1: float, high: float, kind: String, low := 0.0, on_map := true) -> void:
	solid(Vector3((x0 + x1) / 2.0 * s, (low + high) / 2.0, (z0 + z1) / 2.0 * s), Vector3(x1 - x0, high - low, z1 - z0), kind, on_map)

## A straight wall with holes: [from, to, bottom, top] each. A top above the wall leaves a gap in it
func wall(s: int, along_x: bool, at: float, from: float, to: float, high: float, kind: String, gaps: Array, thick := 0.4, wood := true) -> void:
	var start := from
	for g in gaps + [[to, to, 0.0, 0.0]]:
		if g[0] - start > 0.01:
			_run(s, along_x, at, start, g[0], 0.0, high, kind, thick)
		if g[1] > g[0]:
			if g[2] > 0.0:
				_run(s, along_x, at, g[0], g[1], 0.0, g[2], kind, thick)
			if g[3] < high:
				_run(s, along_x, at, g[0], g[1], g[3], high, kind, thick)
				var mid: float = (g[0] + g[1]) / 2.0
				a._dress.frame((Vector3(mid, 0, at) if along_x else Vector3(at, 0, mid)) * s, along_x, g[1] - g[0] - 0.02, g[2] + 0.01 if g[2] > 0.0 else 0.0, g[3] - 0.01, wood)   # a centimetre proud of the wall, or the two flicker
		start = g[1]

func _run(s: int, along_x: bool, at: float, from: float, to: float, low: float, high: float, kind: String, thick: float) -> void:
	if along_x:
		block(s, from, to, at - thick / 2.0, at + thick / 2.0, high, kind, low, low == 0.0)
	else:
		block(s, at - thick / 2.0, at + thick / 2.0, from, to, high, kind, low, low == 0.0)

## A solid wedge, high at z0, down to the floor at z1
func ramp(s: int, x0: float, x1: float, z0: float, z1: float, high: float) -> void:
	var wedge := PrismMesh.new()
	wedge.left_to_right = 0.0
	wedge.size = Vector3(z1 - z0, high, x1 - x0)
	var body: StaticBody3D = a._collider(Vector3((x0 + x1) / 2.0 * s, high / 2.0, (z0 + z1) / 2.0 * s), Vector3.ONE)
	body.rotation.y = -PI / 2.0 * s
	(body.get_child(0) as CollisionShape3D).shape = wedge.create_convex_shape()
	var m := MeshInstance3D.new()
	m.mesh = wedge
	m.material_override = a._materials.boards
	body.add_child(m)

## Ceiling, roof and the clip that keeps people off it. Bullets and grenades meet the real roof
func roof(s: int, x0: float, x1: float, z0: float, z1: float, at: float, kind: String) -> void:
	block(s, x0 - 0.15, x1 + 0.15, z0 - 0.15, z1 + 0.15, at + 0.22, kind, at, false)
	_off_limits(s, x0, x1, z0, z1, at + 0.22)
	if x1 - x0 > 6.0:   # a room, not a shed: plaster overhead with beams
		a._dress._trim(Vector3((x0 + x1) / 2.0 * s, at - 0.012, (z0 + z1) / 2.0 * s), Vector3(x1 - x0 - 0.4, 0.02, z1 - z0 - 0.4), a._materials.ceiling)
		for i in int((z1 - z0) / 2.4):
			a._dress._trim(Vector3((x0 + x1) / 2.0 * s, at - 0.08, (z0 + 1.6 + i * 2.4) * s), Vector3(x1 - x0 - 0.4, 0.14, 0.14), a._dress._colour(Color(0.24, 0.16, 0.1)))

func _off_limits(s: int, x0: float, x1: float, z0: float, z1: float, from: float) -> void:
	a._clip(Vector3((x0 + x1) / 2.0 * s, (from + 14.0) / 2.0, (z0 + z1) / 2.0 * s), Vector3(x1 - x0, 14.0 - from, z1 - z0))

func floor_patch(at: Vector3, size: Vector2, kind: String, lift := 0.0) -> void:
	a._dress._trim(Vector3(at.x, 0.004 + lift, at.z), Vector3(size.x, 0.02, size.y), a._materials[kind])

func light(s: int, x: float, z: float, y := 2.5, reach := 9.0, energy := 1.7, tint := Color(1, 0.92, 0.78)) -> void:
	var l := OmniLight3D.new()
	l.position = Vector3(x * s, y, z * s)
	l.omni_range = reach
	l.omni_attenuation = 0.8
	l.light_energy = energy
	l.light_color = tint
	l.light_specular = 0.2
	a.add_child(l)
	a._dress._trim(l.position + Vector3.UP * 0.32, Vector3(0.9, 0.08, 0.22), a._dress._glow())

func board(s: int, words: String, at: Vector3, turn := 0.0, size := 110, tint := Color(0.96, 0.93, 0.84)) -> void:
	var l := Label3D.new()
	l.text = words
	l.font = FONT
	l.font_size = size
	l.pixel_size = 0.0052
	l.outline_size = 10
	l.outline_modulate = Color(0.08, 0.08, 0.1)
	l.modulate = tint
	l.position = at * Vector3(s, 1, s)
	l.rotation.y = turn + (PI if s < 0 else 0.0)
	a.add_child(l)

func team(s: int) -> int:
	return 0 if s > 0 else 1

# --- the ground ----------------------------------------------------------------------------

func _ground() -> void:
	for s in [1, -1]:
		floor_patch(Vector3(0, 0, 41 * s), Vector2(68, 10), "asphalt")
		floor_patch(Vector3(0, 0, 32 * s), Vector2(68, 8), "cobble")
		floor_patch(Vector3(-16 * s, 0, 27 * s), Vector2(36, 2), "cobble")
		floor_patch(Vector3(-6 * s, 0, 20 * s), Vector2(4, 12), "cobble")          # alley
		floor_patch(Vector3(-29 * s, 0, 20 * s), Vector2(10, 12), "asphalt")
		floor_patch(Vector3(19.5 * s, 0, 21 * s), Vector2(29, 14), "asphalt")       # long street and outer lane
		floor_patch(Vector3(0, 0, 10 * s), Vector2(68, 8), "asphalt")
		floor_patch(Vector3(11 * s, 0, 0), Vector2(6, 12), "pavement")
		floor_patch(Vector3(24 * s, 0, 0), Vector2(20, 12), "cobble")
		floor_patch(Vector3(0, 0, 6.9 * s), Vector2(28, 1.8), "pavement", 0.004)       # pavement round the bank
		for i in 9:
			a._dress._trim(Vector3((-22 + i * 5.5) * s, 0.02, 10.6 * s), Vector3(2.0, 0.012, 0.14), a._materials.white_line)
		for i in 4:
			a._dress._trim(Vector3(8 * s, 0.02, (16 + i * 4) * s), Vector3(0.14, 0.012, 2.0), a._materials.white_line)
		for i in 6:   # crossing in front of the alley
			a._dress._trim(Vector3((-7.6 + i * 0.66) * s, 0.021, 11.2 * s), Vector3(0.34, 0.012, 3.4), a._materials.white_line)
		a._dress._put(s, "water_manhole_cover", 1.5, 11.8, 0, false, -0.03)
		a._dress._put(s, "water_manhole_cover", 30.6, 20, 0, false, -0.03)

# --- base ----------------------------------------------------------------------------------

func _base(s: int) -> void:
	var gaps := GATES.map(func(g): return [g[0], g[1], 0.0, 2.6])
	wall(s, true, BASE_Z, -34, 34, 3.6, "base_wall", gaps, 0.5, false)
	var tint: Color = Buildings.OWNER[team(s)]
	var paint := StandardMaterial3D.new()
	paint.albedo_color = tint.darkened(0.15)
	paint.roughness = 0.7
	a._materials["team%d" % team(s)] = paint
	for side in [0.27, -0.27]:   # whose base it is, from both sides
		a._dress._trim(Vector3(0, 2.95, (BASE_Z + side) * s), Vector3(68, 0.34, 0.03), paint)
	for g in GATES:
		_gate(s, g[0], g[1], tint)
	for x in [-12.5, 13.5]:
		a._dress._put(s, "covered_car", x, 43.2, 0)
	a._dress._put(s, "utility_box_02", -20.5, 45.3, 180)
	a._dress._put(s, "steel_frame_shelves_01", 18.5, 45.4, 180)
	a._dress._put(s, "wooden_military_crate", -17.6, 44.9, 0)
	a._dress._put(s, "metal_office_desk", 8.6, 45.3, 180)
	for x in [-31, 30]:
		a._dress._put(s, "Barrel_01", x, 44.6, 0)
		a._dress._put(s, "street_lamp_01", x, 45.4, 180)
	for x in [-17.0, 17.0]:   # nobody sees along the whole base either
		block(s, x - 0.3, x + 0.3, 37.6, 41.0, 2.4, "base_wall")
	for x in [-24.0, 0.0, 24.0]:
		light(s, x, 45.4, 2.8, 9.0, 0.9)

## The base gates. Everybody walks out; nobody walks into the other side's. You can see that: a curtain of light in
## the owner's colour, bars, and a no-entry sign. Bullets pass, so it hides nothing and protects nobody from a shot.
func _gate(s: int, x0: float, x1: float, tint: Color) -> void:
	var mid := (x0 + x1) / 2.0
	var curtain := StandardMaterial3D.new()
	curtain.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	curtain.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	curtain.cull_mode = BaseMaterial3D.CULL_DISABLED
	curtain.albedo_color = Color(tint, 0.20 if s < 0 else 0.07)
	var glow := StandardMaterial3D.new()
	glow.albedo_color = tint
	glow.emission_enabled = true
	glow.emission = tint
	glow.emission_energy_multiplier = 0.7
	var sheet := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.size = Vector2(x1 - x0, 2.6)
	sheet.mesh = quad
	sheet.material_override = curtain
	sheet.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	sheet.position = Vector3(mid * s, 1.3, BASE_Z * s)
	a.add_child(sheet)
	a._dress._trim(Vector3(mid * s, 0.02, BASE_Z * s), Vector3(x1 - x0, 0.03, 0.3), glow)
	a._dress._trim(Vector3(mid * s, 2.55, BASE_Z * s), Vector3(x1 - x0, 0.06, 0.1), glow)
	if s > 0:
		return
	# The far base, the only one the player can be kept out of. Bots cannot path in: their links go one way
	for i in 6:
		a._dress._trim(Vector3((x0 + (i + 0.5) * (x1 - x0) / 6.0) * s, 1.3, BASE_Z * s), Vector3(0.025, 2.5, 0.025), glow)
	var body: StaticBody3D = a._collider(Vector3(mid * s, 1.5, BASE_Z * s), Vector3(x1 - x0, 3.0, 0.3))
	body.collision_layer = 2
	var disc := CylinderMesh.new()
	disc.top_radius = 0.42
	disc.bottom_radius = 0.42
	disc.height = 0.04
	a._dress._add(disc, Transform3D(Basis(Vector3.RIGHT, PI / 2.0), Vector3(mid * s, 1.5, (BASE_Z - 0.08) * s)), glow)
	a._dress._trim(Vector3(mid * s, 1.5, (BASE_Z - 0.115) * s), Vector3(0.56, 0.15, 0.04), a._materials.white_line)

# --- behind the houses ---------------------------------------------------------------------

func _yards(s: int) -> void:
	# Two solid houses reach the base wall and split the yards, with a passage past each
	block(s, -14.0, -11.0, 28.4, 35.75, 3.3, "tenement")
	roof(s, -14.0, -11.0, 28.4, 35.75, 3.3, "tiles")
	block(s, 13.0, 16.5, 30.6, 35.75, 3.3, "cafe")
	roof(s, 13.0, 16.5, 30.6, 35.75, 3.3, "tiles")
	# Screens outside the gates, a kiosk that ends the long street
	block(s, -29.2, -22.8, 31.4, 31.8, 2.3, "plaster")
	block(s, 7.2, 9.8, 28.2, 31.2, 2.4, "container")
	_off_limits(s, 7.2, 9.8, 28.2, 31.2, 2.4)
	a._dress._put(s, "planter_box_01", -26.0, 30.9, 0)
	a._dress._put(s, "outdoor_table_chair_set_01", -2.6, 30.6, 0, false)
	a._dress._put(s, "metal_trash_can", 5.6, 28.9, 0)
	a._dress._put(s, "trashbag", 6.1, 29.0, 20, false)
	a._dress._put(s, "Barrel_01", -10.4, 35.2, 0)
	a._dress._put(s, "covered_car", 26.2, 31.2, 90)
	a._dress._put(s, "utility_box_02", -33.4, 33.0, 90)
	a._dress._put(s, "wooden_crate_02", -17.2, 34.9, 0)
	a._dress._put(s, "cardboard_box_01", -17.1, 34.9, 20, false, 0.37)
	a._dress._put(s, "street_lamp_01", -20.5, 35.4, 180, false)
	a._dress._put(s, "street_lamp_01", 18.6, 35.4, 180, false)
	for x in [-9.0, 2.6, 28.5]:
		a._dress._put(s, "industrial_wall_lamp", x, 35.7, 180, false, 1.9)

func _skirt(s: int, x0: float, x1: float, z0: float, z1: float) -> void:
	a._dress._trim(Vector3((x0 + x1) / 2.0 * s, 0.1, (z0 + z1) / 2.0 * s), Vector3(x1 - x0 + 0.06, 0.22, z1 - z0 + 0.06), a._dress._colour(Color(0.38, 0.36, 0.33)))

## East of the blue plot. Front room to the street with a view of the bank, back room to the yard
func _cafe(s: int) -> void:
	floor_patch(Vector3(0.5 * s, 0, 21.75 * s), Vector2(8.6, 13.1), "boards", 0.006)
	wall(s, true, 15.2, -4, 5, ROOM, "cafe", [[-3.3, -1.6, 0.0, 2.05], [0.2, 3.6, 0.95, 2.1]])
	wall(s, true, 28.3, -4, 5, ROOM, "cafe", [[2.0, 3.7, 0.0, 2.05]])
	wall(s, false, -3.8, 15.4, 28.1, ROOM, "cafe", [[18.8, 20.5, 0.0, 2.05]])
	wall(s, false, 4.8, 15.4, 28.1, ROOM, "cafe", [[17.2, 19.6, 0.95, 2.1], [24.0, 25.7, 0.0, 2.05]])
	wall(s, true, 22.4, -3.6, 4.6, ROOM, "plaster", [[-2.6, -0.9, 0.0, 2.05]], 0.3)
	roof(s, -4, 5, 15, 28.5, ROOM, "tiles")
	block(s, 1.0, 1.7, 18.6, 21.4, 1.0, "counter")
	a._dress._put(s, "CashRegister_01", 1.35, 19.2, 90, false, 1.0)
	a._dress._put(s, "metal_office_desk", -2.7, 27.5, 0)
	a._dress._put(s, "wooden_display_shelves_01", 4.2, 22.0, 180, false)
	a._dress._put(s, "Sofa_01", 1.4, 23.1, 0)
	a._dress._put(s, "painted_wooden_cabinet", -3.3, 24.6, 90)
	a._dress._put(s, "outdoor_table_chair_set_01", -0.6, 17.0, 20, false)
	light(s, 0.5, 18.6)
	light(s, 0.5, 25.4)
	if s > 0:
		a._dress._awning(1.9, 14.98, -1.0, 4.0, 2.42, Color(0.13, 0.35, 0.42))
	else:
		a._dress._awning(-1.9, -14.98, 1.0, 4.0, 2.42, Color(0.55, 0.3, 0.42))
	board(s, "CAFE", Vector3(-2.4, 2.5, 14.97), PI)
	board(s, "CAFE", Vector3(0, 2.4, 28.55), 0.0)

## A garage with a loading dock: the one raised floor, up a ramp, with a high window on the square
func _workshop(s: int) -> void:
	floor_patch(Vector3(15.5 * s, 0, 21 * s), Vector2(8.6, 11.6), "floor", 0.006)
	wall(s, true, 15.2, 11, 20, ROOM, "works", [[12.2, 14.0, 0.0, 2.05], [16.6, 19.2, 1.6, 2.5]])
	wall(s, true, 26.8, 11, 20, ROOM, "works", [[14.2, 15.9, 0.0, 2.05]])
	wall(s, false, 11.2, 15.4, 26.6, ROOM, "works", [[17.4, 19.6, 0.95, 2.1], [22.4, 24.2, 0.0, 2.05]])
	wall(s, false, 19.8, 15.4, 26.6, ROOM, "works", [])
	roof(s, 11, 20, 15, 27, ROOM, "sheet")
	block(s, 16.2, 19.6, 15.4, 20.6, 0.7, "slab")
	ramp(s, 16.2, 19.6, 20.6, 24.4, 0.7)
	block(s, 16.02, 16.2, 20.6, 23.6, 1.15, "crate")       # a board along it, or bots would try to step on from the side
	block(s, 12.6, 14.4, 19.6, 20.9, 1.1, "crate")
	a._dress._put(s, "metal_tool_chest", 11.8, 26.0, 90, false)
	a._dress._put(s, "worn_metal_rack", 17.4, 26.2, 180, false)
	for i in 3:
		a._dress._put(s, "old_tyre", 19.1, 26.0, i * 40, false, i * 0.14)
	a._dress._put(s, "Barrel_01", 11.85, 16.0, 0)
	light(s, 13.6, 18.4)
	light(s, 16.5, 23.8)
	board(s, "GARAGE", Vector3(13.1, 2.5, 14.97), PI)
	board(s, "GARAGE", Vector3(10.97, 2.5, 20.6), -PI / 2.0)

## Solid houses that keep the streets apart
func _tenements(s: int) -> void:
	for h in [[20.0, 28.0, 15.0, 28.0, "tenement"], [-28.0, -24.7, 17.4, 24.4, "plaster"], [25.0, 28.0, -7.0, 7.0, "yellow"]]:
		block(s, h[0], h[1], h[2], h[3], 3.4, h[4])
		roof(s, h[0], h[1], h[2], h[3], 3.4, "tiles")
		_skirt(s, h[0], h[1], h[2], h[3])
	# Fronts that are painted on: shut, and flat, so nobody waits for them to open
	for f in [[22.2, 14.95, 180], [25.6, 14.95, 180], [22.4, 28.05, 0], [25.4, 28.05, 0]]:
		a._dress._put(s, "rollershutter_window_02", f[0], f[1], f[2], false, 0.6)
	for z in [19.5, 22.4]:
		a._dress._put(s, "rollershutter_window_02", -28.05, z, -90, false, 0.6)
	for z in [-4.0, 0.0, 4.0]:
		a._dress._put(s, "rollershutter_window_02", 28.05, z, 90, false, 0.6)
	a._dress._put(s, "exterior_aircon_unit", 28.1, 24.0, 90, false, 2.0)
	a._dress._put(s, "exterior_aircon_unit", 24.0, 14.9, 180, false, 2.2)

# --- streets round the bank ----------------------------------------------------------------

func _streets(s: int) -> void:
	# Tall things that overlap across the street, so no view runs its whole length and one smoke closes what is left
	block(s, -12.6, -10.0, 8.8, 14.0, 2.4, "container")
	_off_limits(s, -12.6, -10.0, 8.8, 14.0, 2.4)
	block(s, 15.5, 17.6, 5.0, 11.0, 2.6, "arcade")
	roof(s, 15.5, 17.6, 5.2, 11.0, 2.6, "sheet")
	block(s, -21.0, -19.0, 6.6, 9.3, 2.4, "cafe")
	roof(s, -21.0, -19.0, 6.6, 9.3, 2.4, "tiles")
	board(s, "NEWS", Vector3(-20.0, 1.9, 9.33), 0.0, 80)
	# The alley bends: two sheds that overlap, or it would be a slot from yard to yard
	for shed in [[-8.0, -5.8, 14.6, 17.0], [-6.3, -4.0, 24.8, 27.0]]:
		block(s, shed[0], shed[1], shed[2], shed[3], 2.6, "works")
		roof(s, shed[0], shed[1], shed[2], shed[3], 2.6, "sheet")
	# Low cover: shoot over it standing
	a._dress._put(s, "concrete_road_barrier", 3.6, 10.4, 0)
	a._dress._put(s, "covered_car", -4.6, 12.6, 90)
	a._dress._put(s, "concrete_road_barrier", 10.2, 13.0, 90)
	a._dress._put(s, "covered_car", 24.2, 11.4, 90)
	a._dress._put(s, "planter_box_01", 9.0, 5.2, 90)
	a._dress._put(s, "planter_box_01", 9.0, -3.2, 90)
	block(s, 12.6, 13.8, 3.6, 4.8, 1.0, "crate")
	a._dress.crate(Vector3(13.2 * s, 0.5, 4.2 * s), Vector3(1.2, 1.0, 1.2))
	block(s, 9.2, 10.4, 18.6, 19.8, 1.0, "crate")
	a._dress.crate(Vector3(9.8 * s, 0.5, 19.2 * s), Vector3(1.2, 1.0, 1.2))
	a._dress._put(s, "concrete_road_barrier", 6.6, 25.4, 0)
	a._dress._put(s, "metal_trash_can", -4.5, 24.0, 90)
	a._dress._put(s, "wooden_crate_02", -7.4, 27.2, 0, false)
	a._dress._put(s, "metal_trash_can", 13.6, -5.6, 0)
	for p in [[-15.0, 13.5, 180], [7.3, 14.4, 180], [23.0, 14.6, 180], [13.6, 0.2, 270]]:
		a._dress._put(s, "street_lamp_01", p[0], p[1], p[2], false)
	a._dress._bunting(Vector3(5, 2.9, 17) * Vector3(s, 1, s), Vector3(11, 2.9, 18.6) * Vector3(s, 1, s), true)
	a._dress._bunting(Vector3(5, 2.9, 23) * Vector3(s, 1, s), Vector3(11, 2.9, 21.6) * Vector3(s, 1, s), true)
	a._dress._bunting(Vector3(8, 3.3, 3) * Vector3(s, 1, s), Vector3(14, 2.9, 4) * Vector3(s, 1, s), true)

## One each side of the bank, with a window on its entrance
func _arcade(s: int) -> void:
	floor_patch(Vector3(18 * s, 0, 0), Vector2(7.6, 9.6), "boards", 0.006)
	wall(s, false, 14.2, -5, 5, ROOM, "arcade", [[-3.9, -2.2, 0.0, 2.05], [0.6, 3.0, 0.95, 2.1]])
	wall(s, false, 21.8, -5, 5, ROOM, "arcade", [[1.9, 3.6, 0.0, 2.05]])
	wall(s, true, 4.8, 14.4, 21.6, ROOM, "arcade", [[18.6, 20.3, 0.0, 2.05]])
	wall(s, true, -4.8, 14.4, 21.6, ROOM, "arcade", [[18.2, 19.9, 0.0, 2.05]])
	roof(s, 14, 22, -5, 5, ROOM, "sheet")
	var lit := [Color(0.2, 0.9, 1.0), Color(1.0, 0.4, 0.85), Color(1.0, 0.85, 0.2), Color(0.4, 1.0, 0.5)]
	var n := 0
	for m in [[17.7, 1.2, 1], [18.6, 1.2, 1], [19.5, 1.2, 1], [17.7, 0.42, -1], [18.6, 0.42, -1], [19.5, 0.42, -1], [15.0, -4.1, 1], [15.9, -4.1, 1]]:   # cabinets: cover you cannot see over
		block(s, m[0] - 0.42, m[0] + 0.42, m[1] - 0.36, m[1] + 0.36, 1.5, "sign_dark", 0.0, false)
		var glow := StandardMaterial3D.new()
		glow.albedo_color = lit[n % 4]
		glow.emission_enabled = true
		glow.emission = lit[n % 4]
		glow.emission_energy_multiplier = 1.1
		a._dress._trim(Vector3(m[0] * s, 1.1, (m[1] + 0.37 * m[2]) * s), Vector3(0.6, 0.42, 0.03), glow)
		a._dress._trim(Vector3(m[0] * s, 1.42, (m[1] + 0.375 * m[2]) * s), Vector3(0.74, 0.12, 0.03), glow)
		n += 1
	block(s, 15.6, 17.2, -2.0, -1.4, 1.0, "counter")
	light(s, 16.2, 2.6)
	light(s, 19.6, -2.2)
	board(s, "ARCADE", Vector3(13.97, 2.5, -0.6), -PI / 2.0, 110, Color(1.0, 0.75, 0.95))
	board(s, "ARCADE", Vector3(19.4, 2.5, 5.03), 0.0, 100, Color(1.0, 0.75, 0.95))

## Down each side of the map. Two blocks that overlap make it an S, so it is never one line from yard to yard
func _outer_lane(s: int) -> void:
	block(s, 30.4, 33.95, 4.4, 7.0, 2.8, "container")
	roof(s, 30.4, 33.95, 4.4, 7.0, 2.8, "sheet")
	block(s, 28.05, 31.6, -7.0, -4.4, 2.8, "container")
	roof(s, 28.05, 31.6, -7.0, -4.4, 2.8, "sheet")
	a._dress._put(s, "concrete_road_barrier", 30.0, 17.4, 0)
	a._dress._put(s, "covered_car", 32.6, 24.6, 0)
	a._dress._put(s, "wooden_military_crate", 33.0, 0.0, 90)
	a._dress._put(s, "concrete_road_barrier", 31.6, -13.4, 0)
	a._dress._put(s, "Barrel_01", 28.5, 9.0, 0)
	a._dress._put(s, "street_lamp_01", 33.6, 13.0, 270, false)
	a._dress._put(s, "utility_box_02", 33.4, 30.6, 90)

# --- what others ask the map ---------------------------------------------------------------

## Middle of a base gate on blue's side, for the one-way links
func gates() -> Array:
	return GATES.map(func(g): return Vector3((g[0] + g[1]) / 2.0, 0, BASE_Z))

func in_base(pos: Vector3, team_no: int) -> bool:
	return (pos.z if team_no == 0 else -pos.z) > BASE_Z

func ground(pos: Vector3) -> String:
	var p := pos if pos.z >= 0.0 else -pos
	if pos.y > 0.3:
		return "stone" if p.x > 15.0 and p.x < 20.0 and p.z > 15.0 else "metal"
	if p.x > -4.0 and p.x < 5.0 and p.z > 15.0 and p.z < 28.5:
		return "wood"
	if absf(pos.x) > 14.0 and absf(pos.x) < 22.0 and absf(pos.z) < 5.0:
		return "wood"
	if p.z > 26.0 and p.z < 36.0 or p.x > -8.0 and p.x < -4.0 and p.z > 14.0 and p.z < 26.0 or absf(pos.x) > 14.0 and absf(pos.z) < 6.0:
		return "cobble"
	return "stone"

## Where a point is, in a word or two you can shout
func place(pos: Vector3) -> String:
	var p := pos if pos.z >= 0.0 else -pos
	var whose := "YOUR " if pos.z >= 0.0 else "THEIR "
	if p.z > BASE_Z:
		return whose + "BASE"
	if absf(pos.x) < 8.0 and absf(pos.z) < 6.0:
		return "VAULT" if absf(pos.x) < 2.8 and absf(pos.z) < 2.2 else "BANK"
	if absf(pos.x) >= 28.0 and absf(pos.z) < 30.0:
		return "WEST LANE" if pos.x < 0.0 else "EAST LANE"
	if absf(pos.z) < 6.0:
		var way := "WEST " if pos.x < 0.0 else "EAST "
		return way + ("STREET" if absf(pos.x) < 14.0 else "ARCADE" if absf(pos.x) < 22.0 else "ALLEY")
	if p.z < 14.0:
		return whose + "SIDE STREET" if absf(p.x) < 17.0 else whose + "SQUARE"
	if p.z > 28.4 or p.z > 26.0 and p.x < -4.0:
		return whose + "YARD"
	if p.x < -8.0:
		return whose + "PLOT"
	return whose + ("ALLEY" if p.x < -4.0 else "CAFE" if p.x < 5.0 else "LONG" if p.x < 11.0 else "GARAGE" if p.x < 20.0 else "HOUSES")

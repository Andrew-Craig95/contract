extends RefCounted
## The three building plots. Same footprint for all of them, so any building can later stand on any plot.
## In this step the middle one is a finished bank and the other two are foundations with low cover.
const SIZE := Vector2(16, 12)
const PLOTS := [Vector3(0, 0, 0), Vector3(-16, 0, 20), Vector3(16, 0, -20)]   # middle, blue, red
const WALL := 3.2           # the net code rejects anybody above 4 m, so ceilings stay under it
# Deep on purpose: the tone mapping turns anything bright into a pastel
const NEUTRAL := Color(0.95, 0.72, 0.3)
const OWNER := [Color(0.01, 0.16, 1.0), Color(1.0, 0.02, 0.01)]
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
# The shortcut on blue's side, and where its twin is for red: from, to along x, at this z
const SHORTCUT := [-5.5, -3.7, 5.8]
const SHORTCUT_HIGH := 2.1

var d: RefCounted            # district.gd, which has the tools
var a: Node3D
var owner_paint: Array[StandardMaterial3D] = []   # everything that shows who owns the bank
var owner_lights: Array[OmniLight3D] = []
var owner_signs: Array[Label3D] = []
var shutters: Array = []     # per team: {body, leaf, lamp, open}

static func tint(team: int) -> Color:
	return NEUTRAL if team < 0 else OWNER[team]

## Inside the bank's four walls
static func in_bank(pos: Vector3) -> bool:
	return absf(pos.x) < 7.6 and absf(pos.z) < 5.6 and pos.y < WALL

func build() -> void:
	_bank()
	for s in [1, -1]:
		_foundation(s)
	show_owner(-1)
	set_shortcuts(-1)

# --- the bank ------------------------------------------------------------------------------

func _glow(strength: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_PER_PIXEL
	mat.emission_enabled = true
	mat.emission_energy_multiplier = strength
	mat.roughness = 0.6
	owner_paint.append(mat)
	return mat

func _bank() -> void:
	var strip := _glow(1.1)
	var soft := _glow(0.55)
	a._materials["owner"] = soft
	d.floor_patch(Vector3.ZERO, Vector2(15.4, 11.4), "bank_floor")
	for s in [1, -1]:
		# Outside walls. Two wide public entrances, offset; a window each on the south, west, north and east
		d.wall(s, true, 5.8, -8, 8, WALL, "bank_stone", [[SHORTCUT[0], SHORTCUT[1], 0.0, SHORTCUT_HIGH], [2.2, 4.6, 1.0, 2.25]], 0.4, false)
		d.wall(s, false, -7.8, -5.6, 5.6, WALL, "bank_stone", [[-2.4, 0.8, 0.0, 2.6], [2.9, 4.9, 1.0, 2.25]], 0.4, false)
		# The vault in the middle, two offset doors
		d.wall(s, true, 2.15, -3.0, 3.0, WALL, "vault_steel", [[0.8, 2.4, 0.0, 2.1]], 0.35, false)
		d.wall(s, false, -2.83, -1.98, 1.98, WALL, "vault_steel", [], 0.35, false)
		# Lobby: a counter to shoot over, a partition that cuts the long view, a pillar by the entrance
		d.block(s, -5.9, -3.7, 2.3, 2.8, 1.0, "counter")
		d.block(s, -1.75, -1.45, 3.9, 5.6, 2.3, "bank_wood")
		d.block(s, 5.0, 5.5, 2.9, 4.7, 1.0, "counter")
		d.block(s, -5.65, -5.05, -3.9, -3.3, WALL, "bank_stone")
		a._dress._trim(Vector3(-4.8 * s, 1.03, 2.55 * s), Vector3(2.4, 0.06, 0.7), a._materials.bank_trim)
		a._dress._trim(Vector3(5.25 * s, 1.03, 3.8 * s), Vector3(0.7, 0.06, 2.0), a._materials.bank_trim)
		# Vault: deposit boxes along the closed walls
		d.block(s, -2.65, -2.25, -1.6, 0.6, 1.9, "deposit", 0.0, false)
		for i in 4:
			for k in 5:
				a._dress._trim(Vector3(-2.235 * s, 0.22 + i * 0.44, (-1.38 + k * 0.44) * s), Vector3(0.03, 0.38, 0.38), a._materials.bank_trim)
		# Owner's colour: a band all round the roof, over every way in, and along the lobby ceiling
		a._dress._trim(Vector3(0, WALL + 0.17, 6.03 * s), Vector3(16.14, 0.3, 0.08), strip)
		a._dress._trim(Vector3(-8.03 * s, WALL + 0.17, 0), Vector3(0.08, 0.3, 12.14), strip)
		a._dress._trim(Vector3(-8.02 * s, 2.72, -0.8 * s), Vector3(0.1, 0.12, 3.4), strip)
		a._dress._trim(Vector3(0, WALL - 0.05, 4.4 * s), Vector3(13.0, 0.06, 0.12), strip)
		a._dress._trim(Vector3(-5.3 * s, WALL - 0.05, 0), Vector3(0.12, 0.06, 8.6), strip)
		for at in [Vector3(-5.2, 2.7, 0.4), Vector3(1.8, 2.7, 4.0)]:
			var light := OmniLight3D.new()
			light.position = at * Vector3(s, 1, s)
			light.omni_range = 9.0
			light.omni_attenuation = 0.8
			light.light_energy = 1.9
			light.light_specular = 0.2
			a.add_child(light)
			owner_lights.append(light)
		# BANK on all four sides
		_sign(Vector3(0.0, WALL + 0.75, 5.7) * Vector3(s, 1, s), 0.0 if s > 0 else PI)
		_sign(Vector3(-7.7, WALL + 0.75, 0.0) * Vector3(s, 1, s), -PI / 2.0 if s > 0 else PI / 2.0)
		_shutter(s)
	d.light(1, 0, 0, 2.7, 6.0, 1.5)
	# A safe in the middle of the vault, taller than a standing eye, or both doors and two windows line up right through
	# the building. Gold on pallets either side of it
	d.block(1, -0.6, 0.6, -0.45, 0.45, 1.5, "deposit")
	d.block(1, -0.6, 0.6, 0.45, 0.95, 0.3, "counter", 0.0, false)
	d.block(1, -0.6, 0.6, -0.95, -0.45, 0.3, "counter", 0.0, false)
	var ingot := preload("res://looks.gd").bar(Vector3(0.15, 0.065, 0.32))
	for i in 6:
		for k in 2:
			a._dress._add(ingot, Transform3D(Basis(), Vector3(-0.42 + i * 0.168, 0.335, -0.7 + k * 1.4)), preload("res://looks.gd").gold())
	# A solid roof with a low parapet, and a tower of light on it that shows the owner across the map
	d.solid(Vector3(0, WALL + 0.15, 0), Vector3(16, 0.3, 12), "bank_stone", false)
	d.solid(Vector3(0, WALL + 4.0, 0), Vector3(1.1, 7.4, 1.1), "owner", false)
	for y in [4.6, 6.8, 9.0]:
		d.solid(Vector3(0, y, 0), Vector3(1.3, 0.16, 1.3), "bank_trim", false)
	a._clip(Vector3(0, 9.0, 0), Vector3(16, 11.0, 12))

func _sign(at: Vector3, turn: float) -> void:
	var back := Vector3(4.6, 0.9, 0.12) if absf(sin(turn)) < 0.5 else Vector3(0.12, 0.9, 4.6)
	d.solid(at, back, "sign_dark", false)
	var l := Label3D.new()
	l.text = "BANK"
	l.font = FONT
	l.font_size = 150
	l.pixel_size = 0.0062
	l.outline_size = 0
	l.shaded = false
	l.position = at + Vector3(sin(turn), 0, cos(turn)) * 0.075
	l.rotation.y = turn
	a.add_child(l)
	owner_signs.append(l)

## A roller shutter with its own lamp: green lamp and rolled up = yours to use, hazard stripes and red lamp = closed
func _shutter(s: int) -> void:
	var mid: float = (SHORTCUT[0] + SHORTCUT[1]) / 2.0
	var wide: float = SHORTCUT[1] - SHORTCUT[0]
	var at := Vector3(mid * s, SHORTCUT_HIGH / 2.0, SHORTCUT[2] * s)
	var body: StaticBody3D = a._collider(at, Vector3(wide, SHORTCUT_HIGH, 0.16))
	var leaf := Node3D.new()
	body.add_child(leaf)
	var slats := int(SHORTCUT_HIGH / 0.15)
	for i in slats:
		var m := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(wide, 0.146, 0.16 if i % 2 == 0 else 0.12)
		m.mesh = box
		m.material_override = a._materials["hazard" if i in [6, 7, 8] else "shutter"]
		m.position.y = -SHORTCUT_HIGH / 2.0 + (i + 0.5) * SHORTCUT_HIGH / slats
		leaf.add_child(m)
	# The roll it goes up into, always there
	d.solid(Vector3(mid * s, SHORTCUT_HIGH + 0.17, (SHORTCUT[2] + 0.3) * s), Vector3(wide + 0.3, 0.34, 0.24), "shutter", false)
	var lamp := StandardMaterial3D.new()
	lamp.emission_enabled = true
	lamp.emission_energy_multiplier = 2.2
	for face in [0.44, -0.22]:
		var m := MeshInstance3D.new()
		var box := BoxMesh.new()
		box.size = Vector3(wide * 0.8, 0.1, 0.05)
		m.mesh = box
		m.material_override = lamp
		m.position = Vector3(mid * s, SHORTCUT_HIGH + 0.17, (SHORTCUT[2] + face) * s)
		a.add_child(m)
	shutters.append({"body": body, "leaf": leaf, "lamp": lamp, "open": false})

## Lights, signs and the tower, at once
func show_owner(team: int) -> void:
	var c := tint(team)
	for mat in owner_paint:
		mat.albedo_color = c
		mat.emission = c
	for light in owner_lights:
		light.light_color = c.lerp(Color(1, 0.95, 0.86), 0.6)   # tinted, never so much that people disappear in it
	for l in owner_signs:
		l.modulate = c.lightened(0.35)

## Opens the owner's shortcut and closes the other. Only between rounds, when everybody is at base
func set_shortcuts(team: int) -> void:
	for side in 2:
		var it: Dictionary = shutters[side]
		it.open = side == team
		it.leaf.visible = not it.open
		it.body.collision_layer = 0 if it.open else 1
		var c := Color(0.2, 1.0, 0.35) if it.open else Color(1.0, 0.12, 0.08)
		it.lamp.albedo_color = c
		it.lamp.emission = c

## What is in the way of walking right now, for the navigation bake: [centre, size]
func closed() -> Array:
	var out: Array = []
	for it in shutters:
		if not it.open:
			out.append([it.body.position, Vector3(SHORTCUT[1] - SHORTCUT[0], SHORTCUT_HIGH, 0.3)])
	return out

# --- the empty plots -----------------------------------------------------------------------

## A building site: the outline of the building to come at knee and chest height, stacks of blocks, a site cabin.
## Coordinates are blue's plot, x -24 to -8 and z 14 to 26
func _foundation(s: int) -> void:
	var c: Vector3 = PLOTS[1]
	d.floor_patch(c * s, SIZE, "slab")
	# Hoarding on the home side, so nobody looks from here into the base
	d.wall(s, true, 26, -24, -8, 2.2, "hoarding", [[-21.4, -18.8, 0.0, 9.0], [-12.6, -10.0, 0.0, 9.0]], 0.16)
	# Footings: shoot over them standing, hide crouched
	d.wall(s, true, 14.2, -24, -13.2, 0.85, "footing", [[-21.6, -19.0, 0.0, 9.0], [-16.4, -14.6, 0.0, 9.0]], 0.4)
	d.wall(s, false, -8.2, 14, 26, 0.85, "footing", [[17.2, 19.8, 0.0, 9.0], [21.6, 24.4, 0.0, 9.0]], 0.4)
	d.wall(s, false, -23.8, 14.4, 26, 0.85, "footing", [[14.4, 17.0, 0.0, 9.0], [24.0, 25.9, 0.0, 9.0]], 0.4)
	d.wall(s, true, 20.4, -20.6, -15.0, 0.85, "footing", [], 0.4)
	d.block(s, -10.6, -8.0, 14.0, 17.0, 2.3, "cabin")          # stops the view down the long street
	d.block(s, -20.6, -19.0, 16.4, 18.0, 1.05, "blocks")
	d.block(s, -16.6, -14.6, 17.8, 19.2, 1.7, "blocks")
	d.block(s, -13.0, -11.4, 21.8, 23.2, 1.05, "blocks")
	d.block(s, -19.2, -16.8, 22.8, 24.0, 1.7, "blocks")
	a._dress._put(s, "cement_bag", -13.6, 16.6, 10, false)
	a._dress._put(s, "cement_bag", -13.6, 16.62, 95, false, 0.12)
	a._dress._put(s, "portable_generator", -22.6, 20.6, 90, true)
	a._dress._put(s, "hand_truck", -19.4, 24.9, 20, false)
	a._dress._put(s, "wooden_crate_02", -22.7, 25.2, 0, false)
	for p in [[-21.0, 20.4], [-14.6, 20.4], [-15.2, 17.2], [-15.2, 23.4], [-21.0, 23.4]]:   # steel waiting for columns
		for k in [[-0.1, -0.1], [0.1, 0.1], [-0.1, 0.1], [0.1, -0.1]]:
			a._dress._trim(Vector3((p[0] + k[0]) * s, 0.25, (p[1] + k[1]) * s), Vector3(0.025, 0.5, 0.025), a._materials.rust)
	d.board(s, "BUILDING PLOT", Vector3(-16, 1.5, 26.1), 0.0, 90)
	d.board(s, "BUILDING PLOT", Vector3(-16, 1.5, 25.9), PI, 90)

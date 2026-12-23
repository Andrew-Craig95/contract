extends Node3D
## Where the cash is: a machine you empty, note by note, into the duffle on your back.
## This node is the machine. Its screen tells its state from across a street: dark = nothing, green = cash, red = emptied.

const Bullet := preload("res://bullet.gd")
const FONT := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
const Art := preload("res://art_geometry.gd")
const Looks := preload("res://looks.gd")
const OFF := Color(0.1, 0.12, 0.14)
const LIVE := Color(0.25, 1.0, 0.45)
const SPENT := Color(1.0, 0.22, 0.16)

var big := false            # the vault in the middle: twice as wide, a screen on both sides
var _glow := StandardMaterial3D.new()
var _texts: Array[Label3D] = []
var _notes: Array[MeshInstance3D] = []
var _state := ""
var _solid_parts: Array[MeshInstance3D] = []

func build(arena: Node3D) -> void:
	var wide := 1.15 if big else 0.72
	var deep := 0.8 if big else 0.56
	var body := _paint(Color(0.14, 0.17, 0.19) if not big else Color(0.32, 0.30, 0.26), 0.56, 0.45)
	var trim := _paint(Color(0.48, 0.51, 0.53), 0.43, 0.7)
	var dark := _paint(Color(0.04, 0.045, 0.05), 0.4, 0.0)
	_glow.emission_enabled = true
	_glow.emission_energy_multiplier = 1.6
	_part(Vector3(0, 0.75, 0), Vector3(wide, 1.5, deep), body)
	_part(Vector3(0, 0.05, 0), Vector3(wide + 0.08, 0.1, deep + 0.08), trim)
	for x in [-1, 1]:
		_part(Vector3(x * (wide / 2.0 - 0.02), 0.78, 0), Vector3(0.06, 1.5, deep + 0.05), trim)
	for face in ([1, -1] if big else [1]):
		var z: float = face * deep / 2.0
		_part(Vector3(0, 1.41, z + face * 0.04), Vector3(wide * 0.94, 0.20, 0.12), _glow)                 # lit header
		_part(Vector3(0, 1.07, z + face * 0.006), Vector3(wide * 0.72, 0.34, 0.03), dark)                         # screen
		_part(Vector3(0, 0.8, z + face * 0.07), Vector3(wide * 0.76, 0.05, 0.2), trim, face * 0.3)  # keys
		_part(Vector3(0, 1.07, z - face * 0.003), Vector3(wide * 0.8, 0.42, 0.03), trim)           # bezel
		_part(Vector3(0, 1.27, z + face * 0.08), Vector3(wide * 0.92, 0.03, 0.18), body)           # hood over the screen
		for k in 12:  # keypad
			_part(Vector3(-0.1 + (k % 4) * 0.045, 0.822 + (floori(k / 4.0)) * 0.012, z + face * (0.12 - (floori(k / 4.0)) * 0.045)), Vector3(0.032, 0.02, 0.03), dark, face * 0.3)
		_part(Vector3(wide * 0.27, 0.83, z + face * 0.08), Vector3(0.1, 0.03, 0.03), _glow, face * 0.3)   # card slot
		_part(Vector3(0, 0.32, z + face * 0.01), Vector3(wide * 0.78, 0.36, 0.03), body)           # the door to the money
		_part(Vector3(wide * 0.3, 0.34, z + face * 0.035), Vector3(0.035, 0.09, 0.03), trim)
		_part(Vector3(0, 0.6, z), Vector3(wide * 0.6, 0.11, 0.04), dark)                           # cash slot
		var notes := _part(Vector3(0, 0.6, z + face * 0.05), Vector3(wide * 0.42, 0.035, 0.14), _paint(Color(0.45, 0.72, 0.42), 0.9, 0.0))
		notes.visible = false
		_notes.append(notes)
		_text("VAULT" if big else "ATM", Vector3(0, 1.41, z + face * 0.105), face, 52, Color(0.03, 0.05, 0.04))
		_texts.append(_text("", Vector3(0, 1.07, z + face * 0.028), face, 46, LIVE))
	var body_collider: StaticBody3D = arena._collider(global_position + Vector3.UP * 0.75, Vector3(wide, 1.5, deep) if absf(global_basis.z.z) > 0.5 else Vector3(deep, 1.5, wide))
	Bullet.made_of(body_collider,"machine")
	if not "--legacy" in OS.get_cmdline_user_args():
		var solid := _solid_parts.filter(func(m):return not m in _notes)
		Art.bind_collision(body_collider,solid)
	arena.boxes.append([global_position + Vector3.UP * 0.75, Vector3(wide, 1.5, deep)])
	show_state("off")

## amount = what is left inside; paying = somebody is taking it right now
func show_state(state: String, amount := 0, paying := false) -> void:
	var tint: Color = {"off": OFF, "live": LIVE, "empty": SPENT}[state]
	if state != _state:
		_state = state
		_glow.albedo_color = tint
		_glow.emission = tint
	for t in _texts:
		t.text = {"off": "", "live": "$%d" % amount, "empty": "EMPTY"}[state]
		t.modulate = tint
	for n in _notes:  # notes shuffle out of the slot
		n.visible = paying
		n.scale.z = 0.5 + fmod(Time.get_ticks_msec() * 0.006, 1.0)

func _paint(c: Color, rough: float, metal: float) -> StandardMaterial3D:
	return Looks.metal(c, rough, metal)

func _part(at: Vector3, size: Vector3, mat: Material, tilt := 0.0) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	m.mesh = Art.bevel_box(size, minf(0.018, size.length() * 0.025))
	m.material_override = mat
	m.position = at
	m.rotation.x = tilt
	add_child(m)
	_solid_parts.append(m)
	return m

func _text(text: String, at: Vector3, face: int, size: int, tint: Color) -> Label3D:
	var l := Label3D.new()
	l.font = FONT
	l.text = text
	l.font_size = size
	l.pixel_size = 0.0036
	l.outline_size = 0
	l.modulate = tint
	l.position = at
	l.rotation.y = 0.0 if face > 0 else PI
	add_child(l)
	return l

## The bag everything goes in: on a back, or on the floor where its carrier fell
static func duffle(gold := false) -> Node3D:
	var root := Node3D.new()
	root.add_to_group("cash")
	var cloth := Looks.cloth(Color(0.12, 0.13, 0.16))
	var strap := Looks.cloth(Color(0.88, 0.62, 0.17) if gold else Color(0.6, 0.38, 0.08))
	var cash := StandardMaterial3D.new()
	cash.albedo_color = Color(0.95, 0.74, 0.16) if gold else Color(0.42, 0.68, 0.38)
	cash.emission_enabled = true
	cash.emission = Color(0.1, 0.25, 0.1)
	var body := CapsuleMesh.new()
	body.radius = 0.15
	body.height = 0.66
	var parts := [[body, Vector3(0, 0.14, 0), Vector3(0, 0, PI / 2.0), Vector3(1, 1, 1.1), cloth]]
	for x in [-0.13, 0.13]:
		var band := CylinderMesh.new()
		band.top_radius = 0.156
		band.bottom_radius = 0.156
		band.height = 0.045
		parts.append([band, Vector3(x, 0.14, 0), Vector3(0, 0, PI / 2.0), Vector3(1, 1, 1.1), strap])
	var handle := TorusMesh.new()
	handle.inner_radius = 0.1
	handle.outer_radius = 0.125
	parts.append([handle, Vector3(0, 0.27, 0), Vector3(PI / 2.0, 0, 0), Vector3(1.15, 1, 0.9), strap])
	for i in 4:  # it is stuffed so full that it will not zip
		var note := BoxMesh.new()
		note.size = Vector3(0.09, 0.05, 0.12)
		parts.append([note, Vector3(-0.12 + i * 0.08, 0.285 + 0.01 * (i % 2), 0.02 * (i % 3 - 1)), Vector3(0.2 * (i % 2), 0.5 * i, 0.15), Vector3.ONE, cash])
	for p in parts:
		var m := MeshInstance3D.new()
		m.mesh = p[0]
		m.position = p[1]
		m.rotation = p[2]
		m.scale = p[3]
		m.material_override = p[4]
		root.add_child(m)
	return root

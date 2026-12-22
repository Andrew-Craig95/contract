extends Node
## Rifle: fixed learnable spray, movement inaccuracy, and the "snap shot" counter-strafe reward.

# slot: 0 primary, 1 pistol, 2 knife. kick = scale of the spray pattern, speed in u/s
const GUNS := {
	"Knife": {"slot": 2, "price": 0, "rpm": 120, "mag": 0, "reload": 0.0, "dmg": 40, "pen": 0.85, "kick": Vector2.ZERO, "speed": 250, "auto": true},
	"Pistol": {"slot": 1, "price": 200, "rpm": 400, "mag": 20, "reload": 2.2, "dmg": 28, "pen": 0.5, "kick": Vector2(0.8, 1.0), "speed": 240, "auto": false},
	"Deagle": {"slot": 1, "price": 700, "rpm": 240, "mag": 7, "reload": 2.2, "dmg": 53, "pen": 0.93, "kick": Vector2(1.5, 3.0), "speed": 230, "auto": false},
	"SMG": {"slot": 0, "price": 1500, "rpm": 800, "mag": 30, "reload": 2.1, "dmg": 26, "pen": 0.6, "kick": Vector2(0.9, 0.85), "speed": 240, "auto": true},
	"AK": {"slot": 0, "price": 2700, "rpm": 500, "mag": 30, "reload": 2.4, "dmg": 36, "pen": 0.775, "kick": Vector2(1.4, 1.25), "speed": 215, "auto": true},
	"M4": {"slot": 0, "price": 3100, "rpm": 550, "mag": 30, "reload": 3.1, "dmg": 33, "pen": 0.7, "kick": Vector2(-1.0, 1.0), "speed": 225, "auto": true},
	"LMG": {"slot": 0, "price": 5200, "rpm": 750, "mag": 100, "reload": 5.5, "dmg": 32, "pen": 0.8, "kick": Vector2(1.2, 1.1), "speed": 195, "auto": true},
	"Sniper": {"slot": 0, "price": 4750, "rpm": 41, "mag": 5, "reload": 3.6, "dmg": 115, "pen": 0.97, "kick": Vector2(0, 3), "speed": 200, "auto": false},
}
# Degrees: [spread that is always there, extra added per shot]
const ACCURACY := {"Knife": [0.0, 0.0], "Pistol": [0.7, 0.5], "Deagle": [0.6, 2.2], "SMG": [0.45, 0.12],
	"AK": [0.12, 0.14], "M4": [0.1, 0.11], "LMG": [0.4, 0.1], "Sniper": [0.0, 0.0]}
# Model, sound and pitch per gun. All art is CC0, see CREDITS.md
# Meshes are real size, face -Z and have the grip at the origin
const MODELS := {
	"Knife": preload("res://assets/models/guns/knife.res"), "Pistol": preload("res://assets/models/guns/pistol.res"),
	"Deagle": preload("res://assets/models/guns/deagle.res"), "SMG": preload("res://assets/models/guns/smg.res"),
	"AK": preload("res://assets/models/guns/ak.res"), "M4": preload("res://assets/models/guns/m4.res"),
	"LMG": preload("res://assets/models/guns/lmg.res"), "Sniper": preload("res://assets/models/guns/sniper.res")}
const NADE_MODEL := preload("res://assets/models/grenade.glb")
const NADE_COLOURS := {"HE": Color(0.25, 0.4, 0.15), "Flash": Color(0.75, 0.8, 0.9), "Smoke": Color(0.35, 0.36, 0.4)}
const HAND_GRIP := preload("res://assets/models/guns/hand2.res")
const HAND_FORE := preload("res://assets/models/guns/hand1.res")
# Where the support hand holds each gun, relative to the grip
const FORE_HOLD := {"Pistol": Vector3(-0.02, -0.02, 0.0), "Deagle": Vector3(-0.02, -0.03, 0.0), "SMG": Vector3(0, 0.01, -0.2),
	"AK": Vector3(0, 0.02, -0.33), "M4": Vector3(0, 0.02, -0.3), "LMG": Vector3(0, 0.0, -0.24), "Sniper": Vector3(0, 0.0, -0.34)}
const SHOTS := {
	"Pistol": [preload("res://assets/sounds/shot_light.wav"), 1.0], "Deagle": [preload("res://assets/sounds/shot_medium.wav"), 0.7],
	"SMG": [preload("res://assets/sounds/shot_light.wav"), 0.85], "AK": [preload("res://assets/sounds/shot_heavy.wav"), 1.0],
	"M4": [preload("res://assets/sounds/shot_heavy.wav"), 1.15], "LMG": [preload("res://assets/sounds/shot_heavy.wav"), 0.85],
	"Sniper": [preload("res://assets/sounds/shot_sniper.wav"), 0.9]}
const RELOAD_SOUND := preload("res://assets/sounds/reload.wav")
const SCOPE_SOUND := preload("res://assets/sounds/scope.ogg")
const PIN_SOUND := preload("res://assets/sounds/pin.ogg")
const NADES := {"HE": 300, "Flash": 200, "Smoke": 300}
const SNAP_WINDOW := 0.12     # seconds the gold crosshair lasts
const RECOVERY := 18.0        # bullets of recoil recovered per second
# Cumulative aim offset per bullet in degrees: x = right, y = up
const PATTERN: Array[Vector2] = [
	Vector2(0, 0), Vector2(0.05, 0.4), Vector2(0, 1.1), Vector2(-0.1, 2.1), Vector2(0.1, 3.2),
	Vector2(0.2, 4.4), Vector2(0.1, 5.5), Vector2(-0.3, 6.4), Vector2(-0.8, 7.0), Vector2(-1.3, 7.4),
	Vector2(-1.7, 7.7), Vector2(-1.4, 8.0), Vector2(-0.6, 8.2), Vector2(0.4, 8.3), Vector2(1.3, 8.4),
	Vector2(1.9, 8.5), Vector2(2.3, 8.7), Vector2(2.2, 9.0), Vector2(1.6, 9.1), Vector2(0.8, 9.0),
	Vector2(-0.2, 9.1), Vector2(-1.1, 9.3), Vector2(-1.8, 9.4), Vector2(-2.2, 9.3), Vector2(-1.9, 9.5),
	Vector2(-1.0, 9.6), Vector2(0.0, 9.5), Vector2(0.9, 9.6), Vector2(1.5, 9.7), Vector2(1.8, 9.8)]

var player: CharacterBody3D
var camera: Camera3D
var ammo := 20
var current := "Pistol"
var slots: Array[String] = ["", "Pistol", "Knife"]
var clips := {"Pistol": 20, "Knife": 0}
var nades: Array[String] = []
var nade := ""  # grenade in hand, "" if holding a weapon
var primed := 0  # 0 = holding it, 1 = left click held (full throw), 2 = right click held (lob)
var _nade_ready := false  # both buttons were up since the grenade came out
var scoped := false
var _fire_was_down := false
var _index := 0.0       # position in the spray pattern
var _cooldown := 0.0
var _reload := 0.0
var _snap := 0.0
var _armed := false
var _spread := 0.0
var _bloom := 0.0
var _hit_time := 0.0
var _hit_head := false
var _gun: Node3D
var _cross: Control
var _ammo_label: Label

func setup(p: CharacterBody3D, cam: Camera3D, layer: CanvasLayer) -> void:
	player = p
	camera = cam
	_gun = Node3D.new()
	camera.add_child(_gun)
	_cross = Control.new()
	_cross.set_anchors_preset(Control.PRESET_FULL_RECT)
	_cross.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_cross.draw.connect(_draw_cross)
	layer.add_child(_cross)

func _ready() -> void:
	equip("Pistol")

## New round: dying loses your loadout, surviving keeps it
func restock(died: bool) -> void:
	if died:
		slots.assign(["", "Pistol", "Knife"])
		clips = {"Pistol": 20, "Knife": 0}
		nades.clear()
		nade = ""
		current = "Knife"
		equip("Pistol")
	elif nade != "":
		equip(current)
	for item in clips:
		clips[item] = GUNS[item].mag
	ammo = GUNS[current].mag
	_reload = 0.0

func gun() -> Dictionary:
	return GUNS[current]

func equip(name: String) -> void:
	if name == "":
		return
	if nade == "" and clips.has(current):
		clips[current] = ammo
	current = name
	nade = ""
	primed = 0
	ammo = clips[name]
	_reload = 0.0
	_cooldown = 0.25  # draw time
	_index = 0.0
	scoped = false
	for c in _gun.get_children():
		c.queue_free()
	_gun.add_child(make_model(name, 1.0))
	_hand(HAND_GRIP, Vector3(0, -0.01, 0.035))
	if FORE_HOLD.has(name):
		_hand(HAND_FORE, FORE_HOLD[name] + (Vector3(0, 0.045, 0.07) if gun().slot == 0 else Vector3(0, 0, 0.122)))

## The hand meshes are left-handed, so they are mirrored
func _hand(mesh: Mesh, pos: Vector3) -> void:
	var m := MeshInstance3D.new()
	m.mesh = mesh
	m.scale = Vector3(-0.72, 0.72, 0.72)
	m.position = pos
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.16, 0.17, 0.15)  # gloves and sleeves
	mat.roughness = 0.9
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	m.material_override = mat
	_gun.add_child(m)

## Takes a grenade out. Fires nothing: hold to line it up, release to throw.
func equip_nade(kind: String) -> void:
	if not kind in nades:
		return
	if nade == "":
		clips[current] = ammo
	nade = kind
	primed = 0
	_nade_ready = false
	scoped = false
	_reload = 0.0
	for c in _gun.get_children():
		c.queue_free()
	_gun.position = Vector3(0.12, -0.35, -0.3)  # comes up from below
	_gun.add_child(nade_model(kind))
	_hand(HAND_GRIP, Vector3(0.0, -0.02, 0.035))

func nade_model(kind: String) -> Node3D:
	var model: Node3D = NADE_MODEL.instantiate()
	model.scale = Vector3.ONE * 0.14
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		for i in m.mesh.get_surface_count():
			var mat := m.mesh.surface_get_material(i).duplicate() as StandardMaterial3D
			if mat.albedo_color.s > 0.3:  # the green body
				mat.albedo_color = NADE_COLOURS[kind]
			m.set_surface_override_material(i, mat)
	return model

## Dead: nothing in hand
func put_away() -> void:
	nade = ""
	primed = 0
	scoped = false
	_reload = 0.0
	_snap = 0.0

func shot_stream(name: String) -> AudioStream:
	return SHOTS[name][0]


func make_model(name: String, size: float) -> Node3D:
	var root := Node3D.new()
	var m := MeshInstance3D.new()
	m.mesh = MODELS[name]
	m.scale = Vector3.ONE * size
	root.add_child(m)
	return root

func buy(item: String) -> void:
	var price := 0
	if GUNS.has(item):
		price = GUNS[item].price
	elif NADES.has(item):
		price = NADES[item]
		if nades.size() >= 4:
			return
	else:
		price = 650 if item == "Armour" else 1000
	if player.money < price:
		return
	player.money -= price
	if GUNS.has(item):
		slots[GUNS[item].slot] = item
		clips[item] = GUNS[item].mag
		if current == item:
			ammo = clips[item]
		equip(item)
	elif NADES.has(item):
		nades.append(item)
	else:
		player.armor = 100
		player.helmet = player.helmet or item != "Armour"

func _unhandled_input(event: InputEvent) -> void:
	if Input.mouse_mode != Input.MOUSE_MODE_CAPTURED or not player.alive:
		return
	if event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode:
			KEY_1: equip(slots[0])
			KEY_2: equip(slots[1])
			KEY_3: equip(slots[2])
			KEY_4:  # first press takes one out, pressing again cycles
				var kinds := NADES.keys().filter(func(k): return k in nades)
				if kinds.size() > 0:
					equip_nade(kinds[(kinds.find(nade) + 1) % kinds.size()])
			KEY_5: equip_nade("HE")
			KEY_6: equip_nade("Flash")
			KEY_7: equip_nade("Smoke")
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		if current == "Sniper" and nade == "":
			scoped = not scoped
			player.noise("scope", SCOPE_SOUND, 0.0, 1.0 if scoped else 0.8)

func _throw() -> void:
	var g := preload("res://grenade.gd").new()
	g.kind = nade
	g.player = player
	var aim := Basis.from_euler(Vector3(player._pitch + 0.1, player._yaw, 0))
	g.velocity = -aim.z * (16.0 if primed == 1 else 7.0) + player.velocity
	g.position = player.global_position + Vector3.UP * player._eye

	get_tree().current_scene.add_child(g)
	nades.erase(nade)
	equip(current)

## Called by the player once per physics tick, after movement.
func tick(delta: float, wish_dir: Vector3) -> void:
	var flat := Vector3(player.velocity.x, 0, player.velocity.z)
	var ups: float = flat.length() / player.U
	_update_snap(delta, wish_dir, flat, ups)

	# Accurate below ~34% of run speed, as in CS
	var top: float = gun().speed
	var moving := clampf((ups - top * 0.34) / (top * 0.66), 0.0, 1.0)
	player.run_speed = top
	_bloom = maxf(_bloom - 4.0 * delta, 0.0)
	var base: float = ACCURACY[current][0] * (0.7 if player._crouched else 1.0)
	_spread = base + _bloom + 3.5 * moving
	if not player.is_on_floor():
		_spread = 7.0
	if player._has_bag:
		_spread *= 1.4
	if _snap > 0.0:
		_spread = base if gun().slot == 1 else 0.0
	if current == "Sniper" and not scoped:
		_spread += 6.0

	var down: bool = Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)
	var clicked := down and not _fire_was_down
	_fire_was_down = down
	_cooldown = maxf(_cooldown - delta, -delta)
	if nade != "":
		_spread = 0.0  # steady crosshair to line up with
		_hold_nade(down, Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT))
		return
	var mag: int = gun().mag
	if _reload > 0.0:
		_reload -= delta
		if _reload <= 0.0:
			ammo = mag
	elif mag > 0 and ((Input.is_physical_key_pressed(KEY_R) and ammo < mag) or ammo == 0):
		_reload = gun().reload
		player.noise("reload", RELOAD_SOUND)
		scoped = false

	var trigger: bool = down if gun().auto else clicked
	if trigger and _cooldown <= 0.0 and _reload <= 0.0 and (mag == 0 or ammo > 0):
		_cooldown = maxf(_cooldown, -delta) + 60.0 / gun().rpm
		_shoot()
	elif not down or not gun().auto:
		_index = maxf(_index - RECOVERY * delta, 0.0)

## Press and hold to get ready, release to throw. Switching weapon cancels.
func _hold_nade(left: bool, right: bool) -> void:
	if not left and not right and primed == 0:
		_nade_ready = true
	elif _nade_ready and primed == 0:
		primed = 1 if left else 2
		player.noise("pin", PIN_SOUND)
	elif (primed == 1 and not left) or (primed == 2 and not right):
		_throw()


func _update_snap(delta: float, wish_dir: Vector3, flat: Vector3, ups: float) -> void:
	_snap = maxf(_snap - delta, 0.0)
	if not player.is_on_floor():
		_armed = false
		return
	# Armed by pressing against your own momentum while fast; releasing keys is not enough
	if ups > gun().speed * 0.6 and wish_dir.dot(flat.normalized()) < -0.7:
		_armed = true
	if _armed and ups <= gun().speed * 0.34:
		_armed = false
		_snap = SNAP_WINDOW
		_index = 0.0

func _recoil() -> Vector2:
	var i := int(_index)
	var a := PATTERN[mini(i, 29)]
	var b := PATTERN[mini(i + 1, 29)]
	return a.lerp(b, _index - i) * gun().kick

func _shoot() -> void:
	var knife := current == "Knife"
	if not knife:
		ammo -= 1
	var rec := _recoil()
	var off := Vector2.from_angle(randf() * TAU) * randf() * _spread
	var aim := Basis.from_euler(Vector3(
		player._pitch + deg_to_rad(rec.y + off.y),
		player._yaw - deg_to_rad(rec.x + off.x), 0))
	var from: Vector3 = player.global_position + Vector3.UP * player._eye
	var to := from - aim.z * (1.6 if knife else 200.0)
	var query := PhysicsRayQueryParameters3D.create(from, to, 0xFFFFFFFF, [player.get_rid()])
	var hit := player.get_world_3d().direct_space_state.intersect_ray(query)
	var gold := _snap > 0.0
	if hit:
		to = hit.position
		var body: Object = hit.collider
		if body.has_meta("zone"):
			var zone: String = body.get_meta("zone")
			var target: Node3D = body.get_parent()
			if target.team != player.team:  # no friendly fire
				target.hit(gun().dmg, zone, gun().pen, player)
				_hit_time = 0.15
				_hit_head = zone == "head"
		else:
			_flash(Vector3.ONE * 0.05, to, Basis(), Color.BLACK, 5.0)
	# Tracer
	var start := camera.global_transform * Vector3(0.18, -0.14, -0.6)
	if not knife and start.distance_to(to) > 1.0:
		var look := Basis.looking_at((to - start).normalized())
		look.z *= start.distance_to(to)
		_flash(Vector3(0.008, 0.008, 1.0), (start + to) / 2.0, look,
			Color(1, 0.8, 0.1) if gold else Color(1, 0.95, 0.8), 0.05)
	_snap = 0.0
	_bloom = minf(_bloom + ACCURACY[current][1], 5.0)
	_index = minf(_index + 1.0, 29.0)
	_gun.position.z += -0.15 if knife else 0.04
	if not knife:
		player.noise("shot", shot_stream(current), 0.0, (1.3 if gold else randf_range(0.97, 1.03)) * SHOTS[current][1])
	if current == "Sniper":
		scoped = false

func _process(delta: float) -> void:
	_hit_time = maxf(_hit_time - delta, 0.0)
	var rec := _recoil()
	# The view follows half the recoil, so the crosshair does not tell the whole story
	var target := Vector2(-deg_to_rad(rec.x), deg_to_rad(rec.y)) * 0.5
	player._punch = player._punch.lerp(target, 1.0 - exp(-30.0 * delta))
	var rest := Vector3(0.15, -0.19, -0.34) if gun().slot == 0 else Vector3(0.11, -0.13, -0.44)
	if nade != "":
		rest = [Vector3(0.12, -0.12, -0.36), Vector3(0.17, -0.03, -0.26), Vector3(0.14, -0.2, -0.28)][primed]
	if _reload > 0.0:
		rest.y -= 0.15
	_gun.position = _gun.position.lerp(rest, 1.0 - exp(-18.0 * delta))
	camera.fov = 25.0 if scoped else 74.0
	_gun.visible = not scoped and player.alive
	_cross.visible = player.alive
	_cross.queue_redraw()

func _draw_cross() -> void:
	var c := _cross.size / 2.0
	var gap := 4.0 + minf(_spread, 8.0) * 10.0
	var colour := Color(1, 0.8, 0.1) if _snap > 0.0 else Color(0.2, 1, 0.4)
	for d in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT]:
		_cross.draw_line(c + d * gap, c + d * (gap + 7.0), colour, 2.0)
	if _hit_time > 0.0:
		for d in [Vector2(1.4, 1.25), Vector2(-1, 1), Vector2(1, -1), Vector2(-1, -1)]:
			_cross.draw_line(c + d * 6.0, c + d * 12.0, Color.RED if _hit_head else Color.WHITE, 2.0)

func _mesh(size: Vector3, colour: Color) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	m.mesh = box
	var mat := StandardMaterial3D.new()
	mat.albedo_color = colour
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.material_override = mat
	return m

func _flash(size: Vector3, pos: Vector3, basis: Basis, colour: Color, life: float) -> void:
	var m := _mesh(size, colour)
	m.physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
	get_tree().current_scene.add_child(m)
	m.global_transform = Transform3D(basis, pos)
	get_tree().create_timer(life).timeout.connect(m.queue_free)

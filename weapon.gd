extends Node
## Rifle: fixed learnable spray, movement inaccuracy, and the "snap shot" counter-strafe reward.

# slot: 0 primary, 1 pistol, 2 knife. kick = scale of the spray pattern, speed in u/s
const GUNS := {
	"Knife": {"slot": 2, "price": 0, "rpm": 120, "mag": 0, "reload": 0.0, "dmg": 40, "pen": 0.85, "kick": Vector2.ZERO, "speed": 250, "auto": true, "len": 0.2},
	"Pistol": {"slot": 1, "price": 200, "rpm": 400, "mag": 20, "reload": 2.2, "dmg": 28, "pen": 0.5, "kick": Vector2(0.8, 1.0), "speed": 240, "auto": false, "len": 0.2},
	"Deagle": {"slot": 1, "price": 700, "rpm": 240, "mag": 7, "reload": 2.2, "dmg": 53, "pen": 0.93, "kick": Vector2(1.5, 3.0), "speed": 230, "auto": false, "len": 0.26},
	"SMG": {"slot": 0, "price": 1500, "rpm": 800, "mag": 30, "reload": 2.1, "dmg": 26, "pen": 0.6, "kick": Vector2(0.9, 0.85), "speed": 240, "auto": true, "len": 0.34},
	"AK": {"slot": 0, "price": 2700, "rpm": 500, "mag": 30, "reload": 2.4, "dmg": 36, "pen": 0.775, "kick": Vector2(1.4, 1.25), "speed": 215, "auto": true, "len": 0.48},
	"M4": {"slot": 0, "price": 3100, "rpm": 550, "mag": 30, "reload": 3.1, "dmg": 33, "pen": 0.7, "kick": Vector2(-1.0, 1.0), "speed": 225, "auto": true, "len": 0.48},
	"LMG": {"slot": 0, "price": 5200, "rpm": 750, "mag": 100, "reload": 5.5, "dmg": 32, "pen": 0.8, "kick": Vector2(1.2, 1.1), "speed": 195, "auto": true, "len": 0.55},
	"Sniper": {"slot": 0, "price": 4750, "rpm": 41, "mag": 5, "reload": 3.6, "dmg": 115, "pen": 0.97, "kick": Vector2(0, 3), "speed": 200, "auto": false, "len": 0.65},
}
# Degrees: [spread that is always there, extra added per shot]
const ACCURACY := {"Knife": [0.0, 0.0], "Pistol": [0.7, 0.5], "Deagle": [0.6, 2.2], "SMG": [0.45, 0.12],
	"AK": [0.12, 0.14], "M4": [0.1, 0.11], "LMG": [0.4, 0.1], "Sniper": [0.0, 0.0]}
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
var _sound: AudioStreamPlayer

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
	_sound = AudioStreamPlayer.new()
	_sound.stream = _make_shot_sound()
	_sound.volume_db = -10.0
	_sound.max_polyphony = 4
	add_child(_sound)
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
	ammo = clips[name]
	_reload = 0.0
	_cooldown = 0.25  # draw time
	_index = 0.0
	scoped = false
	for c in _gun.get_children():
		c.queue_free()
	var length: float = gun().len
	_part(Vector3(0.05, 0.07, length), Vector3.ZERO, Color(0.6, 0.62, 0.65) if name == "Knife" else Color(0.12, 0.12, 0.13))
	_part(Vector3(0.045, 0.14, 0.06), Vector3(0, -0.09, length * 0.25), Color(0.25, 0.2, 0.12))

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
	if Input.mouse_mode != Input.MOUSE_MODE_CAPTURED:
		return
	if event is InputEventKey and event.pressed and not event.echo:
		match event.physical_keycode:
			KEY_1: equip(slots[0])
			KEY_2: equip(slots[1])
			KEY_3: equip(slots[2])
			KEY_4:
				if nades.size() > 0:
					nades.append(nades.pop_front())
					nade = nades[0]
					scoped = false
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		if current == "Sniper" and nade == "":
			scoped = not scoped

func _throw() -> void:
	var g := preload("res://grenade.gd").new()
	g.kind = nade
	g.player = player
	var aim := Basis.from_euler(Vector3(player._pitch + 0.1, player._yaw, 0))
	g.velocity = -aim.z * 16.0 + player.velocity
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
		if clicked:
			_throw()
		return
	var mag: int = gun().mag
	if _reload > 0.0:
		_reload -= delta
		if _reload <= 0.0:
			ammo = mag
	elif mag > 0 and ((Input.is_physical_key_pressed(KEY_R) and ammo < mag) or ammo == 0):
		_reload = gun().reload
		scoped = false

	var trigger: bool = down if gun().auto else clicked
	if trigger and _cooldown <= 0.0 and _reload <= 0.0 and (mag == 0 or ammo > 0):
		_cooldown = maxf(_cooldown, -delta) + 60.0 / gun().rpm
		_shoot()
	elif not down or not gun().auto:
		_index = maxf(_index - RECOVERY * delta, 0.0)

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
			body.get_parent().hit(gun().dmg, zone, gun().pen)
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
		_sound.pitch_scale = (1.3 if gold else randf_range(0.95, 1.05)) * sqrt(0.48 / gun().len)
		_sound.play()
	if current == "Sniper":
		scoped = false

func _process(delta: float) -> void:
	_hit_time = maxf(_hit_time - delta, 0.0)
	var rec := _recoil()
	# The view follows half the recoil, so the crosshair does not tell the whole story
	var target := Vector2(-deg_to_rad(rec.x), deg_to_rad(rec.y)) * 0.5
	player._punch = player._punch.lerp(target, 1.0 - exp(-30.0 * delta))
	var rest := Vector3(0.18, -0.16, -0.38)
	if _reload > 0.0:
		rest.y -= 0.15
	_gun.position = _gun.position.lerp(rest, 1.0 - exp(-18.0 * delta))
	camera.fov = 25.0 if scoped else 74.0
	_gun.visible = not scoped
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

func _part(size: Vector3, pos: Vector3, colour: Color) -> void:
	var m := _mesh(size, colour)
	m.position = pos
	_gun.add_child(m)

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

func _make_shot_sound() -> AudioStreamWAV:
	var data := PackedByteArray()
	data.resize(4410 * 2)
	for i in 4410:
		var env := exp(-i / 700.0)
		data.encode_s16(i * 2, int((randf_range(-0.7, 0.7) + 0.3 * sin(i * 0.02)) * env * 30000))
	var wav := AudioStreamWAV.new()
	wav.format = AudioStreamWAV.FORMAT_16_BITS
	wav.mix_rate = 44100
	wav.data = data
	return wav

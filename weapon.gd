extends Node
## Rifle: fixed learnable spray, movement inaccuracy, and the "snap shot" counter-strafe reward.

# slot: 0 primary, 1 pistol, 2 knife. kick = scale of the spray pattern, speed in u/s
const GUNS := {
	"Knife": {"slot": 2, "price": 0, "rpm": 120, "mag": 0, "reload": 0.0, "dmg": 40, "pen": 0.85, "kick": Vector2.ZERO, "speed": 250, "auto": true},
	"Pistol": {"slot": 1, "price": 200, "rpm": 400, "mag": 20, "reload": 2.2, "dmg": 28, "pen": 0.5, "kick": Vector2(0.8, 1.2), "speed": 240, "auto": false},
	"Deagle": {"slot": 1, "price": 700, "rpm": 240, "mag": 7, "reload": 2.2, "dmg": 53, "pen": 0.93, "kick": Vector2(1.5, 3.4), "speed": 230, "auto": false},
	"SMG": {"slot": 0, "price": 1500, "rpm": 800, "mag": 30, "reload": 2.1, "dmg": 26, "pen": 0.6, "kick": Vector2(1.0, 1.0), "speed": 240, "auto": true},
	"AK": {"slot": 0, "price": 2700, "rpm": 600, "mag": 30, "reload": 2.4, "dmg": 36, "pen": 0.775, "kick": Vector2(1.6, 1.4), "speed": 215, "auto": true},
	"M4": {"slot": 0, "price": 3100, "rpm": 666, "mag": 30, "reload": 3.1, "dmg": 33, "pen": 0.7, "kick": Vector2(-1.2, 1.15), "speed": 225, "auto": true},
	"LMG": {"slot": 0, "price": 5200, "rpm": 750, "mag": 100, "reload": 5.5, "dmg": 32, "pen": 0.8, "kick": Vector2(1.2, 1.1), "speed": 195, "auto": true},
	"Sniper": {"slot": 0, "price": 4750, "rpm": 41, "mag": 5, "reload": 3.6, "dmg": 115, "pen": 0.97, "kick": Vector2(0, 3), "speed": 200, "auto": false},
}
# Degrees: [spread that is always there, extra added per shot]. 0 = the first standing shot goes exactly where you aim
const ACCURACY := {"Knife": [0.0, 0.0], "Pistol": [0.45, 0.42], "Deagle": [0.0, 1.9], "SMG": [0.4, 0.11],
	"AK": [0.0, 0.17], "M4": [0.0, 0.14], "LMG": [0.33, 0.12], "Sniper": [0.0, 0.0]}
# Share of their speed a hit takes away. Bigger rounds stop people dead; the same for bots and players
const STOPPING := {"Knife": 0.5, "Pistol": 0.3, "SMG": 0.4, "M4": 0.7, "LMG": 0.75, "AK": 0.8, "Deagle": 0.88, "Sniper": 0.97}
const SHAKE_OFF := 0.9        # share of full speed won back per second after the last hit
const BLOOM_FADE := 3.0       # how fast the per-shot spread settles; slower than the guns fire, so spraying costs you
# Model, sound and pitch per gun. All art is CC0, see CREDITS.md
# Meshes are real size, face -Z and have the grip at the origin
const MODELS := {
	"Knife": preload("res://assets/models/guns/knife.res"), "Pistol": preload("res://assets/models/guns/pistol.res"),
	"Deagle": preload("res://assets/models/guns/deagle.res"), "SMG": preload("res://assets/models/guns/smg.res"),
	"AK": preload("res://assets/models/guns/ak.res"), "M4": preload("res://assets/models/guns/m4.res"),
	"LMG": preload("res://assets/models/guns/lmg.res"), "Sniper": preload("res://assets/models/guns/sniper.res")}
const NADE_MODEL := preload("res://assets/models/grenade.glb")
const NADE_COLOURS := {"HE": Color(0.25, 0.4, 0.15), "Flash": Color(0.75, 0.8, 0.9), "Smoke": Color(0.35, 0.36, 0.4), "Fire": Color(0.85, 0.3, 0.05)}
# Long guns with a separate magazine piece, so a reload can really swap it
const PARTS := {
	"SMG": [preload("res://assets/models/guns/smg_body.res"), preload("res://assets/models/guns/smg_mag.res")],
	"AK": [preload("res://assets/models/guns/ak_body.res"), preload("res://assets/models/guns/ak_mag.res")],
	"M4": [preload("res://assets/models/guns/m4_body.res"), preload("res://assets/models/guns/m4_mag.res")],
	"LMG": [preload("res://assets/models/guns/lmg_body.res"), preload("res://assets/models/guns/lmg_mag.res")],
	"Sniper": [preload("res://assets/models/guns/sniper_body.res"), preload("res://assets/models/guns/sniper_mag.res")]}
const Arms := preload("res://arms.gd")
const Bullet := preload("res://bullet.gd")
# Underside of the part the support hand holds, relative to the grip
const FORE_HOLD := {"SMG": Vector3(0, 0.055, -0.2), "AK": Vector3(0, 0.085, -0.33), "M4": Vector3(0, 0.095, -0.28),
	"LMG": Vector3(0, 0.03, -0.24), "Sniper": Vector3(0, 0.05, -0.3)}
# Middle of the magazine
const MAG_AT := {"Pistol": Vector3(0, -0.03, 0.0), "Deagle": Vector3(0, -0.03, 0.0), "SMG": Vector3(0, -0.04, -0.12),
	"AK": Vector3(0, -0.04, -0.19), "M4": Vector3(0, -0.01, -0.13), "LMG": Vector3(0, -0.05, 0.1), "Sniper": Vector3(0, 0.0, -0.107)}
# Where the hand works the action to finish a reload
const BOLT_AT := {"Pistol": Vector3(0, 0.055, 0.0), "Deagle": Vector3(0, 0.08, 0.0), "SMG": Vector3(-0.02, 0.1, -0.28),
	"AK": Vector3(-0.01, 0.13, -0.12), "M4": Vector3(-0.02, 0.1, -0.05), "LMG": Vector3(-0.02, 0.09, -0.1), "Sniper": Vector3(0.02, 0.08, 0.02)}
# Reload, as shares of its length. The bullets are in at MAG_IN; leave after that and you keep them
const MAG_OUT := 0.2
const MAG_IN := 0.56
const BOLT := 0.76
const MAG_OUT_SOUND := preload("res://assets/sounds/mag_out.wav")
const MAG_IN_SOUND := preload("res://assets/sounds/mag_in.wav")
const BOLT_SOUND := preload("res://assets/sounds/bolt.wav")
const SHOTS := {
	"Pistol": [preload("res://assets/sounds/shot_light.wav"), 1.0], "Deagle": [preload("res://assets/sounds/shot_medium.wav"), 0.7],
	"SMG": [preload("res://assets/sounds/shot_light.wav"), 0.85], "AK": [preload("res://assets/sounds/shot_heavy.wav"), 1.0],
	"M4": [preload("res://assets/sounds/shot_heavy.wav"), 1.15], "LMG": [preload("res://assets/sounds/shot_heavy.wav"), 0.85],
	"Sniper": [preload("res://assets/sounds/shot_sniper.wav"), 0.9]}
const RELOAD_SOUND := preload("res://assets/sounds/reload.wav")
const SCOPE_SOUND := preload("res://assets/sounds/scope.ogg")
const PIN_SOUND := preload("res://assets/sounds/pin.ogg")
const NADES := {"HE": 300, "Flash": 200, "Smoke": 300, "Fire": 400}
const SNAP_WINDOW := 0.12     # seconds the gold crosshair lasts
# Recoil settles fast at first, then evenly: bullets per second = RECOVERY + index * RECOVERY_PULL
const RECOVERY := 9.0
const RECOVERY_PULL := 5.0
const VIEW_TRACK := 0.5       # share of the recoil the view follows; the red dot shows the rest
# What each shot does to the view and the gun, on top of the pattern:
# [view jolt in degrees, gun climb in degrees, gun push back in metres, muzzle flash size]
const PUNCH := {"Knife": [0.0, 0.0, 0.0, 0.0], "Pistol": [0.7, 9.0, 0.05, 0.16], "Deagle": [2.2, 22.0, 0.09, 0.3],
	"SMG": [0.4, 2.5, 0.035, 0.17], "AK": [0.75, 4.5, 0.06, 0.27], "M4": [0.6, 3.5, 0.05, 0.23],
	"LMG": [0.65, 4.0, 0.06, 0.3], "Sniper": [3.0, 14.0, 0.14, 0.4]}
# Heavier guns lag further behind the mouse, swing more as you move and take longer to bring up
const WEIGHT := {"Knife": 0.3, "Pistol": 0.55, "Deagle": 0.85, "SMG": 0.75, "AK": 1.05, "M4": 1.0, "LMG": 1.6, "Sniper": 1.4}
const THUMP := preload("res://assets/sounds/thump.wav")
const HIT_SOUND := preload("res://assets/sounds/hit_body.wav")
const HEAD_SOUND := preload("res://assets/sounds/hit_head.wav")
const KILL_SOUND := preload("res://assets/sounds/kill.wav")
# Cumulative aim offset per bullet in degrees: x = right, y = up
const PATTERN: Array[Vector2] = [
	Vector2(0, 0), Vector2(0.05, 0.7), Vector2(0, 1.6), Vector2(-0.1, 2.7), Vector2(0.1, 3.9),
	Vector2(0.2, 5.0), Vector2(0.1, 6.0), Vector2(-0.3, 6.8), Vector2(-0.8, 7.2), Vector2(-1.3, 7.5),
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
var _hit_kill := false
var _jolt := Vector3.ZERO     # quick view kick: yaw, pitch, roll in radians. Looks only, never moves bullets
var _climb := Vector3.ZERO    # gun rotation from firing, on a spring so it overshoots like a real mass
var _climb_speed := Vector3.ZERO
var _push := 0.0              # metres the gun is shoved back
var _push_speed := 0.0
var _drag := Vector2.ZERO     # how far the gun trails your aim
var _last_aim := Vector2.ZERO
var _bob := 0.0
var _dip := 0.0               # landing
var _fall := 0.0
var _muzzles := {}            # barrel tip per gun, read from the models
var show_dot := true          # red dot on where the next bullet of a spray goes
var _gun: Node3D
var _arms: Node3D
var _mag: Node3D              # the magazine in the gun, or in the hand while reloading
var _lean := Vector3.ZERO     # gun tilt while reloading
var _cross: Control
var _ammo_label: Label

func setup(p: CharacterBody3D, cam: Camera3D, layer: CanvasLayer) -> void:
	player = p
	camera = cam
	_gun = Node3D.new()
	camera.add_child(_gun)
	_arms = Arms.new()
	_gun.add_child(_arms)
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
	_cooldown = 0.2 + 0.25 * WEIGHT[name]  # draw time
	_rest = Vector3(0.12, -0.5, -0.25)  # comes up from below
	_lean = Vector3(-0.9, 0.3, 0.3)
	_index = 0.0
	scoped = false
	_empty_hands()
	_mag = null
	if PARTS.has(name):
		for i in 2:
			var part := MeshInstance3D.new()
			part.mesh = PARTS[name][i]
			_gun.add_child(part)
			_mag = part
	else:
		var model := make_model(name, 1.0)
		_gun.add_child(model)
		if name == "Knife":  # blade up and across, clear of the fist
			model.rotation = Vector3(0.75, 0.6, 0.0)
			model.position = Vector3(-0.012, 0.012, -0.012)
		if MAG_AT.has(name):  # pistols: the magazine is hidden in the grip until you pull it
			_mag = _mesh(Vector3(0.018, 0.085, 0.032), Color(0.1, 0.1, 0.11))
			_mag.material_override.shading_mode = BaseMaterial3D.SHADING_MODE_PER_PIXEL
			_gun.add_child(_mag)
	_pose_hands()

func _empty_hands() -> void:
	for c in _gun.get_children():
		if c != _arms:
			c.queue_free()

## [wrist, knuckles point, palm faces, finger bend] in gun space
func _pose(what: String) -> Array:
	var pistol: bool = gun().slot == 1
	match what:
		"grip":
			if current == "Knife":
				return [Vector3(0.035, -0.01, 0.09), Vector3(-0.15, 0.1, -1), Vector3(-1, -0.2, 0.1), Arms.GRIP]
			return [Vector3(0.032, -0.022 if pistol else 0.012, 0.1 if pistol else 0.088), Vector3(-0.12, -0.12, -1), Vector3(-1, 0, 0.1), Arms.GRIP]
		"fore":
			if pistol:
				return [Vector3(-0.04, -0.058, 0.09), Vector3(0.3, 0.05, -1), Vector3(1, 0.1, 0.3), Arms.GRIP]
			return [FORE_HOLD[current] + Vector3(-0.062, -0.04, 0.07), Vector3(0.62, 0.12, -0.8), Vector3(-0.1, 1, 0.1), Arms.HOLD]
		"mag":
			return [MAG_AT[current] + Vector3(-0.045, -0.05, 0.075), Vector3(0.25, 0.35, -0.9), Vector3(1, 0.1, 0.25), Arms.MAG]
		"pouch":
			return [Vector3(-0.16, -0.42, 0.12), Vector3(0.2, -0.3, -0.9), Vector3(1, 0.1, 0.2), Arms.MAG]
		"bolt":
			return [BOLT_AT[current] + Vector3(-0.075, 0.0, 0.075), Vector3(0.6, 0.1, -0.8), Vector3(0.6, -0.8, 0.0), Arms.HOLD]
		"pulled":
			return [BOLT_AT[current] + Vector3(-0.075, 0.0, 0.145), Vector3(0.6, 0.1, -0.8), Vector3(0.6, -0.8, 0.0), Arms.GRIP]
		"nade":
			return [Vector3(0.02, -0.045, 0.07), Vector3(-0.1, 0.35, -0.9), Vector3(-0.35, 0.85, 0.2), Arms.HOLD]
		"pin":
			return [Vector3(-0.085, 0.0, 0.06), Vector3(0.75, 0.3, -0.6), Vector3(0.5, -0.4, -0.5), Arms.GRIP]
	return [Vector3(-0.3, -0.5, 0.15), Vector3(0.2, 0, -1), Vector3(1, 0, 0), Arms.PALM]

## What the support hand does through a reload: [share of the reload, pose]
const HAND_KEYS := [[0.0, "fore"], [0.14, "mag"], [0.2, "mag"], [0.32, "pouch"], [0.38, "pouch"], [0.52, "mag"], [0.58, "mag"],
	[0.7, "bolt"], [0.76, "pulled"], [0.8, "bolt"], [0.94, "fore"], [1.0, "fore"]]

func _pose_hands() -> void:
	var here := _gun.transform.affine_inverse()
	var right := _pose("nade" if nade != "" else "grip")
	_arms.hand("R", right[0], right[1], right[2], right[3], here * Vector3(0.3, -0.42, 0.16))
	var a := _pose("fore" if nade == "" and current != "Knife" else "pin" if nade != "" and primed > 0 and _pin_time > 0.0 else "away")
	var b := a
	var t := 0.0
	var phase := reload_phase()
	if phase > 0.0:
		for i in HAND_KEYS.size() - 1:
			if phase >= HAND_KEYS[i][0] and phase <= HAND_KEYS[i + 1][0]:
				a = _pose(HAND_KEYS[i][1])
				b = _pose(HAND_KEYS[i + 1][1])
				t = smoothstep(HAND_KEYS[i][0], HAND_KEYS[i + 1][0], phase)
	var wrist: Vector3 = a[0].lerp(b[0], t)
	var curl: Dictionary = b[3] if t > 0.5 else a[3]
	_arms.hand("L", wrist, a[1].lerp(b[1], t), a[2].lerp(b[2], t), curl, here * Vector3(-0.3, -0.5, 0.05))
	if _mag:
		var home: Vector3 = MAG_AT[current] if gun().slot == 1 else Vector3.ZERO
		_mag.visible = gun().slot == 0 or (phase > MAG_OUT and phase < MAG_IN)
		_mag.position = home
		if phase > MAG_OUT and phase < MAG_IN:   # it goes where the hand goes
			_mag.position = home + wrist - _pose("mag")[0]

## 0 when not reloading, otherwise how far through
func reload_phase() -> float:
	return clampf(1.0 - _reload / gun().reload, 0.001, 1.0) if _reload > 0.0 else 0.0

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
	_empty_hands()
	_mag = null
	_rest = Vector3(0.12, -0.35, -0.3)  # comes up from below
	_gun.add_child(nade_model(kind))
	_pose_hands()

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

## The barrel tip: the average of the front-most points of the model
func muzzle_at(name: String) -> Vector3:
	if not _muzzles.has(name):
		var mesh: Mesh = MODELS[name]
		var front := mesh.get_aabb().position.z
		var sum := Vector3.ZERO
		var n := 0
		for i in mesh.get_surface_count():
			for v: Vector3 in mesh.surface_get_arrays(i)[Mesh.ARRAY_VERTEX]:
				if v.z < front + 0.015:
					sum += v
					n += 1
		_muzzles[name] = sum / maxi(n, 1)
	return _muzzles[name]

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
			KEY_K: show_dot = not show_dot
			KEY_4:  # first press takes one out, pressing again cycles
				var kinds := NADES.keys().filter(func(k): return k in nades)
				if kinds.size() > 0:
					equip_nade(kinds[(kinds.find(nade) + 1) % kinds.size()])
			KEY_5: equip_nade("HE")
			KEY_6: equip_nade("Flash")
			KEY_7: equip_nade("Smoke")
			KEY_8: equip_nade("Fire")
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		if current == "Sniper" and nade == "":
			scoped = not scoped
			player.noise("scope", SCOPE_SOUND, 0.0, 1.0 if scoped else 0.8)

func _throw() -> void:
	var g := preload("res://grenade.gd").new()
	g.kind = nade
	g.thrower = player
	g.game = player.game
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
	_bloom *= exp(-BLOOM_FADE * delta)
	var base: float = ACCURACY[current][0] * (0.7 if player._crouched else 1.0)
	_spread = base + _bloom + 5.0 * moving
	if not player.is_on_floor():
		_spread = 7.0
	if player._has_bag:
		_spread *= 1.4
	if _snap > 0.0:
		_spread = base if gun().slot == 1 else 0.0
	if current == "Sniper" and not scoped:
		_spread += 6.0

	var down: bool = not player.looting and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)
	var clicked := down and not _fire_was_down
	_fire_was_down = down
	_cooldown = maxf(_cooldown - delta, -delta)
	if nade != "":
		_spread = 0.0  # steady crosshair to line up with
		_hold_nade(down, Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT))
		return
	var mag: int = gun().mag
	if _reload > 0.0:
		var was := reload_phase()
		_reload -= delta
		var now := reload_phase() if _reload > 0.0 else 1.0
		for step in [[MAG_OUT, MAG_OUT_SOUND, 0.03], [MAG_IN, MAG_IN_SOUND, -0.06], [BOLT, BOLT_SOUND, 0.05]]:
			if was < step[0] and now >= step[0]:
				player.noise("reload", step[1])
				_climb.x -= step[2] * 1.4   # the gun jerks with each part
				_push += step[2] * 0.4
				if step[0] == MAG_IN:
					ammo = mag
	elif mag > 0 and ((Input.is_physical_key_pressed(KEY_R) and ammo < mag) or ammo == 0):
		_reload = gun().reload
		scoped = false

	var trigger: bool = down if gun().auto else clicked
	if trigger and _cooldown <= 0.0 and _reload <= 0.0 and (mag == 0 or ammo > 0):
		_cooldown = maxf(_cooldown, -delta) + 60.0 / gun().rpm
		_shoot()
	elif not down or not gun().auto:
		_index = maxf(_index - (RECOVERY + _index * RECOVERY_PULL) * (1.0 if gun().auto else 0.6) * delta, 0.0)

## Press and hold to get ready, release to throw. Switching weapon cancels.
func _hold_nade(left: bool, right: bool) -> void:
	if not left and not right and primed == 0:
		_nade_ready = true
	elif _nade_ready and primed == 0:
		primed = 1 if left else 2
		_pin_time = 0.35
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
		if _index < 1.0:  # rewards a clean first shot, never a shortcut out of a spray
			_snap = SNAP_WINDOW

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
	var from: Vector3 = camera.global_position  # exactly what the last frame showed
	var to := from - aim.z * (1.6 if knife else 200.0)
	var shot := Bullet.trace(player.get_world_3d().direct_space_state, from, to, Bullet.POWER[current], 1, [player.get_rid()], player.game.bots, true)
	to = shot.end
	var gold := _snap > 0.0
	var fx: Node3D = player.game.fx
	var line := -aim.z
	for hole in shot.passed:
		fx.impact(hole[0], hole[1])
	if shot.body:
		var target: Node3D = shot.body
		if target.team != player.team:  # no friendly fire
			_hit_head = shot.zone == "head"
			_hit_time = 0.2
			target.slow(STOPPING[current] * shot.left)
			target.hit(gun().dmg * shot.left, shot.zone, gun().pen, player)
			_hit_kill = target.health <= 0
			_hit_time = 0.35 if _hit_kill else 0.2
			fx.blood(to, line, _hit_head)
			var sound: Node = player.game.noise
			sound._own(HEAD_SOUND if _hit_head else HIT_SOUND, 0.0, randf_range(0.95, 1.05))
			if _hit_kill:
				sound._own(KILL_SOUND, 0.0, 1.0)
	elif shot.wall:
		fx.impact(to, shot.wall.normal)
	if not knife:
		var tip := muzzle_at(current)
		if not scoped:
			fx.muzzle(_gun, tip + Vector3(0, 0, -0.03), PUNCH[current][3])
			fx.shell(_gun.global_transform * Vector3(0.03, 0.05, -0.05), camera.global_basis.x)
		fx.tracer(_gun.global_transform * tip if not scoped else camera.global_transform * Vector3(0, -0.1, -0.5), to,
			Color(1, 0.75, 0.15) if gold else Color(1, 0.85, 0.55))
	_snap = 0.0
	_bloom = minf(_bloom + ACCURACY[current][1], 5.0)
	_index = minf(_index + 1.0, 29.0)
	# The kick lands on this very frame, then settles
	var push: Array = PUNCH[current]
	var side := randf_range(-1, 1)
	_jolt += Vector3(side * 0.25, 1.0, side * 0.6) * deg_to_rad(push[0])
	_climb += Vector3(1.0, side * 0.25, -side * 0.5) * deg_to_rad(push[1])
	_push += -0.15 if knife else push[2]
	_gun.position.z += -0.15 if knife else push[2]
	_gun.rotation = _climb + _lean
	_aim_view(1.0)
	if not knife:
		# The low end you feel more than hear. Only for your own gun, so it gives nothing away
		player.game.noise._own(THUMP, -5.0 + 4.0 * WEIGHT[current], 1.25 - 0.3 * WEIGHT[current])
		player.noise("shot", shot_stream(current), 0.0, (1.3 if gold else randf_range(0.97, 1.03)) * SHOTS[current][1])
	if current == "Sniper":
		scoped = false

## The view follows part of the recoil, plus the jolt of the last shot
func _aim_view(blend: float) -> void:
	var rec := _recoil()
	_view = _view.lerp(Vector2(-deg_to_rad(rec.x), deg_to_rad(rec.y)) * VIEW_TRACK, blend)
	player._punch = _view + Vector2(_jolt.x, _jolt.y)
	player._roll = _jolt.z

var _view := Vector2.ZERO

func _process(delta: float) -> void:
	_hit_time = maxf(_hit_time - delta, 0.0)
	_jolt *= exp(-20.0 * delta)
	_spring(minf(delta, 0.03))
	_aim_view(1.0 - exp(-60.0 * delta))
	var rest := Vector3(0.15, -0.19, -0.34) if gun().slot == 0 else Vector3(0.11, -0.13, -0.44)
	if nade != "":
		rest = [Vector3(0.12, -0.12, -0.36), Vector3(0.17, -0.03, -0.26), Vector3(0.14, -0.2, -0.28)][primed]
	var tilt := Vector3.ZERO
	_pin_time -= delta
	if _reload > 0.0 and reload_phase() < 0.9:  # roll the magazine up into view, then level off for the bolt
		var late := reload_phase() > 0.62
		rest += Vector3(-0.03, 0.02, 0.0) if late else Vector3(-0.035, 0.055, 0.0)
		tilt = Vector3(0.08, 0.1, 0.12) if late else Vector3(0.3, 0.12, -0.42)
	var heft: float = WEIGHT[current] if nade == "" else 0.4
	_lean = _lean.lerp(tilt, 1.0 - exp(-12.0 / (0.6 + 0.4 * heft) * delta))
	_carry(delta, heft)
	var swing := Vector3(sin(_bob) * 0.007, -absf(cos(_bob)) * 0.008, 0) * heft * _stride
	_gun.rotation = _climb + _lean + Vector3(_drag.y, _drag.x, _drag.x * 0.6)
	_rest = _rest.lerp(rest, 1.0 - exp(-14.0 / (0.6 + 0.4 * heft) * delta))
	_gun.position = _rest + swing + Vector3(_drag.x * 0.25, -_drag.y * 0.2 - _dip, _push)
	camera.fov = 25.0 if scoped else 74.0
	_pose_hands()
	_gun.visible = not scoped and player.alive
	_cross.visible = player.alive
	_cross.queue_redraw()

var _rest := Vector3(0.12, -0.5, -0.25)
var _stride := 0.0
var _pin_time := 0.0

## Kick and return with a little overshoot
func _spring(dt: float) -> void:
	_climb_speed += (-_climb * 420.0 - _climb_speed * 27.0) * dt
	_climb += _climb_speed * dt
	_push_speed += (-_push * 520.0 - _push_speed * 30.0) * dt
	_push += _push_speed * dt

## The gun trails the mouse, swings with your stride and drops when you land. None of it moves your aim
func _carry(delta: float, heft: float) -> void:
	var aim := Vector2(player._yaw, player._pitch)
	var turned := Vector2(wrapf(aim.x - _last_aim.x, -PI, PI), aim.y - _last_aim.y)
	_last_aim = aim
	_drag = (_drag - turned * 0.22 * heft).limit_length(0.11 * heft)
	_drag *= exp(-11.0 / (0.5 + 0.5 * heft) * delta)
	var speed := Vector2(player.velocity.x, player.velocity.z).length()
	var on_floor: bool = player.is_on_floor()
	_stride = lerpf(_stride, clampf(speed / 4.0, 0.0, 1.0) if on_floor else 0.0, 1.0 - exp(-10.0 * delta))
	_bob += speed * delta * PI / player.STEP_LENGTH
	if not on_floor:
		_fall = minf(_fall, player.velocity.y)
	elif _fall < -1.0:
		_dip = minf(-_fall * 0.011, 0.07) * (0.6 + 0.4 * heft)
		_fall = 0.0
	_dip *= exp(-9.0 * delta)

func _draw_cross() -> void:
	var c := _cross.size / 2.0
	var gap := 4.0 + minf(_spread, 8.0) * 10.0
	var colour := Color(1, 0.8, 0.1) if _snap > 0.0 else Color(0.2, 1, 0.4)
	for d in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT]:
		_cross.draw_line(c + d * gap, c + d * (gap + 7.0), colour, 2.0)
	# Where the next bullet really goes while you are spraying
	if show_dot and nade == "" and _index > 0.6 and gun().auto:
		var rec := _recoil()
		var aim := Basis.from_euler(Vector3(player._pitch + deg_to_rad(rec.y), player._yaw - deg_to_rad(rec.x), 0))
		var at := camera.unproject_position(camera.global_position - aim.z * 50.0)
		_cross.draw_circle(at, 4.0, Color(0, 0, 0, 0.6))
		_cross.draw_circle(at, 2.8, Color(1, 0.2, 0.15))
	if _hit_time > 0.0:
		var tint := Color.RED if _hit_head or _hit_kill else Color.WHITE
		var from := 9.0 if _hit_kill else 6.0
		for d in [Vector2(1, 1), Vector2(-1, 1), Vector2(1, -1), Vector2(-1, -1)]:
			_cross.draw_line(c + d * from, c + d * (from + (11.0 if _hit_kill else 7.0)), tint, 3.0 if _hit_kill else 2.0)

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

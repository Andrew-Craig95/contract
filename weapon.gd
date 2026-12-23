extends Node
## Guns: a set recoil per gun, calm at first and wild in a long spray, movement inaccuracy, and the "snap shot" counter-strafe reward.

# slot: 0 primary, 1 pistol, 2 knife. speed in u/s
const GUNS := {
	"Knife": {"slot": 2, "price": 0, "rpm": 120, "mag": 0, "reload": 0.0, "dmg": 40, "pen": 0.85, "speed": 250, "auto": true},
	"Pistol": {"slot": 1, "price": 200, "rpm": 400, "mag": 20, "reload": 2.2, "dmg": 28, "pen": 0.5, "speed": 240, "auto": false},
	"Deagle": {"slot": 1, "price": 700, "rpm": 240, "mag": 7, "reload": 2.2, "dmg": 53, "pen": 0.93, "speed": 230, "auto": false},
	"SMG": {"slot": 0, "price": 1500, "rpm": 800, "mag": 30, "reload": 2.1, "dmg": 26, "pen": 0.6, "speed": 240, "auto": true},
	"AK": {"slot": 0, "price": 2700, "rpm": 600, "mag": 30, "reload": 2.4, "dmg": 36, "pen": 0.775, "speed": 215, "auto": true},
	"M4": {"slot": 0, "price": 3100, "rpm": 666, "mag": 30, "reload": 3.1, "dmg": 33, "pen": 0.7, "speed": 225, "auto": true},
	"LMG": {"slot": 0, "price": 5200, "rpm": 750, "mag": 100, "reload": 5.5, "dmg": 32, "pen": 0.8, "speed": 195, "auto": true},
	"Sniper": {"slot": 0, "price": 4750, "rpm": 41, "mag": 5, "reload": 3.6, "dmg": 115, "pen": 0.97, "speed": 200, "auto": false},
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
const NADE_COLOURS := {"HE": Color(0.25, 0.4, 0.15), "Flash": Color(0.75, 0.8, 0.9), "Smoke": Color(0.35, 0.36, 0.4), "Fire": Color(0.85, 0.3, 0.05), "Clays": Color(0.95, 0.6, 0.1)}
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
const V18_SHOTS := {
	"Pistol": preload("res://assets/sounds/v18_shot_light.wav"),
	"SMG": preload("res://assets/sounds/v18_shot_light.wav"),
	"Deagle": preload("res://assets/sounds/v18_shot_medium.wav"),
	"AK": preload("res://assets/sounds/v18_shot_heavy.wav"),
	"M4": preload("res://assets/sounds/v18_shot_heavy.wav"),
	"LMG": preload("res://assets/sounds/v18_shot_heavy.wav"),
	"Sniper": preload("res://assets/sounds/v18_shot_sniper.wav")}
# One shot per gun, in the street and under a roof. Built by tools/build_gun_audio.py
const NEW_SHOTS := {
	"Pistol": [preload("res://assets/sounds/guns/pistol_out.wav"), preload("res://assets/sounds/guns/pistol_in.wav")],
	"Deagle": [preload("res://assets/sounds/guns/deagle_out.wav"), preload("res://assets/sounds/guns/deagle_in.wav")],
	"SMG": [preload("res://assets/sounds/guns/smg_out.wav"), preload("res://assets/sounds/guns/smg_in.wav")],
	"AK": [preload("res://assets/sounds/guns/ak_out.wav"), preload("res://assets/sounds/guns/ak_in.wav")],
	"M4": [preload("res://assets/sounds/guns/m4_out.wav"), preload("res://assets/sounds/guns/m4_in.wav")],
	"LMG": [preload("res://assets/sounds/guns/lmg_out.wav"), preload("res://assets/sounds/guns/lmg_in.wav")],
	"Sniper": [preload("res://assets/sounds/guns/sniper_out.wav"), preload("res://assets/sounds/guns/sniper_in.wav")]}
const SOUND_SETS := ["New", "v22", "v14"]
static var sound_set := "New"   # F7 or the settings
const RELOAD_SOUND := preload("res://assets/sounds/reload.wav")
const SCOPE_SOUND := preload("res://assets/sounds/scope.ogg")
const PIN_SOUND := preload("res://assets/sounds/pin.ogg")
const NADES := {"HE": 300, "Flash": 200, "Smoke": 300, "Fire": 400, "Clays": 200}
# Bullets you carry besides the full magazine. No more until the next round or another gun
const SPARE := {"Pistol": 100, "Deagle": 35, "SMG": 90, "AK": 90, "M4": 90, "LMG": 200, "Sniper": 20}
const Grenade := preload("res://grenade.gd")
const WHOOSH := preload("res://assets/sounds/smoke_pop.ogg")
const ZOOM := [0.0, 27.0, 11.0]   # view angle per scope step
const GLASS_TIME := 0.22      # to bring the scope to your eye
const BOLT_TIME := 0.95       # off the scope after each shot
const SNAP_WINDOW := 0.12     # seconds the gold crosshair lasts
# Recoil settles fast at first, then evenly: bullets per second = RECOVERY + index * RECOVERY_PULL
const RECOVERY := 7.0
const RECOVERY_PULL := 4.0
const VIEW_TRACK := 0.5       # share of the climb the view follows
const WILD_TRACK := 0.85      # and of the drift: you see it going, so you can fight it
const WILD_FADE := 5.0        # how fast the drift settles once you let go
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
const NEW_KILL_SOUND := preload("res://assets/sounds/kill_new.wav")
# Every gun climbs its own way, in degrees from where you aim: x = right, y = up. One point every second bullet,
# after the last it keeps going the same way at a third of the pace
const CLIMB := {
	"Knife": [Vector2.ZERO, Vector2.ZERO],
	"Pistol": [Vector2.ZERO, Vector2(0.3, 1.8), Vector2(-0.3, 3.8), Vector2(0.5, 5.8)],
	"Deagle": [Vector2.ZERO, Vector2(1.2, 5.6), Vector2(0.6, 12.0), Vector2(2.4, 18.0)],
	"Sniper": [Vector2.ZERO, Vector2(0.4, 5.0)],
	"AK": [Vector2.ZERO, Vector2(0.5, 2.3), Vector2(1.5, 5.0), Vector2(2.7, 7.3), Vector2(3.1, 9.0), Vector2(2.2, 10.2)],      # hammers up and right, then hooks back
	"M4": [Vector2.ZERO, Vector2(-0.1, 1.3), Vector2(-0.4, 2.9), Vector2(-1.0, 4.4), Vector2(-1.8, 5.6), Vector2(-2.7, 6.4)],   # a smooth lean to the left
	"SMG": [Vector2.ZERO, Vector2(0.7, 0.9), Vector2(-0.5, 1.9), Vector2(0.9, 2.8), Vector2(-0.7, 3.6), Vector2(0.8, 4.3)],     # rattles from side to side
	"LMG": [Vector2.ZERO, Vector2(-0.9, 3.0), Vector2(-0.6, 5.2), Vector2(0.4, 6.4), Vector2(1.4, 6.9), Vector2(1.8, 7.2)],     # one big heave, then it rolls
}
# [calm bullets, degrees each one after that throws the gun, and the number its wild part is drawn from].
# Always the same path for the same gun, so all of it can be learned
const HOLD := {"Knife": [99, 0.0, 1], "Pistol": [5, 0.35, 2], "Deagle": [2, 0.8, 3], "Sniper": [99, 0.0, 4],
	"AK": [6, 0.75, 5], "M4": [8, 0.6, 6], "SMG": [10, 0.6, 7], "LMG": [9, 0.5, 8]}
const WILD_MOST := 9.0       # degrees the drift can reach

var player: CharacterBody3D
var camera: Camera3D
var ammo := 20
var current := "Pistol"
var slots: Array[String] = ["", "Pistol", "Knife"]
var clips := {"Pistol": 20, "Knife": 0}
var spares: Dictionary = SPARE.duplicate()   # bullets not in a magazine, per gun
var nades: Array[String] = []
var nade := ""  # grenade in hand, "" if holding a weapon
var primed := 0  # 0 = holding it, 1 = left click held (full throw), 2 = right click held (lob)
var _nade_ready := false  # both buttons were up since the grenade came out
var zoom := 0           # 0 = off the scope, 1, 2 = how far in
var scoped := false     # really looking through it: not while it comes up, or while the bolt is worked
var _glass := 0.0       # 0 to 1, the scope coming up to the eye
var _glass_view: ColorRect
var _throwing := 0.0    # seconds left of the arm swing
var _after := 0.0       # then before the next weapon comes up
var _arc: Array = []    # where a grenade let go now would fly
var _ring: MeshInstance3D
var _fire_was_down := false
var _index := 0.0       # bullets into the spray
var _wild := Vector2.ZERO   # where a long spray has dragged the gun, degrees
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
var show_dot := false         # red dot on where the next bullet of a spray goes
var show_arc := true          # path of the grenade you are about to throw
var cross_tint := Color(0.2, 1, 0.4)
var cross_size := 7.0
var cross_thick := 2.0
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
	_glass_view = ColorRect.new()
	_glass_view.set_anchors_preset(Control.PRESET_FULL_RECT)
	_glass_view.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_glass_view.visible = false
	var glass := ShaderMaterial.new()
	glass.shader = preload("res://scope.gdshader")
	_glass_view.material = glass
	layer.add_child(_glass_view)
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
	spares = SPARE.duplicate()
	for item in clips:
		clips[item] = GUNS[item].mag
	ammo = GUNS[current].mag
	_reload = 0.0
	zoom = 0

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
	zoom = 0
	_throwing = 0.0
	_after = 0.0
	_empty_hands()
	_mag = null
	if PARTS.has(name):
		for i in 2:
			var part := MeshInstance3D.new()
			part.mesh = PARTS[name][i]
			preload("res://weapon_finish.gd").apply_to(part, name)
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
	var curl: Dictionary = a[3]
	if a[3] != b[3]:
		curl = {}
		for f in Arms.FINGERS:
			curl[f] = []
			for j in 3:
				curl[f].append(lerpf(a[3][f][j],b[3][f][j],t))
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
	zoom = 0
	_throwing = 0.0
	_after = 0.0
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
			var original := m.mesh.surface_get_material(i)
			if not original is StandardMaterial3D:
				continue
			var mat := original.duplicate() as StandardMaterial3D
			if mat.albedo_color.s > 0.3:  # the green body
				mat.albedo_color = NADE_COLOURS[kind]
			m.set_surface_override_material(i, mat)
	return model

## Dead: nothing in hand
func put_away() -> void:
	nade = ""
	primed = 0
	zoom = 0
	_throwing = 0.0
	_after = 0.0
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

## at = where it is fired from, so that a roof over it can be heard
func shot_stream(name: String, at := Vector3.INF) -> AudioStream:
	if not player.game.is_economic() or sound_set == "v14":
		return SHOTS[name][0]
	if sound_set == "v22":
		return V18_SHOTS[name]
	return NEW_SHOTS[name][1 if at != Vector3.INF and roofed(at) else 0]

func shot_pitch(name: String) -> float:
	return 1.0 if sound_set == "New" and player.game.is_economic() else SHOTS[name][1]

func roofed(at: Vector3) -> bool:
	return not player.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(at, at + Vector3.UP * 7.0, 1, [player.get_rid()])).is_empty()

var _kill_frame := -1

## A kill of yours that did not come from a bullet still gets its mark and its sound. Never twice for one shot
func confirm_kill() -> void:
	_hit_kill = true
	_hit_time = 0.35
	kill_sound()

## Something you threw hurt somebody
func confirm_hit() -> void:
	if _hit_time <= 0.05:
		_hit_head = false
		_hit_kill = false
	_hit_time = maxf(_hit_time, 0.2)
	player.game.noise._own(HIT_SOUND, -10.0, 0.9)

func kill_sound() -> void:
	if _kill_frame == Engine.get_physics_frames():
		return
	_kill_frame = Engine.get_physics_frames()
	var fresh: bool = sound_set == "New" and player.game.is_economic()
	player.game.noise._own(NEW_KILL_SOUND if fresh else KILL_SOUND, -5.0 if fresh else -10.0 if player.game.is_economic() else 0.0, 1.0)

func make_model(name: String, size: float) -> Node3D:
	var root := Node3D.new()
	var m := MeshInstance3D.new()
	m.mesh = MODELS[name]
	preload("res://weapon_finish.gd").apply_to(m, name)
	m.scale = Vector3.ONE * size
	root.add_child(m)
	return root

func price_of(item: String) -> int:
	if GUNS.has(item):
		return GUNS[item].price
	if NADES.has(item):
		return NADES[item]
	if item == "Jammer":
		return 400
	return 650 if item == "Armour" else 350 if player.armor >= 100 and not player.helmet else 1000

## Nothing more to gain from buying this
func owned(item: String) -> bool:
	if GUNS.has(item):
		return item in slots
	if NADES.has(item):
		return nades.size() >= 4 or nades.count(item) >= (2 if item == "Flash" else 1)
	if item == "Jammer":
		return player.kit
	return player.armor >= 100 and (item == "Armour" or player.helmet)

func buy(item: String) -> void:
	if player.game.network and player.game.network.is_client:
		player.game.network.request("buy", {"item": item})
		return
	var price := price_of(item)
	if not player.game.shop_item_allowed(item) or player.money < price or owned(item) or not player.game.can_buy():
		return
	player.money -= price
	if GUNS.has(item):
		take(item, GUNS[item].mag, SPARE[item])
	elif NADES.has(item):
		nades.append(item)
	elif item == "Jammer":
		player.kit = true
	else:
		player.armor = 100
		player.helmet = player.helmet or item != "Armour"

## A gun into its slot, bought or off the floor. What was there drops
func take(item: String, clip: int, spare: int) -> void:
	var slot: int = GUNS[item].slot
	if nade == "" and clips.has(current):
		clips[current] = ammo
	if slots[slot] != "":
		_let_go(slots[slot], 0.7)
	slots[slot] = item
	clips[item] = clip
	spares[item] = spare
	if current == item:
		ammo = clip
	nade = ""
	primed = 0
	if not clips.has(current):
		current = "Knife"
	ammo = clips[current]
	equip(item)

func _let_go(item: String, throw: float) -> void:
	var ahead := Vector3(-sin(player._yaw), 0, -cos(player._yaw))
	if item != "Pistol":  # nobody wants the one everybody starts with
		player.game.drop_gun(item, clips[item], spares[item], player.global_position, ahead * throw)
	slots[GUNS[item].slot] = ""
	clips.erase(item)

## G: throws the gun in your hands to a teammate, or out of the way
func drop_held() -> void:
	if nade != "" or current == "Knife":
		return
	clips[current] = ammo
	var gone := current
	current = "Knife"
	ammo = 0
	_let_go(gone, 2.2)
	equip(slots[0] if slots[0] != "" else slots[1] if slots[1] != "" else "Knife")

## Dying leaves your best gun on the floor
func drop_all() -> void:
	if clips.has(current):
		clips[current] = ammo
	var best := slots[0] if slots[0] != "" else slots[1]
	if best != "" and best != "Pistol":
		current = "Knife"
		ammo = 0
		_let_go(best, 0.5)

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
			KEY_9: equip_nade("Clays")
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		if current == "Sniper" and nade == "" and _reload <= 0.0:
			zoom = (zoom + 1) % 3
			_glass = minf(_glass, 0.35) if zoom > 0 else 0.0
			player.noise("scope", SCOPE_SOUND, 0.0, [0.8, 1.0, 1.15][zoom])

## Speed limit in u/s with what is in your hands
func top_speed() -> float:
	if nade != "" or _after > 0.0:
		return 245.0
	return 110.0 if zoom > 0 else float(gun().speed)

## [where a throw starts, how fast]. 1 = full arm, 2 = underhand, 3 = both buttons, in between
func _launch() -> Array:
	var up: float = 0.16 * (1.0 - absf(player._pitch) / 1.6)   # level throws go up a little, as an arm does
	var aim := Basis.from_euler(Vector3(player._pitch + up, player._yaw, 0))
	var eye: Vector3 = player.global_position + Vector3.UP * (player._eye - (0.0 if primed != 2 else 0.25))
	var at := eye - aim.z * 0.2
	var hit := player.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(eye,at,1,[player.get_rid()]))
	if hit:
		at = hit.position + hit.normal * .05
	return [at, -aim.z * [0.0, 17.0, 7.0, 12.0][primed] + player.velocity]

func _throw() -> void:
	var g := Grenade.new()
	g.kind = nade
	g.thrower = player
	g.game = player.game
	var from := _launch()
	g.position = from[0]
	g.velocity = from[1]
	if player.game.network and player.game.network.is_client:
		player.game.network.request("throw", {"kind": nade, "velocity": from[1], "origin": from[0]})
		g.free()
	else:
		get_tree().current_scene.add_child(g)
	player.noise("pin", WHOOSH, 4.0, 1.5)
	nades.erase(nade)
	_empty_hands()
	_after = 0.28

## The flight of what you are holding, as far as its second bounce
func _plot() -> void:
	_arc.clear()
	if not show_arc or nade == "" or primed == 0 or _throwing > 0.0 or _after > 0.0:
		if _ring:
			_ring.visible = false
		return
	var from := _launch()
	var ball := {"at": from[0], "v": from[1], "bounces": 0, "rest": false}
	var space := player.get_world_3d().direct_space_state
	_arc.append(ball.at)
	for i in ceili(Grenade.FUSE[nade] * 128.0) + 1:
		Grenade.fly(space, ball, 1.0 / 128.0, [player.get_rid()])
		if i % 4 == 3:
			_arc.append(ball.at)
		if ball.rest or (nade == "Fire" and ball.bounces >= 1) or i / 128.0 > Grenade.FUSE[nade]:
			break
	_arc.append(ball.at)
	if _ring == null:
		_ring = MeshInstance3D.new()
		var hoop := TorusMesh.new()
		hoop.inner_radius = 0.97
		hoop.outer_radius = 1.0
		_ring.mesh = hoop
		var mat := StandardMaterial3D.new()
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_ring.material_override = mat
		_ring.physics_interpolation_mode = Node.PHYSICS_INTERPOLATION_MODE_OFF
		player.get_parent().add_child(_ring)
	_ring.visible = true
	var reach: float = Grenade.REACH[nade]
	_ring.scale = Vector3(reach, 1.0, reach)
	_ring.global_position = ball.at + Vector3.UP * 0.03
	_ring.material_override.albedo_color = Color(NADE_COLOURS[nade].lightened(0.45), 0.6)

## Called by the player once per physics tick, after movement.
func tick(delta: float, wish_dir: Vector3) -> void:
	var flat := Vector3(player.velocity.x, 0, player.velocity.z)
	var ups: float = flat.length() / player.U
	if not player.game.is_economic():
		_update_snap(delta, wish_dir, flat, ups)
	else:
		_snap = 0.0

	# Accurate below ~34% of run speed, as in CS
	var top := top_speed()
	scoped = zoom > 0 and _glass >= 1.0 and _reload <= 0.0
	var accuracy_top: float = top * player._load() if player.game.is_economic() else top
	var moving := clampf((ups - accuracy_top * 0.34) / (accuracy_top * 0.66), 0.0, 1.0)
	player.run_speed = top
	_bloom *= exp(-BLOOM_FADE * delta)
	if _cooldown <= 0.0:   # between two shots of a spray it stays where it is
		_wild *= exp(-WILD_FADE * delta)
	var base: float = ACCURACY[current][0] * (0.7 if player._crouched else 1.0)
	_spread = base + _bloom + 5.0 * moving
	if not player.is_on_floor():
		_spread = 7.0

	if _snap > 0.0 and not player.game.is_economic():
		_spread = base if gun().slot == 1 else 0.0
	if current == "Sniper" and not scoped:
		_spread += 6.0

	var down: bool = (not player.looting or player.game.is_economic()) and Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT)
	var clicked := down and not _fire_was_down
	_fire_was_down = down
	_cooldown = maxf(_cooldown - delta, -delta)
	if _after > 0.0:   # the arm comes back before the gun does
		_after -= delta
		if _after <= 0.0:
			nade = ""
			equip(current)
		return
	if nade != "":
		_spread = 0.0  # steady crosshair to line up with
		_hold_nade(down, Input.mouse_mode == Input.MOUSE_MODE_CAPTURED and Input.is_mouse_button_pressed(MOUSE_BUTTON_RIGHT), delta)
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
					var fresh := mini(mag - ammo, spares[current])
					ammo += fresh
					spares[current] -= fresh
					if player.game.network and player.game.network.is_client:
						player.game.network.request("reload", {"gun":current})
	elif mag > 0 and spares[current] > 0 and ((Input.is_physical_key_pressed(KEY_R) and ammo < mag) or ammo == 0):
		_reload = gun().reload
		zoom = 0
	elif mag > 0 and ammo == 0 and clicked:  # nothing left at all
		player.noise("pin", PIN_SOUND, 0.0, 0.7)

	var trigger: bool = down if gun().auto else clicked
	if trigger and _cooldown <= 0.0 and _reload <= 0.0 and (mag == 0 or ammo > 0):
		_cooldown = maxf(_cooldown, -delta) + 60.0 / gun().rpm
		_shoot()
	elif not down or not gun().auto:
		_index = maxf(_index - (RECOVERY + _index * RECOVERY_PULL) * (1.0 if gun().auto else 0.6) * delta, 0.0)

## Press and hold to get ready, release to throw. Switching weapon cancels.
func _hold_nade(left: bool, right: bool, delta := 1.0 / 128.0) -> void:
	if _throwing > 0.0:   # the arm is already on its way
		_throwing -= delta
		if _throwing <= 0.0:
			_throw()
	elif not left and not right and primed == 0:
		_nade_ready = true
	elif _nade_ready and primed == 0:
		primed = 1 if left else 2
		_pin_time = 0.35
		player.noise("pin", PIN_SOUND)
	elif primed > 0:
		if not left and not right:
			_throwing = 0.09
		else:
			primed = 3 if primed == 3 or (left and right) else 1 if left else 2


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

func _climbed() -> Vector2:
	var path: Array = CLIMB[current]
	var at := _index / 2.0
	var last := path.size() - 1
	if at < last:
		return path[int(at)].lerp(path[int(at) + 1], at - int(at))
	return path[last] + (path[last] - path[last - 1]) * (at - last) / 3.0

func _recoil() -> Vector2:
	return _climbed() + _wild

static var _ways := {}

## Which way bullet n of the wild part throws the gun: a wandering line, the same every time
static func _throw_at(gun_name: String, n: int) -> Vector2:
	if not _ways.has(gun_name):
		var dice := RandomNumberGenerator.new()
		dice.seed = HOLD[gun_name][2]
		var way := dice.randf() * TAU
		var list: Array[Vector2] = []
		for i in 100:
			list.append(Vector2.from_angle(way) * Vector2(1.0, 0.7))
			way += dice.randf_range(-1.5, 1.5)
		_ways[gun_name] = list
	return _ways[gun_name][mini(n, 99)]

## Bullets past the calm ones. They pull harder the longer you keep the trigger down
func _over() -> float:
	return maxf(_index - HOLD[current][0], 0.0)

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
	var remote: bool = player.game.network != null and player.game.network.is_client
	if remote:
		player.game.network.request("shot", {"gun":current,"direction":-aim.z})
	var shot := Bullet.trace(player.get_world_3d().direct_space_state, from, to, Bullet.POWER[current], 1, [player.get_rid()], player.game.bots, true)
	to = shot.end
	if not remote and not knife and player.game.targets.shot(from, to):
		_hit_head = false
		_hit_kill = false
		_hit_time = 0.2
	var gold: bool = _snap > 0.0 and not player.game.is_economic()
	var fx: Node3D = player.game.fx
	var line := -aim.z
	for hole in shot.passed:
		fx.impact(hole[0], hole[1])
	if shot.body:
		var target: Node3D = shot.body
		if target.team != player.team and not remote:  # authority handles real damage
			_hit_head = shot.zone == "head"
			_hit_time = 0.2
			target.slow(STOPPING[current] * shot.left)
			target.hit(gun().dmg * shot.left, shot.zone, gun().pen, player)
			_hit_kill = target.health <= 0
			_hit_time = 0.35 if _hit_kill else 0.2
			fx.blood(to, line, _hit_head)
			var sound: Node = player.game.noise
			sound._own(HEAD_SOUND if _hit_head else HIT_SOUND, -8.0 if player.game.is_economic() else 0.0, randf_range(0.95, 1.05))
			if _hit_kill:
				kill_sound()
				player.game.aimed_kill(_hit_head)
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
	_bloom = minf(_bloom + ACCURACY[current][1] * (1.0 + 0.2 * _over()), 4.0)
	_index = minf(_index + 1.0, 40.0)
	var over := _over()
	if over > 0.0:
		_wild = (_wild + _throw_at(current, int(over)) * HOLD[current][1] * minf(0.6 + over * 0.08, 1.8)).limit_length(WILD_MOST)
	# The kick lands on this very frame, then settles
	var push: Array = PUNCH[current]
	var side := randf_range(-1, 1)
	var rough := minf(1.0 + over * 0.05, 1.8)   # the whole gun bucks harder as it gets away from you
	_jolt += Vector3(side * 0.25 * rough * rough, rough, side * 0.6 * rough) * deg_to_rad(push[0])
	_climb += Vector3(1.0, side * 0.25, -side * 0.5) * deg_to_rad(push[1]) * rough
	_push += -0.15 if knife else push[2]
	_gun.position.z += -0.15 if knife else push[2]
	_gun.rotation = _climb + _lean
	_aim_view(1.0)
	if not knife:
		# The low end you feel more than hear. Only for your own gun, so it gives nothing away
		if sound_set != "New" or not player.game.is_economic():   # the new shots have all the body they need
			player.game.noise._own(THUMP, -20.0 + 4.0 * WEIGHT[current], 1.25 - 0.3 * WEIGHT[current])
		player.noise("shot", shot_stream(current, from), 0.0, (1.3 if gold else randf_range(0.97, 1.03)) * shot_pitch(current))
		if player.game.network and not remote:
			player.game.network.broadcast_shot(player,from,to,current)
	if current == "Sniper" and zoom > 0:   # off the glass to work the bolt, then straight back on
		_glass = -BOLT_TIME / GLASS_TIME

## The view follows part of the recoil, plus the jolt of the last shot
func _aim_view(blend: float) -> void:
	var rec := _climbed() * VIEW_TRACK + _wild * WILD_TRACK
	_view = _view.lerp(Vector2(-deg_to_rad(rec.x), deg_to_rad(rec.y)), blend)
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
		rest = [Vector3(0.12, -0.12, -0.36), Vector3(0.2, 0.0, -0.2), Vector3(0.15, -0.27, -0.2), Vector3(0.18, -0.1, -0.2)][primed]
		if _throwing > 0.0 or _after > 0.0:   # the swing: over the shoulder, or up from the hip
			rest = Vector3(0.0, -0.02, -0.75) if primed != 2 else Vector3(0.04, 0.0, -0.7)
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
	_rest = _rest.lerp(rest, 1.0 - exp((-34.0 if _throwing > 0.0 or _after > 0.0 else -14.0 / (0.6 + 0.4 * heft)) * delta))
	_gun.position = _rest + swing + Vector3(_drag.x * 0.25, -_drag.y * 0.2 - _dip, _push)
	_look_through(delta)
	_plot()
	_pose_hands()
	_gun.visible = not _glass_view.visible and player.alive
	_cross.visible = player.alive
	_cross.queue_redraw()

## The scope: the glass comes up, the world jumps closer, and the picture swims when you swing or walk
func _look_through(delta: float) -> void:
	if zoom > 0 and nade == "" and player.alive:
		_glass = minf(_glass + delta / GLASS_TIME, 1.0)
	else:
		_glass = 0.0
	var on := _glass > 0.5
	camera.fov = ZOOM[zoom] if on else player.view
	_glass_view.visible = on
	if not on:
		return
	var glass: ShaderMaterial = _glass_view.material
	var pace: float = Vector2(player.velocity.x, player.velocity.z).length() / (110.0 * player.U)
	glass.set_shader_parameter("aspect", _glass_view.size.x / maxf(_glass_view.size.y, 1.0))
	glass.set_shader_parameter("height", _glass_view.size.y)
	glass.set_shader_parameter("blur", clampf(maxf(pace, 0.0 if player.is_on_floor() else 1.5), 0.0, 1.5))
	glass.set_shader_parameter("dark", clampf((1.0 - _glass) * 2.0, 0.0, 1.0))
	glass.set_shader_parameter("drift", Vector2(-_drag.x, _drag.y) * 1.3 + Vector2(sin(_bob) * 0.012, absf(cos(_bob)) * 0.012) * _stride)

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
	_draw_arc()
	var gap := 4.0 + minf(_spread, 8.0) * 10.0
	var colour := Color(1, 0.8, 0.1) if _snap > 0.0 else cross_tint
	if current != "Sniper" or nade != "":  # the sniper has its glass and nothing else
		for d in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT]:
			_cross.draw_line(c + d * gap, c + d * (gap + cross_size), colour, cross_thick)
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

## Fades in away from the hand, so it never covers what is right in front of you
func _draw_arc() -> void:
	for i in range(1, _arc.size()):
		if camera.is_position_behind(_arc[i - 1]) or camera.is_position_behind(_arc[i]):
			continue
		var t := float(i) / _arc.size()
		_cross.draw_line(camera.unproject_position(_arc[i - 1]), camera.unproject_position(_arc[i]), Color(1, 1, 1, 0.1 + 0.6 * t), 1.5 + t, true)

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

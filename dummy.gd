extends Node3D
## Animated operator with per-zone hitboxes that follow the skeleton. Faces +Z.

const MODEL := preload("res://assets/models/swat.glb")
const MULT := {"head": 4.0, "neck": 3.0, "chest": 1.0, "stomach": 1.25, "arm": 0.75, "leg": 0.75}
# zone, from bone, to bone, width, depth, extra length
const HITBOXES := [
	["leg", "UpperLeg.L", "LowerLeg.L", 0.17, 0.19, 0.04], ["leg", "LowerLeg.L", "Foot.L", 0.14, 0.16, 0.04],
	["leg", "UpperLeg.R", "LowerLeg.R", 0.17, 0.19, 0.04], ["leg", "LowerLeg.R", "Foot.R", 0.14, 0.16, 0.04],
	["arm", "UpperArm.L", "LowerArm.L", 0.12, 0.13, 0.04], ["arm", "LowerArm.L", "Middle1.L", 0.1, 0.1, 0.1],
	["arm", "UpperArm.R", "LowerArm.R", 0.12, 0.13, 0.04], ["arm", "LowerArm.R", "Middle1.R", 0.1, 0.1, 0.1],
	["stomach", "Hips", "Torso", 0.34, 0.24, 0.02],
	["chest", "Torso", "Neck", 0.4, 0.28, 0.0],
	["neck", "Neck", "Head", 0.12, 0.13, 0.02],
	["head", "Head", "", 0.23, 0.26, 0.0],
]
const HEAD_LENGTH := 0.28
const TEAM_COLOURS := [Color(0.12, 0.3, 0.65), Color(0.65, 0.1, 0.08)]

var armoured := false
var team := 1
var health := 100
var _parts: Array[StaticBody3D] = []
var _label: Label3D
var _anim: AnimationPlayer
var _skel: Skeleton3D
var _playing := ""
var _bones := {}
var _to_local: Transform3D  # skeleton space to this node's space

func _ready() -> void:
	add_to_group("targets")
	scale = Vector3.ONE * 0.765  # match the 72-unit (1.37 m) player
	var model := MODEL.instantiate()
	add_child(model)
	_skel = model.find_children("*", "Skeleton3D", true, false)[0]
	_anim = model.find_children("*", "AnimationPlayer", true, false)[0]
	_anim.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	for i in _skel.get_bone_count():
		_bones[_skel.get_bone_name(i)] = i
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var strength := 0.4 if m.name in ["Swat_Body", "Swat_Head"] else 0.1  # vest and helmet show the team
		for i in m.mesh.get_surface_count():
			var mat := m.mesh.surface_get_material(i).duplicate() as StandardMaterial3D
			mat.albedo_color = mat.albedo_color.lerp(TEAM_COLOURS[team], strength)
			m.set_surface_override_material(i, mat)
	_to_local = global_transform.affine_inverse() * _skel.global_transform
	for h in HITBOXES:
		var a := _bone(h[1]).origin
		var length: float = HEAD_LENGTH if h[2] == "" else a.distance_to(_bone(h[2]).origin)
		_part(h[0], Vector3(h[3], length + h[5], h[4]))
	_label = Label3D.new()
	_label.position.y = 2.05
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	add_child(_label)
	_play("Idle_Gun", true)
	_update_hitboxes()

## Bone transform in this node's space
func _bone(bone: String) -> Transform3D:
	return _to_local * _skel.get_bone_global_pose(_bones[bone])

## Bends an arm so the wrist reaches target (this node's space), elbow hanging towards pole
func _reach(side: String, target: Vector3, pole: Vector3) -> void:
	var inv := _to_local.affine_inverse()
	var up: int = _bones["UpperArm." + side]
	var low: int = _bones["LowerArm." + side]
	var a := _skel.get_bone_global_pose(up)
	var b := _skel.get_bone_global_pose(low)
	var c := _skel.get_bone_global_pose(_bones["Wrist." + side])
	var t := inv * target
	var l1 := a.origin.distance_to(b.origin)
	var l2 := b.origin.distance_to(c.origin)
	var d := clampf(a.origin.distance_to(t), absf(l1 - l2) * 1.05, (l1 + l2) * 0.995)
	var dir := (t - a.origin).normalized()
	var bend := (inv.basis * pole).normalized()
	bend = (bend - dir * bend.dot(dir)).normalized()
	var along := (l1 * l1 - l2 * l2 + d * d) / (2.0 * d)
	var elbow := a.origin + dir * along + bend * sqrt(maxf(l1 * l1 - along * along, 0.0))
	var turn := Quaternion((b.origin - a.origin).normalized(), (elbow - a.origin).normalized())
	_skel.set_bone_global_pose(up, Transform3D(Basis(turn) * a.basis, a.origin))
	var fore := Basis(turn) * b.basis
	var hand := Basis(turn) * (c.origin - b.origin)
	var turn2 := Quaternion(hand.normalized(), (a.origin + dir * d - elbow).normalized())
	_skel.set_bone_global_pose(low, Transform3D(Basis(turn2) * fore, elbow))

func _part(zone: String, size: Vector3) -> void:
	var body := StaticBody3D.new()
	body.collision_layer = 2  # bullets hit these, movement ignores them
	body.set_meta("zone", zone)
	var col := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = size
	col.shape = shape
	body.add_child(col)
	add_child(body)
	_parts.append(body)

func _update_hitboxes() -> void:
	for i in HITBOXES.size():
		var h: Array = HITBOXES[i]
		var from := _bone(h[1])
		var to: Vector3 = from.origin + from.basis.y.normalized() * HEAD_LENGTH if h[2] == "" else _bone(h[2]).origin
		var y := (to - from.origin).normalized()
		var x := y.cross(Vector3.BACK if absf(y.z) < 0.9 else Vector3.RIGHT).normalized()
		_parts[i].transform = Transform3D(Basis(x, y, x.cross(y)), (from.origin + to) / 2.0)

func _play(anim: String, loop := false, restart := false, speed := 1.0) -> void:
	_anim.speed_scale = speed
	if anim == _playing and not restart:
		return
	_playing = anim
	var full := "CharacterArmature|" + anim
	_anim.get_animation(full).loop_mode = Animation.LOOP_LINEAR if loop else Animation.LOOP_NONE
	if restart:
		_anim.stop(true)
	_anim.play(full, 0.12)

## pen = fraction of damage that gets through armour
func hit(base: float, zone: String, pen: float, by: Node3D = null) -> void:
	var dmg: float = base * MULT[zone]
	if armoured and zone in ["head", "chest", "stomach", "arm"]:
		dmg *= pen
	damage(int(dmg), zone, by)

func damage(amount: int, zone: String, _by: Node3D = null) -> void:
	if health <= 0:
		return
	health -= amount
	if health <= 0:
		_die()

func _die() -> void:
	_label.text = ""
	_play("Death")
	for p in _parts:
		p.collision_layer = 0

func _physics_process(delta: float) -> void:
	_anim.advance(delta)
	if health > 0:
		_pose_arms()
		_update_hitboxes()

func _pose_arms() -> void:
	pass

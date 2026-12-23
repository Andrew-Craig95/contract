extends Node3D
## Animated operator. Bullets test against its exact shape, see shape.gd. Faces +Z.

const MODEL := preload("res://assets/models/swat.glb")
const MULT := preload("res://shape.gd").MULT
const Shape := preload("res://shape.gd")
const OperatorKit := preload("res://operator_kit.gd")
const Looks := preload("res://looks.gd")
const CLOTH := 2.0             # weave and camo repeats per metre
const SIZE := 0.765           # stand height matches the controller
const LIFT := [0.13, 0.32]    # own light per team, so enemies never sink into the shade
# A thin red edge on enemies: the true body in solid red, with the painted body drawn slightly smaller inside it.
# So the edge is part of the target, never an extra outline. Depth tested: walls and smoke still hide it completely
const EDGE_CODE := "shader_type spatial;
render_mode unshaded, cull_front, shadows_disabled;
void fragment() { ALBEDO = vec3(1.0, 0.09, 0.06); }"
const EDGE_PIXELS := 1.6
const EDGE_MOST := 0.013      # metres
static var _edge: ShaderMaterial
const TEAM_COLOURS := [Color(0.12, 0.3, 0.65), Color(0.65, 0.1, 0.08)]

var armoured := false
var team := 1
var health := 100
var _model: Node3D
var _drawn: Transform3D        # where the last frame showed the skeleton
var _drawn_bones: Array[Transform3D] = []
var _drawn_kit: Dictionary = {}
var _skins: Array[StandardMaterial3D] = []
var _label: Label3D
var _anim: AnimationPlayer
var _skel: Skeleton3D
var _playing := ""
var _bones := {}
var _to_local: Transform3D  # skeleton space to this node's space
var _flinch := 0.0          # rocks the body back when hit
var _snap_head := 0.0
var crouched_pose := false
var _kit_meshes: Array[MeshInstance3D] = []
var _ankles := {}           # where each foot joins its shin, in the shin's space

func _ready() -> void:
	add_to_group("targets")
	scale = Vector3.ONE * (0.82 if "--legacy" in OS.get_cmdline_user_args() else SIZE)
	var model := MODEL.instantiate()
	add_child(model)
	_model = model
	_skel = model.find_children("*", "Skeleton3D", true, false)[0]
	_anim = model.find_children("*", "AnimationPlayer", true, false)[0]
	_anim.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	for i in _skel.get_bone_count():
		_bones[_skel.get_bone_name(i)] = i
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		m.mesh = Looks.refine(m.mesh, 100.0, CLOTH)
		var strength := 0.34 if m.name in ["Swat_Body", "Swat_Head"] else 0.1  # vest and helmet show the team
		for i in m.mesh.get_surface_count():
			var mat := m.mesh.surface_get_material(i).duplicate() as StandardMaterial3D
			mat.albedo_color = mat.albedo_color.lerp(TEAM_COLOURS[team], strength)
			var part := mat.resource_name
			if part != "Skin":
				mat.normal_enabled = true
				mat.normal_texture = preload("res://assets/textures/cloth_nor.jpg")
				mat.normal_scale = 0.9
			if part == "Swat":
				if "--legacy" in OS.get_cmdline_user_args():
					mat.albedo_texture = Looks.camo()
					mat.albedo_color = mat.albedo_color * 1.35
				else:
					mat.albedo_texture = null
					mat.albedo_color = Color("#526874") if team == 0 else Color("#92785e")
					if has_meta("volt_uniform"):mat.albedo_color=Color("#587e88") if team==0 else Color("#b18167")
				mat.roughness = 0.92
			elif part == "Swat_Black":
				mat.albedo_color=Color("#454f54") if m.name=="Swat_Head" else Color("#394248") if m.name=="Swat_Body" else Color("#313b40")
				mat.roughness = 0.79
				mat.metallic = 0.05
				mat.normal_scale = 0.42
			elif part == "Skin" and not "--legacy" in OS.get_cmdline_user_args():
				mat.albedo_color=Color("#333c41")
				mat.roughness=0.91
			elif part == "Visor":
				mat.normal_enabled = false
				mat.roughness = 0.08
				mat.metallic = 0.6
			mat.emission_enabled = true
			mat.emission = mat.albedo_color
			mat.emission_texture = mat.albedo_texture
			mat.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY if mat.albedo_texture else BaseMaterial3D.EMISSION_OP_ADD
			mat.emission_energy_multiplier = LIFT[team]
			if part == "Visor":
				mat.albedo_color = Color("#263b48") if not has_meta("volt_uniform") else Color("#314d57") if team==0 else Color("#554037")
				mat.emission_enabled = false
			if team == 1 and "--legacy" in OS.get_cmdline_user_args():
				mat.next_pass = _outline()
				mat.grow = true
				_skins.append(mat)
			m.set_surface_override_material(i, mat)
	for s in ["L", "R"]:
		var shin := _skel.get_bone_global_rest(_bones["LowerLeg." + s])
		_ankles[s] = shin.affine_inverse() * _skel.get_bone_global_rest(_bones["Foot." + s]).origin
	_to_local = global_transform.affine_inverse() * _skel.global_transform
	_drawn = _skel.global_transform
	Shape.prepare(model, _skel)
	if not "--legacy" in OS.get_cmdline_user_args():
		OperatorKit.equip(self,_skel,team)
		for m: MeshInstance3D in model.find_children("*","MeshInstance3D",true,false):
			if m.has_meta("hit_zone"):
				_kit_meshes.append(m)
	_label = Label3D.new()
	_label.position.y = 2.05
	_label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	add_child(_label)
	_play("Idle_Gun", true)

static func _outline() -> ShaderMaterial:
	if _edge == null:
		_edge = ShaderMaterial.new()
		_edge.shader = Shader.new()
		_edge.shader.code = EDGE_CODE
	return _edge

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
	_aim_bone(up, Basis(turn) * a.basis)
	var fore := Basis(turn) * b.basis
	var hand := Basis(turn) * (c.origin - b.origin)
	var turn2 := Quaternion(hand.normalized(), (a.origin + dir * d - elbow).normalized())
	_aim_bone(low, Basis(turn2) * fore)

## Turns a bone to a skeleton-space direction. Only ever writes the angle: writing the whole pose back each
## tick lets tiny size errors compound until limbs stretch across the map.
func _aim_bone(bone: int, facing: Basis) -> void:
	var parent := _skel.get_bone_global_pose(_skel.get_bone_parent(bone)).basis
	_skel.set_bone_pose_rotation(bone, (parent.inverse() * facing).get_rotation_quaternion())

## Where a bullet from -> to touches the body, or {}. as_seen: test against the last frame drawn, not this tick
func struck(from: Vector3, to: Vector3, as_seen := false) -> Dictionary:
	if health <= 0:
		return {}
	var middle := global_position + Vector3.UP * 0.7
	if Geometry3D.get_closest_point_to_segment(middle, from, to).distance_to(middle) > 1.3:
		return {}
	var skin := Shape.struck(_model,_skel,_drawn if as_seen else _skel.global_transform,from,to,_drawn_bones if as_seen else [])
	var gear := Shape.rigid_struck(_kit_meshes,from,to,as_seen,"chest",_drawn_kit)
	return Shape.closer(skin,gear,from)

## This temporary crouched stance has consistent rendered and ballistic geometry.
## The old rig has no authored crouch/jump clips; scale the entire silhouette,
## including rigid armour, not just the movement capsule.
func set_stance(crouch: bool) -> void:
	if crouch == crouched_pose:
		return
	crouched_pose = crouch
	scale.y = SIZE * (54.0/72.0 if crouch else 1.0)
	_drawn = _skel.global_transform
	_drawn_bones.clear()
	_drawn_kit.clear()

func _process(_delta: float) -> void:
	_drawn = get_global_transform_interpolated() * _to_local
	if health>0:
		_drawn_bones.resize(_skel.get_bone_count())
		for i in _drawn_bones.size():
			_drawn_bones[i]=_skel.get_bone_global_pose(i)
		for m in _kit_meshes:
			_drawn_kit[m]=m.get_global_transform_interpolated()
	if not _skins.is_empty() and health > 0:  # keep the edge the same width on screen at any range
		var cam := get_viewport().get_camera_3d()
		if cam:
			var pixel := cam.global_position.distance_to(global_position) * 2.0 * tan(deg_to_rad(cam.fov) / 2.0) / 900.0
			for skin in _skins:
				skin.grow_amount = -minf(EDGE_PIXELS * pixel, EDGE_MOST) / _drawn.basis.x.length()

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
	if armoured and (zone in ["head", "chest", "stomach", "arm"] or (has_meta("takeover_armour") and zone=="neck")) and not (has_meta("network_player") and zone == "head" and not has_meta("takeover_armour")):
		dmg *= pen
	damage(int(dmg), zone, by)

func damage(amount: int, zone: String, _by: Node3D = null) -> void:
	if health <= 0:
		return
	_flinch = 1.0
	if zone in ["head", "neck"]:
		_snap_head = 1.0
	health -= amount
	if health <= 0:
		_die()

func _die() -> void:
	_label.text = ""
	for skin in _skins:  # bodies lose the edge, so it always means a live enemy
		skin.next_pass = null
		skin.grow_amount = 0.0
		skin.emission_energy_multiplier = LIFT[0]
	_play("Death", false, false, 1.35)

## Bends a bone on top of the animation, which resets it every tick
func _bend(bone: String, angle: float) -> void:
	var i: int = _bones[bone]
	_skel.set_bone_pose_rotation(i, _skel.get_bone_pose_rotation(i) * Quaternion(Vector3.RIGHT, angle))

## This model's feet are not joined to its legs: they are bones of their own that only line up in finished
## animations. Whenever two animations blend they drift off the shin and the boot stretches between the two.
## So every tick each foot is put back on the end of its leg.
func _join_feet() -> void:
	for s in ["L", "R"]:
		var foot: int = _bones["Foot." + s]
		var root := _skel.get_bone_global_pose(_skel.get_bone_parent(foot))
		var ankle: Vector3 = _skel.get_bone_global_pose(_bones["LowerLeg." + s]) * _ankles[s]
		_skel.set_bone_pose_position(foot, root.affine_inverse() * ankle)

func _physics_process(delta: float) -> void:
	_anim.advance(delta)
	_join_feet()
	_flinch *= exp(-9.0 * delta)
	_snap_head *= exp(-9.0 * delta)
	if health > 0:
		if _flinch > 0.02:
			_bend("Torso", -0.38 * _flinch)
			_bend("Head", -0.7 * _snap_head)
		_pose_arms()
	
func _pose_arms() -> void:
	pass

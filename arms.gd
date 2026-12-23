extends Node3D
## Your own arms: a rigged pair of hands that wraps round whatever you hold. Lives inside the gun, so the
## hands stay glued to it while it kicks. Elbows stay with the camera.

const MODEL := preload("res://assets/models/src/arms/fps_arms.fbx")
const SIZE := 0.088          # the model is about eleven times life size
# Finger bend in degrees, knuckle to tip
const GRIP := {"index": [28, 42, 25], "middle": [72, 85, 45], "ring": [76, 85, 45], "pinky": [78, 85, 45], "thumb": [18, 22, 20]}
const HOLD := {"index": [42, 48, 30], "middle": [46, 50, 32], "ring": [50, 52, 32], "pinky": [54, 52, 32], "thumb": [8, 6, 4]}
const MAG := {"index": [40, 45, 25], "middle": [46, 48, 28], "ring": [52, 50, 28], "pinky": [56, 52, 28], "thumb": [14, 14, 10]}
const PALM := {"index": [8, 10, 6], "middle": [8, 10, 6], "ring": [10, 12, 8], "pinky": [12, 12, 8], "thumb": [0, 0, 0]}
const FINGERS := {"index": "f_index", "middle": "f_middle", "ring": "f_ring", "pinky": "f_pinky", "thumb": "thumb"}

var skel: Skeleton3D
var _rest := {}      # side -> {wrist basis, bones}

func _ready() -> void:
	var model := MODEL.instantiate()
	add_child(model)
	skel = model.find_children("*", "Skeleton3D", true, false)[0]
	var n: Node3D = skel   # drop the turn and scale the file brings along
	while n != self:
		n.transform = Transform3D()
		n = n.get_parent()
	model.scale = Vector3.ONE * SIZE
	for side in ["R", "L"]:
		_measure(side)
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		m.mesh = _dress(m)
		m.extra_cull_margin = 5.0
		m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF

func _at(bone: String) -> Transform3D:
	return skel.get_bone_global_rest(skel.find_bone(bone))

## Works out which way the fingers point and the palm faces in the rest pose
func _measure(side: String) -> void:
	var wrist := _at("hand." + side).origin
	var ahead := (_at("f_middle.01." + side).origin - wrist).normalized()
	var across := (_at("f_index.01." + side).origin - _at("f_pinky.01." + side).origin)
	across = (across - ahead * across.dot(ahead)).normalized()
	var palm := ahead.cross(across)
	var bend := (_at("f_middle.03." + side).origin - _at("f_middle.01." + side).origin)
	if palm.dot(bend) < 0.0:
		palm = -palm
	var bones := {}
	for f in FINGERS:
		var list := []
		for i in 3:
			var b := skel.find_bone("%s.0%d.%s" % [FINGERS[f], i + 1, side])
			var here := skel.get_bone_global_rest(b)
			# Hinge: turns the finger from pointing ahead towards the palm
			var hinge := ahead.cross(palm).normalized() if f != "thumb" else (palm * 0.75 - ahead * 0.25).cross(-across).normalized() * -1.0
			list.append([b, skel.get_bone_rest(b).basis.get_rotation_quaternion(), (here.basis.inverse() * hinge).normalized()])
		bones[f] = list
	_rest[side] = {"frame": Basis(across, palm, -ahead).orthonormalized(), "fingers": bones}

## Puts a hand somewhere. pos = wrist in gun space; ahead = where the knuckles point; palm = where the palm faces.
func hand(side: String, pos: Vector3, ahead: Vector3, palm: Vector3, curl: Dictionary, elbow: Vector3) -> void:
	var r: Dictionary = _rest[side]
	ahead = ahead.normalized()
	palm = (palm - ahead * palm.dot(ahead)).normalized()
	var rest: Basis = r.frame
	var across := palm.cross(-ahead) * signf(rest.determinant())
	var turn := Basis(across, palm, -ahead) * rest.inverse()
	var wrist := pos / SIZE
	for bone in ["hand.%s.control" % side]:
		var i := skel.find_bone(bone)
		skel.set_bone_global_pose(i, Transform3D(turn * skel.get_bone_global_rest(i).basis, wrist))
	# Forearm runs from the elbow to the wrist and shares half the hand's twist, so the sleeve does not wring
	_point("forearm." + side, "hand." + side, elbow / SIZE, wrist, turn)
	_point("upper_arm." + side, "forearm." + side, elbow / SIZE + Vector3(0, -1.6, 2.6), elbow / SIZE, Basis())
	for f in FINGERS:
		for j in 3:
			var b: Array = r.fingers[f][j]
			skel.set_bone_pose_rotation(b[0], b[1] * Quaternion(b[2], deg_to_rad(curl[f][j])))

func _point(bone: String, end: String, from: Vector3, to: Vector3, turn: Basis) -> void:
	var i := skel.find_bone(bone)
	var rest := skel.get_bone_global_rest(i)
	var along := (_at(end).origin - rest.origin)
	var way := (to - from).normalized()
	var carried := (turn * along).normalized()
	var facing := Basis(Quaternion(carried, way)) * turn
	# Keep the wrist end exact; the elbow end is off screen
	skel.set_bone_global_pose(i, Transform3D(facing * rest.basis, to - way * along.length()))

## The arms come bare. Hands become gloves, forearms a slightly thicker sleeve with a cuff.
func _dress(m: MeshInstance3D) -> ArrayMesh:
	var out := ArrayMesh.new()
	for s in m.mesh.get_surface_count():
		var a: Array = m.mesh.surface_get_arrays(s)
		var verts: PackedVector3Array = a[Mesh.ARRAY_VERTEX]
		var normals: PackedVector3Array = a[Mesh.ARRAY_NORMAL]
		var to_skel: Transform3D = skel.global_transform.affine_inverse() * m.global_transform
		var tint := PackedColorArray()
		tint.resize(verts.size())
		for i in verts.size():
			var p: Vector3 = to_skel * verts[i]
			var side := "R" if p.x < 0.0 else "L"
			var elbow := _at("forearm." + side).origin
			var wrist := _at("hand." + side).origin
			var t := (p - elbow).dot((wrist - elbow).normalized()) / elbow.distance_to(wrist)   # 1 = wrist
			tint[i] = Color(t * 0.5, 0, 0)
			if t < 0.86:
				verts[i] += normals[i] * 0.09
		a[Mesh.ARRAY_VERTEX] = verts
		a[Mesh.ARRAY_COLOR] = tint
		out.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a, [], {}, m.mesh.surface_get_format(s) & Mesh.ARRAY_FLAG_USE_8_BONE_WEIGHTS)
		var mat := ShaderMaterial.new()
		mat.shader = SKIN
		out.surface_set_material(s, mat)
	return out

static var SKIN: Shader = _shader()

static func _shader() -> Shader:
	var sh := Shader.new()
	sh.code = """
shader_type spatial;
render_mode cull_disabled;
varying vec3 rest;
varying float along;
void vertex() { rest = VERTEX; along = COLOR.r * 2.0; }
float grain(vec3 p) { return fract(sin(dot(floor(p), vec3(12.99, 78.23, 37.72))) * 43758.5); }
void fragment() {
	vec2 micro = vec2(rest.x * 38.0 + rest.z * 21.0, rest.y * 45.0 - rest.z * 24.0);
	float detail = 1.0 - smoothstep(0.25, 1.1, max(fwidth(micro.x), fwidth(micro.y)));
	float weave = 0.5 + detail * 0.22 * sin(micro.x) * sin(micro.y);
	vec3 sleeve = mix(vec3(0.055, 0.073, 0.087), vec3(0.103, 0.133, 0.151), weave);
	sleeve *= 0.85 + 0.3 * smoothstep(0.35, 0.65, sin(rest.x * 3.1 + 1.0) * sin(rest.y * 2.7) * sin(rest.z * 3.7) + 0.5);
	vec3 glove = vec3(0.03, 0.031, 0.034) * (0.85 + 0.3 * grain(rest * 26.0));
	float strap = smoothstep(0.92, 0.935, along) * (1.0 - smoothstep(0.99, 1.015, along));
	float stitch = smoothstep(0.817, 0.821, along) * (1.0-smoothstep(0.825, 0.830, along));
	float stitched = stitch * smoothstep(-0.3, 0.4, sin(rest.z * 27.0 + rest.x * 35.0));
	float cuff = step(0.80, along) * step(along, 0.865);
	float is_glove = step(0.865, along);
	ALBEDO = mix(sleeve * (1.0 - 0.35 * cuff), glove, is_glove);
	ALBEDO = mix(ALBEDO, vec3(0.095, 0.106, 0.106), strap);
	ALBEDO = mix(ALBEDO, vec3(0.14,0.16,0.15), stitched * (1.0-is_glove));
	ROUGHNESS = mix(0.91, 0.68, is_glove);
	SPECULAR = 0.35;
	if (!FRONT_FACING) { NORMAL = -NORMAL; }
}
"""
	return sh

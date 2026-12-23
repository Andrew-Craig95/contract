extends RefCounted
## Bullets against the exact shape on screen: every triangle of the character in the pose it is in right now.
## No boxes. If the crosshair is on the body it hits, if it is a hair off it misses.
## Triangles are sorted into limbs and then small patches, so a shot only works through the few it passes.

const ZONES := {"Head": "head", "Neck": "neck", "Chest": "chest", "Torso": "chest", "Shoulder": "chest",
	"UpperLeg": "leg", "LowerLeg": "leg", "Foot": "leg", "PT": "leg",
	"Abdomen": "stomach", "Hips": "stomach", "Body": "stomach", "Root": "stomach"}  # the rest is arms and hands
const PATCH := 16

static var _pieces: Array = []  # per mesh: {points, bones, weights, per, binds, bind_bone}
static var _limbs: Array = []   # {piece, zone, middle, radius, moved_by, patches: [{middle, radius, moved_by, tris}]}

## Done once at load, so the first shot is not a stutter
static func prepare(model: Node, skel: Skeleton3D) -> void:
	if not _limbs.is_empty():
		return
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if m.skin == null:
			continue
		var bind_bone := PackedInt32Array()
		var binds: Array[Transform3D] = []
		for i in m.skin.get_bind_count():
			var bone := m.skin.get_bind_bone(i)
			bind_bone.append(bone if bone >= 0 else skel.find_bone(m.skin.get_bind_name(i)))
			binds.append(m.skin.get_bind_pose(i))
		for s in m.mesh.get_surface_count():
			var a := m.mesh.surface_get_arrays(s)
			var points: PackedVector3Array = a[Mesh.ARRAY_VERTEX]
			var bones: PackedInt32Array = a[Mesh.ARRAY_BONES]
			var weights: PackedFloat32Array = a[Mesh.ARRAY_WEIGHTS]
			var index: PackedInt32Array = a[Mesh.ARRAY_INDEX]
			var per := bones.size() / points.size()
			var piece := {"points": points, "bones": bones, "weights": weights, "per": per, "binds": binds, "bind_bone": bind_bone}
			_pieces.append(piece)
			var by_bone := {}
			for t in range(0, index.size(), 3):
				var main := 0
				var most := -1.0
				for k in per:
					if weights[index[t] * per + k] > most:
						most = weights[index[t] * per + k]
						main = bones[index[t] * per + k]
				if not by_bone.has(main):
					by_bone[main] = []
				by_bone[main].append([index[t], index[t + 1], index[t + 2]])
			for bind: int in by_bone:
				var limb := _ball(piece, by_bone[bind])
				limb.piece = _pieces.size() - 1
				limb.zone = ZONES.get(skel.get_bone_name(bind_bone[bind]).get_slice(".", 0), "arm")
				limb.patches = []
				_split(piece, by_bone[bind], limb.patches)
				_limbs.append(limb)

## Cuts triangles in half along their longest side until the patches are small
static func _split(piece: Dictionary, tris: Array, out: Array) -> void:
	if tris.size() <= PATCH:
		out.append(_ball(piece, tris))
		return
	var box := AABB(piece.points[tris[0][0]], Vector3.ZERO)
	for t in tris:
		box = box.expand(piece.points[t[0]])
	var axis := box.get_longest_axis_index()
	tris.sort_custom(func(a, b): return piece.points[a[0]][axis] < piece.points[b[0]][axis])
	_split(piece, tris.slice(0, tris.size() / 2), out)
	_split(piece, tris.slice(tris.size() / 2), out)

## Ball around some triangles, and every bone that moves them
static func _ball(piece: Dictionary, tris: Array) -> Dictionary:
	var flat := PackedInt32Array()
	for t in tris:
		flat.append_array(t)
	var box := AABB(piece.points[flat[0]], Vector3.ZERO)
	var by := {}
	for v in flat:
		box = box.expand(piece.points[v])
		for k: int in piece.per:
			if piece.weights[v * piece.per + k] > 0.0:
				by[piece.bones[v * piece.per + k]] = true
	var radius := 0.0
	for v in flat:
		radius = maxf(radius, box.get_center().distance_to(piece.points[v]))
	return {"middle": box.get_center(), "radius": radius, "moved_by": by.keys(), "tris": flat}

## Nearest point where the line from -> to touches the character: {position, zone, share} or {}.
## place is where the skeleton is in the world.
static func struck(model: Node, skel: Skeleton3D, place: Transform3D, from: Vector3, to: Vector3) -> Dictionary:
	if _limbs.is_empty():
		prepare(model, skel)
	# In centimetres from the muzzle. The model's own units are so small that Godot rounds its triangles away
	var cm := Transform3D(Basis.from_scale(Vector3.ONE * 100.0), -from * 100.0) * place
	var line := (to - from) * 100.0
	var long := line.length_squared()
	var best := INF
	var out := {}
	var poses := []   # per mesh: bind -> where it moves points to
	for piece in _pieces:
		poses.append({})
	for limb: Dictionary in _limbs:
		var piece: Dictionary = _pieces[limb.piece]
		var pose: Dictionary = poses[limb.piece]
		for bind: int in limb.moved_by:
			if not pose.has(bind):
				pose[bind] = cm * skel.get_bone_global_pose(piece.bind_bone[bind]) * piece.binds[bind]
		if not _passes(limb, pose, line, long):
			continue
		var points: PackedVector3Array = piece.points
		var bones: PackedInt32Array = piece.bones
		var weights: PackedFloat32Array = piece.weights
		var per: int = piece.per
		for patch: Dictionary in limb.patches:
			if not _passes(patch, pose, line, long):
				continue
			var moved := {}
			var tris: PackedInt32Array = patch.tris
			for v in tris:
				if not moved.has(v):
					var at := Vector3.ZERO
					for k in range(v * per, v * per + per):
						if weights[k] > 0.0:
							at += pose[bones[k]] * points[v] * weights[k]
					moved[v] = at
			for t in range(0, tris.size(), 3):
				var hit = Geometry3D.segment_intersects_triangle(Vector3.ZERO, line, moved[tris[t]], moved[tris[t + 1]], moved[tris[t + 2]])
				if hit != null:
					var share: float = hit.dot(line) / long
					if share < best:
						best = share
						out = {"position": from.lerp(to, share), "zone": limb.zone, "share": share}
	return out

## Could the line touch this ball? Skin moved by several bones always lies between where each bone alone would
## put it, so a ball around all of those can never miss any of it.
static func _passes(ball: Dictionary, pose: Dictionary, line: Vector3, long: float) -> bool:
	var by: Array = ball.moved_by
	var first: Transform3D = pose[by[0]]
	var middle: Vector3 = first * ball.middle
	var reach := 0.0
	for i in range(1, by.size()):
		reach = maxf(reach, middle.distance_to(pose[by[i]] * ball.middle))
	reach += ball.radius * first.basis.x.length() * 1.02
	return (line * clampf(middle.dot(line) / long, 0.0, 1.0)).distance_squared_to(middle) <= reach * reach

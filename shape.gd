extends RefCounted
## Bullets against the exact shape on screen: every triangle of the character in the pose it is in right now.
## No boxes. If the crosshair is on the body it hits, if it is a hair off it misses.
## Triangles are sorted into limbs and then small patches, so a shot only works through the few it passes.

const MULT := {"head":4.0,"neck":3.0,"chest":1.0,"stomach":1.25,"arm":0.75,"leg":0.75}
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
	var weight_error:=0.0
	for v in flat:
		box = box.expand(piece.points[v])
		var total:=0.0
		for k: int in piece.per:
			var w: float=piece.weights[v * piece.per + k]
			total+=w
			if w>0.0:
				by[piece.bones[v * piece.per + k]]=true
		weight_error=maxf(weight_error,absf(total-1.0))
	var radius := 0.0
	for v in flat:
		radius = maxf(radius, box.get_center().distance_to(piece.points[v]))
	return {"middle": box.get_center(), "radius": radius, "moved_by": by.keys(), "tris": flat,"weight_error":weight_error}

## Nearest point where the line from -> to touches the character: {position, zone, share} or {}.
## place is where the skeleton is in the world.
static func struck(model: Node, skel: Skeleton3D, place: Transform3D, from: Vector3, to: Vector3, drawn_poses: Array=[]) -> Dictionary:
	if _limbs.is_empty():
		prepare(model, skel)
	# In centimetres from the muzzle. The model's own units are so small that Godot rounds its triangles away
	var cm := Transform3D(Basis.from_scale(Vector3.ONE * 100.0), -from * 100.0)
	var line := (to - from) * 100.0
	var long := line.length_squared()
	if long<0.00000001:
		return {}
	var best := INF
	var out := {}
	var poses := []   # per mesh: bind -> world transform and muzzle-relative transform
	var world_poses:=[]
	for piece in _pieces:
		poses.append({})
		world_poses.append({})
	for limb: Dictionary in _limbs:
		var piece: Dictionary = _pieces[limb.piece]
		var pose: Dictionary = poses[limb.piece]
		var world: Dictionary = world_poses[limb.piece]
		for bind: int in limb.moved_by:
			if not pose.has(bind):
				var bone: int = piece.bind_bone[bind]
				world[bind] = place * (drawn_poses[bone] if bone<drawn_poses.size() else skel.get_bone_global_pose(bone)) * piece.binds[bind]
				pose[bind] = cm * world[bind]
		if not _passes(limb, pose, line, long,from.length()*100.0):
			continue
		var points: PackedVector3Array = piece.points
		var bones: PackedInt32Array = piece.bones
		var weights: PackedFloat32Array = piece.weights
		var per: int = piece.per
		for patch: Dictionary in limb.patches:
			if not _passes(patch, pose, line, long,from.length()*100.0):
				continue
			var moved := {}
			var tris: PackedInt32Array = patch.tris
			for v in tris:
				if not moved.has(v):
					var at := Vector3.ZERO
					for k in range(v * per, v * per + per):
						if weights[k] > 0.0:
							at += world[bones[k]] * points[v] * weights[k]
					# Apply muzzle translation after skinning: imported quantised weights
					# do not always sum to exactly one.
					moved[v] = (at-from)*100.0
			for t in range(0, tris.size(), 3):
				var hit = Geometry3D.segment_intersects_triangle(Vector3.ZERO, line, moved[tris[t]], moved[tris[t + 1]], moved[tris[t + 2]])
				if hit != null:
					var share: float = hit.dot(line) / long
					if share < best:
						best = share
						out = {"position": from+hit/100.0, "zone": limb.zone, "share": share}
	return out

## Could the line touch this ball? Skin moved by several bones always lies between where each bone alone would
## put it, so a ball around all of those can never miss any of it.
static func _passes(ball: Dictionary, pose: Dictionary, line: Vector3, long: float, muzzle_distance: float) -> bool:
	var by: Array = ball.moved_by
	var first: Transform3D = pose[by[0]]
	var middle: Vector3 = first * ball.middle
	var reach := 0.0
	for i in range(1, by.size()):
		reach = maxf(reach, middle.distance_to(pose[by[i]] * ball.middle))
	var largest := 0.0
	for bone in by:
		var b: Basis = pose[bone].basis
		# Upper bound on the largest singular value (Gershgorin rows).
		# Unlike one column length this remains conservative for crouch scale.
		var xy:=absf(b.x.dot(b.y))
		var xz:=absf(b.x.dot(b.z))
		var yz:=absf(b.y.dot(b.z))
		var bound:=sqrt(maxf(b.x.length_squared()+xy+xz,maxf(b.y.length_squared()+xy+yz,b.z.length_squared()+xz+yz)))
		largest=maxf(largest,bound)
	reach += ball.radius * largest * 1.02
	reach += ball.weight_error * (muzzle_distance + middle.length() + reach) + 0.02
	return (line * clampf(middle.dot(line) / long, 0.0, 1.0)).distance_squared_to(middle) <= reach * reach

## Rigid armour, helmets, webbing and carried sacks use the very same rendered
## triangles, not a guessed bounding box. The mesh is immutable and cached.
static func rigid_struck(meshes: Array, from: Vector3, to: Vector3, as_seen: bool, zone: String="chest", drawn: Dictionary={}) -> Dictionary:
	var best := {}
	var best_distance := INF
	var line := (to-from)*100.0
	var total := line.length_squared()
	if total < 0.00000001:
		return best
	for m: MeshInstance3D in meshes:
		if not is_instance_valid(m) or m.mesh==null:
			continue
		var t: Transform3D = drawn.get(m,m.get_global_transform_interpolated()) if as_seen else m.global_transform
		var inv := t.affine_inverse()
		# Bounds only prune the work. Every accepted hit uses the real triangle.
		if not m.mesh.get_aabb().grow(0.0001).intersects_segment(inv*from,inv*to):
			continue
		if not m.mesh.has_meta("ballistic_faces"):
			m.mesh.set_meta("ballistic_faces",m.mesh.get_faces())
		var faces: PackedVector3Array = m.mesh.get_meta("ballistic_faces")
		for i in range(0,faces.size(),3):
			var hit: Variant = Geometry3D.segment_intersects_triangle(Vector3.ZERO,line,(t*faces[i]-from)*100.0,(t*faces[i+1]-from)*100.0,(t*faces[i+2]-from)*100.0)
			if hit != null and hit.length_squared()<best_distance:
				best_distance=hit.length_squared()
				best={"position":from+hit/100.0,"share":sqrt(best_distance/total),"zone":m.get_meta("hit_zone",zone)}
	return best

static func closer(a: Dictionary, b: Dictionary, from: Vector3) -> Dictionary:
	if a.is_empty():
		return b
	if b.is_empty():
		return a
	return a if from.distance_squared_to(a.position) <= from.distance_squared_to(b.position) else b

extends RefCounted
## One bullet, for players and bots alike: what it goes through, who it reaches and how much is left of it.

# What each gun can push through, against the cost of the things in the way below.
# The LMG is the wallbang gun: poor in a straight duel, best at shooting through things.
const POWER := {"Knife": 0.0, "Pistol": 0.3, "SMG": 0.4, "M4": 0.9, "Deagle": 0.95, "AK": 1.1, "Sniper": 2.0, "LMG": 2.4}
# [cost to enter, cost per metre inside]. Anything not listed stops every bullet: stone, brick, concrete, the ground
const COST := {"wood": [0.35, 0.12], "light": [0.2, 0.0], "steel": [1.4, 0.05], "machine": [0.9, 0.0]}
const MOST := 5               # things one bullet can pass

static var _shapes := {}      # mesh -> its triangles, for props

## Remembers what a solid thing is made of, and its real outline if it is a detailed model
static func made_of(body: StaticBody3D, stuff: String, model: Node = null) -> void:
	body.set_meta("stuff", stuff)
	if model == null:
		return
	var parts := model.find_children("*", "MeshInstance3D", true, false)
	body.set_meta("parts", parts)
	for m: MeshInstance3D in parts:
		if not _shapes.has(m.mesh):
			_shapes[m.mesh] = m.mesh.generate_triangle_mesh()

## Follows a bullet. targets = characters it may hit. Returns:
## end = where it stopped, left = share of its damage that remains there,
## body and zone if it reached a character, wall if it hit something solid (what the physics ray returned),
## passed = [position, normal] of every hole it made on the way in and out
static func trace(space: PhysicsDirectSpaceState3D, from: Vector3, to: Vector3, power: float, mask: int, skip: Array[RID], targets: Array, as_seen: bool) -> Dictionary:
	var out := {"end": to, "left": 1.0, "body": null, "zone": "", "wall": {}, "passed": []}
	var line := (to - from).normalized()
	var start := from
	var spent := 0.0
	var ignore := skip.duplicate()
	var things := 0
	while things < MOST:
		var wall := _nearest(space, start, to, mask, ignore)
		var stop: Vector3 = wall.position if wall else to
		for t: Node3D in targets:
			var touch: Dictionary = t.struck(start, stop, as_seen)
			if touch:
				stop = touch.position
				out.body = t
				out.zone = touch.zone
		out.end = stop
		if out.body or wall.is_empty():
			return out
		out.wall = wall
		var cost: Array = COST.get(wall.collider.get_meta("stuff", ""), [INF, 0.0])
		var inside := _depth(wall.collider, stop, line)
		spent += cost[0] + cost[1] * inside
		if spent >= power:
			return out
		out.left = 1.0 - spent / power
		out.wall = {}
		out.passed.append([stop, wall.normal])
		if not wall.collider.has_meta("parts"):
			out.passed.append([stop + line * inside, line])
		ignore.append(wall.rid)
		start = stop
		things += 1
	return out

## The first real surface. A prop has a box for walking into, but bullets only care about its true shape
static func _nearest(space: PhysicsDirectSpaceState3D, from: Vector3, to: Vector3, mask: int, ignore: Array[RID]) -> Dictionary:
	var best := {}
	var looked := ignore.duplicate()
	for i in 24:
		var wall := space.intersect_ray(PhysicsRayQueryParameters3D.create(from, best.get("position", to), mask, looked))
		if wall.is_empty():
			break
		if not wall.collider.has_meta("parts"):
			return wall
		looked.append(wall.rid)
		var real := _touch(wall.collider, from, to)
		if real and (best.is_empty() or from.distance_to(real.position) < from.distance_to(best.position)):
			best = {"collider": wall.collider, "rid": wall.rid, "position": real.position, "normal": real.normal}
	return best

## Where the line really meets a prop, or {}
static func _touch(body: Node, from: Vector3, to: Vector3) -> Dictionary:
	var best := INF
	var out := {}
	for m: MeshInstance3D in body.get_meta("parts"):
		var inv := m.global_transform.affine_inverse()
		var hit: Dictionary = _shapes[m.mesh].intersect_segment(inv * from, inv * to)
		if hit:
			var at: Vector3 = m.global_transform * hit.position
			if from.distance_squared_to(at) < best:
				best = from.distance_squared_to(at)
				var normal: Vector3 = (m.global_transform.basis.inverse().transposed() * hit.normal).normalized()
				out = {"position": at, "normal": normal if normal.dot(to - from) < 0.0 else -normal}
	return out

## Metres from a point on a box to where the line leaves it
static func _depth(body: Node3D, at: Vector3, line: Vector3) -> float:
	var shape: Shape3D = body.get_child(0).shape if body.get_child_count() > 0 and body.get_child(0) is CollisionShape3D else null
	if not shape is BoxShape3D:
		return 0.0
	var p := body.global_transform.affine_inverse() * at
	var d := body.global_basis.inverse() * line
	var far := INF
	for i in 3:
		if absf(d[i]) > 0.0001:
			far = minf(far, (signf(d[i]) * shape.size[i] / 2.0 - p[i]) / d[i])
	return maxf(far, 0.0)

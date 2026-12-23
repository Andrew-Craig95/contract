extends SceneTree
## How far people can see each other in the district, standing eye to standing eye, on a grid over the walkable map.
## Prints the longest lines, how much of the map is seen at which range, and anything that looks from base to base.
## godot --headless --path . --script tools/sightlines.gd -- --map=District
const EYE := 1.22
func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	change_scene_to_file("res://main.tscn")
	for i in 40:
		await physics_frame
	var arena: Node3D = current_scene
	var nav: RID = arena.get_world_3d().navigation_map
	var space := arena.get_world_3d().direct_space_state
	var points: Array[Vector3] = []
	for x in range(-33, 34, 2):
		for z in range(-45, 46, 2):
			var at := Vector3(x, 0, z)
			var on := NavigationServer3D.map_get_closest_point(nav, at)
			if on.y < 1.4 and Vector2(on.x - x, on.z - z).length() < 0.35:
				points.append(at + Vector3.UP * EYE)
	var lines: Array = []
	var buckets := {}
	var bases := 0
	for i in points.size():
		for k in range(i + 1, points.size()):
			var far := points[i].distance_to(points[k])
			if far < 12.0:
				continue
			if space.intersect_ray(PhysicsRayQueryParameters3D.create(points[i], points[k], 1)).is_empty():
				var b := int(far / 10.0) * 10
				buckets[b] = buckets.get(b, 0) + 1
				if points[i].z * points[k].z < 0.0 and absf(points[i].z) > 36.0 and absf(points[k].z) > 36.0:
					bases += 1
				if far > 36.0:
					lines.append([far, points[i], points[k]])
	lines.sort_custom(func(a, b): return a[0] > b[0])
	print(points.size(), " points; open pairs by range: ", buckets, "; base to base: ", bases)
	var shown: Array = []
	for l in lines:     # one of each kind
		if shown.any(func(o): return (o[1].distance_to(l[1]) < 6.0 and o[2].distance_to(l[2]) < 6.0) or (o[1].distance_to(l[2]) < 6.0 and o[2].distance_to(l[1]) < 6.0)):
			continue
		shown.append(l)
		print("%.0f m  (%d, %d) %s  to  (%d, %d) %s" % [l[0], l[1].x, l[1].z, arena.exchange.place(l[1]), l[2].x, l[2].z, arena.exchange.place(l[2])])
		if shown.size() >= 24:
			break
	quit()

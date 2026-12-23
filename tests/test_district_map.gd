extends SceneTree
## The district as people and bots walk it: reachability, run times on the real controller, base gates, bank windows,
## shortcuts that follow the owner, symmetry, sightlines.
## godot --headless --path . --fixed-fps 128 --script tests/test_district_map.gd -- --map=District
const M := preload("res://movement.gd")
const Buildings := preload("res://buildings.gd")
const DT := 1.0 / 128.0
var checks := 0
var failed := 0
var game: Node
var arena: Node3D
var map: RID
var p: CharacterBody3D

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	call_deferred("run")

func long(path: PackedVector3Array) -> float:
	var sum := 0.0
	for i in range(1, path.size()):
		sum += Vector2(path[i].x - path[i - 1].x, path[i].z - path[i - 1].z).length()
	return sum

func route(from: Vector3, to: Vector3) -> PackedVector3Array:
	var path := NavigationServer3D.map_get_path(map, from, to, true)
	return path if path.size() > 1 and Vector2(path[-1].x - to.x, path[-1].z - to.z).length() < 0.8 else PackedVector3Array()

func ray(a: Vector3, b: Vector3) -> Dictionary:
	return arena.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(a, b, 1, [p.get_rid()]))

func tick(dir: Vector3) -> void:
	await physics_frame
	p._move_tick(DT, dir, 0.0, false)

## Runs the player's own controller along the route. Seconds, or -1 if it got stuck
func run_it(from: Vector3, to: Vector3) -> float:
	var path := route(from, to)
	if path.is_empty():
		return -1.0
	p.set_crouched(false)
	p.spawn_at(from, 0.0)
	for i in 8:
		await tick(Vector3.ZERO)
	var time := 0.0
	var i := 1
	while i < path.size():
		var way := (path[i] - p.global_position) * Vector3(1, 0, 1)
		if way.length() < 0.35:
			i += 1
			continue
		await tick(way.normalized())
		time += DT
		if time > 30.0:
			print("stuck at ", p.global_position, " heading for ", path[i])
			return -1.0
	return time

## Longest of so many ordinary frames, to hold a bake against
func calm(frames := 40) -> float:
	var worst := 0.0
	var last := Time.get_ticks_usec()
	for i in frames:
		await process_frame
		worst = maxf(worst, (Time.get_ticks_usec() - last) / 1000.0)
		last = Time.get_ticks_usec()
	return worst

func bake_done(before: int) -> float:
	var version := NavigationServer3D.map_get_iteration_id(map)
	var from := Time.get_ticks_usec()
	var worst := 0.0
	var last := Time.get_ticks_usec()
	while arena.nav_bakes == before and Time.get_ticks_usec() - from < 20000000:
		await process_frame
		worst = maxf(worst, (Time.get_ticks_usec() - last) / 1000.0)
		last = Time.get_ticks_usec()
	var took := (Time.get_ticks_usec() - from) / 1000.0
	while NavigationServer3D.map_get_iteration_id(map) == version and Time.get_ticks_usec() - from < 20000000:
		await process_frame
		worst = maxf(worst, (Time.get_ticks_usec() - last) / 1000.0)
		last = Time.get_ticks_usec()
	for k in 20:
		await physics_frame
	var ordinary: float = await calm()
	print("background bake: %.0f ms, longest frame from start until the new map is in use %.1f ms, longest ordinary frame %.1f ms" % [took, worst, ordinary])
	return worst - ordinary

func own(team: int) -> void:
	game.bank_state.owner = team
	game._new_round()

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	arena = current_scene
	for child in arena.get_children():
		if child.has_method("owner_team"):
			game = child
	check(game != null, "the district runs its own match")
	game.set_physics_process(false)
	p = game.player
	p.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
	map = arena.get_world_3d().navigation_map
	while NavigationServer3D.map_get_iteration_id(map) == 0:
		await physics_frame
	for i in 60:      # and the gate links join on the pass after that
		await physics_frame
	M.use("New")

	# --- everything can be reached, from both sides
	var consts: Dictionary = arena.exchange.get_script().get_script_constant_map()
	var places := {"bank": Vector3(5.2, 0, 1.0), "vault": Vector3(1.6, 0, 1.0), "blue plot": Vector3(-17.5, 0, 21.6), "red plot": Vector3(17.5, 0, -21.6)}
	for list in ["APPROACH", "INSIDE", "OUTSIDE"]:
		for i in consts[list].size():
			places["%s %d" % [list, i]] = consts[list][i][0]
			places["%s %d for red" % [list, i]] = -consts[list][i][0]
	for team in 2:
		var home: Vector3 = game.side(consts.HOME, team)
		for name in places:
			check(not route(home, places[name]).is_empty(), "%s from base %d" % [name, team])
		for i in consts.SPAWNS.size():
			check(not route(game.spawn_point(team, i), Vector3(5.2, 0, 1.0)).is_empty(), "spawn %d of team %d reaches the bank" % [i, team])
	# Three ways out of each base, none of them the only one
	for s in [1, -1]:
		for g in arena.exchange.gates():
			check(not route(g * s + Vector3(0, 0, 2 * s), Vector3(5.2, 0, 1.0)).is_empty(), "gate %s leads somewhere" % (g * s))
	# No dead ends: from every walkable spot outside there is a way to both plots
	var seen := 0
	var lost := 0
	for x in range(-33, 34, 3):
		for z in range(-34, 35, 3):
			var at := Vector3(x, 0, z)
			var on := NavigationServer3D.map_get_closest_point(map, at)
			if on.y > 1.4 or Vector2(on.x - x, on.z - z).length() > 0.2:
				continue
			seen += 1
			if route(at, places["blue plot"]).is_empty() or route(at, places["red plot"]).is_empty():
				lost += 1
				print("cut off: ", at)
	check(seen > 250 and lost == 0, "%d walkable spots, %d cut off" % [seen, lost])
	# Nobody walks into a base, not even their own
	check(route(Vector3(0, 0, 32), Vector3(0, 0, 42)).is_empty() and route(Vector3(0, 0, -32), Vector3(0, 0, -42)).is_empty(), "bots cannot path into a base")

	# --- both halves are the same thing turned round
	var odd := 0
	for b in arena.boxes:
		if not arena.boxes.any(func(o): return (o[0] * Vector3(-1, 1, -1)).distance_to(b[0]) < 0.02 and o[1].distance_to(b[1]) < 0.02):
			odd += 1
			print("no twin: ", b)
	check(odd == 0, "%d boxes without a twin" % odd)

	# --- sight from spawn to spawn
	var open := 0
	for i in consts.SPAWNS.size():
		for k in consts.SPAWNS.size():
			if ray(game.spawn_point(0, i) + Vector3.UP * 1.22, game.spawn_point(1, k) + Vector3.UP * 1.22).is_empty():
				open += 1
	check(open == 0, "%d spawn to spawn sightlines" % open)

	# --- the shortcut belongs to whoever held the bank when the round started
	var bank_mid := Vector3(-4.6, 0, 3.8)
	check(game.owner_team() == -1 and arena.exchange.bank.closed().size() == 2, "nobody's bank: both doors shut")
	var shut := long(route(Vector3(-4.6, 0, 9), bank_mid))
	for owner in [0, 1, -1]:
		var before: int = arena.nav_bakes
		var from := Time.get_ticks_usec()
		own(owner)
		print("new round call, owner %d: %.1f ms" % [owner, (Time.get_ticks_usec() - from) / 1000.0])
		for b in game.bots:
			b.set_physics_process(false)
		await bake_done(before)
		for side in 2:
			var s := 1.0 if side == 0 else -1.0
			var way := long(route(Vector3(-4.6, 0, 9) * s, bank_mid * s))
			var usable: bool = side == owner
			check(way < 6.5 if usable else way > shut - 0.5, "owner %d: door of %d, %.1f m round" % [owner, side, way])
			var hit := ray(Vector3(-4.6, 1.0, 9) * Vector3(s, 1, s), Vector3(-4.6, 1.0, 5) * Vector3(s, 1, s))
			check(hit.is_empty() == usable, "owner %d: shutter of %d is %s" % [owner, side, "up" if usable else "down"])
			check(arena.exchange.bank.shutters[side].leaf.visible != usable, "and looks it")
			# nobody inside the leaf when it closes
			for who in game.alive(0) + game.alive(1):
				check(who.global_position.distance_to(arena.exchange.bank.shutters[side].body.position) > 10.0, "nobody near a door that moves")
		for team in 2:
			check(not route(game.side(consts.HOME, team), Vector3(5.2, 0, 1.0)).is_empty(), "bank still reachable for %d" % team)

	# The bake alone, without nine people spawning in the same frame
	var bakes: int = arena.nav_bakes
	arena.rebake_navigation()
	var hitch: float = await bake_done(bakes)
	check(hitch < 8.0, "a background bake makes a frame %.1f ms longer than ordinary ones" % hitch)   # one 128 Hz tick

	# --- run times: real controller, pistol out, straight along the route
	p.frozen = false
	game.time = 10.0
	var from_base := Vector3(0, 0, 41)
	var times := {}
	for goal in [["own plot", Vector3(-15, 0, 22), 5.0, 7.0], ["bank", Vector3(6.6, 0, 0.6), 8.0, 10.5], ["enemy plot", Vector3(15, 0, -22), 13.0, 16.5]]:
		times[goal[0]] = await run_it(from_base, goal[1])
		check(times[goal[0]] > goal[2] and times[goal[0]] < goal[3], "%s takes %.1f s" % [goal[0], times[goal[0]]])
	var before: int = arena.nav_bakes
	own(0)
	await bake_done(before)
	p.frozen = false
	game.time = 10.0
	for b in game.bots:
		b.set_physics_process(false)
	times["bank through the shortcut"] = await run_it(from_base, Vector3(-4.6, 0, 4.4))
	check(times["bank through the shortcut"] > 0.0 and times["bank through the shortcut"] < times.bank, "the shortcut is quicker")
	for g in 3:   # each gate, and up the ramp, on foot
		times["gate %d to the bank" % g] = await run_it(arena.exchange.gates()[g] + Vector3(0, 0, 1.4), Vector3(6.6, 0, 0.6))
		check(times["gate %d to the bank" % g] > 0.0, "gate %d can be run" % g)
	times["garage dock"] = await run_it(Vector3(12, 0, 23), Vector3(18, 0.7, 17))
	check(p.global_position.y > 0.65 and p.global_position.y < 0.8, "up the ramp to the dock, feet at %.2f" % p.global_position.y)
	print("RUN TIMES (s, pistol): ", times)

	# --- the enemy base keeps you out, your own does not keep you in
	for g in arena.exchange.gates():
		p.spawn_at(-g + Vector3(0, 0, 2.0), 0.0)
		for i in 200:
			await tick(Vector3.FORWARD)
		check(p.global_position.z > -36.0, "their gate stops you, at z %.1f" % p.global_position.z)
		check(ray(-g + Vector3(0, 1, 2), -g + Vector3(0, 1, -2)).is_empty(), "but not a bullet")

	# --- a crouch jump gets you in at every bank window, for each preset
	for preset in ["New", "v22", "v14"]:
		M.use(preset)
		for w in [[Vector3(3.4, 0, 8.4), Vector3.FORWARD], [Vector3(-10.4, 0, 3.9), Vector3.RIGHT]]:
			for s in [1.0, -1.0]:
				var good := false
				var plain := false
				for crouch in [true, false]:
					for lead in [20, 30, 40, 50]:
						p.set_crouched(false)
						p.spawn_at(w[0] * s, 0.0)
						for i in 8:
							await tick(Vector3.ZERO)
						for i in lead:
							await tick(w[1] * s)
						p._jump_timer = M.BUFFER
						for i in 90:
							await tick(w[1] * s)
							if crouch and i == 12:
								p.set_crouched(true)
						if Buildings.in_bank(p.global_position):
							if crouch:
								good = true
							else:
								plain = true
							break
				check(good, "%s: crouch jump through the window at %s" % [preset, w[0] * s])
				check(not plain, "%s: standing up you do not fit through it" % preset)
	M.use("New")
	p.set_crouched(false)

	# --- nowhere to stand above 4 m (the net code's limit), and nothing to climb onto a roof with
	var high := 0
	for x in range(-33, 34, 2):
		for z in range(-35, 36, 2):
			var q := PhysicsShapeQueryParameters3D.new()
			var body := CapsuleShape3D.new()
			body.radius = 0.29
			body.height = 1.03
			q.shape = body
			q.collision_mask = 3
			for y in [2.95, 3.5, 4.2]:
				q.transform.origin = Vector3(x, y + 0.6, z)
				var under := ray(Vector3(x, y + 0.6, z), Vector3(x, y - 0.3, z))
				if under and under.position.y > 2.3 and arena.get_world_3d().direct_space_state.intersect_shape(q, 1).is_empty():
					high += 1
					print("standable roof at ", Vector3(x, y, z))
	check(high == 0, "%d places to stand on roofs" % high)
	print("DISTRICT MAP: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)

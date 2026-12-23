extends SceneTree
## Every grenade, thrown from the hand in the running game on the district: long, medium and short.
## Flight against the arc you see before throwing, then what each one does.
## godot --headless --path . --fixed-fps 128 --script tests/test_district_grenades.gd -- --map=District
const Grenade := preload("res://grenade.gd")
var checks := 0
var failed := 0
var game: Node
var p: CharacterBody3D
var w: Node

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	call_deferred("run")

func clear() -> void:
	for g in get_nodes_in_group("grenades") + get_nodes_in_group("smoke") + get_nodes_in_group("fire"):
		g.queue_free()
	for l in current_scene.get_children():
		if l is CanvasLayer:
			l.queue_free()
	await process_frame
	await physics_frame

## From the hand: hold, line up, release, arm swing, flight. Returns {arc end, landed, time, thrown}
func throw(kind: String, button: int, from: Vector3, yaw: float, pitch: float, until_effect := true) -> Dictionary:
	p.spawn_at(from, yaw)
	p._pitch = pitch
	w.nades.assign([kind])
	w.equip_nade(kind)
	await physics_frame
	w._hold_nade(false, false)
	w._hold_nade(button != 2, button != 1)
	if button == 3:
		w._hold_nade(true, true)
	check(w.primed == button, "%s primed %d" % [kind, button])
	w._plot()
	var arc: Vector3 = w._arc[-1]
	w._hold_nade(false, false)
	for i in 14:
		if w._throwing > 0.0:
			w._hold_nade(false, false)
	var out := get_nodes_in_group("grenades")
	check(out.size() == 1 and w.nades.is_empty(), "%s left the hand" % kind)
	if out.is_empty():
		return {}
	var g: Node3D = out[0]
	var last: Vector3 = g.position
	var time := 0.0
	while is_instance_valid(g) and g.is_in_group("grenades") and not g.is_queued_for_deletion() and time < 5.0:
		last = g.position
		await physics_frame
		time += 1.0 / 128.0
	if is_instance_valid(g) and not g.is_queued_for_deletion():
		last = g.position
	w._after = 0.0
	w.nade = ""
	w.equip("Pistol")
	return {"arc": arc, "end": last, "time": time, "far": Vector2(last.x - from.x, last.z - from.z).length(), "off": last.distance_to(arc)}

func enemy(i: int, at: Vector3) -> Node3D:
	var b: Node3D = game.bots.filter(func(o): return o.team == 1)[i]
	b.position = at
	b.health = 100
	b.blind = 0.0
	b.reset_physics_interpolation()
	return b

func whites() -> Array:
	return current_scene.get_children().filter(func(c): return c is CanvasLayer and c.layer == 5 and not c.is_queued_for_deletion())

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	for child in current_scene.get_children():
		if child.has_method("owner_team"):
			game = child
	p = game.player
	w = p._weapon
	game.set_physics_process(false)
	p.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
		b.position = Vector3(0, 0, -44)
	p.frozen = false
	game.time = 30.0
	await physics_frame

	# --- flight: down the long street, three strengths each
	print("thrown      metres   flight   off the arc")
	for kind in ["HE", "Flash", "Smoke", "Fire"]:
		var far: Array = []
		for b in [[1, "long"], [3, "medium"], [2, "short"]]:
			var r: Dictionary = await throw(kind, b[0], Vector3(8.35, 0, 27.4), 0.0, 0.12)
			print("%-6s %-7s %4.1f m  %4.2f s   %.2f m" % [kind, b[1], r.far, r.time, r.off])
			check(r.off < 0.35, "%s %s ends %.2f m from the arc" % [kind, b[1], r.off])
			far.append(r.far)
			await clear()
		check(far[0] > far[1] + 2.0 and far[1] > far[2] + 1.0, "%s: long, medium and short are three throws: %s" % [kind, far])
	# Bounced off a wall, still where the arc said
	for kind in ["HE", "Smoke"]:
		var r: Dictionary = await throw(kind, 1, Vector3(7.5, 0, 12.5), 0.9, 0.05)
		check(r.off < 0.35, "%s off the bank's wall ends %.2f m from the arc" % [kind, r.off])
		await clear()
	# On the move the throw takes your speed with it
	p.velocity = Vector3(0, 0, -4.5)
	w.nades.assign(["HE"])

	# --- HE: hurts near, less further out, nothing behind a wall, never your own crew, and tells you
	var spot := Vector3(8.0, 0.1, 17.0)
	var near := enemy(0, Vector3(8.0, 0, 15.6))
	var mid := enemy(1, Vector3(8.0, 0, 12.6))
	var walled := enemy(2, Vector3(3.0, 0, 17.0))      # inside the cafe, 5 m away
	var mate: Node3D = game.bots.filter(func(b): return b.team == 0)[0]
	mate.position = Vector3(8.6, 0, 16.0)
	mate.health = 100
	p.position = Vector3(8, 0, 34)
	w._hit_time = 0.0
	_burst("HE", spot)
	await physics_frame
	await physics_frame
	print("HE: 1.4 m %d, 4.4 m %d, behind a wall %d, own mate %d" % [100 - near.health, 100 - mid.health, 100 - walled.health, 100 - mate.health])
	check(near.health < 65 and near.health > 0, "HE hurts next to it: %d left" % near.health)
	check(mid.health < 100 and mid.health > near.health, "less further out: %d left" % mid.health)
	check(walled.health == 100, "a wall stops it")
	check(mate.health == 100, "your own are not hurt")
	check(w._hit_time > 0.0, "and you get a hit mark")
	near.health = 20
	near.record.armour = false
	var money: int = p.money
	_burst("HE", spot)
	await physics_frame
	await physics_frame
	check(near.health <= 0 and w._hit_kill and p.money > money, "a grenade kill pays and marks like any other")
	await clear()
	# Yours can hurt you
	p.health = 100
	p.position = Vector3(8, 0, 19)
	_burst("HE", spot)
	await physics_frame
	await physics_frame
	check(p.health < 100 and p.health > 0, "your own HE hurts you: %d left" % p.health)
	p.health = 100
	await clear()

	# --- flash: in front, behind, round a corner, through smoke
	var white := {}
	for look in [["looking at it", 0.0, Vector3(8, 1.2, 14)], ["back turned", PI, Vector3(8, 1.2, 14)], ["round a corner", 0.0, Vector3(2, 1.2, 12)]]:
		p.spawn_at(Vector3(8, 0, 22), look[1])
		await physics_frame
		_burst("Flash", look[2])
		await physics_frame
		await physics_frame
		var layers := whites()
		white[look[0]] = layers[0].get_child(0).modulate.a if not layers.is_empty() else 0.0
		await clear()
	print("flash, how white: ", white)
	check(white["looking at it"] > 0.9 and white["back turned"] == 0.0 and white["round a corner"] == 0.0, "flash blinds eyes that see it, and only those")
	var seer := enemy(3, Vector3(8, 0, 9))
	var hidden := enemy(1, Vector3(1, 0, 18))
	_burst("Flash", Vector3(8, 1.2, 14))
	await physics_frame
	await physics_frame
	check(seer.blind > 2.0 and hidden.blind <= 0.0, "enemies too: %.1f s, and %.1f s behind a wall" % [seer.blind, hidden.blind])
	p.spawn_at(Vector3(8, 0, 11), 0.0)
	check(not seer._can_see(Vector3(8, 1.2, 9), p.chest()), "a blind bot does not see you")
	seer.blind = 0.0
	check(seer._can_see(Vector3(8, 1.2, 9), p.chest()), "a bot that is over it does")
	await clear()

	# --- smoke: closes a street, both ways, for its time
	p.spawn_at(Vector3(8, 0, 22), 0.0)
	seer.position = Vector3(8, 0, 9)
	var a := Vector3(8, 1.2, 22)
	var b := Vector3(8, 1.2, 9)
	check(not Grenade.smoked(self, a, b), "clear before")
	_burst("Smoke", Vector3(8, 0.1, 15))
	for i in 128:
		await physics_frame
	await create_timer(0.8).timeout
	check(Grenade.smoked(self, a, b) and not seer._can_see(b, p.chest()), "smoke stands between you")
	check(not game._spots(seer.global_position), "and you cannot spot through it")
	var gap := 0
	for x in range(50, 111):     # the long street is 6 m wide, 5 to 11
		if x > 53 and x < 107 and not Grenade.smoked(self, Vector3(x * 0.1, 1.2, 22), Vector3(x * 0.1, 1.2, 9)):
			gap += 1
	print("smoke in the long street: %d of 53 straight lines past it still open" % gap)
	check(gap == 0, "one smoke closes the long street")
	await clear()

	# --- fire: on the ground where it lands, hurts who stands in it, not behind a wall, then goes out
	near = enemy(3, Vector3(8.5, 0, 15))
	walled = enemy(2, Vector3(4.2, 0, 18.4))
	_burst("Fire", Vector3(8.0, 1.0, 15), true)
	for i in 128:
		await physics_frame
	print("fire, first second: %d in it, %d through a wall" % [100 - near.health, 100 - walled.health])
	check(near.health <= 73 and near.health > 0, "fire burns: %d left after a second" % near.health)
	check(walled.health == 100, "not through a wall")
	check(get_nodes_in_group("fire").size() == 1, "still burning")
	for i in 128 * 6:
		await physics_frame
	check(get_nodes_in_group("fire").is_empty(), "out after its time")
	await clear()

	# --- it outlives whoever threw it: killed, and back as somebody new, his fire still burns
	var thrower: Node3D = game.bots.filter(func(o): return o.team == 1 and o.health > 0)[0]
	var g := Grenade.new()
	g.kind = "Fire"
	g.thrower = thrower
	g.game = game
	g.position = Vector3(8, 0.5, 15)
	current_scene.add_child(g)
	p.health = 100
	p.armor = 0
	p.spawn_at(Vector3(8.4, 0, 15), 0.0)
	for i in 60:
		await physics_frame
	var after_first: int = p.health
	game.bots.erase(thrower)
	thrower.queue_free()
	for i in 60:
		await physics_frame
	check(after_first < 100 and p.health < after_first, "a dead man's fire still burns: %d, then %d" % [after_first, p.health])
	await clear()

	# --- bots throw them too: from their posts round the bank, at what the match aims for, for both crews
	var consts: Dictionary = game.arena.exchange.get_script().get_script_constant_map()
	for team in 2:
		var tosser: Node3D = game.bots.filter(func(o): return o.team == team and o.health > 0)[0]
		for kind in ["Smoke", "Flash", "HE", "Fire"]:
			var from := 0
			for post in consts.APPROACH:
				tosser.position = game.side(post[0], team)
				for one in consts.AIMS[kind]:
					var aim: Vector3 = one * Vector3(1, 1 if team == 0 else -1, 1)
					tosser.record.nades = [kind]
					if tosser.position.distance_to(game.side(aim, team)) > 4.5 and tosser.toss(kind, game.side(aim, team)):
						from += 1
						break
			print("crew %d can throw %s from %d of 5 posts" % [team, kind, from])
			check(from >= 2, "crew %d throws %s from %d posts" % [team, kind, from])
			await clear()
	print("DISTRICT GRENADES: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)

func _burst(kind: String, at: Vector3, live := false) -> void:
	var g := Grenade.new()
	g.kind = kind
	g.thrower = p
	g.game = game
	g.position = at
	current_scene.add_child(g)
	if not live:
		g._explode()

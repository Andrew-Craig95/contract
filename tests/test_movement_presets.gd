extends SceneTree
## The three movement presets on a real controller at 128 Hz, on an empty platform above the map:
## jump height, airtime, ground covered per hop, crouch easing, landing dip, ledge catch.
## godot --headless --path . --fixed-fps 128 --script tests/test_movement_presets.gd -- --map=Exchange
const M := preload("res://movement.gd")
const DT := 1.0 / 128.0
const TOP := Vector3(0, 60, 0)
var p: CharacterBody3D
var checks := 0
var failed := 0

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	call_deferred("run")

func tick(dir: Vector3) -> void:
	await physics_frame
	p._move_tick(DT, dir, 0.0, false)

func block(at: Vector3, size: Vector3) -> StaticBody3D:
	var body := StaticBody3D.new()
	var col := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = size
	col.shape = box
	body.add_child(col)
	body.position = at
	current_scene.add_child(body)
	return body

func settle(at := TOP) -> void:
	p.set_crouched(false)
	p.spawn_at(at, 0.0)
	for i in 24:
		await tick(Vector3.ZERO)

## Best possible air strafe: always at the angle that adds the most
func ideal(v: Vector3, speed: float, side: float, load: float) -> Vector3:
	var flat := M.horizontal(v)
	var cap := M.AIR_CAP * (speed / (250.0 * M.U) if M.BY_GUN else load)
	var along := maxf(0.0, cap - M.AIR_ACCEL * speed * DT)
	return flat.normalized().rotated(Vector3.UP, side * acos(clampf(along / flat.length(), 0.0, 1.0)))

## A hop chain. how: "none" = only W, "ideal" = perfect, "human" = A or D held with a steady mouse turn, changing side each hop.
## Returns [metres per hop once up to speed, u/s then, hops until 97% of that]
func chain(how: String, hops := 12) -> Array:
	await settle(TOP + Vector3(-70, 0, 0))
	for i in 110:
		await tick(Vector3.RIGHT)
	var limit: float = p._weapon.top_speed() * p._load() * M.U
	var from := p.global_position
	var lengths: Array = []
	var speeds: Array = []
	var side := 1.0
	var view := 0.0
	p._jump_timer = M.BUFFER
	var n := 0
	var air := 0
	while n < hops:
		var way := Vector3.RIGHT
		if how == "ideal":
			way = ideal(p.velocity, limit, 1.0 if air % 16 < 8 else -1.0, p._load())
		elif how == "human" and not p.is_on_floor():
			view += side * deg_to_rad(75.0) * DT     # an easy, steady turn: 39 degrees a hop
			way = Vector3.RIGHT.rotated(Vector3.UP, view + side * PI / 2.0)
		var was := p.is_on_floor()
		await tick(way)
		air += 1
		if not was and p.is_on_floor():
			lengths.append(Vector2(p.global_position.x - from.x, p.global_position.z - from.z).length())
			speeds.append(M.horizontal(p.velocity).length() / M.U)
			from = p.global_position
			n += 1
			side = -side
			air = 0
			p._jump_timer = M.BUFFER
			if how == "human":
				view = atan2(-p.velocity.z, p.velocity.x)
	var best: float = lengths[-1]
	var until := 0
	while until < speeds.size() and speeds[until] < 0.97 * speeds[-1]:
		until += 1
	return [best, speeds[-1], until + 1]

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var game: Node
	for n in current_scene.get_children():
		if n.has_method("is_economic") and n.is_economic():
			game = n
	game.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
	p = game.player
	p.set_physics_process(false)
	p.frozen = false
	game.time = 10.0
	block(TOP + Vector3.DOWN * 0.5, Vector3(400, 1, 400))
	var expect := {"New": [0.72, 0.80, 0.50, 0.54], "v22": [0.83, 0.99, 0.66, 0.72], "v14": [0.72, 0.80, 0.50, 0.54]}
	var far := {}
	for preset in ["New", "v22", "v14"]:
		M.use(preset)
		await settle()
		for i in 100:
			await tick(Vector3.RIGHT)
		var base := p.global_position.y
		var run_speed := M.horizontal(p.velocity).length()
		var top := base
		var ticks := 0
		p._jump_timer = M.BUFFER
		await tick(Vector3.RIGHT)
		ticks = 1
		var given := M.horizontal(p.velocity).length() - run_speed
		while not p.is_on_floor() and ticks < 200:
			await tick(Vector3.RIGHT)
			top = maxf(top, p.global_position.y)
			ticks += 1
		var height := top - base
		var airtime := ticks * DT
		check(height > expect[preset][0] and height < expect[preset][1], "%s jump height %.3f" % [preset, height])
		check(airtime > expect[preset][2] and airtime < expect[preset][3], "%s airtime %.3f" % [preset, airtime])
		check(absf(given) < 0.03 if preset != "v14" else given > 0.5, "%s speed given by a jump: %.3f m/s" % [preset, given])
		print("%s: jump %.3f m (%.0f u), airtime %.3f s, speed handed over by the jump %+.0f u/s" % [preset, height, height / M.U, airtime, given / M.U])
		for gun in ["Pistol", "AK"]:
			if gun == "AK":
				p._weapon.take("AK", 30, 90)
				p._weapon._cooldown = 0.0
			for how in ["none", "human", "ideal"]:
				var got: Array = await chain(how)
				far["%s %s %s" % [preset, gun, how]] = got
				print("   %-6s %-5s  %.2f m per hop at %d u/s, reached after %d hops" % [gun, how, got[0], got[1], got[2]])
		p._weapon.restock(true)
		# Ledge catch: a 1.06 m box is out of reach of either jump alone
		var box := block(TOP + Vector3(6, 0.53, 0), Vector3(4, 1.06, 4))
		await settle(TOP + Vector3(1.5, 0, 0))
		for i in 44:   # so that the jump reaches the box near its top
			await tick(Vector3.RIGHT)
		p._jump_timer = M.BUFFER
		for i in 110:
			await tick(Vector3.RIGHT)
		var up := p.global_position.y - TOP.y > 1.0
		check(up == M.LEDGE, "%s ledge catch: feet at %.2f" % [preset, p.global_position.y - TOP.y])
		box.queue_free()
		# How long the view takes into a crouch
		await settle()
		p.set_crouched(true)
		var low: float = p.CROUCH_EYE
		var time := 0.0
		p._process(0.001)
		while p._eye > low + 0.001 and time < 0.5:
			p._process(0.001)
			time += 0.001
		check(absf(time - M.EYE_TIME) < 0.006, "%s crouch view takes %.3f s" % [preset, time])
		print("   crouch view %.0f ms, ledge catch %s" % [time * 1000.0, "yes" if up else "no"])
		p.set_crouched(false)
		# Landing dip
		await settle()
		p._jump_timer = M.BUFFER
		await tick(Vector3.ZERO)
		while not p.is_on_floor():
			await tick(Vector3.ZERO)
		check(absf(p._sink - M.DIP) < 0.004, "%s landing dip %.3f" % [preset, p._sink])
	check(far["New Pistol none"][0] < far["New Pistol ideal"][0] * 0.75, "New: hopping without strafing gains nothing")
	check(far["New Pistol ideal"][0] > 3.4, "New: a well strafed chain beats v14's 3.4 m a hop")
	check(far["New AK ideal"][0] > 3.4, "New: also with a rifle in hand")
	check(far["New Pistol human"][0] > 3.4, "New: an ordinary steady strafe gets there too")
	M.use("nonsense")
	check(M.preset == "New", "unknown preset falls back to New")
	print("MOVEMENT PRESETS: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)

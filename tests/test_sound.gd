extends SceneTree
## Where a sound seems to come from, how far, and how dull. The same function decides for you and for bots.
## godot --headless --path . --script tests/test_sound.gd -- --map=District
const Ears := preload("res://noise.gd")
var checks := 0
var failed := 0
var game: Node
var n: Node

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	for child in current_scene.get_children():
		if child.has_method("is_economic"):
			game = child
	game.set_physics_process(false)
	game.player.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
	for i in 60:
		await physics_frame
	n = game.noise
	var ear := Vector3(8, 1.2, 24)          # in the long street
	var cases := [
		["down the street", Vector3(8, 0.5, 12), 40.0, "clear"],
		["just round the cafe's corner", Vector3(3.0, 0.5, 13.0), 40.0, "round"],
		["inside the cafe, back room", Vector3(0.0, 0.5, 23.4), 40.0, "round"],
		["other side of the cafe", Vector3(-6, 0.5, 21), 60.0, "round"],
		["behind the tenement", Vector3(30, 0.5, 22), 60.0, ""],
	]
	var last := 1.1
	for c in cases:
		var r: Dictionary = n.reaches(ear, c[1], c[2])
		var direct := ear.distance_to(c[1])
		if r.is_empty():
			print("%-32s direct %4.1f m: not heard" % [c[0], direct])
			check(false, c[0])
			continue
		var turn := rad_to_deg((r.from - ear).angle_to(c[1] - ear))
		print("%-32s direct %4.1f m, heard from %4.1f m, %3.0f degrees off, treble %.2f, %s, bus %s" % [c[0], direct, r.far, turn, r.treble, r.how, Ears.ear_bus(r.treble)])
		check(c[3] == "" or r.how == c[3], "%s: %s" % [c[0], r.how])
		check(r.far >= direct - 0.01, "never nearer than it is")
		check(absf(r.from.distance_to(ear) - r.far) < 0.05, "placed at the distance it travelled")
		if c[3] != "":
			last = r.treble
	# The seeming direction is an opening you can see
	var r: Dictionary = n.reaches(ear, Vector3(3.0, 0.5, 13.0), 40.0)
	check((r.from - ear).normalized().dot(Vector3(0, 0, -1)) > 0.9, "round the corner: it comes from down the street, not out of the wall")
	# Longer detours are duller, through solid wall is the dullest
	var trebles: Array = Ears.ROUND.map(func(s): return s[1])
	var sorted := trebles.duplicate()
	sorted.sort()
	sorted.reverse()
	check(trebles == sorted and Ears.SOLID < trebles[-1], "graded: %s, wall %.2f" % [trebles, Ears.SOLID])
	var solid: Dictionary = n.reaches(Vector3(-24.2, 1.2, 0.0), Vector3(-28.8, 0.5, 0.0), 20.0)
	print("through a solid house: ", solid)
	check(not solid.is_empty() and solid.how == "solid" and Ears.ear_bus(solid.treble) in ["Ear1200", "Ear1700"], "through solid wall is the dullest bus")
	# Reach still counts, along the way it travels
	check(n.reaches(ear, Vector3(30, 0.5, 22), 20.0).is_empty(), "steps behind the tenement are out of reach")
	# Into a base and out of it, although the gates are one way for feet
	var out: Dictionary = n.reaches(Vector3(-7, 1.2, 40), Vector3(-7, 0.5, 31), 40.0)
	var back: Dictionary = n.reaches(Vector3(-7, 1.2, 31), Vector3(-7, 0.5, 40), 40.0)
	check(not out.is_empty() and not back.is_empty() and out.how == "round" and back.how == "round" and absf(out.far - back.far) < 2.5, "through a gate both ways: %.1f and %.1f m" % [out.get("far", 0), back.get("far", 0)])
	# Behind and below
	var ahead := Vector3.FORWARD
	var steps: Array = []
	for angle in [0, 90, 120, 150, 180]:
		steps.append(snappedf(Ears.facing(ahead.rotated(Vector3.UP, deg_to_rad(angle)), ahead), 0.01))
	print("treble left at 0, 90, 120, 150, 180 degrees: ", steps)
	for i in 4:
		check(steps[i + 1] < steps[i], "duller the further behind")
	var low := Ears.facing(Vector3(0, -0.7, -0.7), ahead)
	var high := Ears.facing(Vector3(0, 0.7, -0.7), ahead)
	check(low < high and high < 1.0, "below %.2f is duller than above %.2f" % [low, high])
	# Every bus it can name exists
	for t in range(1, 101):
		var bus: String = Ears.ear_bus(t / 100.0)
		if bus != "" and AudioServer.get_bus_index(bus) < 0:
			check(false, "bus " + bus)
	# Bots hear exactly what you would hear standing there
	var bot: Node3D = game.bots.filter(func(b): return b.team == 1)[0]
	var same := 0
	var rng := RandomNumberGenerator.new()
	rng.seed = 5
	var heard := 0
	for i in 120:
		var at := Vector3(rng.randf_range(-20, 20), 0, rng.randf_range(-25, 25))
		var from := Vector3(rng.randf_range(-20, 20), 0.5, rng.randf_range(-25, 25))
		bot.position = at
		bot._heard_time = 0.0
		bot._target = null
		n.make("step", game.player.step_sound(from), game.player, from)
		var you: bool = not n.reaches(at + Vector3.UP * 1.2, from, n.REACH.step).is_empty()
		same += int(you == (bot._heard_time > 0.0))
		heard += int(you)
	check(same == 120 and heard > 5 and heard < 115, "bots and players agree on %d of 120 steps, %d heard" % [same, heard])
	# What it costs
	var t0 := Time.get_ticks_usec()
	for i in 500:
		n.reaches(ear, Vector3(-6, 0.5, 21), 60.0)
	print("one sound round a corner costs %.0f microseconds here" % ((Time.get_ticks_usec() - t0) / 500.0))
	print("SOUND: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)

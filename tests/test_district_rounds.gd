extends SceneTree
## Lets the mode run by itself with a passive player, to catch script errors, stuck bots and rounds that never end.
## Not a balance test: it says nothing about how the mode plays.
## The clock starts 70 s in, so that two rounds with their last waves and endings fit in about a minute; --full plays one whole.
## godot --headless --path . --fixed-fps 128 --script tests/test_district_rounds.gd -- --map=District [--full]
var game: Node
var last := -1
var rounds := 0
var done := false
var failed := 0
var captures := 0
var was := -1
var stuck := {}
var highest := 0.0
var in_base := 0
var thrown := {}
var began := 0
var frames := 0
var full := "--full" in OS.get_cmdline_user_args()

func _initialize() -> void:
	change_scene_to_file("res://main.tscn")
	began = Time.get_ticks_msec()

func _process(_delta: float) -> bool:
	if done:
		return false
	if game == null:
		if current_scene:
			for child in current_scene.get_children():
				if child.has_method("owner_team"):
					game = child
		return false
	frames += 1
	if game.time < -0.5:
		game.time = -0.5
	if not full and game.time > 0.1 and game.time < 60.0:
		game.time = 70.0
		game.ready_in = [84.0, 84.0]
	if game.owner_team() != was:
		was = game.owner_team()
		captures += int(was >= 0)
	for g in get_nodes_in_group("grenades"):
		if not g.has_meta("seen"):
			g.set_meta("seen", true)
			thrown[g.kind] = thrown.get(g.kind, 0) + 1
	if game.time > 5.0 and game.over <= 0.0 and frames % 64 == 0:
		for b in game.bots:
			if b.health <= 0:
				continue
			highest = maxf(highest, b.position.y)
			var enemy_side: float = -b.position.z if b.team == 0 else b.position.z
			in_base += int(enemy_side > 36.0)
			# Wants to be somewhere else, sees nobody, and has not moved for five seconds
			var job: Dictionary = game.jobs[b.team].get(b, {})
			var key: String = b.record.name
			var s: Array = stuck.get(key, [b.position, 0.0])
			if b.position.distance_to(s[0]) > 0.4 or b._target != null or b._heard_time > 0.0 or job.is_empty() or b.position.distance_to(job.pos) < 1.2:
				stuck[key] = [b.position, 0.0]
			else:
				s[1] += 0.5
				if s[1] >= 5.0:
					failed += 1
					push_error("%s stuck at %s, wants %s" % [key, b.position, job.pos])
					s[1] = 0.0
				stuck[key] = s
	if game.over > 0.0 and last != game.rounds:
		last = game.rounds
		rounds += 1
		print("round %d ended after %.0f s: %s" % [game.rounds, game.time, game.summary])
	if rounds >= (1 if full else 2) or Time.get_ticks_msec() - began > 85000:
		done = true
		call_deferred("finish")
	return false

func finish() -> void:
	print("captures %d, thrown %s, highest feet %.2f m, seen inside the enemy base %d times" % [captures, thrown, highest, in_base])
	if rounds < (1 if full else 2) or captures < 1 or in_base > 0 or highest > 0.9:
		failed += 1
	print("DISTRICT ROUNDS: ", "PASS" if failed == 0 else "FAIL", ", ", rounds, " rounds")
	current_scene.queue_free()
	await process_frame
	await process_frame
	quit(1 if failed else 0)

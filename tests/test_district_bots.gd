extends SceneTree
## Bots take the bank, hold it, and take it back, each crew against an empty bank (the other crew is parked), and their
## feet follow the ramp. Says nothing about how well they fight.
## godot --headless --path . --fixed-fps 128 --script tests/test_district_bots.gd -- --map=District
const Buildings := preload("res://buildings.gd")
var checks := 0
var failed := 0
var game: Node

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	call_deferred("run")

func crew(t: int) -> Array:
	return game.bots.filter(func(b): return b.team == t and b.health > 0)

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	for child in current_scene.get_children():
		if child.has_method("owner_team"):
			game = child
	for i in 40:
		await physics_frame
	for team in 2:
		game.bank_state.owner = 1 - team       # theirs, and they are not home
		game._new_round()
		game.player.set_physics_process(false)
		await process_frame
		await process_frame
		game.time = -0.05
		for i in 20:
			await physics_frame
		game.player.position = game.side(Vector3(30, 0, 44), 0)
		for b in crew(1 - team):
			b.set_physics_process(false)
			b.position = game.side(Vector3(-30, 0, 44), 1 - team)
		var started: float = game.time
		while game.owner_team() != team and game.time < 80.0:
			await physics_frame
		var taken: float = game.time
		check(game.owner_team() == team, "crew %d takes it back" % team)
		var inside := 0
		var ways := {}
		while game.time < taken + 14.0:
			await physics_frame
		var out := 0
		for b in crew(team):
			var at: Vector3 = b.position
			inside += int(Buildings.in_bank(at))
			out += int(not Buildings.in_bank(at) and at.length() < 24.0)
			var job: Dictionary = game.jobs[team].get(b, {})
			check(not job.is_empty() and at.distance_to(job.pos) < 1.6, "%s is at his post: %s, wants %s" % [b.record.name, at, job.get("pos")])
		print("crew %d: bank taken %.0f s into the round, then %d hold inside and %d outside" % [team, taken, inside, out])
		check(inside >= 3 and inside + out == crew(team).size(), "three inside, the rest on the way in")
	# Feet on the ramp and the dock, both halves
	var b: Node3D = crew(0)[0]
	for s in [1.0, -1.0]:
		for spot in [[Vector3(18, 0, 24.4), 0.0], [Vector3(18, 0, 22.5), 0.35], [Vector3(18, 0, 21.0), 0.63], [Vector3(18, 0, 17), 0.7], [Vector3(14, 0, 17), 0.0]]:
			b.position = Vector3(spot[0].x * s, maxf(spot[1] - 0.1, 0.0), spot[0].z * s)
			for i in 40:
				b._stand()
			check(absf(b.position.y - spot[1]) < 0.06, "feet at %.2f on %s" % [b.position.y, spot[0] * s])
	print("DISTRICT BOTS: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)

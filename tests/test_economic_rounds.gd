extends SceneTree
## Runs ordinary game physics with a passive human slot and bots. Not a balance benchmark.
const Rules := preload("res://economic_rules.gd")
var game: Node
var finished := 0
var last_round := 0
var steps := 0
var checked_score := false
var finishing := false

func _initialize() -> void:
	change_scene_to_file("res://main.tscn")

func _process(_delta: float) -> bool:
	if finishing:
		return false
	if game == null and current_scene != null:
		for child in current_scene.get_children():
			if child.has_method("is_economic") and child.is_economic():
				game = child
				break
	if game == null:
		return false
	if game.time < -1.0:
		game.time = -1.0
	if game.time >= 0.0:
		var total: int = game.banked[0] + game.banked[1]
		for bag in game.bags:
			total += bag.amount
		if not game.reserve_open:
			total += Rules.RESERVE
		if total != Rules.MAP_CASH:
			push_error("Cash invariant broken: %d" % total)
			quit(1)
			return true
	if game.over > 0.0 and last_round != game.rounds:
		last_round = game.rounds
		finished += 1
		checked_score = checked_score or game.banked[0] + game.banked[1] > 0
		print("Round ", game.rounds, " | live=", snappedf(game.time,0.1), "s | ", game.banked, " | ", game.summary, " | ", game.settlement)
		if finished == 3:
			print("ROUND SMOKE: three completed rounds; money conservation checked every live frame")
			finishing = true
			call_deferred("finish", checked_score)
			return false
	steps += 1
	if steps > 65000:
		push_error("Round smoke exceeded 65,000 frames")
		quit(1)
		return true
	return false

func finish(success: bool) -> void:
	current_scene.process_mode = Node.PROCESS_MODE_DISABLED
	current_scene.queue_free()
	game = null
	await process_frame
	await process_frame
	quit(0 if success else 1)

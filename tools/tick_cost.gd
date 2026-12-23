extends SceneTree
## CPU time of the match itself, bots fighting, nothing drawn. For comparing maps and versions on one machine only.
## godot --headless --path . --fixed-fps 128 --script tools/tick_cost.gd -- --map=District
var game: Node
var n := 0
var from := 0
var worst := 0.0
var last := 0
func _initialize() -> void:
	change_scene_to_file("res://main.tscn")
func _process(_d: float) -> bool:
	if game == null:
		if current_scene:
			for c in current_scene.get_children():
				if c.has_method("is_economic"):
					game = c
		return false
	if game.time < -0.5:
		game.time = -0.5
	if game.time < 12.0:
		from = Time.get_ticks_usec()
		last = from
		return false
	n += 1
	worst = maxf(worst, (Time.get_ticks_usec() - last) / 1000.0)
	last = Time.get_ticks_usec()
	if n == 3000:
		print("%s: %.2f ms a tick on average, worst %.1f ms" % [game.arena.map_name, (Time.get_ticks_usec() - from) / 3000.0 / 1000.0, worst])
		quit()
	return false

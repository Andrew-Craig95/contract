extends SceneTree
## Renders the district in the real game, HUD included. Needs a display and Vulkan (software will do):
##   xvfb-run -s "-screen 0 2560x1440x24" godot --path . --resolution 2560x1440 -s tools/screenshots.gd -- --map=District --no-warmup --out=/tmp/shots [--only=name,name] [--fast] [--bounce]
## Prints draw calls and object counts per view.
const VIEWS := {   # position, look at, [owner, hud]
	"01_base_exit": [Vector3(-0.5, 0, 40.5), Vector3(-3.0, 1.2, 30), -1],
	"02_yard_west": [Vector3(-18, 0, 34), Vector3(-16, 1.0, 20), -1],
	"03_plot": [Vector3(-22.8, 0, 25), Vector3(-10, 0.8, 15), 0],
	"04_alley": [Vector3(-7.4, 0, 27.6), Vector3(-6.2, 1.0, 14), 0],
	"05_cafe": [Vector3(-2.5, 0, 21), Vector3(2.2, 1.2, 14), 1],
	"06_long_street": [Vector3(8.6, 0, 30.5), Vector3(9.2, 1.0, 0), 1],
	"07_garage": [Vector3(12.4, 0, 25.6), Vector3(18, 1.0, 17), -1],
	"08_south_street": [Vector3(24, 0, 12.8), Vector3(0, 1.4, 9), 0],
	"09_bank_blue": [Vector3(-13.2, 0, 7.6), Vector3(-6, 1.6, 0), 0],
	"10_bank_red": [Vector3(6.6, 0, 12.6), Vector3(0, 1.8, 2), 1],
	"11_bank_shortcut": [Vector3(-6.0, 0, 11.5), Vector3(-4.2, 1.2, 5), 0],
	"12_bank_shut": [Vector3(6.0, 0, -11.5), Vector3(4.2, 1.2, -5), 0],
	"13_lobby_blue": [Vector3(-6.8, 0, 4.6), Vector3(3, 1.0, 3.2), 0],
	"14_lobby_red": [Vector3(6.9, 0, 2.6), Vector3(3.2, 1.0, -5), 1],
	"15_vault": [Vector3(1.6, 0, 3.0), Vector3(-1.0, 0.9, -1), 1],
	"16_arcade": [Vector3(21, 0, 3.6), Vector3(15, 1.0, -1), -1],
	"17_west_street": [Vector3(-11, 0, 7.6), Vector3(-10.4, 1.2, -10), 1],
	"18_outer_lane": [Vector3(30.5, 0, 33), Vector3(30.6, 1.0, 0), -1],
	"19_square": [Vector3(27, 0, 8), Vector3(14, 1.2, 13), 0],
	"20_enemy_gate": [Vector3(1.0, 0, -29.5), Vector3(1.75, 1.3, -36), 1],
	"21_across_map": [Vector3(-26, 0, 12.5), Vector3(0, 3.5, 0), 1],
	"22_back_alley": [Vector3(-23.4, 0, 6.6), Vector3(-23.4, 1.2, -8), -1],
}
var game: Node
var out := "/tmp/shots"
var only: PackedStringArray = []
var fast := false
var verbose := false
var bounce := false    # takes minutes a frame without a graphics card
var shadow_size := 0
var settle := 3         # frames before a picture, 24 with --bounce so that the light arrives

## Software rendering: everything but the picture itself goes at a sixteenth of the pixels, with small shadows.
## The picture has the game's own defaults: full resolution, 4x edge smoothing, High shadows
func cheap(on: bool) -> void:
	root.scaling_3d_scale = 0.25 if on else 1.0
	root.msaa_3d = Viewport.MSAA_DISABLED if on or fast else Viewport.MSAA_4X
	var wanted_size := 1024 if on or fast else 8192
	if wanted_size != shadow_size:
		shadow_size = wanted_size
		RenderingServer.directional_shadow_atlas_set_size(wanted_size, true)

func _initialize() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--out="):
			out = arg.trim_prefix("--out=")
		elif arg == "--bounce":
			bounce = true
		elif arg == "--verbose":
			verbose = true
		elif arg == "--fast":
			fast = true
		elif arg.begins_with("--only="):
			only = arg.trim_prefix("--only=").split(",")
	DirAccess.make_dir_recursive_absolute(out)
	if bounce:
		settle = 24
	call_deferred("run")

func wanted(name: String) -> bool:
	if only.is_empty():
		return true
	for o in only:
		if name.begins_with(o):
			return true
	return false

func snap(name: String, frames := 5) -> void:
	var clock := Time.get_ticks_msec()
	cheap(true)
	for i in mini(frames, 3) if fast else frames:
		await process_frame
		if verbose:
			print("   frame %d, a frame every %.1f s" % [i, (Time.get_ticks_msec() - clock) / 1000.0 / (i + 1)])
	cheap(false)
	await process_frame
	await process_frame
	await RenderingServer.frame_post_draw
	root.get_texture().get_image().save_jpg("%s/%s.jpg" % [out, name], 0.9)
	print("(%.1f s a frame)" % ((Time.get_ticks_msec() - clock) / 1000.0 / maxi(1, mini(frames, 3) if fast else frames)))
	print("%s: %d draw calls, %d objects, %d primitives, %d nodes" % [name, RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME),
		RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME), RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME),
		Performance.get_monitor(Performance.OBJECT_NODE_COUNT)])

func look(from: Vector3, to: Vector3) -> void:
	var p: CharacterBody3D = game.player
	p.spawn_at(from, 0.0)
	var way := (to - (from + Vector3.UP * 1.22)).normalized()
	p._yaw = atan2(-way.x, -way.z)
	p._pitch = asin(way.y)

func own(team: int) -> void:
	game.bank_state.owner = team
	game.shortcut_owner = team
	game.arena.exchange.bank.show_owner(team)
	game.arena.exchange.bank.set_shortcuts(team)

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	cheap(true)
	for child in current_scene.get_children():
		if child.has_method("is_economic"):
			game = child
	game.set_physics_process(false)
	game.player.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
		b._anim.advance(0.1)
	if not bounce:     # the settings' own "Bounced light: Off"
		game.player._settings.put("bounce", "Off")
	if fast:     # layout check only: no bounced light, small shadows
		game.arena.environment.sdfgi_enabled = false
		game.arena.environment.ssao_enabled = false
		game.arena.environment.ambient_light_energy = 0.9
		RenderingServer.directional_shadow_atlas_set_size(1024, true)
		root.msaa_3d = Viewport.MSAA_DISABLED
	print("loaded after %.0f s" % (Time.get_ticks_msec() / 1000.0))
	for i in 6:      # past the warm-up cover, and long enough for the bounced light to settle
		await create_timer(0.35).timeout
	game.time = 47.0
	game.player.frozen = false
	game.player._weapon.take("AK", 30, 90)
	game.player._weapon.nades.assign(["HE", "Flash", "Smoke", "Fire"])
	game.player.armor = 100
	for b in game.bots:     # one friend and one enemy in view here and there
		b.position = Vector3(0, -50, 0)
	for name in VIEWS:
		if not wanted(name):
			continue
		var v: Array = VIEWS[name]
		own(v[2])
		look(v[0], v[1])
		var way: Vector3 = (v[1] - v[0]) * Vector3(1, 0, 1)
		var at := NavigationServer3D.map_get_closest_point(game.arena.get_world_3d().navigation_map, v[0] + way * 0.62 + way.normalized().cross(Vector3.UP) * 1.2)
		var enemy: Node3D = game.bots.filter(func(b): return b.team == 1)[0]
		enemy.position = at * Vector3(1, 0, 1)
		enemy.rotation.y = atan2(-way.x, -way.z)
		enemy.reset_physics_interpolation()
		await snap(name, 2 if fast else settle)
		settle = 6 if bounce else 3
	if wanted("hud"):
		await hud()
	quit()

## The HUD in each state it can be in
func hud() -> void:
	var enemy: Node3D = game.bots.filter(func(b): return b.team == 1)[0]
	var mates: Array = game.bots.filter(func(b): return b.team == 0)
	own(1)
	look(Vector3(-6.6, 0, 3.8), Vector3(-1.0, 1.0, 3.0))
	enemy.position = Vector3(0, -50, 0)
	game.inside = [2, 0]
	game.bank_state.side = 0
	game.bank_state.progress = 5.2
	game.pops.append({"text": "+$450", "left": 1.2, "pay": 450})
	game._log_kill(game.player, enemy)
	game.player._weapon._hit_time = 5.0
	game.player._weapon._hit_kill = true
	await snap("hud_1_capturing", 4)
	game.inside = [2, 1]
	game.bank_state.contested = true
	enemy.position = Vector3(1.0, 0, 3.2)
	enemy.reset_physics_interpolation()
	await snap("hud_2_contested", 6)
	game.bank_state.contested = false
	game.player._weapon._hit_time = 0.0
	mates[0].position = Vector3(-10.5, 0, 6.0)
	mates[0].rotation.y = 0.6
	mates[0].reset_physics_interpolation()
	game.player.damage(1000, "chest", enemy)
	game.watching = mates[0]
	game.player.money = 3150
	game.returning[0].left = 6.4
	game.returning[0].all = 15.0
	await create_timer(0.6).timeout
	await snap("hud_3_dead", 40)
	game.returning.clear()
	game.time = 138.0
	await snap("hud_4_dead_for_good", 6)
	game.player.revive()
	look(Vector3(-11, 0, 8), Vector3(-2, 1.8, 0))
	own(0)
	game.bank_state.progress = 0.0
	game.time = 154.0
	game.overtime = 4.0
	game.inside = [2, 1]
	await snap("hud_5_overtime", 8)
	game._end(0, "HELD THROUGH OVERTIME")
	await snap("hud_6_round_won", 6)
	game.over = 0.0
	game._end(1, "HELD THE BANK")
	own(1)
	await snap("hud_7_round_lost", 6)
	game._new_round()
	game.time = -9.0
	await snap("hud_8_before_round", 10)
	var hud_node: Control = game.find_children("*", "Control", true, false).filter(func(c): return c.has_method("_scoreboard"))[0]
	hud_node.draw.connect(hud_node._scoreboard)
	await snap("hud_9_tab", 6)

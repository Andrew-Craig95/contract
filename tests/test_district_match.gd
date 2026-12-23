extends SceneTree
## The building mode in the live scene: capture, contest, overtime, waves, fees, shop, owner carried over, presets.
## godot --headless --path . --fixed-fps 128 --script tests/test_district_match.gd -- --map=District
const R := preload("res://district_rules.gd")
const M := preload("res://movement.gd")
const W := preload("res://weapon.gd")
const Buildings := preload("res://buildings.gd")
var checks := 0
var failed := 0
var game: Node
var p: CharacterBody3D

func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failed += 1
		push_error(label)

func _initialize() -> void:
	call_deferred("run")

func hold_still() -> void:
	game.set_physics_process(false)
	p.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)

## The match clock by hand, without anybody walking about
func pass_time(seconds: float) -> void:
	for i in roundi(seconds * 32.0):
		game._think = 9.0
		game._physics_process(1.0 / 32.0)

func team(t: int) -> Array:
	return game.bots.filter(func(b): return b.team == t and b.health > 0)

func away() -> void:
	p.position = Vector3(0, 0, 32)
	for b in game.bots:
		b.position = Vector3(-6.0 + b.index * 2, 0, 33.0 if b.team == 0 else -33.0)

func fresh(owner := -1) -> void:
	game.bank_state.owner = owner
	game._new_round()
	await process_frame
	await process_frame
	hold_still()
	game.time = -0.01
	game._physics_process(0.02)
	away()

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	for child in current_scene.get_children():
		if child.has_method("owner_team"):
			game = child
	p = game.player
	hold_still()
	var bank: RefCounted = game.arena.exchange.bank

	# --- before the round
	check(game.time < 0.0 and p.frozen and game.can_buy() and game.owner_team() == -1, "round 1 starts neutral, frozen, shop open")
	check(game.bags.is_empty() and game.opening.is_empty() and game.reserve.is_empty(), "no cash on the map")
	check(not game.can_hire(0) and game.in_reach() == 0.0 and game.merc_status(0) == "", "no mercs, nothing to pick up")
	var spots := {}
	for a in game.alive(0) + game.alive(1):
		spots[a.global_position.snapped(Vector3.ONE * 0.5)] = true
	check(spots.size() == 10, "ten people, ten places")
	p.money = 5000
	p._weapon.buy("AK")
	p._weapon.buy("Armour")
	check(p.money == 5000 - 2700 - 650 and p._weapon.slots[0] == "AK" and p.armor == 100, "shopping before the round")
	game.time = -0.01
	game._physics_process(0.02)
	check(not p.frozen and game.can_buy(), "and for a moment after the start")
	pass_time(6.2)
	check(not game.can_buy(), "then it closes")

	# --- capture
	away()
	p.position = Vector3(5, 0, 1)
	pass_time(7.8)
	check(game.owner_team() == -1 and game.bank_state.progress > 7.5, "still neutral at 7.8 s")
	pass_time(0.4)
	check(game.owner_team() == 0, "yours at 8 s")
	check(bank.owner_paint[0].emission.is_equal_approx(Buildings.OWNER[0]) and bank.owner_paint[1].albedo_color.is_equal_approx(Buildings.OWNER[0]), "lights change that moment")
	check(not bank.shutters[0].open and game.shortcut_owner == -1, "but the side door waits for the next round")
	var thief: Node3D = team(1)[0]
	thief.position = Vector3(-5, 0, 1)
	pass_time(2.0)
	check(game.bank_state.progress == 0.0 and game.bank_state.contested, "nobody takes it while both are in")
	p.position = Vector3(0, 0, 12)
	pass_time(4.0)
	check(absf(game.bank_state.progress - 4.0) < 0.1 and game.bank_state.side == 1, "theirs counts up once you leave")
	p.position = Vector3(-6.4, 0, 4.0)
	pass_time(2.0)
	check(absf(game.bank_state.progress - 4.0) < 0.1 and game.bank_state.contested, "your return pauses it")
	thief.position = Vector3(0, 0, -20)
	pass_time(5.0)
	check(game.bank_state.progress == 0.0, "and it drains")

	# --- dying and being paid: AK, vest at the time of death, one smoke
	pass_time(35.0 - game.time)
	away()
	p._weapon.nades.assign(["Smoke"])
	p.armor = 100
	game._count_kit()
	check(game.kit_of(p) == 2700 + 650 + 300, "kit worth %d" % game.kit_of(p))
	var killer: Node3D = team(1)[1]
	killer.record.money = 1000
	p.position = Vector3(8, 0, 20)
	p.damage(1000, "chest", killer)
	check(not p.alive and p.armor == 0, "down, and the vest is gone before anybody can count it")
	var due := R.killer_pay(3650)
	check(killer.record.money == 1000 + due and due == 500, "the killer still gets half of %d: %d" % [R.fee(3650), killer.record.money - 1000])
	check(p._weapon.slots[0] == "" and game.drops.any(func(d): return d.gun == "AK"), "your gun is on the floor")
	check(absf(game.wave_left() - 5.0) < 0.1, "back with the wave at 40 s: %.2f s" % game.wave_left())
	check(game.can_buy(), "you can shop meanwhile")
	p.money = 4000
	p._weapon.buy("M4")
	p._weapon.buy("Armour")
	check(p._weapon.slots[0] == "M4" and p.money == 4000 - 3100 - 650, "bought while down")
	var mate: Node3D = team(0)[0]
	var mate_name: String = mate.record.name
	mate.record.gun = "AK"
	mate.record.money = 0
	mate.damage(1000, "chest", killer)
	pass_time(4.8)
	check(not p.alive, "not before the wave")
	pass_time(0.4)
	check(p.alive and p.health == 100 and p.armor == 100 and p._weapon.slots[0] == "M4", "back with what you bought")
	check(game.arena.exchange.in_base(p.global_position, 0), "at base")
	var again: Array = team(0).filter(func(b): return b.record.name == mate_name)
	check(again.size() == 1 and again[0].record.gun == "Pistol" and again[0].global_position.distance_to(p.global_position) > 1.2, "so is your mate, without his gun, on another spot")
	check(game.can_buy(), "shop open at base")
	p.position = Vector3(0, 0, 30)
	check(not game.can_buy(), "but not in the street")
	p.position = Vector3(0, 0, 41)
	pass_time(R.REBUY + 0.2)
	check(not game.can_buy(), "nor for long")
	hold_still()

	# --- you kill somebody
	var victim: Node3D = team(1)[2]
	victim.record.gun = "Pistol"
	victim.record.armour = false
	victim.record.nades = []
	victim.position = Vector3(10, 0, 10)
	var had: int = p.money
	victim.damage(1000, "head", p)
	check(p.money == had + 50 and game.pops[-1].text == "+$50", "a bare pistol pays 50, and says so by the crosshair")
	check(p._weapon._hit_kill and p._weapon._hit_time > 0.3, "with the kill mark")
	victim = team(1)[2]
	victim.record.gun = "AK"
	victim.position = Vector3(2, 0, -42)
	had = p.money
	victim.damage(1000, "head", p)
	check(p.money == had, "nothing for killing somebody in their own base")
	had = killer.record.money
	mate = team(0)[1]
	mate.position = Vector3(0, 0, 41)
	mate.record.gun = "AK"
	mate.damage(1000, "head", killer)
	check(killer.record.money == had, "nor for them in yours")
	var before: int = p.money
	mate = team(0)[0]
	mate.position = Vector3(0, 0, 20)
	mate.damage(1000, "head", p)
	check(p.money == before, "nothing for your own people")

	# --- the end: held
	await fresh(0)
	check(game.owner_team() == 0 and game.shortcut_owner == 0 and bank.shutters[0].open and not bank.shutters[1].open, "ownership carries over and opens your side door")
	pass_time(149.9 - game.time)
	check(game.over <= 0.0, "not over yet")
	var money: int = p.money
	pass_time(0.3)
	check(game.over > 0.0 and game.score[0] == 1 and game.won and p.money == mini(money + 2100, 10000), "holding it at 0:00 wins and pays 2100")

	# --- overtime
	await fresh(1)
	team(0)[0].position = Vector3(5, 0, 1)
	team(1)[0].position = Vector3(-5, 0, 1)
	pass_time(150.5 - game.time)
	check(game.over <= 0.0 and game.overtime > 0.0, "an enemy inside: overtime")
	p.damage(1000, "chest", team(1)[1])
	check(game.wave_left() < 0.0 and not game.can_buy(), "death is final in overtime")
	team(1)[0].position = Vector3(0, 0, -33)
	pass_time(8.2)
	check(game.over > 0.0 and game.score[0] == 2 and game.owner_team() == 0, "taken in overtime: that crew wins")
	await fresh(1)
	team(0)[0].position = Vector3(5, 0, 1)
	team(1)[0].position = Vector3(-5, 0, 1)
	pass_time(151.0 - game.time)
	check(game.over <= 0.0, "overtime again")
	team(0)[0].position = Vector3(0, 0, 33)
	pass_time(0.2)
	check(game.over > 0.0 and game.score[1] == 1 and not game.won, "they leave, the holder wins")
	await fresh(1)
	team(0)[0].position = Vector3(5, 0, 1)
	team(1)[0].position = Vector3(-5, 0, 1)
	pass_time(150.0 + R.OVERTIME_CAP + 0.2 - game.time)
	check(game.over > 0.0 and game.score[1] == 2, "and at the cap of %d s" % int(R.OVERTIME_CAP))

	# --- draw
	await fresh(-1)
	money = p.money
	p.money = 1000
	pass_time(150.2 - game.time)
	check(game.over > 0.0 and game.draw_round and p.money == 2400 and game.score == [2, 2], "nobody's bank: a draw, 1400 each")

	# --- the last wave and after
	await fresh(0)
	pass_time(125.0 - game.time)
	team(1)[0].damage(1000, "chest", p)
	check(game.returning.size() == 1 and absf(game.returning[0].left - 5.0) < 0.1, "the last wave is at 130 s")
	pass_time(5.2)
	hold_still()
	check(team(1).size() == 5, "and brings people back")
	for b in team(1):
		b.damage(1000, "chest", p)
	check(game.returning.is_empty(), "nobody comes back after it")
	pass_time(0.1)
	check(game.over > 0.0 and game.won, "nobody left to take it: over at once")

	# --- first to seven, then from the start
	await fresh(0)
	game.score = [6, 0]
	pass_time(150.2 - game.time)
	check(game.match_finished and game.match_winner == 0 and game.score[0] == 7, "first to seven")
	pass_time(5.2)
	check(game.score == [0, 0] and game.owner_team() == -1 and p.money == 800 and game.shortcut_owner == -1, "a new match starts empty handed")
	await process_frame
	hold_still()

	# --- both ways round: red can do all of it too
	await fresh(1)
	check(bank.shutters[1].open and not bank.shutters[0].open and bank.owner_paint[0].emission.is_equal_approx(Buildings.OWNER[1]), "their colour, their door")

	# --- the switches
	var settings: Node = p._settings
	for step in ["v22", "v14", "New"]:
		check(settings.cycle("feel") and M.preset == step, "F6 goes to %s" % step)
	for step in ["v22", "v14", "New"]:
		check(settings.cycle("sounds") and W.sound_set == step, "F7 goes to %s" % step)
	var streams := {}
	for g in ["Pistol", "Deagle", "SMG", "AK", "M4", "LMG", "Sniper"]:
		streams[p._weapon.shot_stream(g, Vector3(9, 1.2, 25))] = true
	check(streams.size() == 7, "seven guns, seven sounds")
	check(p._weapon.shot_stream("AK", Vector3(-5, 1.2, 1)) != p._weapon.shot_stream("AK", Vector3(-11, 1.2, 4)), "inside the bank an AK sounds different")
	check(p._weapon.roofed(Vector3(1, 1.2, 20)) and not p._weapon.roofed(Vector3(8, 1.2, 20)), "roof over the cafe, none over the street")
	W.sound_set = "v22"
	check(p._weapon.shot_stream("AK") == W.V18_SHOTS.AK and p._weapon.shot_pitch("M4") == 1.15, "v22 sounds as they were")
	W.sound_set = "v14"
	check(p._weapon.shot_stream("AK") == W.SHOTS.AK[0], "v14 sounds as they were")
	W.sound_set = "New"

	# --- the HUD draws in every state without tripping over the missing contracts
	var hud: Control = game.find_children("*", "Control", true, false).filter(func(c): return c.has_method("_scoreboard"))[0]
	for state in [-5.0, 40.0, 151.0]:
		game.time = state
		game.overtime = maxf(0.0, state - 150.0)
		check(hud._clock()[0] >= 0.0 and game.headline().size() == 2 and hud._job_icon(0) != "", "HUD at %.0f" % state)
	print("DISTRICT MATCH: ", checks - failed, "/", checks, " passed")
	quit(1 if failed else 0)

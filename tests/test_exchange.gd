extends SceneTree
## Exchange navigation, bullion load, deposit lock, alternate transfer, wipe and merc lifecycle.
const Rules := preload("res://economic_rules.gd")
var checks := 0
var failures := 0
func check(ok: bool, label: String) -> void:
	checks += 1
	if not ok:
		failures += 1
		push_error(label)
func _initialize() -> void:
	call_deferred("run")
func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	await physics_frame
	await physics_frame
	var game: Node
	for child in current_scene.get_children():
		if child.has_method("is_economic") and child.is_economic():
			game = child
			break
	check(game != null, "match loads")
	if not game:
		quit(1)
		return
	game.set_physics_process(false)
	game.player.set_physics_process(false)
	for b in game.bots:
		b.set_physics_process(false)
	check(game.arena.map_name == "Exchange", "default Exchange map")
	var nav: RID = game.arena.get_world_3d().navigation_map
	for i in 100:
		if NavigationServer3D.map_get_iteration_id(nav)>0 and NavigationServer3D.map_get_path(nav,game.side(game.HOME,0),game.home(0),true).size()>1:break
		await physics_frame
	for team in 2:
		for at in game.arena.machines.keys()+[game.home(team),game.extraction(team)]:
			var path := NavigationServer3D.map_get_path(nav,game.side(game.HOME,team),at,true)
			check(path.size()>1 and path[-1].distance_to(at)<1.5,"reachable terminal or deposit %s team %s" % [at,team])
	game.time = 0
	game._start()
	game.time = Rules.RESERVE_AT - 0.01
	game._physics_process(0.02)
	var gold = game.bags.filter(func(b): return b.cargo_type == "gold")[0]
	game.transfer_cash(gold,game.player)
	check(game.carried_cash(game.player)==200 and game.cargo_load(game.player)==400,"bullion weighs twice cash")
	var intruder: Node3D = game.alive(1)[0]
	intruder.position = game.home(0)
	game._update_bank_control(3.1)
	check(game.bank_owner[0]==1,"opponent capture locks deposit")
	game.player.money = 2000
	game.player.position = game.extraction(0)
	game._update_bags(0.0)
	check(game.banked[0]==200 and game.player.money==1700,"paid transfer deposits cargo exactly")
	intruder.position = game.home(1)
	game.player.position = game.home(0)
	game._update_bank_control(3.1)
	check(game.bank_owner[0]==0,"deposit reclaim")
	# Force a close 2v2; each death passes through the real state transition.
	game.time=55
	var own: Array = game.alive(0)
	var other: Array = game.alive(1)
	game.player.damage(1000,"body")
	own.filter(func(b): return b!=game.player)[0].damage(1000,"body")
	own.filter(func(b): return b!=game.player)[1].damage(1000,"body")
	for b in other.slice(0,3):
		b.damage(1000,"body")
	for acc in game._merc_accounts(0):
		acc.money=2000
	check(game.can_hire(0),"close round and funds permit hire")
	check(game.hire_merc(0) and game.merc_spent[0]==5000,"hire commits team funds")
	check(not game.hire_merc(0) and game.player.money==1000,"no repeat hiring or overdraw")
	game._update_merc(6.1)
	check(game.player.alive and game.alive(0).size()==3 and game.player._weapon.slots[0]=="SMG","sixth man returns with fixed kit")
	check(game.is_merc(game.player) and game.merc_match_used.has("You"),"match-wide eligibility recorded")
	game._new_round()
	await process_frame
	check(game.player._weapon.slots[0]=="" and game.player.armor==0,"leased gear removed between rounds")
	check(game.merc_match_used.has("You") and not game.merc_used[0],"round hire resets but match restriction remains")
	print("EXCHANGE: ",checks-failures,"/",checks," passed")
	quit(1 if failures else 0)

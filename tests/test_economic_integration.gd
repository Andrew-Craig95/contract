extends SceneTree

const Rules := preload("res://economic_rules.gd")
var failures := 0
var checks := 0

func check(condition: bool, message: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		push_error(message)

func cash_total(game: Node) -> int:
	var total: int = game.banked[0] + game.banked[1]
	for bag in game.bags:
		total += bag.amount
	if not game.reserve_open:
		total += Rules.RESERVE
	return total

func _initialize() -> void:
	call_deferred("run")

func run() -> void:
	change_scene_to_file("res://main.tscn")
	await process_frame
	await process_frame
	var game: Node = current_scene.get_node_or_null("EconomicMatch")
	if game == null:
		for child in current_scene.get_children():
			if child.has_method("is_economic") and child.is_economic():
				game = child
				break
	check(game != null, "economic mode loads")
	if game == null:
		quit(1)
		return
	game.set_physics_process(false)
	var nav:RID=game.arena.get_world_3d().navigation_map
	for i in 100:
		if NavigationServer3D.map_get_iteration_id(nav)>0:break
		await physics_frame
	for bot in game.bots:
		bot.set_physics_process(false)
	game.player.set_physics_process(false)
	check(game.bots.size() == 9, "5v5 roster")
	check(not game.shop_item_allowed("Jammer") and not game.shop_item_allowed("Clays"), "old distractions excluded")
	check(game.can_buy(), "pre-round shop open")
	for seed_index in 30:
		game._deal()
		var total := 0
		var unique := {}
		for entry in game.opening + game.reserve:
			total += entry.amount
			unique[entry.pos] = true
		check(total == Rules.MAP_CASH and unique.size() == 5, "cash layout conserved and unique")
		check(game.opening[1].pos == -game.opening[2].pos and game.opening[1].amount == game.opening[2].amount, "opening sides mirrored")
		check(game.arena.machines.has(game.reserve[0].pos) and game.arena.machines.has(game.reserve[1].pos), "reserve machines valid")
	game.rounds = 1
	game._deal()
	game.choice[0] = 0
	game.time = 0
	game._start()
	check(not game.can_buy(), "active round shop closed")
	check(game.bags.size() == 3 and cash_total(game) == Rules.MAP_CASH, "three opening opportunities only")
	var money_before: int = game.player.money
	var collected := 0
	while collected < 1200:
		var source = game.bags.filter(func(b): return b.holder == null and b.amount > 0)[0]
		var moved: int = game.transfer_cash(source, game.player)
		check(moved > 0 and moved <= 200, "bounded exact transfer")
		collected += moved
	check(game.carried_cash(game.player) == 1200, "carrier has $1200")
	check(cash_total(game) == Rules.MAP_CASH, "sources reduced by collection")
	check(game.banked == [0, 0] and game.player.money == money_before, "collection gives no score or purchasing money")
	check(cash_total(game) == Rules.MAP_CASH, "cash conserved on transfer")
	game.player.health = 47
	game.player._weapon.ammo = 3
	for held in game.bags.duplicate():
		if held.holder == game.player:
			game._bank(held, 0)
	check(game.banked[0] == 1200 and game.done[0], "banking completes selected quota")
	check(game.known_reserve[0] and not game.known_reserve[1], "secret advance reserve intel")
	check(game.player.money == money_before, "contract reward reserved until settlement")
	check(game.player.health == 47 and game.player._weapon.ammo == 3, "no heal or ammo refill")
	check(cash_total(game) == Rules.MAP_CASH, "cash conserved on banking")
	var second = game.bags.filter(func(b): return b.holder == null and b.amount > 0)[0]
	game.transfer_cash(second, game.player)
	var handoff: int = game.carried_cash(game.player)
	game.drop_cash(game.player)
	check(game.carried_cash(game.player) == 0, "voluntary cash handoff releases cargo")
	var dropped = game.bags.filter(func(b): return b.machine == null and b.holder == null and b.amount == handoff)[0]
	var mate: Node3D = game.bots[0]
	check(game.transfer_cash(dropped, mate) == handoff and game.carried_cash(mate) == handoff, "teammate can recover cargo")
	check(cash_total(game) == Rules.MAP_CASH, "handoff conserves cash")
	second = game.bags.filter(func(b): return b.holder == null and b.amount > 0)[0]
	game.transfer_cash(second, game.player)
	var before_death: int = game.carried_cash(game.player)
	game.player.damage(1000, "body")
	check(game.carried_cash(game.player) == 0 and before_death > 0, "death drops cash")
	check(game.bags.any(func(b): return b.holder == null and b.machine == null and b.amount == before_death), "dropped loot is recoverable")
	check(cash_total(game) == Rules.MAP_CASH, "death cannot destroy or duplicate cash")
	game.time = Rules.RESERVE_AT - 0.01
	game._physics_process(0.02)
	check(game.reserve_open and game.bags.any(func(b): return b.machine != null and b.at == game.reserve[0].pos), "reserve opens to both crews")
	check(cash_total(game) == Rules.MAP_CASH, "reserve release conserves cash")
	game.score = [0, 2]
	game.player.money = 0
	var old_score: Array = game.banked.duplicate()
	game._end(1, "test settlement")
	var expected_cash := int(old_score[0] * Rules.EQUIPMENT_SHARE)
	var pre_support: int = expected_cash + Rules.LOSS_PAY + game.deals[0].reward
	var expected_support := Rules.backer_support(pre_support, 3)
	check(game.sponsor_paid == expected_support and expected_support > 0, "losing low purse gets backer support")
	check(game.player.money == pre_support + expected_support, "separate equipment settlement")
	check(game.banked == old_score, "investor and contract rewards cannot increase score")
	var paid: int = game.player.money
	game._end(1, "duplicate settlement")
	check(game.player.money == paid, "settlement idempotent")
	game._new_round()
	await process_frame
	check(game.bags.is_empty() and game.banked == [0, 0], "new round resets map cash")
	check(not game.done[0] and not game.reserve_open and not game.known_reserve[0], "contract state resets")
	print("INTEGRATION: ", checks - failures, "/", checks, " checks passed")
	quit(1 if failures else 0)

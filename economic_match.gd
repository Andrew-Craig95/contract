extends "res://match.gd"
## v15 economic warfare: a shared cash pool, secret strategic contracts and separate equipment funding.
## The original v14 Match is retained and selectable with --legacy.

const Rules := preload("res://economic_rules.gd")
const EconomicHud := preload("res://economic_hud.gd")
const SIDE_OPTIONS := [Vector3(24, 0, 5), Vector3(32.8, 0, 3), Vector3(31.8, 0, 12.83)]

var opening: Array = []
var reserve: Array = []
var reserve_open := false
var site_cash := [[0, 0, 0], [0, 0, 0]]
var sponsor_paid := 0
var contract_paid := 0
var cash_paid := 0
var operating_paid := 0
var previous_settlement := ""
var draw_round := false
var match_finished := false
var match_winner := -1
var settlement := ""
var loose_intel: Array = []
var known_reserve := [false, false]
var deposited_by := {}

func is_economic() -> bool:
	return true

func round_limit() -> float:
	return Rules.ROUND_TIME

func _make_hud() -> Control:
	return EconomicHud.new()

func _build_cams() -> void:
	pass # no cameras or automatic information in the initial experiment

func shop_item_allowed(item: String) -> bool:
	return item not in ["Clays", "Jammer"]

func _deal() -> void:
	var options := SIDE_OPTIONS.duplicate()
	options.shuffle()
	var middle: int = [1200, 1800, 2400].pick_random()
	var side_amount: int = (Rules.MAP_CASH - Rules.RESERVE - middle) / 2
	opening = [
		{"pos": Vector3.ZERO, "amount": middle, "site": 0},
		{"pos": -options[0], "amount": side_amount, "site": 1},
		{"pos": options[0], "amount": side_amount, "site": 2},
	]
	reserve = [
		{"pos": -options[1], "amount": Rules.RESERVE / 2, "site": 1},
		{"pos": options[1], "amount": Rules.RESERVE / 2, "site": 2},
	]
	var focus_site: int = 0 if middle >= side_amount else [1, 2].pick_random()
	deals = [
		{"name": "Capital preservation", "kind": "quota", "target": 1200, "reward": 200, "goal": "BANK $1,200 FROM ANYWHERE"},
		{"name": "Diversify", "kind": "spread", "target": 500, "reward": 350, "goal": "BANK $500 FROM TWO AREAS"},
		{"name": "High stakes", "kind": "focus", "target": 1500, "site": focus_site, "reward": 500, "goal": "BANK $1,500 FROM %s" % SITE_NAMES[focus_site]},
	]
	# Fields inherited by the baseline minimap/bot helpers.
	for c in deals:
		c.need = 1
		c.value = c.reward
		c.bags = []
		c.hot = false

func _new_round() -> void:
	previous_settlement = settlement
	if match_finished:
		previous_settlement = ""
		score = [0, 0]
		stats.clear()
		deposited_by.clear()
		player.armor = 0
		player.helmet = false
		streak = [0, 0]
		player.money = START_MONEY
		player.alive = false
		for r in roster[0] + roster[1]:
			r.money = START_MONEY
			r.gun = "Pistol"
			r.armour = false
			r.kit = false
			r.nades = []
		match_finished = false
		match_winner = -1
	super()
	site_cash = [[0, 0, 0], [0, 0, 0]]
	reserve_open = false
	known_reserve = [false, false]
	draw_round = false
	sponsor_paid = 0
	contract_paid = 0
	cash_paid = 0
	operating_paid = 0
	settlement = ""
	loose_intel.clear()
	_waves_left.clear()
	raid = false
	player.kit = false
	player._weapon.nades.erase("Clays")
	spawn = [0, 0]
	# Bots vary their approach; this isn't a vote simulation or a human competitive test.
	var mean_money: float = 0.0
	for r in roster[1]:
		mean_money += float(r.money) / TEAM_SIZE
	choice[1] = 0 if mean_money < 1600 else [0, 1, 2].pick_random()

func choose_spawn(_i: int) -> bool:
	return false # equal timings; no paid forward spawn in this experiment

func can_buy() -> bool:
	return over <= 0.0 and time < 0.0 and player.alive

func _start() -> void:
	player.frozen = false
	buy_until = 0.0
	_bots_buy()
	for entry in opening:
		_make_source(entry)
	_announce("CASH IS LIVE • BANK WHAT YOU TAKE", "contract")

func _shop(b: Node3D) -> void:
	var r: Dictionary = b.record
	var eco: bool = choice[b.team] == 0 and b.index % 2 == 0
	# Keep a cheap runner on an eco plan even if the crew can afford a gun.
	if not eco and r.gun in ["Pistol", "SMG"]:
		var options := ["AK", "SMG"] if b.team == 1 else ["M4", "AK", "SMG"]
		for gun in options:
			var cost: int = player._weapon.GUNS[gun].price
			if gun != r.gun and r.money >= cost:
				r.money -= cost
				r.gun = gun
				break
	if not eco and not r.armour and r.money >= 650:
		r.money -= 650
		r.armour = true
	r.kit = false
	r.nades.erase("Clays")
	if not eco and r.nades.size() < 2 and r.money >= 300 and not "Smoke" in r.nades:
		r.money -= 300
		r.nades.append("Smoke")
	b.equip()

func _make_source(entry: Dictionary) -> void:
	var bag := Bag.new()
	bag.kind = entry.site
	bag.team = -1
	bag.at = entry.pos
	bag.amount = entry.amount
	bag.machine = arena.machines[bag.at]
	bag.machine.show_state("live", bag.amount)
	bags.append(bag)

func value(bag: Bag) -> int:
	return bag.amount

func counts(bag: Bag, team: int) -> bool:
	var c: Dictionary = deals[choice[team]]
	return c.kind != "focus" or bag.kind == c.site

func goals(team: int) -> Array:
	var c: Dictionary = deals[choice[team]]
	if c.kind == "focus":
		return opening.filter(func(e): return e.site == c.site).map(func(e): return e.pos)
	return opening.map(func(e): return e.pos)

func possible(team: int) -> bool:
	return not done[team] # contracts can be abandoned without forfeiting the round

func carried_cash(who: Node3D) -> int:
	var total := 0
	for bag in bags:
		if bag.holder == who:
			total += bag.amount
	return total

func equipment_load(who: Node3D) -> int:
	if who == player:
		return Rules.equipment_load(player._weapon.slots, player.armor > 0, player.helmet, player._weapon.nades.size())
	return Rules.equipment_load([who.record.gun], who.record.armour, false, who.record.nades.size())

func capacity(who: Node3D) -> int:
	return Rules.capacity(equipment_load(who))

func remaining_capacity(who: Node3D) -> int:
	return maxi(0, capacity(who) - carried_cash(who))

func load_speed(who: Node3D) -> float:
	return Rules.load_speed(equipment_load(who), carried_cash(who))

func _reaching(a: Node3D, pos: Vector3) -> bool:
	return remaining_capacity(a) > 0 and super(a, pos)

func grab_time(_bag: Bag) -> float:
	return Rules.PICKUP_SECONDS

func grab_state() -> Array:
	for bag in bags:
		if bag.holder == null and bag.taker == player and player.looting:
			return [maxf(0.0, Rules.PICKUP_SECONDS - bag.taken), bag.taken / Rules.PICKUP_SECONDS]
	return []

func in_reach() -> float:
	if remaining_capacity(player) == 0:
		return 0.0
	for bag in bags:
		if bag.holder == null and _near(player.global_position, bag.at, _reach(bag.at)):
			return Rules.PICKUP_SECONDS
	return 0.0

## Transfers one integer amount. Never rounds or manufactures cash when splitting a bag.
func transfer_cash(source: Bag, who: Node3D) -> int:
	var amount := Rules.transfer(source.amount, remaining_capacity(who))
	if amount <= 0:
		return 0
	source.amount -= amount
	var existing: Bag = null
	for bag in bags:
		if bag.holder == who and bag.kind == source.kind:
			existing = bag
			break
	if existing == null:
		existing = Bag.new()
		existing.kind = source.kind
		existing.team = -1
		existing.holder = who
		existing.node = Cash.duffle()
		get_parent().add_child(existing.node)
		bags.append(existing)
	existing.amount += amount
	_wear(existing)
	if source.amount == 0:
		if source.machine:
			source.machine.show_state("empty")
		elif is_instance_valid(source.node):
			source.node.queue_free()
		bags.erase(source)
	return amount

func _update_bags(delta: float) -> void:
	# Credit all deposits before checking victory, including a carrier's multiple source bags.
	var deposited := false
	for bag in bags.duplicate():
		if bag.holder != null:
			_wear(bag)
			if _near(bag.holder.global_position, home(bag.holder.team), BANK_RADIUS):
				_bank(bag, bag.holder.team)
				deposited = true
	if deposited:
		_check_race(0)
		if over > 0.0:
			return
	# One source interaction per actor per tick, even when dropped bags overlap.
	var occupied := {}
	for bag in bags.duplicate():
		if bag.holder != null:
			continue
		var who := _taker(bag.at, bag.taker)
		if who != null and occupied.has(who):
			who = null
		if bag.taker != who:
			bag.taker = who
			bag.taken = 0.0
		if bag.machine:
			bag.machine.show_state("live", bag.amount, who != null)
		if who == null:
			continue
		occupied[who] = true
		_working(who, bag.at)
		bag.taken += delta
		if bag.taken >= Rules.PICKUP_SECONDS:
			bag.taken -= Rules.PICKUP_SECONDS
			transfer_cash(bag, who)

func _bank(bag: Bag, team: int) -> void:
	var amount := bag.amount
	banked[team] += amount
	var carrier_name := actor_name(bag.holder)
	deposited_by[carrier_name] = deposited_by.get(carrier_name, 0) + amount
	site_cash[team][bag.kind] += amount
	bags.erase(bag)
	bag.node.queue_free()
	if team == 0:
		_announce("BANKED $%d" % amount, "bank")
	if not done[team]:
		progress[team] = Rules.contract_progress(deals[choice[team]], site_cash[team], banked[team])
		if progress[team] >= 1.0:
			_finish_contract(team)

func _finish_contract(team: int) -> void:
	if done[team]:
		return
	done[team] = true
	known_reserve[team] = true
	if team == 0:
		_announce("CONTRACT COMPLETE • +$%d NEXT BUY%s" % [deals[choice[0]].reward, " • RESERVE INTEL" if not reserve_open else ""], "contract")
	# Reward is paid exactly once, in settlement. Neither cash nor combat stats change here.

func aimed_kill(_head: bool) -> void:
	pass # no kill bonuses, ammunition refills or arcade targets

func _check_race(_team: int) -> void:
	var winner := Rules.decisive_winner(banked)
	if winner >= 0:
		_end(winner, "Majority of map cash secured")
	elif wiped >= 0 and Rules.leader(banked) == 1 - wiped:
		_end(1 - wiped, "Opposition eliminated and cash lead secured")
	elif banked[0] + banked[1] == Rules.MAP_CASH:
		_end(Rules.leader(banked), "All map cash secured")

func _physics_process(delta: float) -> void:
	if over > 0.0:
		over -= delta
		if over <= 0.0:
			_new_round()
		return
	var was := time
	time += delta
	if was < 0.0 and time >= 0.0:
		_start()
	if time < 0.0:
		return
	if not reserve_open and time >= Rules.RESERVE_AT:
		reserve_open = true
		for entry in reserve:
			_make_source(entry)
		# Public locations from release, private advance notice for finished contracts.
		_announce("NEW RESERVES LIVE • $%d TOTAL" % Rules.RESERVE, "pickup")
	if time >= Rules.ROUND_TIME:
		_end(Rules.leader(banked), "Time expired — most cash banked")
		return
	if wiped >= 0:
		wipe_left -= delta
		if wipe_left <= 0.0:
			_end(Rules.leader(banked), "Recovery window closed")
			return
	_think -= delta
	if _think <= 0.0:
		_think = 0.25
		for team in 2:
			_assign(team)
		_check_player_job(0.25)
		_bots_ping()
		_scout()
		_bots_scavenge()
	_loot_noise -= delta
	player.looting = false
	_update_bags(delta)
	if _loot_noise <= 0.0:
		_loot_noise = 0.8
	player.has_duffle = carried_cash(player) > 0

func _scout() -> void:
	# Only genuine sightings for enemy positions: never infer a secret contract from shared cash.
	for enemy in alive(1):
		var spotted: bool = _spots(enemy.global_position + Vector3.UP * 0.6)
		for mate in alive(0):
			if mate != player and mate._target == enemy:
				spotted = true
		if spotted:
			seen[enemy] = [enemy.global_position, time]
	for enemy in seen.keys():
		if not is_instance_valid(enemy) or enemy.health <= 0 or time - seen[enemy][1] > MEMORY:
			seen.erase(enemy)
	loose_intel.clear()
	for bag in bags:
		if bag.machine != null or bag.holder != null:
			continue
		if _spots(bag.at):
			loose_intel.append(bag)
		else:
			for mate in alive(0):
				if mate != player and mate.position.distance_to(bag.at) < 15.0 and mate._can_see(mate.position + Vector3.UP * 1.2, bag.at + Vector3.UP * 0.3):
					loose_intel.append(bag)
					break

func _crew_sees_loose(team: int, bag: Bag) -> bool:
	if team == 0:
		return bag in loose_intel
	for mate in alive(team):
		if mate.position.distance_to(bag.at) < 16.0 and mate._can_see(mate.position + Vector3.UP * 1.2, bag.at + Vector3.UP * 0.3):
			return true
	return false

func _cash_priority(bag: Bag, team: int, contract: Dictionary) -> float:
	var priority: float = bag.amount
	if done[team]:
		return priority
	match contract.kind:
		"quota":
			priority = 2000.0 - absf(bag.amount - 1200)
		"spread":
			priority += 1000.0 if site_cash[team][bag.kind] < contract.target else 0.0
		"focus":
			priority += 2500.0 if bag.kind == contract.site else 0.0
	return priority

func _assign(team: int) -> void:
	var now := {}
	var free: Array = alive(team).filter(func(a): return not burdened(a) or (emptying(a) != null and remaining_capacity(a) > 0))
	# Prefer the chosen economic strategy, but always leave other cash as an option.
	var candidates: Array = bags.filter(func(b): return b.holder == null and b.amount > 0 and (b.machine != null or _crew_sees_loose(team, b)))
	var contract: Dictionary = deals[choice[team]]
	candidates.sort_custom(func(a, b):
		return _cash_priority(a, team, contract) > _cash_priority(b, team, contract)
	)
	var front: Vector3 = candidates[0].at if not candidates.is_empty() else GOLD_SPOTS[focus[team]].pos
	focus[team] = site_of(front)
	go_at[team] = 0.0
	# Keep the current machine interaction until the operator stops or fills up.
	for a in free.duplicate():
		var current: Bag = emptying(a)
		if current != null and remaining_capacity(a) > 0:
			now[a] = {"pos": current.at, "bag": current}
			free.erase(a)
	var assigned: Array = now.values().map(func(j): return j.bag)
	for bag in candidates:
		if bag in assigned or free.is_empty():
			continue
		var available := free.filter(func(a): return a != player or player_skip <= 0.0)
		if available.is_empty():
			break
		available.sort_custom(func(a, b): return a.global_position.distance_to(bag.at) < b.global_position.distance_to(bag.at))
		var collector = available[0]
		now[collector] = {"pos": bag.at, "bag": bag}
		free.erase(collector)
		assigned.append(bag)
	# Remaining players cover routes and trade for collectors rather than all stacking one site.
	var support_sites := candidates.map(func(b): return b.at)
	if support_sites.is_empty():
		support_sites = opening.map(func(e): return e.pos)
	for a in free:
		var i: int = 4 if a == player else a.index
		var at: Vector3 = support_sites[i % support_sites.size()]
		var cover := at + side(Vector3((1 if i % 2 == 0 else -1) * 2.2, 0, 4.0), team)
		var reachable := NavigationServer3D.map_get_closest_point(arena.get_world_3d().navigation_map, cover)
		now[a] = {"pos": reachable, "bag": null}
	if team == 0:
		for a in orders.keys():
			var order: Dictionary = orders[a]
			if not is_instance_valid(a) or a.health <= 0 or time > order.until or (order.bag != null and (not order.bag in bags or order.bag.holder != null)):
				orders.erase(a)
			elif not burdened(a):
				now[a] = {"pos": order.pos, "bag": order.bag}
	jobs[team] = now

func _unhandled_input(ev: InputEvent) -> void:
	if ev is InputEventKey and ev.pressed and not ev.echo and ev.physical_keycode == KEY_X and time >= 0.0 and over <= 0.0 and player.alive:
		if carried_cash(player) > 0:
			drop_cash(player)
			_announce("CARGO DROPPED • ANY CREW CAN TAKE IT")
		return
	super(ev)

func drop_cash(who: Node3D) -> void:
	for bag in bags:
		if bag.holder == who:
			bag.holder = null
			bag.at = who.global_position
			bag.taker = null
			bag.taken = 0.0
			bag.node.transform = Transform3D(Basis.IDENTITY, bag.at)
			bag.node.visible = true

func actor_died(who: Node3D, by: Node3D) -> void:
	if over > 0.0 or (who != player and not who in bots):
		return
	drop_cash(who)
	if who == player:
		player._weapon.drop_all()
	elif who.record.gun != "Pistol":
		drop_gun(who.record.gun, maxi(who._ammo, 1), player._weapon.SPARE[who.record.gun], who.global_position)
	fallen[who.team].append(who)
	_log_kill(by, who)
	if who == player or who == watching:
		watching = null
		watch_next()
	var team: int = who.team
	if not alive(team).is_empty():
		return
	if alive(1 - team).is_empty():
		_end(Rules.leader(banked), "Both crews eliminated")
	elif Rules.leader(banked) == 1 - team:
		_end(1 - team, "Opposition eliminated and cash lead secured")
	else:
		wiped = team
		wipe_left = minf(Rules.WIPE_GRACE, Rules.ROUND_TIME - time)
		_announce("CREW WIPED • CASH STILL DECIDES", "contract")

func _end(winner: int, why: String) -> void:
	if over > 0.0:
		return
	draw_round = winner < 0
	won = winner == 0
	if not draw_round:
		score[winner] += 1
	for team in 2:
		var earned_cash := int(banked[team] * Rules.EQUIPMENT_SHARE)
		var bonus: int = deals[choice[team]].reward if done[team] else 0
		if team == 0:
			var room: int = MAX_MONEY - player.money
			cash_paid = mini(earned_cash, room)
			operating_paid = mini(Rules.OPERATING_PAY, room - cash_paid)
			contract_paid = mini(bonus, room - cash_paid - operating_paid)
		_pay(team, earned_cash + Rules.OPERATING_PAY + bonus)
		var deficit: int = maxi(0, score[1 - team] - score[team])
		if team == 0:
			sponsor_paid = Rules.backer_support(player.money, deficit)
			player.money = mini(MAX_MONEY, player.money + sponsor_paid)
		for r in roster[team]:
			r.money = mini(MAX_MONEY, r.money + Rules.backer_support(r.money, deficit))
	settlement = "Cash share +$%d   Operating +$%d   Contract +$%d   Backer +$%d" % [cash_paid, operating_paid, contract_paid, sponsor_paid]
	summary = why
	over = SUMMARY
	if not draw_round and score[winner] >= Rules.WIN_ROUNDS:
		match_finished = true
		match_winner = winner

func headline() -> Array:
	if over > 0.0:
		return ["ROUND DRAW" if draw_round else "ROUND WON" if won else "ROUND LOST", settlement]
	if not player.alive:
		return ["YOU ARE DOWN", "Cash still decides. Watch your crew." if not wiped == 0 else "The opposition needs a lead to claim the round."]
	var carried := carried_cash(player)
	if carried > 0:
		return ["BANK $%d" % carried, "Capacity $%d/$%d • G drop gun • X drop cash" % [carried, capacity(player)]]
	if wiped == 1:
		return ["RECOVERY • %ds" % ceili(wipe_left), "Bank $%d to overtake." % maxi(banked[1] - banked[0] + 1, 0)]
	var c: Dictionary = deals[choice[0]]
	return [c.name.to_upper(), "%s • %d%% complete • +$%d next buy" % [c.goal, roundi(progress[0] * 100), c.reward]]

func markers() -> Array:
	var out: Array = []
	if time < 0.0 or over > 0.0:
		return out
	if player.alive and burdened(player):
		out.append([HOME, "BANK $%d" % carried_cash(player), Color(0.4, 0.7, 1), true])
	var job = jobs[0].get(player)
	# Announce fixed public opening opportunities without revealing an enemy's actions.
	for entry in opening:
		out.append([entry.pos, "$%d START" % entry.amount, Color(0.85, 0.7, 0.4), job != null and job.pos == entry.pos])
	if reserve_open or known_reserve[0]:
		for entry in reserve:
			out.append([entry.pos, "$%d RESERVE%s" % [entry.amount, "" if reserve_open else " IN %ds" % maxi(0, ceili(Rules.RESERVE_AT - time))], Color(0.35, 0.85, 0.75), false])
	for bag in loose_intel:
		if bag in bags and bag.holder == null:
			out.append([bag.at, "$%d DROPPED" % bag.amount, Color(0.35, 1, 0.45), false])
	return out

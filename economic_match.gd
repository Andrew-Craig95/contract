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
var payout_by_actor := {}
var evidence := [{}, {}]
var loose_intel: Array = []
var known_reserve := [false, false]
var deposited_by := {}
var merc_used := [false, false]
var merc_pending := [{}, {}]
var merc_match_used := {}
var merc_hired := {}
var merc_spent := [0, 0]
var known_sources: Dictionary = {}
var merc_check := 0.0
var bank_owner := [0, 1]
var bank_capture := [0.0, 0.0]
var bank_challenger := [-1, -1]
var extraction_paid := [0, 0]
var extraction_spent := 0

func home(team: int) -> Vector3:
	var actual: int = 1-team if network and network.is_client and network.server_team == 1 else team
	return side(arena.exchange.HOME, actual) if arena.exchange else super(actual)

func site_name(site: int) -> String:
	return arena.exchange.SITE_NAMES[site] if arena.exchange else SITE_NAMES[site]

func site_letter(site: int) -> String:
	return site_name(site).left(1)


func is_economic() -> bool:
	return true

func round_limit() -> float:
	return Rules.ROUND_TIME

func _make_hud() -> Control:
	return EconomicHud.new()

func _build_cams() -> void:
	pass # no cameras or automatic information in the initial experiment

func shop_item_allowed(item: String) -> bool:
	return item not in (["Clays", "Jammer", "Deagle", "Armour + helmet"] if network else ["Clays", "Jammer"])

func _deal() -> void:
	var options: Array = (arena.exchange.SIDE_OPTIONS if arena.exchange else SIDE_OPTIONS).duplicate()
	if arena.map_name == "Foundry":
		var middle: int = [600, 800, 1000].pick_random()
		var pocket: int = [200, 300, 400].pick_random()
		var terminal: int = (Rules.MAP_CASH - Rules.RESERVE - middle) / 2 - pocket
		var case_pos: Vector3 = arena.exchange.CASE_OPTIONS.pick_random()
		opening = [
			{"pos": Vector3.ZERO, "amount": middle, "site": 0, "source": "case"},
			{"pos": -options[0], "amount": terminal, "site": 1, "source": "terminal"},
			{"pos": options[0], "amount": terminal, "site": 2, "source": "terminal"},
			{"pos": -case_pos, "amount": pocket, "site": 1, "source": "case"},
			{"pos": case_pos, "amount": pocket, "site": 2, "source": "case"},
		]
		var bullion: Vector3 = options.slice(1).pick_random()
		reserve = [
			{"pos": -bullion, "amount": Rules.RESERVE / 2, "site": 1, "source": "bullion", "cargo_type": "gold"},
			{"pos": bullion, "amount": Rules.RESERVE / 2, "site": 2, "source": "bullion", "cargo_type": "gold"},
		]
	else:
		options.shuffle()
		var middle: int = [600, 1000, 1400].pick_random()
		var side_amount: int = (Rules.MAP_CASH - Rules.RESERVE - middle) / 2
		opening = [
			{"pos": Vector3.ZERO, "amount": middle, "site": 0, "source": "terminal"},
			{"pos": -options[0], "amount": side_amount, "site": 1, "source": "terminal"},
			{"pos": options[0], "amount": side_amount, "site": 2, "source": "terminal"},
		]
		reserve = [
			{"pos": -options[1], "amount": Rules.RESERVE / 2, "site": 1, "cargo_type": "gold", "source": "terminal"},
			{"pos": options[1], "amount": Rules.RESERVE / 2, "site": 2, "cargo_type": "gold", "source": "terminal"},
		]
	# Three different playstyles per round, six objectives across two rounds.
	deals = [
		{"name": "Liquidity", "kind": "quota", "target": 1200, "reward": 300, "goal": "BANK $1,200"},
		{"name": "Divide & secure", "kind": "spread", "target": 400, "reward": 450, "goal": "$400 FROM TWO ZONES"},
		{"name": "Heavy lift", "kind": "bullion", "target": 600, "reward": 600, "goal": "BANK $600 BULLION"},
	] if rounds % 2 == 1 else [
		{"name": "Fast money", "kind": "rush", "target": 800, "reward": 350, "goal": "BANK $800 BY 45s"},
		{"name": "Cut the line", "kind": "deny", "target": 400, "reward": 600, "goal": "LOCK BANK + DEPOSIT $400"},
		{"name": "Split crew", "kind": "teamwork", "target": 300, "reward": 450, "goal": "2 PLAYERS BANK $300 EACH"},
	]
	for c in deals:
		c.need = 1
		c.value = c.reward
		c.bags = []
		c.hot = false

func region_total(site: int) -> int:
	var total := 0
	for entry in opening:
		if entry.site == site:
			total += entry.amount
	return total

func _source_label(bag: Bag) -> String:
	return {"terminal": "TERMINAL", "case": "CASH CASE", "bullion": "BULLION", "": "DROPPED CARGO"}.get(bag.source_kind, "CARGO")

func _new_round() -> void:
	previous_settlement = settlement
	# The agency-supplied kit is leased for this round only, even if the merc survives.
	if merc_hired.has(actor_name(player)):
		player._weapon.restock(true)
		player.armor = 0
		player.helmet = false
	for b in bots:
		if merc_hired.has(actor_name(b)):
			b.record.gun = "Pistol"
			b.record.armour = false
			b.record.kit = false
			b.record.nades = []
	merc_used = [false, false]
	merc_pending = [{}, {}]
	merc_hired.clear()
	merc_spent = [0, 0]
	known_sources.clear()
	bank_owner = [0, 1]
	bank_capture = [0.0, 0.0]
	bank_challenger = [-1, -1]
	extraction_paid = [0, 0]
	extraction_spent = 0
	merc_check = 0.0
	if match_finished:
		merc_match_used.clear()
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
	evidence = [{}, {}]
	payout_by_actor.clear()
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
	_announce("FIRST OPPORTUNITIES LIVE • BANK WHAT YOU TAKE", "contract")

func _shop(b: Node3D) -> void:
	var r: Dictionary = b.record
	if network and not network.is_client and network.is_human_slot(b):
		return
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
	bag.cargo_type = entry.get("cargo_type", "cash")
	bag.source_kind = entry.get("source", "terminal")
	bag.machine = arena.machines.get(bag.at) if bag.source_kind == "terminal" else null
	if bag.machine:
		bag.machine.show_state("live", bag.amount)
	else:
		bag.node = Cash.source_prop(bag.source_kind, bag.amount)
		get_parent().add_child(bag.node)
		bag.node.position = bag.at
	bags.append(bag)

func value(bag: Bag) -> int:
	return bag.amount

func counts(bag: Bag, team: int) -> bool:
	var c: Dictionary = deals[choice[team]]
	return c.kind != "focus" or bag.kind == c.site

func goals(team: int) -> Array:
	var c: Dictionary = deals[choice[team]]
	var entries := opening.filter(func(e): return e.site == c.site) if c.kind == "focus" else opening
	return entries.map(func(e): return GOLD_SPOTS[e.site].pos if arena.exchange else e.pos)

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

func cargo_load(who: Node3D) -> int:
	var load := 0
	for bag in bags:
		if bag.holder == who:
			load += bag.amount * (Rules.GOLD_WEIGHT if bag.cargo_type == "gold" else 1)
	return load

func remaining_capacity(who: Node3D) -> int:
	return maxi(0, capacity(who) - cargo_load(who))

func load_speed(who: Node3D) -> float:
	return Rules.load_speed(equipment_load(who), cargo_load(who))

func _reaching(a: Node3D, pos: Vector3) -> bool:
	return remaining_capacity(a) > 0 and absf(a.global_position.y - pos.y) < 1.3 and super(a, pos) and _source_clear(a, pos)

func _source_clear(actor: Node3D, pos: Vector3) -> bool:
	var ray := PhysicsRayQueryParameters3D.create(actor.global_position + Vector3.UP * 0.85, pos + Vector3.UP * 0.35, 1)
	return arena.get_world_3d().direct_space_state.intersect_ray(ray).is_empty()

func pickup_prompt() -> String:
	for bag in bags:
		if bag.holder == null and _near(player.global_position, bag.at, _reach(bag.at)) and absf(player.global_position.y-bag.at.y)<1.3:
			return "%s  $%d" % [_source_label(bag), bag.amount]
	return ""

func emptying(who: Node3D) -> Bag:
	for bag in bags:
		if bag.source_kind != "" and bag.taker == who:
			return bag
	return null

func grab_time(bag: Bag) -> float:
	match bag.source_kind:
		"terminal": return 0.65
		"case": return 0.22
		"bullion": return 0.85
	return 0.18

func grab_state() -> Array:
	for bag in bags:
		if bag.holder == null and bag.taker == player and player.looting:
			return [maxf(0.0, grab_time(bag) - bag.taken), bag.taken / grab_time(bag)]
	return []

func in_reach() -> float:
	if remaining_capacity(player) == 0:
		return 0.0
	for bag in bags:
		if bag.holder == null and remaining_capacity(player) >= (Rules.GOLD_WEIGHT if bag.cargo_type == "gold" else 1) and _near(player.global_position, bag.at, _reach(bag.at)) and absf(player.global_position.y-bag.at.y)<1.3 and _source_clear(player, bag.at):
			return grab_time(bag)
	return 0.0

## Transfers one integer amount. Never rounds or manufactures cash when splitting a bag.
func transfer_cash(source: Bag, who: Node3D) -> int:
	var weight: int = Rules.GOLD_WEIGHT if source.cargo_type == "gold" else 1
	var amount := Rules.transfer(source.amount, remaining_capacity(who) / weight)
	if amount <= 0 or source not in bags or source.holder != null:
		return 0
	source.amount -= amount
	var existing: Bag = null
	for bag in bags:
		if bag.holder == who and bag.kind == source.kind and bag.cargo_type == source.cargo_type:
			existing = bag
			break
	if existing == null:
		existing = Bag.new()
		existing.kind = source.kind
		existing.cargo_type = source.cargo_type
		existing.team = -1
		existing.holder = who
		existing.node = Cash.duffle(existing.cargo_type == "gold")
		get_parent().add_child(existing.node)
		bags.append(existing)
	existing.amount += amount
	_wear(existing)
	if source.source_kind != "" and is_instance_valid(source.node):
		Cash.update_source_prop(source.node, source.source_kind, source.amount)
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
	var extraction_pass := {}
	for bag in bags.duplicate():
		if bag.holder != null:
			_wear(bag)
			var carrier: Node3D = bag.holder
			var team: int = carrier.team
			var secured: bool = bank_owner[team] == team and _near(carrier.global_position, home(team), BANK_RADIUS)
			var backup: bool = arena.exchange != null and bank_owner[team] != team and _near(carrier.global_position, extraction(team), 2.8)
			if backup and not extraction_pass.has(carrier) and purse(carrier) >= Rules.EXTRACTION_FEE:
				debit(carrier, Rules.EXTRACTION_FEE)
				extraction_paid[team] += Rules.EXTRACTION_FEE
				extraction_pass[carrier] = true
			if secured or (backup and extraction_pass.has(carrier)):
				_bank(bag, team)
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
		if who != null and bag.cargo_type == "gold" and remaining_capacity(who) < Rules.GOLD_WEIGHT:
			who = null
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
		if bag.taken >= grab_time(bag):
			bag.taken -= grab_time(bag)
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
	var e: Dictionary = evidence[team]
	if time <= 45.0:
		e.early = e.get("early", 0) + amount
	if bag.cargo_type == "gold":
		e.gold = e.get("gold", 0) + amount
	var depositors: Dictionary = e.get("depositors", {})
	depositors[carrier_name] = depositors.get(carrier_name, 0) + amount
	e.depositors = depositors
	_update_contract(team)

func _update_contract(team: int) -> void:
	if not done[team]:
		progress[team] = Rules.contract_progress(deals[choice[team]], site_cash[team], banked[team], evidence[team])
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
		_end(winner, "75% of map value secured")
	elif banked[0] + banked[1] == Rules.MAP_CASH:
		_end(Rules.leader(banked), "All map cash secured")

func _physics_process(delta: float) -> void:
	if network and network.is_client:
		return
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
		_announce("BULLION LIVE • $%d TOTAL • HEAVY CARGO" % Rules.RESERVE, "pickup")
	if time >= Rules.ROUND_TIME:
		_end(Rules.leader(banked), "Time expired — most cash banked")
		return
	_update_merc(delta)
	_update_bank_control(delta)
	_think -= delta
	if _think <= 0.0:
		_think = 0.25
		for team in 2:
			_assign(team)
		_check_player_job(0.25)
		_bots_ping()
		_scout()
		_bots_scavenge()
		# Bot-only opposing crew makes the same finite investment decision. Human crew must approve.
		merc_check -= 0.25
		if merc_check <= 0.0:
			merc_check = 2.0
			if (not network or not network.team_has_humans(1)) and can_hire(1) and (banked[1] <= banked[0] or alive(1).size() < alive(0).size()):
				hire_merc(1)
	_loot_noise -= delta
	player.looting = false
	_update_bags(delta)
	if _loot_noise <= 0.0:
		_loot_noise = 0.8
	player.has_duffle = carried_cash(player) > 0

func _scout_sources_local() -> void:
	for bag in bags:
		if bag.source_kind != "" and bag.holder == null and _spots(bag.at):
			known_sources[bag.at] = bag.amount
	for entry in opening + (reserve if reserve_open else []):
		if known_sources.has(entry.pos) and _spots(entry.pos) and not bags.any(func(b): return b.source_kind != "" and b.at == entry.pos):
			known_sources[entry.pos] = 0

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
	_scout_sources_local()
	loose_intel.clear()
	for bag in bags:
		if bag.source_kind != "":
			if _spots(bag.at):
				known_sources[bag.at] = bag.amount
			else:
				for mate in alive(0):
					if mate != player and mate.position.distance_to(bag.at) < 15.0 and mate._can_see(mate.position + Vector3.UP * 1.2, bag.at + Vector3.UP * 0.3):
						known_sources[bag.at] = bag.amount
						break
			continue
		if bag.holder != null:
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
		"bullion":
			priority += 2500.0 if bag.cargo_type == "gold" else 0.0
		"rush", "quota":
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
	var candidates: Array = bags.filter(func(b): return b.holder == null and b.amount > 0 and (b.source_kind != "" or _crew_sees_loose(team, b)))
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
		var available := free.filter(func(a): return a != player and not a.remote_controlled)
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
		var cover := at + side(Vector3((1 if i % 2 == 0 else -1) * 3.2, 0, 5.0), team)
		var carriers: Array = alive(team).filter(func(m): return m != a and burdened(m) and emptying(m) == null)
		carriers.sort_custom(func(x,y): return a.position.distance_to(x.position) < a.position.distance_to(y.position))
		var escort: bool = not carriers.is_empty() and a != player and i % 2 == 0
		if escort:
			cover = carriers[0].global_position + side(Vector3(2.0 if i % 4 == 0 else -2.0, 0, -3.5), team)
		var reachable := NavigationServer3D.map_get_closest_point(arena.get_world_3d().navigation_map, cover)
		now[a] = {"pos": reachable, "bag": null, "escort": escort}
		if a == player and not candidates.is_empty():
			var recommendation = candidates[0]
			now[a] = {"pos": recommendation.at, "bag": recommendation}
	if team == 0:
		for a in orders.keys():
			var order: Dictionary = orders[a]
			if not is_instance_valid(a) or a.health <= 0 or time > order.until or (order.bag != null and (not order.bag in bags or order.bag.holder != null)):
				orders.erase(a)
			elif not burdened(a):
				now[a] = {"pos": order.pos, "bag": order.bag}
	jobs[team] = now

func _unhandled_input(ev: InputEvent) -> void:
	if network and network.is_client:
		network.handle_input(ev)
		return
	if ev is InputEventKey and ev.pressed and not ev.echo:
		if network and ev.physical_keycode in [KEY_F4,KEY_F10]:
			return
		if network and time < 0.0 and ev.physical_keycode in [KEY_F1,KEY_F2,KEY_F3]:
			network.host_vote(ev.physical_keycode-KEY_F1)
			return
		if ev.physical_keycode == KEY_M:
			if network:
				network.host_merc()
				return
			if hire_merc(0):
				_announce("MERC HIRED • ARRIVING IN %ds" % int(Rules.MERC_DELAY), "contract")
			else:
				_announce("MERC UNAVAILABLE • %s" % merc_status(0))
			return
		if is_merc(player) and ev.physical_keycode == KEY_G:
			_announce("LEASED KIT • CANNOT TRANSFER")
			return
		if is_merc(player) and ev.physical_keycode == KEY_E and in_reach() <= 0.0:
			return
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
	if network and network.is_client:
		return
	if over > 0.0 or (who != player and not who in bots):
		return
	drop_cash(who)
	if who in fallen[who.team]:
		return
	if who == player:
		if not is_merc(who):
			player._weapon.drop_all()
	elif who.record.gun != "Pistol" and not is_merc(who):
		var ammo: Array = network.dropped_ammo(who) if network else [maxi(who._ammo,0),who._spare]
		drop_gun(who.record.gun, ammo[0], ammo[1], who.global_position)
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
	else:
		wiped = team
		_sweep_found(1 - team)
		_end(1 - team, "Crew eliminated • found cash recovered")

func _end(winner: int, why: String) -> void:
	if over > 0.0:
		return
	draw_round = winner < 0
	won = winner == 0
	if not draw_round:
		score[winner] += 1
	for team in 2:
		var earned_cash := int(banked[team] * Rules.EQUIPMENT_SHARE)
		var base_pay := Rules.round_pay(team, winner)
		var bonus: int = deals[choice[team]].reward if done[team] else 0
		var deficit: int = maxi(0, score[1 - team] - score[team])
		# Compute per-operator breakdown before mutating accounts, including caps and backers.
		for account in _merc_accounts(team):
			var room: int = MAX_MONEY - account.money
			var base_credit := mini(base_pay, room)
			var bank_credit := mini(earned_cash, room - base_credit)
			var bonus_credit := mini(bonus, room - base_credit - bank_credit)
			var support := Rules.backer_support(account.money + base_credit + bank_credit + bonus_credit, deficit)
			var recap := "%s +$%d   Cash +$%d   Contract +$%d   Backer +$%d" % ["Draw" if winner < 0 else "Win" if team == winner else "Loss",base_credit,bank_credit,bonus_credit,support]
			var key: String = "You" if account is Node else account.name
			payout_by_actor[key] = recap
			if account is Node:
				operating_paid = base_credit
				cash_paid = bank_credit
				contract_paid = bonus_credit
				sponsor_paid = support
				settlement = recap
		_pay(team, earned_cash + base_pay + bonus)
		if team == 0:
			player.money = mini(MAX_MONEY, player.money + sponsor_paid)
		for r in roster[team]:
			r.money = mini(MAX_MONEY, r.money + Rules.backer_support(r.money, deficit))
	merc_pending = [{}, {}]
	summary = why
	over = SUMMARY
	if not draw_round and score[winner] >= Rules.WIN_ROUNDS:
		match_finished = true
		match_winner = winner

func headline() -> Array:
	if over > 0.0:
		return ["ROUND DRAW" if draw_round else "ROUND WON" if won else "ROUND LOST", settlement]
	if not player.alive:
		return ["YOU ARE DOWN", merc_status(0)]
	var carried := carried_cash(player)
	if carried > 0:
		return ["BANK $%d" % carried, "Load %d/%d • G drop gun • X drop cargo" % [cargo_load(player), capacity(player)]]
	var c: Dictionary = deals[choice[0]]
	return [c.name.to_upper(), "%s • %d%% complete • +$%d each next buy" % [c.goal, roundi(progress[0] * 100), c.reward]]

func markers() -> Array:
	var out: Array = []
	if time < 0.0 or over > 0.0:
		return out
	if player.alive and burdened(player):
		var locked: bool = bank_owner[0] != 0
		var use_backup: bool = locked and arena.exchange and purse(player) >= Rules.EXTRACTION_FEE
		out.append([extraction(0) if use_backup else home(0), "TRANSFER $%d (FEE $%d)" % [carried_cash(player), Rules.EXTRACTION_FEE] if use_backup else "RETAKE BANK" if locked else "BANK $%d" % carried_cash(player), Color(0.4, 0.7, 1), true])
	var job = jobs[0].get(player)
	# Announce fixed public opening opportunities without revealing an enemy's actions.
	for entry in opening:
		if known_sources.get(entry.pos,-1) == 0:
			continue
		if entry.get("source","terminal") == "case" and not known_sources.has(entry.pos):
			continue # loose cases must be found; regional totals are public
		var found: bool = known_sources.has(entry.pos) or not arena.exchange
		var display: Vector3 = entry.pos if found else GOLD_SPOTS[entry.site].pos
		out.append([display, "$%d %s" % [known_sources.get(entry.pos,entry.amount), entry.get("source","terminal").to_upper() if found else "SEARCH " + site_name(entry.site)], Color(0.85, 0.7, 0.4), job != null and job.pos == entry.pos])
	if reserve_open or known_reserve[0]:
		for entry in reserve:
			if known_sources.get(entry.pos,-1)==0:
				continue
			var found: bool = known_reserve[0] or known_sources.has(entry.pos) or not arena.exchange
			var display: Vector3 = entry.pos if found else GOLD_SPOTS[entry.site].pos
			out.append([display, "$%d RESERVE%s" % [known_sources.get(entry.pos,entry.amount), "" if reserve_open else " IN %ds" % maxi(0, ceili(Rules.RESERVE_AT - time))], Color(0.35, 0.85, 0.75), false])
	for bag in loose_intel:
		if bag in bags and bag.holder == null:
			out.append([bag.at, "$%d DROPPED" % bag.amount, Color(0.35, 1, 0.45), false])
	return out

## Wipe rewards only money that has been touched/collected, never an untouched source or unopened reserve.
## Banked money remains in both crews' ledgers. Recovery earns cash, not a contract completion.
func _sweep_found(team: int) -> void:
	for bag in bags.duplicate():
		if bag.source_kind != "":
			continue
		banked[team] += bag.amount
		bags.erase(bag)
		if is_instance_valid(bag.node):
			bag.node.queue_free()

func is_merc(who: Node3D) -> bool:
	return merc_hired.has(actor_name(who))

func _merc_candidates(team: int) -> Array:
	var candidates: Array = fallen[team].filter(func(a): return is_instance_valid(a) and not merc_match_used.has(actor_name(a)))
	# Returning the human is the most meaningful choice in a solo offline prototype.
	if team == 0 and player in candidates:
		candidates.erase(player)
		candidates.push_front(player)
	return candidates

func _merc_accounts(team: int) -> Array:
	var accounts: Array = []
	if team == 0:
		accounts.append(player)
	for r in roster[team]:
		accounts.append(r)
	return accounts

func merc_plan(team: int) -> Array:
	return Rules.merc_contributions(_merc_accounts(team).map(func(a): return a.money))

func can_hire(team: int) -> bool:
	if network and network.is_client:
		return network.hire_available
	return over <= 0.0 and wiped < 0 and not merc_used[team] and Rules.merc_close(alive(team).size(), alive(1-team).size(), banked, time) and not _merc_candidates(team).is_empty() and not merc_plan(team).is_empty()

func merc_status(team: int) -> String:
	if network and network.is_client:
		return network.hire_text
	if not merc_pending[team].is_empty():
		return "INBOUND %ds" % ceili(merc_pending[team].left)
	if merc_used[team]:
		return "USED THIS ROUND"
	if not Rules.merc_close(alive(team).size(), alive(1-team).size(), banked, time):
		return "CLOSE ROUND ONLY"
	if _merc_candidates(team).is_empty():
		return "NO ELIGIBLE OPERATOR"
	var plan := merc_plan(team)
	if plan.is_empty():
		return "TEAM FUNDS TOO LOW"
	return "M  HIRE $%d (YOUR $%d)" % [Rules.MERC_COST, plan[0]] if team == 0 else "AVAILABLE"

func hire_merc(team: int) -> bool:
	if not can_hire(team):
		return false
	var accounts := _merc_accounts(team)
	var plan := merc_plan(team)
	var who: Node3D = _merc_candidates(team)[0]
	for i in accounts.size():
		accounts[i].money -= plan[i]
	merc_match_used[actor_name(who)] = true
	merc_used[team] = true
	merc_spent[team] = Rules.MERC_COST
	merc_pending[team] = {"who": who, "left": Rules.MERC_DELAY}
	fallen[team].erase(who)
	return true

func _update_merc(delta: float) -> void:
	for team in 2:
		var r: Dictionary = merc_pending[team]
		if r.is_empty():
			continue
		if over > 0.0 or alive(team).is_empty():
			merc_pending[team] = {}
			continue
		r.left -= delta
		if r.left <= 0.0:
			merc_pending[team] = {}
			_deploy_merc(r.who, team)

func _deploy_merc(who: Node3D, team: int) -> void:
	var at := side(HOME, team)  # home staging, never forward banking point
	merc_hired[actor_name(who)] = true
	if who == player:
		watching = null
		player._weapon.restock(true)
		player._weapon.take("SMG", player._weapon.GUNS.SMG.mag, player._weapon.SPARE.SMG)
		player._weapon.nades.assign(["Smoke"])
		player.armor = 100
		player.helmet = false
		player.revive()
		player.spawn_at(at, 0.0)
		_announce("MERC DEPLOYED • LEASED KIT", "contract")
	else:
		who.record.gun = "SMG"
		who.record.armour = true
		who.record.kit = false
		who.record.nades = ["Smoke"]
		bots.erase(who)
		who.queue_free()
		var bot := _make_bot(team, who.index)
		bot.position = at + side(FORMATION[who.index], team)
		bot.rotation.y = PI if team == 0 else 0.0
		get_parent().add_child(bot)
		bot.reset_physics_interpolation()
		if team == 0:
			_announce("MERC DEPLOYED • LEASED KIT", "contract")

func _bots_scavenge() -> void:
	# Leased gear is fixed and cannot be laundered into saved loadouts.
	for b in bots:
		if b.health <= 0 or b._target != null or is_merc(b) or b.remote_controlled:
			continue
		for d in drops.duplicate():
			if GUN_RANK.get(d.gun, -1) > GUN_RANK.get(b.record.gun, 9) and d.at.distance_to(b.global_position) < 2.0:
				drops.erase(d)
				d.node.queue_free()
				if b.record.gun != "Pistol":
					drop_gun(b.record.gun, b._ammo, player._weapon.SPARE[b.record.gun], b.global_position)
				b.record.gun = d.gun
				b.equip()
				break

func purse(who: Node3D) -> int:
	return player.money if who == player else who.record.money

func debit(who: Node3D, amount: int) -> void:
	if who == player:
		player.money -= amount
	else:
		who.record.money -= amount

func extraction(team: int) -> Vector3:
	var actual: int = 1-team if network and network.is_client and network.server_team == 1 else team
	return side(arena.exchange.EXTRACTION, actual) if arena.exchange else home(team)

func bank_destination(who: Node3D) -> Vector3:
	if arena.exchange and bank_owner[who.team] != who.team and purse(who) >= Rules.EXTRACTION_FEE:
		return extraction(who.team)
	return home(who.team)

func _update_bank_control(delta: float) -> void:
	if not arena.exchange:
		return
	for bank in 2:
		var occupants := [0, 0]
		for team in 2:
			for who in alive(team):
				if _near(who.global_position, home(bank), BANK_RADIUS):
					occupants[team] += 1
		var contest := 0 if occupants[0] > 0 and occupants[1] == 0 else 1 if occupants[1] > 0 and occupants[0] == 0 else -1
		if contest < 0 or contest == bank_owner[bank]:
			bank_capture[bank] = 0.0
			bank_challenger[bank] = -1
			continue
		if contest != bank_challenger[bank]:
			bank_challenger[bank] = contest
			bank_capture[bank] = 0.0
		bank_capture[bank] += delta
		if bank_capture[bank] >= Rules.CAPTURE_TIME:
			bank_owner[bank] = contest
			bank_capture[bank] = 0.0
			bank_challenger[bank] = -1
			if contest != bank:
				evidence[contest].denied = true
				_update_contract(contest)
			if bank == 0:
				_announce("YOUR DEPOSIT RETAKEN" if contest == 0 else "YOUR DEPOSIT LOCKED • BACKUP TRANSFER AVAILABLE", "contract")
			elif contest == 0:
				_announce("OPPOSITION DEPOSIT LOCKED", "contract")

func place(pos: Vector3) -> String:
	var label: String = super(pos)
	if network and network.is_client and network.server_team == 1:
		if label.begins_with("YOUR"):
			return label.replace("YOUR","THEIR")
		if label.begins_with("THEIR"):
			return label.replace("THEIR","YOUR")
	return label

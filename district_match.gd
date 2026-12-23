extends "res://economic_match.gd"
## Step 1 of the building mode: one bank, two crews. Hold it when the clock runs out. Dying costs you your gun and
## the time until the next wave, and pays whoever did it. No cash to carry, no contracts.

const DRules := preload("res://district_rules.gd")
const DistrictHud := preload("res://district_hud.gd")
const Buildings := preload("res://buildings.gd")

var bank_state := {"owner": -1, "side": -1, "progress": 0.0, "contested": false, "captured": false}
var shortcut_owner := -1            # who may use theirs this round
var inside := [0, 0]
var overtime := 0.0                 # seconds past 0:00, 0 = not there yet
var pops: Array = []                # money popups by the crosshair: {text, left, big}
var flash := 0.0                    # the bank icon, just after it changed hands
var ready_in := [0.0, 0.0]          # when a crew stops gathering and goes in
var going_in := [false, false]
var _kit := {"guns": [], "armour": false, "helmet": false, "nades": []}   # yours, last tick: armour is gone before died is heard
var _threw := [0.0, 0.0]
var fund_due := [0, 0]              # the half of the fees nobody gets yet. Counted for step 2, spent nowhere

func _make_hud() -> Control:
	return DistrictHud.new()

func round_limit() -> float:
	return DRules.ROUND_TIME

func site_name(site: int) -> String:
	return arena.exchange.SITE_NAMES[site]

func owner_team() -> int:
	return bank_state.owner

# --- the round -----------------------------------------------------------------------------

## The inherited HUD, scoreboard and _new_round all look at the contract on the table. This one asks for nothing
func _deal() -> void:
	deals = [{"name": "", "kind": "none", "target": 1, "reward": 0, "goal": "", "need": 1, "value": 0, "bags": [], "hot": false}]
	opening = []
	reserve = []

func goals(_team: int) -> Array:
	return []

func _new_round() -> void:
	if match_finished:
		bank_state.owner = -1       # a new match starts with an empty bank
		fund_due = [0, 0]
	super()
	choice = [0, 0]
	bank_state = {"owner": bank_state.owner, "side": -1, "progress": 0.0, "contested": false, "captured": false}
	shortcut_owner = bank_state.owner
	inside = [0, 0]
	overtime = 0.0
	pops.clear()
	flash = 0.0
	going_in = [false, false]
	ready_in = [0.0, 0.0]
	_threw = [0.0, 0.0]
	buy_until = 0.0
	# Everybody is at base now, so the doors can change
	var bank: RefCounted = arena.exchange.bank
	var before: Array = bank.shutters.map(func(it): return it.open)
	bank.set_shortcuts(shortcut_owner)
	bank.show_owner(bank_state.owner)
	if bank.shutters.map(func(it): return it.open) != before:
		arena.rebake_navigation()

func _place(team: int) -> void:
	var i := 0
	if team == 0:
		player.spawn_at(spawn_point(0, 0), 0.0)
		i = 1
	for b in bots:
		if b.team == team:
			b.position = spawn_point(team, i)
			b.rotation.y = PI if team == 0 else 0.0
			b.reset_physics_interpolation()
			i += 1

func spawn_point(team: int, i: int) -> Vector3:
	return side(arena.exchange.SPAWNS[i % arena.exchange.SPAWNS.size()], team)

## The free one furthest from anybody standing at base
func _open_spawn(team: int, who: Node3D) -> Vector3:
	var best := spawn_point(team, 0)
	var most := -1.0
	for i in arena.exchange.SPAWNS.size():
		var at := spawn_point(team, i)
		var room := 99.0
		for other in alive(0) + alive(1):
			if other != who:
				room = minf(room, other.global_position.distance_to(at))
		if minf(room, 4.0) > most:
			most = minf(room, 4.0)
			best = at
	return best

func _start() -> void:
	player.frozen = false
	buy_spot = home(0)
	buy_until = FIRST_BUY
	ready_in = [randf_range(12.0, 18.0), randf_range(12.0, 18.0)]
	for b in bots:
		_shop(b)
	_count_kit()

## Before the round, for a moment after it starts, and while you wait for a wave
func can_buy() -> bool:
	if over > 0.0:
		return false
	if time < 0.0:
		return player.alive
	if not player.alive:
		return returning.any(func(r): return r.who == player)
	return time < buy_until and arena.exchange.in_base(player.global_position, 0)

## Bots buy a gun, then a vest, then something to throw. Now and then one goes cheap
func _shop(b: Node3D) -> void:
	var r: Dictionary = b.record
	var saving: bool = r.money < 2400 and b.index % 2 == 0
	if r.gun in ["Pistol", "SMG"] and not saving:
		for gun in (["AK", "SMG"] if b.team == 1 else ["M4", "AK", "SMG"]):
			var cost: int = player._weapon.GUNS[gun].price
			if gun != r.gun and r.money >= cost:
				r.money -= cost
				r.gun = gun
				break
	if not r.armour and r.money >= 650 and not saving:
		r.money -= 650
		r.armour = true
	r.kit = false
	var want: Array = ["Smoke", "Flash", "HE", "Fire", "Smoke"]
	for k in 2:
		var kind: String = want[(b.index + k * 2) % want.size()]
		if r.nades.size() < 2 and not kind in r.nades and r.money >= player._weapon.NADES[kind] + 300:
			r.money -= player._weapon.NADES[kind]
			r.nades.append(kind)
	b.equip()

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
	_count_kit()
	player.looting = false
	player.has_duffle = false
	_update_returning(delta)
	_update_bank(delta)
	if over > 0.0:
		return
	_think -= delta
	if _think <= 0.0:
		_think = 0.25
		for team in 2:
			_assign(team)
			_utility(team)
		_bots_ping()
		_scout()
		_bots_scavenge()

func _update_bank(delta: float) -> void:
	inside = [0, 0]
	for team in 2:
		for who in alive(team):
			if Buildings.in_bank(who.global_position):
				inside[team] += 1
	bank_state = DRules.capture(bank_state, inside, delta)
	if bank_state.captured:
		_bank_taken()
	if time >= DRules.ROUND_TIME:
		overtime = time - DRules.ROUND_TIME
		var call := DRules.verdict(bank_state.owner, inside, overtime)
		if call[0]:
			_end(call[1], call[2])
			return
	if DRules.next_wave(time) < 0.0:
		var call := DRules.wiped(bank_state.owner, [alive(0).size(), alive(1).size()])
		if call[0]:
			_end(call[1], call[2])

func _bank_taken() -> void:
	var team: int = bank_state.owner
	arena.exchange.bank.show_owner(team)
	flash = 1.6
	_audio.stream = CLEARING_SFX.bank if team == 0 else CLEARING_SFX.contract
	_audio.pitch_scale = 1.0 if team == 0 else 0.7
	_audio.play()
	going_in[1 - team] = false      # whoever lost it gathers again before coming back
	ready_in[1 - team] = time + randf_range(5.0, 9.0)

# --- dying, being paid for it, and coming back ----------------------------------------------

func _count_kit() -> void:
	if player.alive:
		_kit = {"guns": player._weapon.slots.duplicate(), "armour": player.armor > 0, "helmet": player.helmet, "nades": player._weapon.nades.duplicate()}

func kit_of(who: Node3D) -> int:
	var w: Node = player._weapon
	if who == player:
		return DRules.kit_value(_kit.guns, _kit.armour, _kit.helmet, _kit.nades, w.GUNS, w.NADES)
	return DRules.kit_value([who.record.gun], who.record.armour, false, who.record.nades, w.GUNS, w.NADES)

func actor_died(who: Node3D, by: Node3D) -> void:
	if over > 0.0 or (who != player and not who in bots) or who in fallen[who.team]:
		return
	if is_instance_valid(by) and by.team != who.team:
		var home_kill: bool = arena.exchange.in_base(who.global_position, who.team)
		var pay := 0 if home_kill else DRules.killer_pay(kit_of(who))
		if pay > 0:
			cut(by, pay)
			fund_due[by.team] += DRules.fee(kit_of(who)) - pay
		if by == player:
			player._weapon.confirm_kill()
			pops.append({"text": "+$%d" % pay if pay > 0 else "$0", "left": 1.5, "pay": pay})
			if pops.size() > 4:
				pops.pop_front()
	if who == player:
		player._weapon.drop_all()
	elif who.record.gun != "Pistol":
		drop_gun(who.record.gun, maxi(who._ammo, 0), who._spare, who.global_position)
	fallen[who.team].append(who)
	_log_kill(by if is_instance_valid(by) else null, who)
	if who == player or who == watching:
		watching = null
		watch_next()
	var wave := DRules.next_wave(time)
	if wave > 0.0:
		returning.append({"who": who, "team": who.team, "left": wave - time, "all": wave - time})
		if who == player:
			player._weapon.restock(true)    # an empty kit to buy into

func _land(who: Node3D, team: int) -> void:
	var at := _open_spawn(team, who)
	fallen[team].erase(who)
	if who != player:
		var bot_kit: Dictionary = who.record
		bot_kit.nades = []
	super(who, team)
	if who == player:
		player.spawn_at(at, 0.0)
		buy_until = time + DRules.REBUY
		return
	var b: Node3D = bots[-1]
	b.position = at
	b.reset_physics_interpolation()

## Seconds until you are back, -1 if you are not coming back this round
func wave_left() -> float:
	for r in returning:
		if r.who == player:
			return r.left
	return -1.0

func _end(winner: int, why: String) -> void:
	if over > 0.0:
		return
	draw_round = winner < 0
	won = winner == 0
	if not draw_round:
		score[winner] += 1
	for team in 2:
		var pay := Rules.round_pay(team, winner)
		if team == 0:
			operating_paid = mini(pay, MAX_MONEY - player.money)
			settlement = "+$%d" % operating_paid
		_pay(team, pay)
	returning.clear()
	summary = why
	over = SUMMARY
	if not draw_round and score[winner] >= DRules.WIN_ROUNDS:
		match_finished = true
		match_winner = winner

# --- none of these exist here ---------------------------------------------------------------

func can_hire(_team: int) -> bool:
	return false

func merc_status(_team: int) -> String:
	return ""

func hire_merc(_team: int) -> bool:
	return false

func in_reach() -> float:
	return 0.0

func pickup_prompt() -> String:
	return ""

func _unhandled_input(ev: InputEvent) -> void:
	if ev is InputEventKey and ev.physical_keycode in [KEY_M, KEY_X, KEY_F1, KEY_F2, KEY_F3]:
		return
	super(ev)

func place(pos: Vector3) -> String:
	return arena.exchange.place(pos)

func markers() -> Array:
	return [] if time < 0.0 or over > 0.0 or Buildings.in_bank(player.global_position) else [[Vector3(0, 2.2, 0), "BANK", DistrictHud.crew_tint(owner_team()), true]]

func headline() -> Array:
	var holds: String = ["YOU HOLD THE BANK", "THEY HOLD THE BANK", "NOBODY HOLDS THE BANK"][owner_team()]
	return [holds, "Hold it at 0:00 to win the round. 8 s inside with no enemy takes it."]

# --- bots ----------------------------------------------------------------------------------

func _post(list: Array, i: int, team: int, stay: bool) -> Dictionary:
	var it: Array = list[i % list.size()]
	return {"pos": side(it[0], team), "look": side(it[1], team), "bag": null, "escort": stay}

## Take it, hold it, take it back. Attackers gather at five posts round the bank, then go in together.
## Holders keep three inside on the ways in and the rest outside on the way the others come
func _assign(team: int) -> void:
	var now := {}
	var map: Dictionary = arena.exchange.get_script().get_script_constant_map()
	var crew: Array = alive(team)
	var mine: bool = owner_team() == team
	var late := time > DRules.ROUND_TIME - 28.0
	var threatened: bool = bank_state.side == 1 - team or (inside[1 - team] > 0 and mine)
	if not mine and not going_in[team]:
		var here := crew.filter(func(b): return b != player and jobs[team].has(b) and b.global_position.distance_to(jobs[team][b].pos) < 3.0).size()
		if (here >= 3 and time > ready_in[team] - 6.0) or time > ready_in[team] or late or inside[team] > 0:
			going_in[team] = true
	for a in crew:
		var i: int = 4 if a == player else a.index
		var job: Dictionary
		if mine:
			job = _post(map.INSIDE, i, team, true) if threatened or late or i < 3 else _post(map.OUTSIDE, i, team, false)
		elif going_in[team]:
			job = _post(map.INSIDE, i, team, true)
		else:
			job = _post(map.APPROACH, i, team, false)
		now[a] = job
	if team == 0:
		for a in orders.keys():     # your pings come first
			var order: Dictionary = orders[a]
			if not is_instance_valid(a) or a.health <= 0 or time > order.until:
				orders.erase(a)
			elif now.has(a):
				now[a] = {"pos": order.pos, "bag": null, "escort": true}
	jobs[team] = now

## Smoke for the door they are about to use, a flash or HE into the lobby, fire on the spot people hide in
func _utility(team: int) -> void:
	if owner_team() == team and bank_state.side != 1 - team:
		return
	if not going_in[team] and time < ready_in[team] - 2.0 or time < _threw[team]:
		return
	var aims := {"Smoke": [Vector3(-10.0, 0, -3.5), Vector3(10.5, 0, -1.5)], "Flash": [Vector3(-5.2, 1.2, 1.2), Vector3(3.4, 1.2, 4.0)],
		"HE": [Vector3(5.4, 0.3, 0.8), Vector3(-5.0, 0.3, 3.6)], "Fire": [Vector3(-6.6, 0.1, -4.6), Vector3(6.6, 0.1, 4.8)]}
	for b in alive(team):
		if b == player or b._target != null:
			continue
		for kind in b.record.nades.duplicate():
			for spot in aims.get(kind, []):
				var at := side(spot, team)
				var far: float = b.global_position.distance_to(at)
				if far > 4.5 and far < 22.0 and not (kind in ["HE", "Fire", "Flash"] and inside[team] > 0) and b.toss(kind, at):
					_threw[team] = time + 1.6
					return

func _process(delta: float) -> void:
	super(delta)
	flash = maxf(flash - delta, 0.0)
	for p in pops:
		p.left -= delta
	pops = pops.filter(func(p): return p.left > 0.0)

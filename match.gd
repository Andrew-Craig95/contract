extends Node
## 5v5 round loop: buy, safe cash, contract cash, gold, overtime. Also economy, jobs and score.
## Teams are indexed 0 = yours (home at +Z), 1 = theirs. All cash values are per player.

const Bot := preload("res://bot.gd")
const Hud := preload("res://objective_hud.gd")
const NoiseMaker := preload("res://noise.gd")
const BAG := preload("res://assets/models/bag.glb")
const BAR := preload("res://assets/models/gold.glb")
const SFX := {
	"pickup": preload("res://assets/sounds/pickup.ogg"),
	"bank": preload("res://assets/sounds/bank.ogg"),
	"contract": preload("res://assets/sounds/contract.ogg"),
}
const MEMORY := 3.0       # seconds a spotted enemy stays on your team's minimap
const TEAM_SIZE := 5
const BUY := 15.0
const OPEN := 20.0        # contract cash drops
const SETUP := 7.0       # bots hold near their safe cash until this long before the drop
const FLARE := 33.0       # everyone sees where the gold will land
const GOLD := 43.0
const LIMIT := 110.0      # overtime
const SUMMARY := 5.0      # pause after a round
const DRAIN := 10.0       # $ each unbanked bag loses per second in overtime
const WIN_SCORE := 7
const START_MONEY := 800
const MAX_MONEY := 16000
const LOSS_BASE := 1400   # same curve as CS: 1400, 1900, 2400, 2900, 3400
const LOSS_STEP := 500
const LOSS_STEPS := 4
const BONUS := 0.5        # finishing a contract pays this much of its value on top
const BANK_RADIUS := 3.5
const JOB_PATIENCE := 15.0  # seconds before a teammate takes over a job you ignore

# Positions below are for your side. The other team gets them rotated half a turn.
const HOME := Vector3(0, 0, 36)
const SAFE := -1
const SAFE_VALUE := 300
const SAFE_BAGS := [Vector3(-22, 0, 22), Vector3(0, 0, 20), Vector3(22, 0, 21)]
const SPAWNS := [
	{"name": "Base", "cost": 0, "pos": Vector3(0, 0, 36)},
	{"name": "Left flank", "cost": 300, "pos": Vector3(-22, 0, 25)},
	{"name": "Right flank", "cost": 300, "pos": Vector3(22, 0, 25)},
	{"name": "Mid push", "cost": 500, "pos": Vector3(0, 0, 24)},
]
const FORMATION := [Vector3(0, 0, 0), Vector3(-1.5, 0, 0.7), Vector3(1.5, 0, 0.7), Vector3(-3, 0, 1.4), Vector3(3, 0, 1.4)]
const GOLD_SPOTS := [
	{"name": "THE VAULT", "pos": Vector3(0, 0, 0)},
	{"name": "THE LEFT LANE", "pos": Vector3(-23, 0, 0)},
	{"name": "THE RIGHT LANE", "pos": Vector3(23, 0, 0)},
]
# Shared pool, picked in secret. Bag spots are mirrored so neither side is favoured.
# need = bags your team must bank to finish the contract
const CONTRACTS := [
	{"name": "Fast cash", "value": 900, "need": 1, "where": "Side lanes", "risk": "LOW", "bags": [Vector3(24.5, 0, 10), Vector3(-24.5, 0, -10)]},
	{"name": "Quota", "value": 1800, "need": 3, "where": "Spread around mid", "risk": "MEDIUM", "bags": [Vector3(-14, 0, 6), Vector3(22, 0, 4), Vector3(-22, 0, -4), Vector3(14, 0, -6)]},
	{"name": "Heavy haul", "value": 3000, "need": 1, "where": "The vault, dead centre", "risk": "HIGH", "bags": [Vector3(0, 0, 0)]},
]
const NAMES := [["Mason", "Reyes", "Kovac", "Idris"], ["Viper", "Rook", "Dutch", "Silas", "Marek"]]

class Bag:
	var node: Node3D
	var kind := SAFE       # contract index, or SAFE
	var team := 0          # whose safe cash it is
	var holder: Node3D

var player: CharacterBody3D
var arena: Node3D
var score := [0, 0]
var time := 0.0            # negative during the buy phase
var over := 0.0            # counts down after a round ends
var choice := [0, 0]       # contract picked by each team
var spawn := [0, 0]        # spawn picked by each team
var progress := [0, 0]     # contract bags banked
var done := [false, false]
var streak := [0, 0]       # losses in a row, drives the loss bonus
var roster := [[], []]     # what each bot keeps between rounds
var bots: Array = []       # both teams
var bags: Array[Bag] = []  # every bag not banked yet, carried ones included
var drained := 0.0
var gold: Node3D
var flare: Node3D
var spot: Dictionary = GOLD_SPOTS[0]
var gold_spot: Vector3 = GOLD_SPOTS[0].pos
var gold_holder: Node3D
var enemy_known := false   # you have worked out their contract
var raid := false          # their spare players go for your safe cash this round
var jobs := [{}, {}]       # actor -> {"pos", "bag"}
var player_job_time := 0.0
var player_skip := 0.0
var watching: Node3D       # teammate you spectate when down
var earned := 0            # what you made this round
var won := false
var summary := ""
var feed: Array = []       # [text, colour, seconds left]
var event := ""
var event_time := 0.0
var noise: Node
var seen := {}             # enemy -> [last position, time], only what your team has laid eyes on
var _think := 0.0
var _audio: AudioStreamPlayer

func _ready() -> void:
	for team in 2:
		for n in NAMES[team]:
			roster[team].append({"name": n, "money": START_MONEY, "gun": "Pistol", "armour": false})
	var layer := CanvasLayer.new()
	add_child(layer)
	var hud := Hud.new()
	hud.game = self
	layer.add_child(hud)
	noise = NoiseMaker.new()
	noise.game = self
	add_child(noise)
	_audio = AudioStreamPlayer.new()
	_audio.max_polyphony = 4
	add_child(_audio)
	_marker(HOME, Color(0.1, 0.22, 0.42), Vector3(7, 0.03, 5))
	_marker(-HOME, Color(0.42, 0.12, 0.08), Vector3(7, 0.03, 5))
	player.died.connect(func(by): actor_died(player, by))
	_new_round()

# --- helpers -------------------------------------------------------------------------------

func side(pos: Vector3, team: int) -> Vector3:
	return pos if team == 0 else -pos

func home(team: int) -> Vector3:
	return side(HOME, team)

func alive(team: int) -> Array:
	var out: Array = bots.filter(func(b): return b.team == team and b.health > 0)
	if team == 0 and player.alive:
		out.append(player)
	return out

func carried_by(who: Node3D) -> int:
	return bags.filter(func(b): return b.holder == who).size()

func burdened(who: Node3D) -> bool:
	return gold_holder == who or carried_by(who) > 0

func _near(a: Vector3, b: Vector3, r := 1.4) -> bool:
	return Vector2(a.x - b.x, a.z - b.z).length() < r

func _marker(pos: Vector3, colour: Color, size: Vector3) -> Node3D:
	var m := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	m.mesh = box
	var mat := StandardMaterial3D.new()
	mat.albedo_color = colour
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.material_override = mat
	m.position = pos + Vector3.UP * size.y / 2.0
	get_parent().add_child.call_deferred(m)
	return m

## Puts a model on the ground at pos, scaled to the given height
func _prop(scene: PackedScene, pos: Vector3, height: float) -> Node3D:
	var root := Node3D.new()
	var model: Node3D = scene.instantiate()
	root.add_child(model)
	var box := AABB()
	for m: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		var xf := m.transform
		var p := m.get_parent()
		while p != root:
			xf = p.transform * xf
			p = p.get_parent()
		box = xf * m.get_aabb() if box.size == Vector3.ZERO else box.merge(xf * m.get_aabb())
	var s := height / box.size.y
	var centre := box.get_center()
	model.transform = Transform3D(Basis().scaled(Vector3.ONE * s), -Vector3(centre.x, box.position.y, centre.z) * s) * model.transform
	root.position = pos
	get_parent().add_child.call_deferred(root)
	return root

func _announce(text: String, sound := "") -> void:
	event = text
	event_time = 4.0
	if sound != "":
		_audio.stream = SFX[sound]
		_audio.play()

func _log(text: String, colour: Color) -> void:
	feed.append([text, colour, 6.0])
	if feed.size() > 5:
		feed.pop_front()

# --- money ---------------------------------------------------------------------------------

## Everyone on the team gets the amount
func _pay(team: int, amount: int) -> void:
	if team == 0:
		player.money = mini(player.money + amount, MAX_MONEY)
		earned += amount
	for r in roster[team]:
		r.money = mini(r.money + amount, MAX_MONEY)

## Contract values rise with the deficit (capped at 3). Return 1.0 for ranked.
func mult(team: int) -> float:
	return 1.0 + 0.2 * clampi(score[1 - team] - score[team], 0, 3)

func worth(bag: Bag, team: int) -> int:
	if bag.kind == SAFE:
		return int(maxf(SAFE_VALUE - drained, 0.0))
	var c: Dictionary = CONTRACTS[bag.kind]
	return int(maxf(float(c.value) / c.need - drained, 0.0) * mult(team))

## Picks the team's spawn. Changing your mind refunds the old one.
func choose_spawn(i: int) -> bool:
	var funds: int = player.money + SPAWNS[spawn[0]].cost
	if funds < SPAWNS[i].cost:
		_announce("Not enough money for %s" % SPAWNS[i].name)
		return false
	player.money = funds - SPAWNS[i].cost
	spawn[0] = i
	_place(0)
	return true

func _place(team: int) -> void:
	var at := side(SPAWNS[spawn[team]].pos, team)
	var i := 0
	if team == 0:
		player.spawn_at(at, 0.0)
		i = 1
	for b in bots:
		if b.team == team:
			b.position = at + side(FORMATION[i], team)
			b.rotation.y = PI if team == 0 else 0.0
			b.reset_physics_interpolation()
			i += 1

## Bots pay for the spawn, then buy the best kit they can afford
func _bots_buy() -> void:
	for b in bots:
		var r: Dictionary = b.record
		var cost: int = SPAWNS[spawn[b.team]].cost
		r.money = maxi(r.money - cost, 0)
		for option in (["AK", "SMG"] if b.team == 1 else ["M4", "AK", "SMG"]):
			var price: int = player._weapon.GUNS[option].price
			if r.gun in ["Pistol", "SMG"] and r.gun != option and r.money >= price:
				r.money -= price
				r.gun = option
				break
		if not r.armour and r.money >= 650:
			r.money -= 650
			r.armour = true
		b.equip()

# --- round ---------------------------------------------------------------------------------

func _new_round() -> void:
	# Survivors keep their kit, the dead start again
	for b in bots:
		if b.health <= 0:
			b.record.gun = "Pistol"
			b.record.armour = false
	var old: Array = bots + [gold, flare]
	for bag in bags:
		old.append(bag.node)
	old.append_array(get_tree().get_nodes_in_group("grenades"))
	old.append_array(get_tree().get_nodes_in_group("smoke"))
	for n in old:
		if is_instance_valid(n):
			n.queue_free()
	bots.clear()
	bags.clear()
	feed.clear()
	seen.clear()
	gold = null
	flare = null
	gold_holder = null
	progress = [0, 0]
	done = [false, false]
	jobs = [{}, {}]
	spawn = [0, 0]
	enemy_known = false
	drained = 0.0
	earned = 0
	over = 0.0
	player_job_time = 0.0
	player_skip = 0.0
	event_time = 0.0
	time = -BUY
	spot = GOLD_SPOTS.pick_random()
	gold_spot = spot.pos
	choice[1] = randi() % CONTRACTS.size()
	raid = randf() < 0.35
	player._weapon.restock(not player.alive)
	player.revive()
	player.frozen = true
	player._has_bag = false
	for team in 2:
		for i in roster[team].size():
			var b := Bot.new()
			b.game = self
			b.team = team
			b.record = roster[team][i]
			b.index = i
			bots.append(b)
			get_parent().add_child.call_deferred(b)
	_place(0)
	_place(1)

func _start() -> void:
	player.frozen = false
	# Their spawn: usually base, sometimes a push they can afford
	var funds: int = roster[1].map(func(r): return r.money).min()
	var pick := randi() % SPAWNS.size()
	if randf() < 0.5 and funds >= SPAWNS[pick].cost + 650:
		spawn[1] = pick
		_place(1)
	_bots_buy()
	for team in 2:
		for pos in SAFE_BAGS:
			_drop(SAFE, side(pos, team), team)

func _drop(kind: int, pos: Vector3, team := 0) -> void:
	var bag := Bag.new()
	bag.kind = kind
	bag.team = team
	bag.node = _prop(BAG, pos, 0.5 if kind == SAFE else 0.75)
	bags.append(bag)

func _unhandled_input(ev: InputEvent) -> void:
	if ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT and not player.alive:
		watch_next()
	if not (ev is InputEventKey and ev.pressed and not ev.echo):
		return
	var key: int = ev.physical_keycode
	if time < 0.0 and key >= KEY_F1 and key < KEY_F1 + CONTRACTS.size():
		choice[0] = key - KEY_F1
	elif time < 0.0 and key >= KEY_F5 and key < KEY_F5 + SPAWNS.size():
		choose_spawn(key - KEY_F5)
	elif key == KEY_F4:
		player.money = MAX_MONEY  # testing cheat

func watch_next() -> void:
	var mates := alive(0)
	if mates.is_empty():
		watching = null
	else:
		watching = mates[(mates.find(watching) + 1) % mates.size()]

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
	if was < OPEN and time >= OPEN:
		for c in CONTRACTS.size():
			if c in choice:
				for pos in CONTRACTS[c].bags:
					_drop(c, pos)
		_announce("CONTRACT CASH IS LIVE", "contract")
	if was < FLARE and time >= FLARE:
		flare = _marker(gold_spot, Color(1, 0.75, 0.1), Vector3(0.2, 30, 0.2))
		_announce("GOLD IS COMING TO %s" % spot.name, "contract")
	if was < GOLD and time >= GOLD:
		gold = _prop(BAR, gold_spot, 0.4)
		_announce("THE GOLD IS OUT", "contract")
	if was < LIMIT and time >= LIMIT:
		_announce("OVERTIME: EVERYONE IS REVEALED", "contract")
	if time > LIMIT:
		drained += DRAIN * delta
	_think -= delta
	if _think <= 0.0:
		_think = 0.25
		_assign(0)
		_assign(1)
		_check_player_job(0.25)
		_scout()
	_update_bags()
	_update_gold()
	var has_gold := gold_holder == player
	player._has_bag = burdened(player)
	player.bag_speed_mult = 0.6 if has_gold else 0.8
	player.bag_jump_mult = 0.7 if has_gold else 0.9

# --- jobs: who goes where ------------------------------------------------------------------

## Bags the team still wants, most urgent first
func wanted(team: int) -> Array:
	var safe := bags.filter(func(b): return b.kind == SAFE and b.team == team and b.holder == null)
	if time < OPEN:
		return safe
	var out: Array = []
	if not done[team]:
		var held := bags.filter(func(b): return b.kind == choice[team] and b.holder != null and b.holder.team == team).size()
		out = bags.filter(func(b): return b.kind == choice[team] and b.holder == null)
		out.sort_custom(func(a, b): return a.node.position.distance_to(home(team)) < b.node.position.distance_to(home(team)))
		out = out.slice(0, maxi(CONTRACTS[choice[team]].need - progress[team] - held, 0))
	return out + safe

func _assign(team: int) -> void:
	var before: Dictionary = jobs[team]
	var now := {}
	var free: Array = alive(team).filter(func(a): return not burdened(a))
	if gold_out():
		var target: Vector3 = gold.position if gold_holder == null else gold_holder.global_position
		if gold_holder and gold_holder.team != team:
			# Cut the carrier off instead of trailing behind
			target = target.lerp(home(1 - team), 0.35)
		for a in free:
			now[a] = {"pos": target, "bag": null}
		jobs[team] = now
		return
	var takers := free.duplicate()
	if player_skip > 0.0:
		takers.erase(player)
	var list := wanted(team)
	if team == 1 and raid and time < OPEN:
		list += bags.filter(func(b): return b.kind == SAFE and b.team == 0 and b.holder == null).slice(0, 2)
	var open: Array = []
	for bag in list:  # keep existing jobs so nobody flip-flops
		var keeper = null
		for a in takers:
			if before.has(a) and before[a].bag == bag:
				keeper = a
		if keeper:
			now[keeper] = {"pos": bag.node.position, "bag": bag}
			takers.erase(keeper)
			free.erase(keeper)
		else:
			open.append(bag)
	for bag in open:
		if takers.is_empty():
			break
		var at: Vector3 = bag.node.position
		var best = takers[0]
		for a in takers:
			if a.global_position.distance_to(at) < best.global_position.distance_to(at):
				best = a
		now[best] = {"pos": at, "bag": bag}
		takers.erase(best)
		free.erase(best)
	# Everyone else sets up where the money goes next
	for a in free:
		now[a] = {"pos": staging(team), "bag": null}
	jobs[team] = now

## Where the team should be heading when there is nothing to pick up
func staging(team: int) -> Vector3:
	if time >= FLARE or done[team]:
		return gold_spot
	var places: Array = CONTRACTS[choice[team]].bags.duplicate()
	places.sort_custom(func(a, b): return a.distance_to(home(team)) < b.distance_to(home(team)))
	if time < OPEN - SETUP:  # cover the safe cash first, no rushing mid
		return side(Vector3(side(places[0], team).x * 0.5, 0, 19), team)
	return places[0]

## Teammates take over a cash job the player is not going for
func _check_player_job(step: float) -> void:
	player_skip = maxf(player_skip - step, 0.0)
	var job = jobs[0].get(player)
	if job == null or job.bag == null or player.global_position.distance_to(job.pos) < 10.0:
		player_job_time = 0.0
		return
	player_job_time += step
	if player_job_time > JOB_PATIENCE:
		player_job_time = 0.0
		player_skip = 20.0

# --- intel: what your team has seen --------------------------------------------------------

func _scout() -> void:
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
	if enemy_known or choice[0] == choice[1]:
		return
	for bag in bags:
		if bag.kind != choice[1]:
			continue
		var at := bag.node.position + Vector3.UP * 0.4
		var found := _spots(bag.node.position)
		for mate in alive(0):
			if mate != player and mate.position.distance_to(at) < 20.0 and mate._can_see(mate.position + Vector3.UP * 1.2, at):
				found = true
		if found:
			enemy_known = true
			_announce("INTEL: THEY ARE ON %s" % CONTRACTS[choice[1]].name.to_upper())
			return

# --- cash and gold -------------------------------------------------------------------------

func _grabber(pos: Vector3) -> Node3D:
	for a in alive(0) + alive(1):
		if _near(a.global_position, pos):
			return a
	return null

func _update_bags() -> void:
	for bag: Bag in bags.duplicate():
		if bag.holder == null:
			bag.holder = _grabber(bag.node.position)
			if bag.holder:
				noise.make("cash", SFX.pickup, bag.holder, bag.node.position)
			if bag.holder == player:
				_announce("Cash picked up")
			elif bag.holder and bag.kind == SAFE and bag.team == 0 and bag.holder.team == 1:
				_announce("THEY ARE STEALING YOUR SAFE CASH")

		if bag.holder == null:
			continue
		bag.node.position = bag.holder.global_position + Vector3.UP * 1.3
		bag.node.visible = bag.holder != player
		if _near(bag.holder.global_position, home(bag.holder.team), BANK_RADIUS):
			_bank(bag, bag.holder.team)

## The player has a clear view of a point near the ground
func _spots(point: Vector3) -> bool:
	if not player.alive:
		return false
	var target := point + Vector3.UP * 0.4
	var cam: Camera3D = player._camera
	if not cam.is_position_in_frustum(target):
		return false
	var q := PhysicsRayQueryParameters3D.create(cam.global_position, target, 1, [player.get_rid()])
	return cam.get_world_3d().direct_space_state.intersect_ray(q).is_empty()

func _bank(bag: Bag, team: int) -> void:
	var amount := worth(bag, team)
	_pay(team, amount)
	bags.erase(bag)
	bag.node.queue_free()
	if team == 0:
		_announce("+$%d EACH BANKED" % amount, "bank")
	if bag.kind != choice[team] or done[team]:
		return
	progress[team] += 1
	var c: Dictionary = CONTRACTS[choice[team]]
	if progress[team] < c.need:
		return
	done[team] = true
	var bonus := int(c.value * BONUS * mult(team))
	_pay(team, bonus)
	if team == 0:
		_announce("CONTRACT COMPLETE  +$%d EACH%s" % [bonus,
			"" if time >= FLARE else "   GOLD WILL LAND IN %s" % spot.name], "contract")
	else:
		enemy_known = true
		_announce("THEY FINISHED %s" % c.name.to_upper())

## True while enough cash is left for the team to finish its contract
func possible(team: int) -> bool:
	if done[team] or time < OPEN:
		return true
	var left := bags.filter(func(b): return b.kind == choice[team]).size()
	return progress[team] + left >= CONTRACTS[choice[team]].need

func gold_out() -> bool:
	return is_instance_valid(gold)

func _update_gold() -> void:
	if not gold_out():
		return
	if gold_holder == null:
		gold_holder = _grabber(gold.position)
		if gold_holder:
			_announce("YOU HAVE THE GOLD" if gold_holder == player else "%s HAS THE GOLD" % actor_name(gold_holder).to_upper(), "pickup")
	if gold_holder:
		gold.position = gold_holder.global_position + Vector3.UP * 1.45
		gold.visible = gold_holder != player
		if _near(gold_holder.global_position, home(gold_holder.team), BANK_RADIUS):
			_end(gold_holder.team, "Gold secured" if gold_holder.team == 0 else "They banked the gold")

# --- deaths and round end ------------------------------------------------------------------

func actor_name(who: Node3D) -> String:
	return "You" if who == player else who.record.name

func actor_died(who: Node3D, by: Node3D) -> void:
	if who != player and not who in bots:
		return  # left over from the last round
	if gold_holder == who:
		gold_holder = null
		gold.position = who.global_position
		gold.visible = true
	for bag in bags:
		if bag.holder == who:
			bag.holder = null
			bag.node.position = who.global_position
			bag.node.visible = true
	_log("%s  >  %s" % [actor_name(by) if by else "Grenade", actor_name(who)],
		Color(0.45, 0.75, 1) if who.team == 1 else Color(1, 0.45, 0.4))
	if who == player or who == watching:
		watching = null
		watch_next()
	if over > 0.0:
		return
	for team in 2:
		if alive(team).is_empty():
			_end(1 - team, "Enemy team wiped" if team == 1 else "Your team was wiped")
			return

func _end(winner: int, why: String) -> void:
	if over > 0.0:
		return
	var loser := 1 - winner
	score[winner] += 1
	# The winner sweeps up every bag nobody banked; the loser gets the loss bonus
	var loose := 0
	for bag in bags:
		loose += worth(bag, winner)
	_pay(winner, loose)
	streak[winner] = maxi(streak[winner] - 1, 0)
	var consolation: int = LOSS_BASE + LOSS_STEP * mini(streak[loser], LOSS_STEPS)
	streak[loser] += 1
	_pay(loser, consolation)
	won = winner == 0
	summary = "%s.   %s   You made $%d.   Their contract: %s" % [why,
		"Loose cash $%d." % loose if won else "Loss bonus $%d." % consolation, earned, CONTRACTS[choice[1]].name]
	over = SUMMARY
	if score[winner] >= WIN_SCORE:
		summary = "MATCH %s  %d : %d" % ["WON" if won else "LOST", score[0], score[1]]
		score = [0, 0]
		streak = [0, 0]
		player.money = START_MONEY
		player.alive = false  # everyone starts the next match on pistols
		for r in roster[0] + roster[1]:
			r.money = START_MONEY
			r.gun = "Pistol"
			r.armour = false

func _process(delta: float) -> void:
	event_time = maxf(event_time - delta, 0.0)
	for f in feed:
		f[2] -= delta
	feed = feed.filter(func(f): return f[2] > 0.0)

# --- what the HUD should tell the player ---------------------------------------------------

func headline() -> Array:
	var c: Dictionary = CONTRACTS[choice[0]]
	if over > 0.0:
		return ["ROUND WON" if won else "ROUND LOST", summary]
	if not player.alive:
		return ["YOU ARE DOWN", "Watching %s   (click for the next teammate)" % (actor_name(watching) if watching else "nobody")]
	if gold_holder == player:
		return ["TAKE THE GOLD TO YOUR BANK", "Bank it and you win the round"]
	if carried_by(player) > 0:
		var sum := 0
		for bag in bags:
			if bag.holder == player:
				sum += worth(bag, 0)
		return ["BANK THE CASH", "$%d for everyone on your team" % sum]
	if gold_out():
		if gold_holder == null:
			return ["GRAB THE GOLD", "First team to bank it wins the round"]
		if gold_holder.team == 0:
			return ["PROTECT %s" % actor_name(gold_holder).to_upper(), "They have the gold. Get them home"]
		return ["STOP THE GOLD CARRIER", "They win if it reaches their bank"]
	if time < OPEN:
		var left := bags.filter(func(b): return b.kind == SAFE and b.team == 0).size()
		if left > 0:
			return ["SECURE YOUR SAFE CASH", "%d left near your base.  Contract cash drops in %d s" % [left, ceili(OPEN - time)]]
		return ["SET UP FOR %s" % c.name.to_upper(), "%s.  Drops in %d s" % [c.where, ceili(OPEN - time)]]
	if done[0] or time >= FLARE:
		return ["HOLD %s" % spot.name, "Gold lands in %d s" % ceili(GOLD - time)]
	if not possible(0):
		return ["CONTRACT LOST", "Regroup for the gold.  Location shown in %d s" % ceili(FLARE - time)]
	return ["CONTRACT: %s   %d / %d" % [c.name.to_upper(), progress[0], c.need], "Grab the marked cash and bring it to your bank"]

## [position, label, colour, is this your own job]. Only things your team is allowed to know.
func markers() -> Array:
	var out: Array = []
	var green := Color(0.35, 1, 0.45)
	var orange := Color(1, 0.62, 0.2)
	var yellow := Color(1, 0.88, 0.25)
	if time < 0.0 or over > 0.0:
		return out
	if player.alive and burdened(player):
		out.append([HOME, "BANK", Color(0.4, 0.7, 1), true])
	var job = jobs[0].get(player)
	for bag in bags:
		var mine: bool = bag.kind == choice[0] or (bag.kind == SAFE and bag.team == 0)
		if mine and bag.holder == null:
			out.append([bag.node.position, "SAFE $%d" % worth(bag, 0) if bag.kind == SAFE else "CONTRACT $%d" % worth(bag, 0),
				green if bag.kind == SAFE else orange, job != null and job.bag == bag])
	if time < OPEN:
		for pos in CONTRACTS[choice[0]].bags:
			out.append([pos, "%d s" % ceili(OPEN - time), orange, false])
	if gold_out():
		if gold_holder != player:
			out.append([gold.position, "GOLD", yellow, true])
	elif done[0] or time >= FLARE:
		out.append([gold_spot, "GOLD IN %d" % ceili(GOLD - time), yellow, not burdened(player)])
	return out

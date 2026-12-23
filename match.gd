extends Node
## 5v5 round loop. Each round is a race: first team to bank TARGET wins. Killing helps, cash decides.
## Teams are indexed 0 = yours (home at +Z), 1 = theirs. All cash values are per player.

const Bot := preload("res://bot.gd")
const Hud := preload("res://objective_hud.gd")
const NoiseMaker := preload("res://noise.gd")
const Effects := preload("res://fx.gd")
const BAG := preload("res://assets/models/bag.glb")
const BAR := preload("res://assets/models/gold.glb")
const SFX := {
	"pickup": preload("res://assets/sounds/pickup.ogg"),
	"bank": preload("res://assets/sounds/bank.ogg"),
	"contract": preload("res://assets/sounds/contract.ogg"),
	"loot": preload("res://assets/sounds/loot.ogg"),
	"beep": preload("res://assets/sounds/beep.wav"),
}
const MEMORY := 3.0       # seconds a spotted enemy stays on your team's minimap
const TEAM_SIZE := 5
const BUY := 15.0
const OPEN := 22.0        # contract cash drops
const FLARE := 52.0       # everyone sees where the gold will land
const GOLD := 62.0
const LIMIT := 115.0      # most cash banked wins; if level, next cash banked wins
const TARGET := 4500      # bank this much and the round is yours
const GOLD_VALUE := 3000  # and it closes the round, so you can only bank it if it puts you ahead
const WIPE_CLOCK := 35.0  # after a wipe, seconds the survivors have to get ahead on cash
const SUMMARY := 5.0      # pause after a round
const WIN_BONUS := 1500
const WIN_SCORE := 7
const START_MONEY := 800
const MAX_MONEY := 16000
const LOSS_BASE := 1400   # same curve as CS: 1400, 1900, 2400, 2900, 3400
const LOSS_STEP := 500
const LOSS_STEPS := 4
const BONUS := 0.5        # finishing a contract pays this much of its value on top
const BANK_RADIUS := 3.5
# Seconds of standing still, making noise, to take cash
const GRAB_SAFE := 2.0
const GRAB_CASH := {0: 5.0, 1: 4.0, 2: 8.0}   # by contract
const GRAB_GOLD := 6.0
const JOB_PATIENCE := 15.0  # seconds before a teammate takes over a job you ignore

# Positions below are for your side. The other team gets them rotated half a turn.
const HOME := Vector3(0, 0, 41)
const SAFE := -1
const SAFE_VALUE := 300
const SAFE_BAGS := [Vector3(-30, 0, 28), Vector3(0, 0, 24.5), Vector3(30, 0, 28)]
const SPAWNS := [
	{"name": "Base", "cost": 0, "pos": Vector3(0, 0, 41)},
	{"name": "Left flank", "cost": 300, "pos": Vector3(-20, 0, 27)},
	{"name": "Right flank", "cost": 300, "pos": Vector3(20, 0, 27)},
	{"name": "Mid push", "cost": 500, "pos": Vector3(0, 0, 27)},
]
const FORMATION := [Vector3(0, 0, 0), Vector3(-1.5, 0, 0.7), Vector3(1.5, 0, 0.7), Vector3(-3, 0, 1.4), Vector3(3, 0, 1.4)]
# The three open sites. All contract cash and the gold land on one of them.
const GOLD_SPOTS := [
	{"name": "THE VAULT", "pos": Vector3(0, 0, 0)},
	{"name": "THE MARKET", "pos": Vector3(-24, 0, 0)},
	{"name": "THE DEPOT", "pos": Vector3(24, 0, 0)},
]
# One security camera console per site, in the same order. Stand by it to take it; more of you is faster.
# Yours spots running enemies on that site. Hold two when the contracts open and you learn theirs.
const CAMS := [Vector3(3, 0, 0), Vector3(-20.4, 0, 0), Vector3(20.4, 0, 0)]
const CAM_RADIUS := 2.2
const CAM_TIME := 3.0
const CAM_PAY := 100      # each, the first time your team takes it
const CAM_PING := 1.2     # seconds between sweeps
const CAM_SEES := 2.4     # metres a second; walking and crouching stay under it
# Where a team waits before hitting a site: in its own house, by the doors and windows. Offsets from the site.
const HOLDS := [
	[Vector3(-3, 0, 11), Vector3(3, 0, 11), Vector3(-5.8, 0, 10.4), Vector3(5.8, 0, 10.4), Vector3(0, 0, 12.6)],
	[Vector3(-1.6, 0, 11), Vector3(1.6, 0, 11), Vector3(-4.6, 0, 10.6), Vector3(4.6, 0, 10.6), Vector3(0, 0, 12.6)],
]
# Shared pool, picked in secret. Bag spots are mirrored so neither side is favoured.
# need = bags your team must bank to finish the contract
const CONTRACTS := [
	{"name": "Fast cash", "value": 900, "need": 1, "where": "Market or depot", "risk": "LOW", "bags": [Vector3(24, 0, 5), Vector3(-24, 0, -5)]},
	{"name": "Quota", "value": 1600, "need": 2, "where": "Market and depot", "risk": "MEDIUM", "bags": [Vector3(32, 0, 3), Vector3(-16, 0, 3.5), Vector3(16, 0, -3.5), Vector3(-32, 0, -3)]},
	{"name": "Heavy haul", "value": 2200, "need": 1, "where": "The vault, dead centre", "risk": "HIGH", "bags": [Vector3(0, 0, 0)]},
]
# Bot skill, both teams alike. react = seconds before shooting, track = how well aim follows a moving target,
# spread = degrees of error, kick = extra error per bullet in a burst
const LEVELS := [
	{"name": "EASY", "react": 0.75, "track": 4.0, "spread": 2.3, "kick": 0.5},
	{"name": "NORMAL", "react": 0.55, "track": 5.5, "spread": 1.6, "kick": 0.36},
	{"name": "HARD", "react": 0.42, "track": 7.0, "spread": 1.1, "kick": 0.27},
]
const SITE_NAMES := ["VAULT", "MARKET", "DEPOT"]
const NAMES := [["Mason", "Reyes", "Kovac", "Idris"], ["Viper", "Rook", "Dutch", "Silas", "Marek"]]

class Bag:
	var node: Node3D
	var kind := SAFE       # contract index, or SAFE
	var team := 0          # whose safe cash it is
	var holder: Node3D
	var taker: Node3D      # who is working on it
	var taken := 0.0       # seconds they have put in

var player: CharacterBody3D
var arena: Node3D
var score := [0, 0]
var time := 0.0            # negative during the buy phase
var over := 0.0            # counts down after a round ends
var choice := [0, 0]       # contract picked by each team
var spawn := [0, 0]        # spawn picked by each team
var progress := [0, 0]     # contract bags banked
var done := [false, false]
var banked := [0, 0]       # the race, before any comeback multiplier
var lives := [0, 0]        # revives earned and not used yet
var fallen := [[], []]     # who is down, in order
var wiped := -1            # team with nobody left, while the others try to get ahead
var wipe_left := 0.0
var streak := [0, 0]       # losses in a row, drives the loss bonus
var roster := [[], []]     # what each bot keeps between rounds
var bots: Array = []       # both teams
var bags: Array[Bag] = []  # every bag not banked yet, carried ones included

var gold: Node3D
var flare: Node3D
var spot: Dictionary = GOLD_SPOTS[0]
var gold_spot: Vector3 = GOLD_SPOTS[0].pos
var gold_holder: Node3D
var gold_taker: Node3D
var gold_taken := 0.0
var _loot_noise := 0.0
var focus := [0, 0]        # site each team is playing for
var _stage := ["", ""]
var go_at := [0.0, 0.0]    # when the team hits that site together
var hit_site := [false, false]
var _aims := [{}, {}]      # where this hit still wants utility
var enemy_known := false   # you have worked out their contract
var cam_owner := [-1, -1, -1]
var cam_by := [-1, -1, -1]       # who is taking it
var cam_done := [0.0, 0.0, 0.0]  # how far they are, 0 to 1
var cam_fight := [false, false, false]
var _cam_paid := {}
var _cam_plan := [[], []]        # the two each team opens on
var _cam_ping := 0.0
var _cam_last := {}              # actor -> where the last sweep saw them
var _cam_lights: Array = []
var _cam_beep := 0.0
var stats := {}                  # name -> [kills, deaths], whole match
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
var level := 0
var rounds := 0            # since the game started
var noise: Node
var fx: Node3D
var seen := {}             # enemy -> [last position, time], only what your team has laid eyes on
var _think := 0.0
var _audio: AudioStreamPlayer

func _ready() -> void:
	for team in 2:
		for n in NAMES[team]:
			roster[team].append({"name": n, "money": START_MONEY, "gun": "Pistol", "armour": false, "nades": []})
	var layer := CanvasLayer.new()
	add_child(layer)
	var hud := Hud.new()
	hud.game = self
	layer.add_child(hud)
	noise = NoiseMaker.new()
	noise.game = self
	add_child(noise)
	fx = Effects.new()
	get_parent().add_child.call_deferred(fx)
	_audio = AudioStreamPlayer.new()
	_audio.bus = "Soft"
	_audio.volume_db = -6.0
	_audio.max_polyphony = 4
	add_child(_audio)
	for s in [1, -1]:  # painted outline round each drop-off
		var paint := Color(0.2, 0.42, 0.8) if s > 0 else Color(0.8, 0.22, 0.15)
		for k in [-1, 1]:
			_marker(HOME * s + Vector3(0, 0, 2.5 * k), paint, Vector3(7.14, 0.022, 0.14))
			_marker(HOME * s + Vector3(3.5 * k, 0, 0), paint, Vector3(0.14, 0.022, 5))
	_build_cams()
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
	event_time = 2.6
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

## Payouts (not the race) rise with the deficit (capped at 3). Return 1.0 for ranked.
func mult(team: int) -> float:
	return 1.0 + 0.2 * clampi(score[1 - team] - score[team], 0, 3)

## What a bag counts for in the race
func value(bag: Bag) -> int:
	return SAFE_VALUE if bag.kind == SAFE else int(float(CONTRACTS[bag.kind].value) / CONTRACTS[bag.kind].need)

## What a bag pays each player
func worth(bag: Bag, team: int) -> int:
	return value(bag) if bag.kind == SAFE else int(value(bag) * mult(team))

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
		if not r.armour and r.money >= (650 if r.gun != "Pistol" or b.index % 2 == 1 else 1300):
			r.money -= 650
			r.armour = true
		# Utility is how they take space
		var want: Array = ["Smoke", "Flash", "Fire", "HE"].slice(b.index % 3) if b.index % 2 == 0 or r.money > 1500 else []
		for kind in want:
			var price: int = player._weapon.NADES[kind]
			if r.nades.size() < 2 and r.money >= price:
				r.money -= price
				r.nades.append(kind)
		b.equip()

# --- round ---------------------------------------------------------------------------------

func _new_round() -> void:
	# Survivors keep their kit, the dead start again
	for b in bots:
		if b.health <= 0:
			b.record.gun = "Pistol"
			b.record.armour = false
			b.record.nades = []
	var old: Array = bots + [gold, flare]
	for bag in bags:
		old.append(bag.node)
	old.append_array(get_tree().get_nodes_in_group("grenades"))
	old.append_array(get_tree().get_nodes_in_group("smoke"))
	for n in old:
		if is_instance_valid(n):
			n.queue_free()
	fx.clear()
	bots.clear()
	bags.clear()
	feed.clear()
	seen.clear()
	gold = null
	flare = null
	gold_holder = null
	gold_taker = null
	_stage = ["", ""]
	hit_site = [false, false]
	progress = [0, 0]
	done = [false, false]
	banked = [0, 0]
	lives = [0, 0]
	fallen = [[], []]
	wiped = -1
	jobs = [{}, {}]
	spawn = [0, 0]
	enemy_known = false
	cam_owner = [-1, -1, -1]
	cam_by = [-1, -1, -1]
	cam_done = [0.0, 0.0, 0.0]
	cam_fight = [false, false, false]
	_cam_paid.clear()
	_cam_last.clear()
	_paint_cams()

	earned = 0
	over = 0.0
	player_job_time = 0.0
	player_skip = 0.0
	event_time = 0.0
	time = -BUY
	rounds += 1
	spot = GOLD_SPOTS.pick_random()
	gold_spot = spot.pos
	choice[1] = randi() % CONTRACTS.size()
	raid = randf() < 0.2
	player._weapon.restock(not player.alive)
	player.revive()
	player.frozen = true
	player._has_bag = false
	for team in 2:
		for i in roster[team].size():
			get_parent().add_child.call_deferred(_make_bot(team, i))
	_place(0)
	_place(1)

func _make_bot(team: int, i: int) -> Node3D:
	var b := Bot.new()
	b.game = self
	b.team = team
	b.record = roster[team][i]
	b.index = i
	bots.append(b)
	return b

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
		# Open on the site your contract needs, plus one more
		var first := site_of(CONTRACTS[choice[team]].bags[0]) if choice[team] == 2 else randi_range(1, 2)
		var others := [0, 1, 2].filter(func(i): return i != first)
		_cam_plan[team] = [first, others.pick_random()]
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
	elif key == KEY_G and time < -1.0:
		time = -1.0   # ready early
	elif key == KEY_G and time >= OPEN and holding(0):
		go_at[0] = time
	elif key == KEY_F9:
		level = (level + 1) % LEVELS.size()
		_announce("BOTS: %s" % LEVELS[level].name)
	elif key == KEY_F10:
		player.immortal = not player.immortal
		_announce("PRACTICE MODE %s" % ("ON: YOU CANNOT DIE" if player.immortal else "OFF"))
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
		if cam_owner.count(0) >= 2 and not enemy_known:
			enemy_known = true
			_announce("CAMERAS SHOW THEIR CONTRACT: %s" % CONTRACTS[choice[1]].name.to_upper(), "contract")
	if was < FLARE and time >= FLARE:
		flare = _marker(gold_spot, Color(1, 0.75, 0.1), Vector3(0.2, 30, 0.2))
		_announce("GOLD IS COMING TO %s" % spot.name, "contract")
	if was < GOLD and time >= GOLD:
		gold = _prop(BAR, gold_spot, 0.4)
		_announce("THE GOLD IS OUT", "contract")
	if was < LIMIT and time >= LIMIT and wiped < 0:
		if banked[0] != banked[1]:
			_end(0 if banked[0] > banked[1] else 1, "Time. Most cash banked wins")
			return
		_announce("SUDDEN DEATH: NEXT CASH BANKED WINS", "contract")
	if wiped >= 0:
		wipe_left -= delta
		if wipe_left <= 0.0:
			_end(wiped, "They could not catch your cash" if wiped == 0 else "You wiped them, but they banked as much as you or more")
			return
	_think -= delta
	if _think <= 0.0:
		_think = 0.25
		_bring_back(0)
		_bring_back(1)
		for team in 2:
			_lead(team)
			_assign(team)
		_check_player_job(0.25)
		_scout()
	_update_cams(delta)
	_loot_noise -= delta
	player.looting = false
	_update_bags(delta)
	if over <= 0.0:
		_update_gold(delta)
	if _loot_noise <= 0.0:
		_loot_noise = 0.8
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
	if holding(team):
		return safe
	if not done[team]:
		var held := bags.filter(func(b): return b.kind == choice[team] and b.holder != null and b.holder.team == team).size()
		out = bags.filter(func(b): return b.kind == choice[team] and b.holder == null and site_of(b.node.position) == focus[team])
		out.sort_custom(func(a, b): return a.node.position.distance_to(home(team)) < b.node.position.distance_to(home(team)))
		out = out.slice(0, maxi(CONTRACTS[choice[team]].need - progress[team] - held, 0))
	# Then anything else lying around: it all counts in the race
	if done[team] or not possible(team) or wiped == 1 - team:
		var rest := bags.filter(func(b): return b.holder == null and not b in out and not b in safe and (b.kind != SAFE or wiped == 1 - team))
		rest.sort_custom(func(a, b): return a.node.position.distance_to(home(team)) < b.node.position.distance_to(home(team)))
		out += rest.slice(0, 2)
	return out + safe

func _assign(team: int) -> void:
	var before: Dictionary = jobs[team]
	var now := {}
	var free: Array = alive(team).filter(func(a): return not burdened(a))
	if gold_out() and (gold_holder != null or not holding(team)):
		var target: Vector3 = gold.position if gold_holder == null else gold_holder.global_position
		if gold_holder and gold_holder.team != team:
			# Cut the carrier off instead of trailing behind
			target = target.lerp(home(1 - team), 0.35)
		# Everyone chases an enemy carrier. Otherwise most go for the gold and the rest keep banking
		var chasing := free.size()
		if gold_holder == null or gold_holder.team == team:
			chasing = maxi(ceili(free.size() * 0.6), free.size() - wanted(team).size())
		free.sort_custom(func(a, b): return a != b and (a == player or (b != player and a.global_position.distance_to(target) < b.global_position.distance_to(target))))
		for a in free.slice(0, chasing):
			now[a] = {"pos": target, "bag": null}
		free = free.slice(chasing)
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
	# Opening: split up and take the cameras together
	if time < OPEN:
		var left: Array = _cam_plan[team].filter(func(i): return cam_owner[i] != team)
		for a in free.duplicate():
			if left.is_empty():
				break
			var i: int = left[(1 if a == player else a.index) % left.size()]
			if a == player:
				for j in left:
					if a.global_position.distance_to(CAMS[j]) < a.global_position.distance_to(CAMS[i]):
						i = j
			var off := Vector3.ZERO if a == player else Vector3(0.7, 0, 0).rotated(Vector3.UP, a.index * 1.7)
			now[a] = {"pos": CAMS[i] + off, "bag": null, "cam": i}
			free.erase(a)
	# Everyone else waits by the site, then covers it once the team goes in
	for a in free:
		now[a] = {"pos": post(a, team), "bag": null}
	jobs[team] = now

func site_of(pos: Vector3) -> int:
	return 0 if absf(pos.x) < 12.0 else 1 if pos.x < 0.0 else 2

func holding(team: int) -> bool:
	return time < go_at[team] and wiped < 0

func post(who: Node3D, team: int) -> Vector3:
	var i: int = 4 if who == player else who.index
	var site: Vector3 = GOLD_SPOTS[focus[team]].pos
	if holding(team):
		return site + side(HOLDS[mini(focus[team], 1)][i], team)
	return site + side(Vector3(4.5, 0, 0).rotated(Vector3.UP, i * TAU / 5.0 + 0.6), team)

## Picks the site to play for and when to hit it. The team sets up quietly, then goes in together.
func _lead(team: int) -> void:
	var site: int = focus[team]
	var stage := "gold"
	if time < FLARE and not done[team] and possible(team):
		stage = "contract"
		var spots: Array = CONTRACTS[choice[team]].bags if time < OPEN else \
			bags.filter(func(b): return b.kind == choice[team] and b.holder == null).map(func(b): return b.node.position)
		var here := spots.filter(func(p): return site_of(p) == focus[team])
		if not spots.is_empty() and (here.is_empty() or _stage[team] == ""):
			spots = spots.duplicate()
			spots.sort_custom(func(a, b): return a.distance_to(home(team)) < b.distance_to(home(team)))
			site = site_of(spots[0])
	elif time >= FLARE or done[team]:
		site = GOLD_SPOTS.find(spot)
	if stage + str(site) != _stage[team]:
		_stage[team] = stage + str(site)
		focus[team] = site
		hit_site[team] = false
		go_at[team] = maxf((OPEN if stage == "contract" else GOLD - 3.0) + randf_range(1.0, 5.0), time + 6.0 if time > OPEN else 0.0)
	if not hit_site[team] and time >= go_at[team] - 1.5:
		hit_site[team] = true
		_plan_utility(team)
		if team == 0:
			_announce("GO: HIT %s" % GOLD_SPOTS[site].name, "contract")

	if hit_site[team] and time < go_at[team] + 6.0:
		_throw_utility(team)

## Utility before bodies: smoke their way in, flash the site, burn the hiding place
func _plan_utility(team: int) -> void:
	var site: Vector3 = GOLD_SPOTS[focus[team]].pos
	_aims[team] = {
		"Smoke": [site + side(Vector3(0, 0, -5), team), site + side(Vector3(-5, 0, -5), team)],
		"Flash": [site + Vector3.UP * 1.5, site + side(Vector3(3, 1.5, -5), team)],
		"Fire": [site + side(Vector3(6, 0, -5), team), site + side(Vector3(-6, 0, -6.5), team)],
		"HE": [site + side(Vector3(5, 0, -6), team), site],
	}

func _throw_utility(team: int) -> void:
	var aims: Dictionary = _aims[team]
	for b in alive(team):
		if b == player or b.grabbing:
			continue
		for kind in b.record.nades.duplicate():
			if aims[kind].is_empty():
				continue
			if b.toss(kind, aims[kind][0]):
				aims[kind].pop_front()
				break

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

# --- cameras: the opening race, and eyes for the rest of the round --------------------------

func _update_cams(delta: float) -> void:
	_cam_beep -= delta
	for i in CAMS.size():
		var here := [0, 0]
		for team in 2:
			here[team] = alive(team).filter(func(a): return _near(a.global_position, CAMS[i], CAM_RADIUS) and a.global_position.y < 0.6).size()
		cam_fight[i] = here[0] > 0 and here[1] > 0
		if cam_fight[i]:
			continue
		var team := 0 if here[0] > 0 else 1
		if here[team] == 0 or cam_owner[i] == team:
			cam_done[i] = maxf(cam_done[i] - delta * 0.5, 0.0)
			continue
		if cam_by[i] != team:
			cam_by[i] = team
			cam_done[i] = 0.0
		cam_done[i] += delta * [1.0, 1.6, 2.0][mini(here[team], 3) - 1] / CAM_TIME
		if _cam_beep <= 0.0:
			_cam_beep = 0.5
			var who: Node3D = alive(team).filter(func(a): return _near(a.global_position, CAMS[i], CAM_RADIUS))[0]
			noise.make("beep", SFX.beep, who, CAMS[i] + Vector3.UP, 0.0, 1.0 + cam_done[i] * 0.5)
		if cam_done[i] >= 1.0:
			cam_done[i] = 0.0
			cam_owner[i] = team
			_paint_cams()
			if not _cam_paid.has([team, i]):
				_cam_paid[[team, i]] = true
				_pay(team, CAM_PAY)
			_announce("%s CAMERA %s" % [SITE_NAMES[i], "IS YOURS  +$%d" % CAM_PAY if team == 0 else "LOST"], "pickup" if team == 0 else "")
	_cam_ping -= delta
	if _cam_ping > 0.0:
		return
	_cam_ping = CAM_PING
	for a in alive(0) + alive(1):
		var pos: Vector3 = a.global_position
		var quick: bool = _cam_last.has(a) and Vector2(pos.x - _cam_last[a].x, pos.z - _cam_last[a].z).length() / CAM_PING > CAM_SEES
		_cam_last[a] = pos
		if not quick or absf(pos.z) > 9.0:
			continue
		var i := site_of(pos)
		if cam_owner[i] != 1 - a.team or (absf(pos.x) > 10.0 and absf(pos.x) < 14.0):
			continue
		if a.team == 1:
			seen[a] = [pos, time]
		else:
			for b in alive(1):
				if b.global_position.distance_to(pos) < 22.0:
					b.hear(pos, 6.0, "camera")

func _paint_cams() -> void:
	for i in _cam_lights.size():
		_cam_lights[i].albedo_color = [Color(0.3, 0.32, 0.34), Color(0.15, 0.5, 1), Color(1, 0.2, 0.14)][cam_owner[i] + 1]
		_cam_lights[i].emission = _cam_lights[i].albedo_color

## A steel console with a lit screen in its owner's colour
func _build_cams() -> void:
	for at in CAMS:
		var steel := StandardMaterial3D.new()
		steel.albedo_color = Color(0.17, 0.19, 0.21)
		steel.metallic = 0.5
		steel.roughness = 0.5
		var screen := StandardMaterial3D.new()
		screen.emission_enabled = true
		screen.emission_energy_multiplier = 0.7
		_cam_lights.append(screen)
		for part in [[Vector3(0, 0.45, 0), Vector3(0.4, 0.9, 0.6), steel], [Vector3(0, 1.02, 0), Vector3(0.12, 0.3, 0.6), steel],
				[Vector3(0, 1.03, 0), Vector3(0.135, 0.22, 0.5), screen], [Vector3(0, 1.75, 0), Vector3(0.05, 1.2, 0.05), steel],
				[Vector3(0, 2.38, 0), Vector3(0.16, 0.12, 0.34), steel], [Vector3(0, 2.38, 0), Vector3(0.18, 0.05, 0.36), screen]]:
			var m := MeshInstance3D.new()
			var box := BoxMesh.new()
			box.size = part[1]
			m.mesh = box
			m.material_override = part[2]
			m.position = at + part[0]
			get_parent().add_child.call_deferred(m)
	_paint_cams()

# --- cash and gold -------------------------------------------------------------------------

func _reaching(a: Node3D, pos: Vector3) -> bool:
	if not _near(a.global_position, pos) or a.health <= 0:
		return false
	return a.using() if a == player else a.grabbing

## Who is taking the thing at pos. Letting go, dying or fighting starts it over.
func _taker(pos: Vector3, current: Node3D) -> Node3D:
	if is_instance_valid(current) and _reaching(current, pos):
		return current
	for a in alive(0) + alive(1):
		if _reaching(a, pos):
			return a
	return null

func grab_time(bag: Bag) -> float:
	return GRAB_SAFE if bag.kind == SAFE else GRAB_CASH[bag.kind]

func _working(who: Node3D, pos: Vector3) -> void:
	if who == player:
		player.looting = true
	if _loot_noise <= 0.0:
		noise.make("loot", SFX.loot, who, pos, 3.0, randf_range(0.95, 1.05))

## [seconds left, share done] of what the player is taking, [] if nothing
func grab_state() -> Array:
	for bag in bags:
		if bag.holder == null and bag.taker == player and player.looting:
			return [grab_time(bag) - bag.taken, bag.taken / grab_time(bag)]
	if gold_out() and gold_holder == null and gold_taker == player and player.looting:
		return [GRAB_GOLD - gold_taken, gold_taken / GRAB_GOLD]
	return []

## Seconds it takes to grab what is at the player's feet, 0 if nothing is
func in_reach() -> float:
	for bag in bags:
		if bag.holder == null and _near(player.global_position, bag.node.position):
			return grab_time(bag)
	return GRAB_GOLD if gold_out() and gold_holder == null and _near(player.global_position, gold.position) else 0.0

func _update_bags(delta: float) -> void:
	for bag: Bag in bags.duplicate():
		if bag.holder == null:
			var who := _taker(bag.node.position, bag.taker)
			if who != bag.taker:
				bag.taken = 0.0
			bag.taker = who
			if who == null:
				continue
			_working(who, bag.node.position)
			bag.taken += delta
			if bag.taken < grab_time(bag):
				continue
			bag.holder = who
			bag.taker = null
			bag.taken = 0.0
			noise.make("cash", SFX.pickup, bag.holder, bag.node.position)
			if bag.kind == SAFE and bag.team == who.team:
				_bank(bag, who.team)   # your own stash goes straight on the books, no walk back
				continue
			if bag.holder == player:
				pass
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
	banked[team] += value(bag)
	bags.erase(bag)
	bag.node.queue_free()
	if team == 0:
		_announce("+$%d EACH BANKED" % amount, "bank")
	else:
		_announce("THEY BANKED $%d" % value(bag))
	if bag.kind == choice[team] and not done[team]:
		progress[team] += 1
		if progress[team] >= CONTRACTS[choice[team]].need:
			_finish_contract(team)
	_check_race(team)

## Ends the round if this team's latest cash decided it
func _check_race(team: int) -> void:
	if over > 0.0:
		return
	var ahead: bool = banked[team] > banked[1 - team]
	if banked[team] >= TARGET:
		_end(team, "%s banked $%d first" % ["You" if team == 0 else "They", TARGET])
	elif ahead and wiped == 1 - team:
		_end(team, "Wiped out and overtaken" if team == 1 else "You wiped them and took the lead")
	elif ahead and time > LIMIT:
		_end(team, "Sudden death")

func _finish_contract(team: int) -> void:
	var c: Dictionary = CONTRACTS[choice[team]]
	done[team] = true
	lives[team] += 1
	banked[team] += int(c.value * BONUS)
	var bonus := int(c.value * BONUS * mult(team))
	_pay(team, bonus)
	if team == 0:
		_announce("CONTRACT COMPLETE  +$%d EACH%s%s" % [bonus, "" if fallen[0].is_empty() else "   TEAMMATE BACK",
			"" if time >= FLARE else "   GOLD WILL LAND IN %s" % spot.name], "contract")
	else:
		enemy_known = true
		_announce("THEY FINISHED %s" % c.name.to_upper())

## A finished contract brings one fallen teammate back at the bank. Unused, it waits for the next death.
func _bring_back(team: int) -> void:
	if lives[team] <= 0 or fallen[team].is_empty():
		return
	lives[team] -= 1
	var who: Node3D = player if player in fallen[team] else fallen[team][0]
	fallen[team].erase(who)
	if who == player:
		watching = null
		player._weapon.restock(true)
		player.revive()
		player.spawn_at(home(0), 0.0)
		_announce("YOU ARE BACK IN", "contract")
		return
	who.record.gun = "Pistol"
	who.record.armour = false
	who.record.nades = []
	bots.erase(who)
	who.queue_free()
	var b := _make_bot(team, who.index)
	b.position = home(team)
	b.rotation.y = PI if team == 0 else 0.0
	get_parent().add_child(b)
	b.reset_physics_interpolation()
	_log("%s is back" % actor_name(b), Color(0.45, 0.75, 1) if team == 0 else Color(1, 0.45, 0.4))

## The gold closes the round, so it only counts if it puts you in front
func gold_wins(team: int) -> bool:
	return banked[team] + GOLD_VALUE > banked[1 - team]

## True while enough cash is left for the team to finish its contract
func possible(team: int) -> bool:
	if done[team] or time < OPEN:
		return true
	var left := bags.filter(func(b): return b.kind == choice[team]).size()
	return progress[team] + left >= CONTRACTS[choice[team]].need

func gold_out() -> bool:
	return is_instance_valid(gold)

func _update_gold(delta: float) -> void:
	if not gold_out():
		return
	if gold_holder == null:
		var who := _taker(gold.position, gold_taker)
		if who != gold_taker:
			gold_taken = 0.0
		gold_taker = who
		if who == null:
			return
		_working(who, gold.position)
		gold_taken += delta
		if gold_taken >= GRAB_GOLD:
			gold_holder = who
			gold_taker = null
			gold_taken = 0.0
			_announce("YOU HAVE THE GOLD" if gold_holder == player else "%s HAS THE GOLD" % actor_name(gold_holder).to_upper(), "pickup")
	if gold_holder:
		gold.position = gold_holder.global_position + Vector3.UP * 1.45
		gold.visible = gold_holder != player
		var team: int = gold_holder.team
		if _near(gold_holder.global_position, home(team), BANK_RADIUS) and gold_wins(team):
			banked[team] += GOLD_VALUE
			_pay(team, GOLD_VALUE)
			_end(team, "Gold secured" if team == 0 else "They banked the gold")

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
	fallen[who.team].append(who)
	_log_kill(by, who)
	if who == player or who == watching:
		watching = null
		watch_next()
	var team: int = who.team
	if over > 0.0 or not alive(team).is_empty() or lives[team] > 0:
		return
	var other := 1 - team
	if alive(other).is_empty() and lives[other] <= 0:
		_end(other if banked[other] > banked[team] else team, "Nobody left. Most cash banked wins")
	elif banked[other] > banked[team]:
		_end(other, "Enemy team wiped, and you had more cash" if other == 0 else "Your team was wiped, and they had more cash")
	else:
		wiped = team
		wipe_left = WIPE_CLOCK
		_announce("THEY ARE DOWN. GET AHEAD ON CASH" if team == 1 else "YOUR TEAM IS DOWN. THEY MUST BEAT YOUR CASH", "contract")

## Kill feed row: who, with what, headshot or not, whom
func _log_kill(by: Node3D, who: Node3D) -> void:
	var gun := "Grenade"
	if by == player:
		gun = player._weapon.current if player._weapon.nade == "" else player._weapon.nade
	elif by:
		gun = by.record.gun
	var head: bool = by == player and player._weapon._hit_head and player._weapon._hit_time > 0.1 and gun != "Knife"
	feed.append(["", Color.WHITE, 6.0, {"by": actor_name(by) if by else "", "by_team": by.team if by else -1, "gun": gun, "head": head,
		"who": actor_name(who), "team": who.team, "mine": by == player or who == player}])
	if feed.size() > 5:
		feed.pop_front()
	_stat(actor_name(who))[1] += 1
	if by and by.team != who.team:
		_stat(actor_name(by))[0] += 1

func _stat(who: String) -> Array:
	if not stats.has(who):
		stats[who] = [0, 0]
	return stats[who]

func _end(winner: int, why: String) -> void:
	if over > 0.0:
		return
	var loser := 1 - winner
	score[winner] += 1
	_pay(winner, WIN_BONUS)
	streak[winner] = maxi(streak[winner] - 1, 0)
	var consolation: int = LOSS_BASE + LOSS_STEP * mini(streak[loser], LOSS_STEPS)
	streak[loser] += 1
	_pay(loser, consolation)
	won = winner == 0
	summary = "%s.   Banked $%d to $%d.   You made $%d.   Their contract: %s" % [why, banked[0], banked[1], earned, CONTRACTS[choice[1]].name]
	over = SUMMARY
	if score[winner] >= WIN_SCORE:
		summary = "MATCH %s  %d : %d" % ["WON" if won else "LOST", score[0], score[1]]
		score = [0, 0]
		stats.clear()
		streak = [0, 0]
		player.money = START_MONEY
		player.alive = false  # everyone starts the next match on pistols
		for r in roster[0] + roster[1]:
			r.money = START_MONEY
			r.gun = "Pistol"
			r.armour = false
			r.nades = []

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
		if wiped == 0:
			return ["THEY NEED MORE THAN $%d" % banked[0], "They have $%d. If they are not ahead in %d s, you win" % [banked[1], ceili(wipe_left)]]
		return ["YOU ARE DOWN", "Watching %s.  %s" % [actor_name(watching) if watching else "nobody",
			"Finish the contract and you are back in" if possible(0) and not done[0] else "Click for the next teammate"]]
	if gold_holder == player:
		if not gold_wins(0):
			return ["THE GOLD IS NOT ENOUGH YET", "You are $%d behind it. Bank more cash first" % (banked[1] - banked[0] - GOLD_VALUE + 1)]
		return ["TAKE THE GOLD TO YOUR BANK", "Bank it and you win the round"]
	if carried_by(player) > 0:
		var sum := 0
		for bag in bags:
			if bag.holder == player:
				sum += worth(bag, 0)
		return ["BANK THE CASH", "$%d for everyone on your team" % sum]
	if wiped == 1:
		return ["BANK $%d MORE IN %d s" % [banked[1] - banked[0] + 1, ceili(wipe_left)], "They are all down but have the cash. Get ahead or they win"]
	var site: String = GOLD_SPOTS[focus[0]].name
	if gold_out():
		if gold_holder == null:
			if holding(0):
				return ["GOLD IS IN %s" % site, "Team goes in together in %d s   [G] go now" % ceili(go_at[0] - time)]
			return ["GRAB THE GOLD", "Clear %s, then hold E for %d s" % [site, GRAB_GOLD]]
		if gold_holder.team == 0:
			return ["PROTECT %s" % actor_name(gold_holder).to_upper(), "They have the gold. Get them home"]
		return ["STOP THE GOLD CARRIER", "They win if it reaches their bank"]
	if time < OPEN and jobs[0].get(player, {}).has("cam"):
		return ["TAKE THE %s CAMERA" % SITE_NAMES[jobs[0][player].cam], "Stand by the console. It shows you enemies who run there, and two of them show you their contract"]
	if time < OPEN:
		var left := bags.filter(func(b): return b.kind == SAFE and b.team == 0).size()
		if left > 0:
			return ["SECURE YOUR SAFE CASH", "%d left near your base.  Contract cash drops in %d s" % [left, ceili(OPEN - time)]]
		return ["SET UP QUIETLY AT %s" % site, "%s drops in %d s.  Walk, listen, do not give it away" % [c.name, ceili(OPEN - time)]]
	if holding(0) and not done[0] and time < FLARE:
		return ["HIT %s IN %d" % [site, ceili(go_at[0] - time)], "Smokes and flashes first, then everyone goes   [G] go now"]
	if done[0] or time >= FLARE:
		return ["HOLD %s" % spot.name, "Gold lands in %d s" % ceili(GOLD - time)]
	if not possible(0):
		return ["CONTRACT LOST", "Regroup for the gold.  Location shown in %d s" % ceili(FLARE - time)]
	return ["CONTRACT: %s   %d / %d" % [c.name.to_upper(), progress[0], c.need], "Bank it for +$%d%s" % [int(c.value * BONUS), " and %s comes back" % ("a teammate" if fallen[0].size() != 1 else actor_name(fallen[0][0])) if not fallen[0].is_empty() else " and a spare life for the team"]]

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
	if wiped == 1:  # they are gone, so everything is up for grabs
		for bag in bags:
			if bag.holder == null and bag.kind != choice[0] and not (bag.kind == SAFE and bag.team == 0):
				out.append([bag.node.position, "$%d" % value(bag), orange, job != null and job.bag == bag])
	if time < OPEN and not burdened(player):
		for i in 3:
			if i in _cam_plan[0] and cam_owner[i] != 0:
				out.append([CAMS[i], "CAM", Color(0.85, 0.92, 1), job != null and job.get("cam", -1) == i])
	if job != null and job.bag == null and not job.has("cam") and holding(0) and not burdened(player):
		out.append([job.pos, "SET UP HERE", Color.WHITE, true])
	if time < OPEN:
		for pos in CONTRACTS[choice[0]].bags:
			out.append([pos, "%d s" % ceili(OPEN - time), orange, false])
	if gold_out():
		if gold_holder != player:
			out.append([gold.position, "GOLD", yellow, not holding(0)])
	elif done[0] or time >= FLARE:
		out.append([gold_spot, "GOLD IN %d" % ceili(GOLD - time), yellow, false])
	return out

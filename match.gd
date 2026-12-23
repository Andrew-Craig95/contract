extends Node
## 5v5 round loop. Each round is a race: first team to bank TARGET wins. Killing helps, cash decides.
## Teams are indexed 0 = yours (home at +Z), 1 = theirs. All cash values are per player.

const Looks := preload("res://looks.gd")
const Bot := preload("res://bot.gd")
const Hud := preload("res://objective_hud.gd")
const NoiseMaker := preload("res://noise.gd")
const Effects := preload("res://fx.gd")
const Cash := preload("res://cash.gd")
const Grenade := preload("res://grenade.gd")
const SFX := {
	"pickup": preload("res://assets/sounds/pickup.ogg"),
	"bank": preload("res://assets/sounds/bank.ogg"),
	"contract": preload("res://assets/sounds/contract.ogg"),
	"loot": preload("res://assets/sounds/loot.ogg"),
	"beep": preload("res://assets/sounds/beep.wav"),
	"jam": preload("res://assets/sounds/mag_in.wav"),
	"gun_drop": preload("res://assets/sounds/gun_drop.ogg"),
	"gun_pickup": preload("res://assets/sounds/gun_pickup.ogg"),
}
const CLEARING_SFX := {
	"bank": preload("res://assets/sounds/v21_bank.wav"),
	"contract": preload("res://assets/sounds/v21_contract.wav"),
}
const MEMORY := 3.0       # seconds a spotted enemy stays on your team's minimap
const TEAM_SIZE := 5
const BUY := 15.0
const OPEN := 22.0        # contract cash drops
const LIMIT := 115.0      # most cash banked wins; if level, next cash banked wins
const TARGET := 4500      # bank this much and the round is yours
const WIPE_CLOCK := 35.0  # after a wipe, seconds the survivors have to get ahead on cash
const SUMMARY := 5.0      # pause after a round
const WIN_BONUS := 1500
const PAY := 0.3         # what each player pockets of banked cash. The race counts all of it
const WIN_SCORE := 7
const START_MONEY := 800
const MAX_MONEY := 10000
const LOSS_BASE := 1200   # each loss in a row adds a step, so a losing team buys properly every second or third round
const LOSS_STEP := 500
const LOSS_STEPS := 4
const BONUS := 0.5        # finishing a contract pays this much of its value on top
const BANK_RADIUS := 3.5
# Seconds of standing still, making noise, to take cash
const GRAB_SAFE := 2.0
# The gold sits in a safe. The first team to set a drill on it starts a clock everyone can hear but nobody can read.
# Then it is the oldest game there is: do they really jam it, or only want you to look? Do you peek now, or wait?
const DRILL_SET := 3.0    # seconds to set it
const DRILL_FAST := 0.66    # share of that for a team that finished its contract
const DRILL := 32.0       # seconds it runs. Finish = the gold is yours
const JAM := 7.0          # seconds to stop it, in one go. Stopped = the gold is theirs
const JAM_KIT := 3.5      # with a jammer from the shop
# Why you bother. Whoever does the work gets a cut on top of the team's pay, and contract cash melts while nobody takes it
const CUT := 0.25         # of what you carry home
const CUT_DRILL := 300    # for setting one
const CUT_JAM := 600
const MELT_AFTER := 15.0  # seconds after the contracts open
const MELT := 0.015       # share of the price lost each second
const MELT_LEAST := 0.5
const LOSS_DONE := 600    # softer landing if you lose with your contract finished
const SHARP := 150        # headshot kill, or a second kill within QUICK seconds
const QUICK := 3.0
const GRAB_DUFFLE := 1.0  # picking up a dropped one
# A finished contract sends one fallen teammate back in
const REDEPLOY := 6.0     # seconds on the way, spent buying
const REBUY := 10.0       # seconds the shop stays open once back at base
const FIRST_BUY := 6.0    # and at the start of a round
const GUN_RANK := {"Pistol": 0, "SMG": 1, "M4": 2, "AK": 3}  # what teammates and enemies will swap for off the floor
const JOB_PATIENCE := 15.0  # seconds before a teammate takes over a job you ignore

# Positions below are for your side. The other team gets them rotated half a turn.
const HOME := Vector3(0, 0, 41)
const SAFE := -1
# Cash machines. The position is where you stand; FACING is the way the screen looks, in radians
const SAFE_BAGS := [Vector3(-32.8, 0, 28), Vector3(0, 0, 21.45), Vector3(32.8, 0, 28)]
const FACING := {Vector3(-32.8, 0, 28): PI / 2.0, Vector3(0, 0, 21.45): 0.0, Vector3(32.8, 0, 28): -PI / 2.0,
	Vector3(24, 0, 5): PI / 2.0, Vector3(-24, 0, -5): -PI / 2.0,
	Vector3(31.8, 0, 12.83): PI, Vector3(-31.8, 0, -12.83): 0.0,
	Vector3(32.8, 0, 3): -PI / 2.0, Vector3(-32.8, 0, -3): PI / 2.0, Vector3(15.45, 0, -3.3): PI / 2.0, Vector3(-15.45, 0, 3.3): -PI / 2.0}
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
# The pool. Each round deals one of each risk at a fresh price, both teams pick from the same three in secret.
# kind: cash = empty machines, raid = theirs, drift = a duffle that keeps moving, hit = one marked enemy, wire = hold cameras
# need = how many have to be banked, of the ones listed. Spots are mirrored so neither side is favoured
const POOL := [
	{"name": "Fast cash", "kind": "cash", "risk": 0, "value": 900, "need": 1, "grab": 5.0, "goal": "EMPTY 1 OF 2", "bags": [Vector3(24, 0, 5), Vector3(-24, 0, -5)]},
	{"name": "Corner shop", "kind": "cash", "risk": 0, "value": 800, "need": 1, "grab": 3.5, "goal": "EMPTY 1 OF 2", "bags": [Vector3(32.8, 0, 3), Vector3(-32.8, 0, -3)]},
	{"name": "Moving target", "kind": "drift", "risk": 0, "value": 1100, "need": 1, "grab": 2.0, "goal": "CATCH THE DUFFLE", "bags": []},
	{"name": "Quota", "kind": "cash", "risk": 1, "value": 1600, "need": 2, "grab": 4.0, "goal": "EMPTY 2 OF 4",
		"bags": [Vector3(32.8, 0, 3), Vector3(-15.45, 0, 3.3), Vector3(15.45, 0, -3.3), Vector3(-32.8, 0, -3)]},
	{"name": "Both ends", "kind": "cash", "risk": 1, "value": 1700, "need": 2, "grab": 4.0, "goal": "MARKET AND DEPOT", "bags": [Vector3(24, 0, 5), Vector3(-24, 0, -5)]},
	{"name": "Wiretap", "kind": "wire", "risk": 1, "value": 1400, "need": 1, "grab": 0.0, "goal": "HOLD 2 CAMERAS 20s", "bags": []},
	{"name": "Raid", "kind": "raid", "risk": 1, "value": 1800, "need": 2, "grab": 3.0, "goal": "ROB 2 OF THEIR ATMS", "bags": []},
	{"name": "Heavy haul", "kind": "cash", "risk": 2, "value": 2200, "need": 1, "grab": 8.0, "goal": "EMPTY THE VAULT", "bags": [Vector3(0, 0, 0)]},
	{"name": "Clean sweep", "kind": "cash", "risk": 2, "value": 2400, "need": 3, "grab": 3.5, "goal": "EMPTY 3 OF 6",
		"bags": [Vector3(24, 0, 5), Vector3(-24, 0, -5), Vector3(32.8, 0, 3), Vector3(-15.45, 0, 3.3), Vector3(15.45, 0, -3.3), Vector3(-32.8, 0, -3)]},
	{"name": "The hit", "kind": "hit", "risk": 2, "value": 2000, "need": 1, "grab": 1.0, "goal": "DROP THE MARKED MAN", "bags": []},
	{"name": "Inside job", "kind": "cash", "risk": 2, "value": 2300, "need": 2, "grab": 4.0, "goal": "ONE IN EACH HALL", "bags": [Vector3(31.8, 0, 12.83), Vector3(-31.8, 0, -12.83)]},
]
const DEAR := 2600        # no contract is worth more than this, or it would win the round alone
const DRIFT := 16.0       # seconds before the duffle moves on
const DRIFT_SPOTS := [Vector3(0, 0, 0), Vector3(-24, 0, 0), Vector3(24, 0, 0), Vector3(-12, 0, 0), Vector3(12, 0, 0)]
const WIRE := 20.0        # seconds of holding two cameras
const MARK_PING := 3.0    # how often the marked enemy shows up
# Bot skill, both teams alike. react = seconds before shooting, track = how well aim follows a moving target,
# spread = degrees of error, kick = extra error per bullet in a burst. They open wide and walk their fire in over
# settle seconds, and heads = the chance that a bullet landing on a head counts as one
const LEVELS := [
	{"name": "EASY", "react": 0.8, "track": 3.0, "spread": 2.4, "kick": 0.45, "settle": 1.6, "heads": 0.0},
	{"name": "NORMAL", "react": 0.6, "track": 4.5, "spread": 1.8, "kick": 0.36, "settle": 1.0, "heads": 0.35},
	{"name": "HARD", "react": 0.42, "track": 7.0, "spread": 1.2, "kick": 0.27, "settle": 0.5, "heads": 1.0},
]
const SITE_NAMES := ["VAULT", "MARKET", "DEPOT"]
const NAMES := [["Mason", "Reyes", "Kovac", "Idris"], ["Viper", "Rook", "Dutch", "Silas", "Marek"]]

## Cash in one place: inside a machine, in somebody's duffle, or in a duffle on the floor
class Bag:
	var at := Vector3.ZERO # where you stand to reach it
	var machine: Node3D    # the machine it is still in, or null
	var node: Node3D       # the duffle, once it is out
	var kind := SAFE       # contract index, or SAFE
	var team := 0          # whose safe cash it is
	var amount := 0        # exact dollars in the economic ruleset
	var source_kind := "" # terminal, case, bullion; empty means transferred/dropped cargo
	var cargo_type := "cash" # reserve bullion is heavier in the economic mode
	var share := 1.0       # how much of a full machine this is
	var rate := -1.0       # what melting had left of its price when it was taken. -1 = still melting
	var holder: Node3D
	var taker: Node3D      # who is working on it
	var taken := 0.0       # seconds they have put into picking up a dropped duffle

# Dealt fresh every round
var deals: Array = []      # the three contracts on offer
var safe_value := 300      # in each of your own machines
var gold_value := 3000
var FLARE := 52.0          # everyone sees where the gold will land
var GOLD := 62.0
var twist := ""            # what is unusual about this round, "" if nothing
var mark: Array = [null, null]   # the enemy each team has to drop
var mark_at := [Vector3.ZERO, Vector3.ZERO]
var _mark_ping := 0.0
var _drift := 0.0
var _last_deal: Array = []

var player: CharacterBody3D
var arena: Node3D
var score := [0, 0]
var time := 0.0            # negative during the buy phase
var over := 0.0            # counts down after a round ends
var choice := [0, 0]       # contract picked by each team
var spawn := [0, 0]        # spawn picked by each team
var progress := [0.0, 0.0] # contract cash banked, in full machines
var done := [false, false]
var banked := [0, 0]       # the race, before any comeback multiplier
var lives := [0, 0]        # revives earned and not used yet
var fallen := [[], []]     # who is down, in order
var wiped := -1            # team with nobody left, while the others try to get ahead
var wipe_left := 0.0
var returning: Array = []  # on their way back in: {who, team, left}
var buy_until := 0.0       # the shop is open near buy_spot until then
var buy_spot := HOME
var drops: Array = []      # guns on the floor: {node, gun, clip, spare}
var streak := [0, 0]       # losses in a row, drives the loss bonus
var roster := [[], []]     # what each bot keeps between rounds
var bots: Array = []       # both teams
var bags: Array[Bag] = []  # every bag not banked yet, carried ones included

var gold: Node3D
var flare: Node3D
var spot: Dictionary = GOLD_SPOTS[0]
var gold_spot: Vector3 = GOLD_SPOTS[0].pos
var gold_taker: Node3D     # at the safe right now, setting or jamming
var gold_taken := 0.0
var drill_team := -1       # whose drill is running, -1 = none
var drill_left := 0.0
var _drill_beep := 0.0
var _drill: Node3D
var _drill_light: StandardMaterial3D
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
var network: Node
var targets: Node3D
var _waves_left: Array = []   # when drones come over
var _fuse_in := 0.0
var _drill_all := 32.0       # how long the running drill takes in all
var _last_kill := -99.0
var fx: Node3D
var seen := {}             # enemy -> [last position, time], only what your team has laid eyes on
var _called_time := false
var _think := 0.0
var pings: Array = []      # {who, kind, at, left}
var orders := {}           # teammate -> job from one of your pings
var _last_ping := -99.0
var _called := -9.0
const PING_LIFE := 6.0
var _audio: AudioStreamPlayer

func _ready() -> void:
	for team in 2:
		for n in NAMES[team]:
			roster[team].append({"name": n, "money": START_MONEY, "gun": "Pistol", "armour": false, "nades": []})
	var layer := CanvasLayer.new()
	add_child(layer)
	var hud := _make_hud()
	hud.game = self
	layer.add_child(hud)
	noise = NoiseMaker.new()
	noise.game = self
	add_child(noise)
	targets = preload("res://targets.gd").new()
	targets.game = self
	get_parent().add_child.call_deferred(targets)
	fx = Effects.new()
	get_parent().add_child.call_deferred(fx)
	_audio = AudioStreamPlayer.new()
	_audio.bus = "Soft"
	_audio.volume_db = -6.0
	_audio.max_polyphony = 4
	add_child(_audio)
	for s in ([] if is_takeover() else [1, -1]):  # painted outline round each drop-off
		var paint := Color(0.2, 0.42, 0.8) if s > 0 else Color(0.8, 0.22, 0.15)
		for k in [-1, 1]:
			_marker(home(0 if s > 0 else 1) + Vector3(0, 0, 2.5 * k), paint, Vector3(7.14, 0.022, 0.14))
			_marker(home(0 if s > 0 else 1) + Vector3(3.5 * k, 0, 0), paint, Vector3(0.14, 0.022, 5))
	_build_cams()
	player.died.connect(func(by): actor_died(player, by))
	if DisplayServer.get_name() != "headless" and not network:
		_warm_up()
	_new_round()

## Mode hooks let the experiment coexist with the v14 baseline.
func _make_hud() -> Control:
	return Hud.new()

func is_economic() -> bool:
	return false

func is_territory() -> bool:
	return false

func is_stake() -> bool:
	return false

func is_takeover() -> bool:
	return false

func round_limit() -> float:
	return LIMIT

func shop_item_allowed(_item: String) -> bool:
	return true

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
	return carried_by(who) > 0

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

## Close enough to use what is at pos. The vault in the middle is wide and works from any side
func _reach(pos: Vector3) -> float:
	return 1.8 if Vector2(pos.x, pos.z).length() < 0.5 else 1.4

func _announce(text: String, sound := "") -> void:
	event = text
	event_time = 2.6
	if sound != "":
		_audio.stream = CLEARING_SFX[sound] if is_economic() and CLEARING_SFX.has(sound) else SFX[sound]
		_audio.play()

func _log(text: String, colour: Color) -> void:
	feed.append([text, colour, 6.0])
	if feed.size() > 5:
		feed.pop_front()

# --- the deal ------------------------------------------------------------------------------

## One contract of each risk, never one from last round, all at new prices
func _deal() -> void:
	var hand: Array = []
	var used: Array = []
	for risk in [2, 1, 0]:  # no two on the table share a machine
		var fits := POOL.filter(func(c): return c.risk == risk and not c.bags.any(func(p): return p in used))
		var pool := fits.filter(func(c): return not c.name in _last_deal)
		var pick: Dictionary = (pool if not pool.is_empty() else fits).pick_random()
		used += pick.bags
		hand.push_front(pick.name)
	deal(hand)
	_last_deal = hand
	for c in deals:
		c.value = mini(snappedi(int(c.value * randf_range(0.75, 1.25)), 50), DEAR)
		c.hot = false
	if randf() < 0.4:  # somebody is desperate
		var c: Dictionary = deals.pick_random()
		c.hot = true
		c.value = mini(snappedi(int(c.value * 1.5), 50), DEAR)
	safe_value = [200, 250, 300, 350, 400].pick_random()
	gold_value = [2500, 3000, 3000, 3500, 4000].pick_random()
	var roll := randf()
	if roll < 0.15:
		twist = "PAYDAY"
		safe_value *= 2
	elif roll < 0.3:
		twist = "EARLY GOLD"
		FLARE = 34.0
		GOLD = 44.0

## Puts named contracts on the table at list price
func deal(names: Array) -> void:
	deals = []
	for n in names:
		deals.append(POOL.filter(func(c): return c.name == n)[0].duplicate(true))
		deals[-1].hot = false
	safe_value = 300
	gold_value = 3000
	FLARE = 52.0
	GOLD = 62.0
	twist = ""

## This cash counts towards the team's contract
func counts(bag: Bag, team: int) -> bool:
	return bag.kind == choice[team] and (bag.team == team or deals[bag.kind].kind in ["cash", "drift"])

func job_kind(team: int) -> String:
	return deals[choice[team]].kind

## Contracts go live
func _open_contracts() -> void:
	for c in deals.size():
		if not c in choice:
			continue
		for pos in deals[c].bags:
			_drop(c, pos)
		if deals[c].kind == "drift":
			_loose(c, 0, arena.drift_spots().pick_random())
			_drift = DRIFT
	for team in 2:
		if job_kind(team) == "raid":
			for pos in SAFE_BAGS:
				var at := side(pos, 1 - team)
				for old in bags.duplicate():  # whatever was left in it goes with the job
					if old.machine and old.at == at:
						bags.erase(old)
				_drop(choice[team], at, team)
		elif job_kind(team) == "hit":
			var them := alive(1 - team)
			mark[team] = them.pick_random() if not them.is_empty() else null
			_mark_ping = 0.0

## A duffle on the floor
func _loose(kind: int, team: int, at: Vector3) -> void:
	var bag := Bag.new()
	bag.kind = kind
	bag.team = team
	bag.at = at
	bag.node = Cash.duffle()
	bag.node.position = at
	if at == Vector3.ZERO:   # on top of the vault
		bag.node.position.y = 1.5
	get_parent().add_child(bag.node)
	bags.append(bag)

func _update_contracts(delta: float) -> void:
	if time < OPEN:
		return
	_drift -= delta
	if _drift <= 0.0:
		_drift = DRIFT
		for bag in bags:
			if bag.kind != SAFE and deals[bag.kind].kind == "drift" and bag.holder == null and bag.taker == null and bag.at in arena.drift_spots():
				bag.at = arena.drift_spots().filter(func(p): return p != bag.at).pick_random()
				bag.node.position = bag.at + Vector3.UP * (1.5 if bag.at == Vector3.ZERO else 0.0)
				if bag.kind == choice[0] and not done[0]:
					_announce("THE DUFFLE MOVED TO %s" % place(bag.at), "contract")
	_mark_ping -= delta
	var ping := _mark_ping <= 0.0
	if ping:
		_mark_ping = MARK_PING
	for team in 2:
		if done[team]:
			continue
		if job_kind(team) == "wire":
			var eyes: int = cam_owner.count(team)
			if eyes >= 2:
				progress[team] = minf(progress[team] + delta / WIRE * (1.0 if eyes == 2 else 1.5), 1.0)
				if progress[team] >= 1.0:
					banked[team] += int(deals[choice[team]].value * melted(deals[choice[team]]))
					_pay(team, int(deals[choice[team]].value * melted(deals[choice[team]]) * mult(team) * PAY))
					_finish_contract(team)
					_check_race(team)
					if over > 0.0:
						return
		elif job_kind(team) == "hit" and is_instance_valid(mark[team]) and mark[team].health > 0 and ping:
			mark_at[team] = mark[team].global_position
			if team == 0:
				seen[mark[0]] = [mark_at[0], time]

## Where the team has to go for its contract
func goals(team: int) -> Array:
	var c: Dictionary = deals[choice[team]]
	match c.kind:
		"wire":
			return range(3).filter(func(i): return cam_owner[i] != team).map(func(i): return CAMS[i])
		"hit":
			if time >= OPEN and is_instance_valid(mark[team]) and mark[team].health > 0:
				return [mark_at[team]]
		"raid":
			if time < OPEN:
				return SAFE_BAGS.map(func(p): return side(p, 1 - team))
	if time < OPEN:
		return c.bags
	return bags.filter(func(b): return counts(b, team) and b.holder == null).map(func(b): return b.at)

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
	if bag.kind == SAFE:
		return roundi(bag.share * safe_value)
	return roundi(bag.share * float(deals[bag.kind].value) / deals[bag.kind].need * (melted(deals[bag.kind]) if bag.rate < 0.0 else bag.rate))

## Share of its price a contract still has
func melted(c: Dictionary) -> float:
	var after := MELT_AFTER + (WIRE if c.kind == "wire" else 0.0)   # holding cameras takes its time
	return clampf(1.0 - (time - OPEN - after) * MELT, MELT_LEAST, 1.0)

## All a contract is worth right now, bonus included
func pot(c: Dictionary) -> int:
	return int(c.value * melted(c) * (1.0 + BONUS))

## Money for the one who did it
func cut(who: Node3D, amount: int) -> void:
	if who == player:
		player.money = mini(player.money + amount, MAX_MONEY)
		earned += amount
	else:
		who.record.money = mini(who.record.money + amount, MAX_MONEY)

## Shows your team the enemies nearest to you that it cannot see yet
func reveal(count: int) -> void:
	var hidden := alive(1).filter(func(e): return not seen.has(e) or time - seen[e][1] > 1.0)
	hidden.sort_custom(func(a, b): return a.global_position.distance_to(player.global_position) < b.global_position.distance_to(player.global_position))
	for e in hidden.slice(0, count):
		seen[e] = [e.global_position, time + 2.0]

## Clean aim pays: headshots, and kills in quick succession. Bullets back too, so you can take the next one
func aimed_kill(head: bool) -> void:
	var quick := time - _last_kill < QUICK
	_last_kill = time
	if not head and not quick:
		return
	var pay := SHARP * (2 if head and quick else 1)
	cut(player, pay)
	var w: Node = player._weapon
	if w.gun().mag > 0:
		w.ammo = mini(w.ammo + ceili(w.gun().mag / 3.0), w.gun().mag)
	_announce("%s  +$%d" % ["DOUBLE" if quick and not head else "HEADSHOT" if not quick else "DOUBLE HEADSHOT", pay], "pickup")

## What a bag pays each player
func worth(bag: Bag, team: int) -> int:
	return int(value(bag) * PAY * (1.0 if bag.kind == SAFE else mult(team)))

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
		b.record.money = maxi(b.record.money - SPAWNS[spawn[b.team]].cost, 0)
		_shop(b)

func _shop(b: Node3D) -> void:
	var r: Dictionary = b.record
	for option in (["AK", "SMG"] if b.team == 1 else ["M4", "AK", "SMG"]):
		var price: int = player._weapon.GUNS[option].price
		if r.gun in ["Pistol", "SMG"] and r.gun != option and r.money >= price:
			r.money -= price
			r.gun = option
			break
	if not r.armour and r.money >= (650 if r.gun != "Pistol" or b.index % 2 == 1 else 1300):
		r.money -= 650
		r.armour = true
	if not r.get("kit", false) and r.money >= 400 and r.gun != "Pistol" and b.index % 2 == 0:
		r.money -= 400
		r.kit = true
	# Utility is how they take space
	var want: Array = ["Smoke", "Flash", "Fire", "HE"].slice(b.index % 3) if b.index % 2 == 0 or r.money > 1500 else []
	for kind in want:
		var price: int = player._weapon.NADES[kind]
		if r.nades.size() < 2 and r.money >= price:
			r.money -= price
			r.nades.append(kind)
	b.equip()

## The shop: before the round, at base just after it starts, and for whoever is on their way back in
func can_buy() -> bool:
	if over > 0.0:
		return false
	if player.frozen or returning.any(func(r): return r.who == player):
		return true
	return player.alive and time < buy_until and _near(player.global_position, buy_spot, 9.0)

# --- round ---------------------------------------------------------------------------------

func _new_round() -> void:
	# Survivors keep their kit, the dead start again
	for b in bots:
		if b.health <= 0:
			b.record.gun = "Pistol"
			b.record.armour = false
			b.record.kit = false
			b.record.nades = []
	var old: Array = bots + [gold, flare]
	for bag in bags:
		if bag.node:
			old.append(bag.node)
	for d in drops:
		old.append(d.node)
	old.append_array(get_tree().get_nodes_in_group("grenades"))
	old.append_array(get_tree().get_nodes_in_group("smoke"))
	old.append_array(get_tree().get_nodes_in_group("fire"))
	old.append_array(get_tree().get_nodes_in_group("cash"))
	for n in old:
		if is_instance_valid(n):
			n.queue_free()
	fx.clear()
	bots.clear()
	bags.clear()
	player.has_duffle = false
	player.looting = false
	drops.clear()
	pings.clear()
	orders.clear()
	targets.clear()
	_last_kill = -99.0
	_waves_left = [randf_range(8.0, 14.0), randf_range(34.0, 46.0)]
	_called = -9.0
	_last_ping = -99.0
	returning.clear()
	for m in arena.machines.values():
		m.show_state("off")
	feed.clear()
	seen.clear()
	gold = null
	flare = null
	drill_team = -1
	gold_taker = null
	_stage = ["", ""]
	hit_site = [false, false]
	progress = [0.0, 0.0]
	done = [false, false]
	banked = [0, 0]
	_called_time = false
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
	_deal()
	mark = [null, null]
	choice = [mini(choice[0], 2), randi() % deals.size()]
	raid = randf() < 0.2
	player._weapon.restock(not player.alive)
	player.revive()
	player.frozen = true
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
	buy_spot = player.global_position
	buy_until = FIRST_BUY
	# Their spawn: usually base, sometimes a push they can afford
	var funds: int = roster[1].map(func(r): return r.money).min()
	var pick := randi() % SPAWNS.size()
	if randf() < 0.5 and funds >= SPAWNS[pick].cost + 650:
		spawn[1] = pick
		_place(1)
	_bots_buy()
	for team in 2:
		# Open on the site your contract needs, plus one more
		var places := goals(team)
		var first := randi_range(0, 2) if places.is_empty() or job_kind(team) == "wire" else site_of(places.pick_random())
		var others := [0, 1, 2].filter(func(i): return i != first)
		_cam_plan[team] = [first, others.pick_random()]
		for pos in SAFE_BAGS:
			_drop(SAFE, side(pos, team), team)

func _drop(kind: int, pos: Vector3, team := 0) -> void:
	var bag := Bag.new()
	bag.kind = kind
	bag.team = team
	bag.at = pos
	bag.machine = arena.machines[pos]
	bags.append(bag)

func _unhandled_input(ev: InputEvent) -> void:
	if ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_LEFT and not player.alive:
		watch_next()
	if (ev is InputEventMouseButton and ev.pressed and ev.button_index == MOUSE_BUTTON_MIDDLE) or (ev is InputEventKey and ev.pressed and not ev.echo and ev.physical_keycode == KEY_Z):
		ping_view()
	if not (ev is InputEventKey and ev.pressed and not ev.echo):
		return
	var key: int = ev.physical_keycode
	if time < 0.0 and key >= KEY_F1 and key < KEY_F1 + deals.size():
		choice[0] = key - KEY_F1
	elif time < 0.0 and key >= KEY_F5 and key < KEY_F5 + SPAWNS.size():
		choose_spawn(key - KEY_F5)
	elif key == KEY_T and time < -1.0:
		time = -1.0   # ready early
	elif key == KEY_T and time >= OPEN and holding(0):
		go_at[0] = time
	elif key == KEY_G and player.alive and over <= 0.0:
		player._weapon.drop_held()
	elif key == KEY_E and player.alive and in_reach() <= 0.0:
		take_drop()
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
		_open_contracts()
		_announce("CONTRACTS ARE OPEN", "contract")
		if cam_owner.count(0) >= 2 and not enemy_known:
			enemy_known = true
			_announce("CAMERAS SHOW THEIR CONTRACT: %s" % deals[choice[1]].name.to_upper(), "contract")
	if was < FLARE and time >= FLARE:
		flare = _marker(gold_spot, Color(1, 0.75, 0.1), Vector3(0.2, 30, 0.2))
		_announce("GOLD IS COMING TO %s" % spot.name, "contract")
	if was < GOLD and time >= GOLD:
		gold = _safe(gold_spot)
		_announce("THE GOLD IS HERE. SET A DRILL", "contract")
	if time >= LIMIT and wiped < 0 and drill_team < 0 and not _called_time:
		_called_time = true   # a running drill plays out first
		if banked[0] != banked[1]:
			_end(0 if banked[0] > banked[1] else 1, "Time. Most cash banked wins")
			return
		_announce("SUDDEN DEATH: NEXT CASH BANKED WINS", "contract")
	if wiped >= 0 and drill_team < 0:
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
		_bots_ping()
		_scout()
		_bots_scavenge()
	_update_returning(delta)
	if not _waves_left.is_empty() and time >= _waves_left[0]:
		_waves_left.pop_front()
		var over := site_of(player.global_position)
		targets.drones(GOLD_SPOTS[over].pos)
		_announce("CASH DRONES OVER %s" % GOLD_SPOTS[over].name, "pickup")
	_update_cams(delta)
	_update_contracts(delta)
	if over > 0.0:
		return
	_loot_noise -= delta
	player.looting = false
	_update_bags(delta)
	if over <= 0.0:
		_update_gold(delta)
	if _loot_noise <= 0.0:
		_loot_noise = 0.8

	player.has_duffle = carried_by(player) > 0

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
		var missing: float = deals[choice[team]].need - progress[team]
		for b in bags:
			if counts(b, team) and b.holder != null and b.holder.team == team:
				missing -= b.share
		var there := bags.filter(func(b): return counts(b, team) and b.holder == null and site_of(b.at) == focus[team])
		there.sort_custom(func(a, b): return a.at.distance_to(home(team)) < b.at.distance_to(home(team)))
		for b in there:
			if missing > 0.02:
				out.append(b)
				missing -= b.share
	# Then anything else lying around: it all counts in the race
	if done[team] or not possible(team) or wiped == 1 - team:
		var rest := bags.filter(func(b): return b.holder == null and not b in out and not b in safe and (b.kind != SAFE or wiped == 1 - team))
		rest.sort_custom(func(a, b): return a.at.distance_to(home(team)) < b.at.distance_to(home(team)))
		out += rest.slice(0, 2)
	return out + safe

func _assign(team: int) -> void:
	var before: Dictionary = jobs[team]
	var now := {}
	var free: Array = alive(team).filter(func(a): return not burdened(a) or emptying(a) != null)
	if gold_out() and (drill_team >= 0 or not holding(team)):
		var target: Vector3 = gold.position
		var before_gold: Array = free.duplicate()
		before_gold.sort_custom(func(a, b): return a.global_position.distance_to(target) < b.global_position.distance_to(target))
		# One at the safe, the rest on angles round it. With your own drill running nobody touches it, everybody watches
		var hands: Array = before_gold.filter(func(a): return a != player).slice(0, 1) if drill_team != team else []
		if gold_taker in before_gold and drill_team != team:
			hands = [gold_taker]
		if player in before_gold and drill_team != team and not player in hands:
			hands.append(player)
		var watching_it: int = free.size() if drill_team >= 0 else maxi(ceili(free.size() * 0.6), free.size() - wanted(team).size())
		for a in before_gold.slice(0, maxi(watching_it, hands.size())) + hands:
			now[a] = {"pos": target if a in hands else watch_post(a, team), "bag": null}
			free.erase(a)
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
			now[keeper] = {"pos": bag.at, "bag": bag}
			takers.erase(keeper)
			free.erase(keeper)
		else:
			open.append(bag)
	for bag in open:
		if takers.is_empty():
			break
		var at: Vector3 = bag.at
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
	# Contracts that are not about picking something up
	if time >= OPEN and time < FLARE and not done[team] and not holding(team):
		var goal := goals(team)
		if job_kind(team) == "wire":
			for a in free.duplicate():
				if goal.is_empty():
					break
				var i: int = (1 if a == player else a.index) % goal.size()
				if a == player:
					for j in goal.size():
						if a.global_position.distance_to(goal[j]) < a.global_position.distance_to(goal[i]):
							i = j
				var off := Vector3.ZERO if a == player else Vector3(0.7, 0, 0).rotated(Vector3.UP, a.index * 1.7)
				now[a] = {"pos": goal[i] + off, "bag": null, "cam": CAMS.find(goal[i])}
				free.erase(a)
		elif job_kind(team) == "hit" and is_instance_valid(mark[team]) and mark[team].health > 0:
			for a in free:
				var off := Vector3.ZERO if a == player else Vector3(3, 0, 0).rotated(Vector3.UP, a.index * TAU / 5.0)
				now[a] = {"pos": NavigationServer3D.map_get_closest_point(arena.get_world_3d().navigation_map, mark_at[team] + off) * Vector3(1, 0, 1), "bag": null}
			free.clear()
	# Everyone else waits by the site, then covers it once the team goes in
	for a in free:
		now[a] = {"pos": post(a, team), "bag": null}
	if team == 0:  # your pings come first
		for a in orders.keys():
			var o: Dictionary = orders[a]
			if not is_instance_valid(a) or a.health <= 0 or time > o.until or (o.bag != null and (not o.bag in bags or o.bag.holder != null)):
				orders.erase(a)
			elif not burdened(a) or emptying(a) != null:
				for other in now:
					if other != a and other != player and o.bag != null and now[other].bag == o.bag:
						now[other] = {"pos": post(other, team), "bag": null}
				now[a] = {"pos": o.pos, "bag": o.bag}
	jobs[team] = now

func site_of(pos: Vector3) -> int:
	return 0 if absf(pos.x) < 12.0 else 1 if pos.x < 0.0 else 2

func holding(team: int) -> bool:
	return time < go_at[team] and wiped < 0 and drill_team < 0

## An angle on the safe: behind cover, seven or eight metres off, on your own side of it
func watch_post(who: Node3D, team: int) -> Vector3:
	var i: int = 4 if who == player else who.index
	var off: Vector3 = [Vector3(-6.8, 0, 4.6), Vector3(6.8, 0, 4.6), Vector3(-7.6, 0, -2.2), Vector3(7.6, 0, -2.2), Vector3(1.2, 0, 7.8)][i]
	return gold.position * Vector3(1, 0, 1) + side(off, team)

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
		var spots := goals(team)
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
		var at: Vector3 = bag.at + Vector3.UP * 0.4
		var found := _spots(bag.at)
		for mate in alive(0):
			if mate != player and mate.position.distance_to(at) < 20.0 and mate._can_see(mate.position + Vector3.UP * 1.2, at):
				found = true
		if found:
			enemy_known = true
			_announce("INTEL: THEY ARE ON %s" % deals[choice[1]].name.to_upper())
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
	if not _near(a.global_position, pos, _reach(pos)) or a.health <= 0:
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

## Seconds a full machine takes, or picking a duffle off the floor
func grab_time(bag: Bag) -> float:
	if bag.machine == null:
		return GRAB_DUFFLE
	return GRAB_SAFE if bag.kind == SAFE else deals[bag.kind].grab

## The machine this person is taking cash from right now, or null
func emptying(who: Node3D) -> Bag:
	for bag in bags:
		if bag.machine and bag.taker == who:
			return bag
	return null

func _working(who: Node3D, pos: Vector3) -> void:
	if who == player:
		player.looting = true
	if _loot_noise <= 0.0:
		noise.make("loot", SFX.loot, who, pos, 3.0, randf_range(0.95, 1.05))

## [seconds left, share done] of what the player is taking, [] if nothing
func grab_state() -> Array:
	for bag in bags:
		if bag.holder == null and bag.taker == player and player.looting:
			return [bag.share * grab_time(bag), 1.0 - bag.share] if bag.machine else [grab_time(bag) - bag.taken, bag.taken / grab_time(bag)]
	if gold_out() and gold_taker == player and player.looting:
		return [gold_time(player) - gold_taken, gold_taken / gold_time(player)]
	return []

## Seconds it takes to grab what is at the player's feet, 0 if nothing is
func in_reach() -> float:
	for bag in bags:
		if bag.holder == null and _near(player.global_position, bag.at, _reach(bag.at)):
			return grab_time(bag) * (bag.share if bag.machine else 1.0)
	return gold_time(player) if gold_out() and drill_team != 0 and _near(player.global_position, gold.position, _reach(gold.position)) else 0.0

## Seconds this person needs at the safe
func gold_time(who: Node3D) -> float:
	if drill_team < 0:
		return DRILL_SET
	return JAM_KIT if (player.kit if who == player else who.record.get("kit", false)) else JAM

func _update_bags(delta: float) -> void:
	for bag: Bag in bags.duplicate():
		if bag.holder == null:
			var who := _taker(bag.at, bag.taker)
			if who != bag.taker:
				bag.taken = 0.0
				if who and bag.kind == SAFE and bag.team == 0 and who.team == 1:
					_announce("THEY ARE STEALING YOUR SAFE CASH")
			bag.taker = who
			if bag.machine:
				bag.machine.show_state("live", value(bag), who != null)
			if who == null:
				continue
			_working(who, bag.at)
			if bag.machine:  # note by note: stop when you like, what is out is yours and the rest stays in
				var bite := minf(delta / grab_time(bag), bag.share)
				bag.share -= bite
				_stuff(who, bag.kind, bag.team, bite)
				if bag.share > 0.001:
					continue
				bag.machine.show_state("empty")
				noise.make("cash", SFX.pickup, who, bag.at)
				bags.erase(bag)
				continue
			bag.taken += delta
			if bag.taken < grab_time(bag):
				continue
			noise.make("cash", SFX.pickup, who, bag.at)
			_stuff(who, bag.kind, bag.team, bag.share, bag.rate)
			bag.node.queue_free()
			bags.erase(bag)
			continue
		_wear(bag)
		if _near(bag.holder.global_position, home(bag.holder.team), BANK_RADIUS):
			_bank(bag, bag.holder.team)

## Adds cash to the duffle on somebody's back
func _stuff(who: Node3D, kind: int, team: int, share: float, rate := -1.0) -> void:
	if rate < 0.0:
		rate = 1.0 if kind == SAFE else melted(deals[kind])
	for bag in bags:
		if bag.holder == who and bag.kind == kind and bag.team == team:
			bag.rate = (bag.rate * bag.share + rate * share) / (bag.share + share)
			bag.share += share
			return
	var bag := Bag.new()
	bag.kind = kind
	bag.team = team
	bag.share = share
	bag.rate = rate
	bag.holder = who
	bag.node = Cash.duffle()
	get_parent().add_child(bag.node)
	bags.append(bag)
	_wear(bag)

## Slung across the back, where everybody behind them can see it
func _wear(bag: Bag) -> void:
	bag.at = bag.holder.global_position
	bag.node.visible = bag.holder != player
	if bag.holder == player and not is_economic():
		bag.node.position = bag.at
		return
	var yaw: float = player._yaw + PI if bag.holder == player else bag.holder.rotation.y
	var crouch: bool = player._crouched if bag.holder == player else bag.holder.crouched_pose
	var turn := Basis(Vector3.UP,yaw)
	bag.node.transform = Transform3D(turn * Basis.from_euler(Vector3(-PI / 2.0, 0, 0.35)), bag.at + turn * Vector3(0, 0.74 if crouch else 0.98, -0.12))

func cargo_struck(holder: Node3D, from: Vector3, to: Vector3, as_seen: bool) -> Dictionary:
	var best := {}
	for bag in bags:
		if bag.holder == holder and is_instance_valid(bag.node):
			# Local hidden bag follows the exact same wear transform as remote bags.
			if holder==player:
				_wear(bag)
			var hit := preload("res://shape.gd").rigid_struck(bag.node.find_children("*","MeshInstance3D",true,false),from,to,as_seen)
			best = preload("res://shape.gd").closer(best,hit,from)
	return best

func ballistic_targets(shooter: Node3D) -> Array:
	return (alive(0)+alive(1)).filter(func(a): return a!=shooter)

# --- guns on the floor ---------------------------------------------------------------------

func drop_gun(gun: String, clip: int, spare: int, from: Vector3, push := Vector3.ZERO) -> void:
	var node: Node3D = player._weapon.make_model(gun, 1.15)
	get_parent().add_child(node)
	var to := from + push
	var q := PhysicsRayQueryParameters3D.create(from + Vector3.UP * 0.6, to + Vector3.UP * 0.6, 1)
	var wall := arena.get_world_3d().direct_space_state.intersect_ray(q)
	if wall:
		to = wall.position - push.normalized() * 0.35
	var down := arena.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(to + Vector3.UP * 0.6, to + Vector3.DOWN * 5.0, 1))
	to.y = down.position.y + 0.05 if down else 0.05
	node.rotation = Vector3(0, randf() * TAU, PI / 2.0)
	node.position = from + Vector3.UP * 0.8
	node.reset_physics_interpolation()
	var fall := node.create_tween()
	fall.tween_property(node, "position:y", to.y, 0.3).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	fall.parallel().tween_property(node, "position:x", to.x, 0.3)
	fall.parallel().tween_property(node, "position:z", to.z, 0.3)
	drops.append({"node": node, "gun": gun, "clip": clip, "spare": spare, "at": to})
	noise._placed(SFX.gun_drop, to, 12.0, -8.0, 0.8)

## The gun at the player's feet, {} if none
func near_drop() -> Dictionary:
	var best := {}
	for d in drops:
		var away: float = d.at.distance_to(player.global_position)
		if away < 2.0 and (best.is_empty() or away < best.at.distance_to(player.global_position)):
			best = d
	return best

func take_drop() -> void:
	var d := near_drop()
	if d.is_empty():
		return
	drops.erase(d)
	d.node.queue_free()
	player._weapon.take(d.gun, d.clip, d.spare)
	noise.make("reload", SFX.gun_pickup, player, d.at)

## Bots upgrade too, if a better gun lies right by them
func _bots_scavenge() -> void:
	for b in bots:
		if b.health <= 0 or b._target != null:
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

## The player has a clear view of a point near the ground
func _spots(point: Vector3) -> bool:
	if not player.alive:
		return false
	var target := point + Vector3.UP * 0.4
	var cam: Camera3D = player._camera
	if not cam.is_position_in_frustum(target) or Grenade.smoked(get_tree(), cam.global_position, target):
		return false
	var q := PhysicsRayQueryParameters3D.create(cam.global_position, target, 1, [player.get_rid()])
	return cam.get_world_3d().direct_space_state.intersect_ray(q).is_empty()

func _bank(bag: Bag, team: int) -> void:
	var amount := worth(bag, team)
	_pay(team, amount)
	banked[team] += value(bag)
	var mine := int(value(bag) * CUT)
	cut(bag.holder, mine)
	bags.erase(bag)
	bag.node.queue_free()
	if team == 0:
		_announce("$%d BANKED%s" % [value(bag), "   +$%d YOUR CUT" % mine if bag.holder == player else ""], "bank")
	else:
		_announce("THEY BANKED $%d" % value(bag))
	if counts(bag, team) and not done[team]:
		progress[team] += bag.share
		if progress[team] >= deals[choice[team]].need - 0.02:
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
	var c: Dictionary = deals[choice[team]]
	done[team] = true
	lives[team] += 1
	banked[team] += int(c.value * melted(c) * BONUS)
	var bonus := int(c.value * melted(c) * BONUS * mult(team) * PAY)
	_pay(team, bonus)
	if team == 0:
		_announce("CONTRACT DONE  +$%d   HEALED, RELOADED, THEY ARE SHOWN" % int(c.value * melted(c) * BONUS), "contract")
	else:
		enemy_known = true
		_announce("THEY FINISHED %s AND KNOW WHERE YOU ARE" % c.name.to_upper())
	_edge(team)

## A finished contract turns the round your way at once: patched up, topped up, and you know where they are
func _edge(team: int) -> void:
	for a in alive(team):
		a.health = 100
	if team == 0:
		var w: Node = player._weapon
		for g in w.spares:
			w.spares[g] = maxi(w.spares[g], w.SPARE.get(g, 0))
		for e in alive(1):
			seen[e] = [e.global_position, time + 2.0]
	else:
		var them := alive(0)
		for b in alive(1):
			if not them.is_empty():
				them.sort_custom(func(x, y): return x.global_position.distance_to(b.global_position) < y.global_position.distance_to(b.global_position))
				b.hear(them[0].global_position, 6.0, "camera")

## A finished contract calls in one reinforcement: a fallen teammate, on the way to base for REDEPLOY seconds with
## the shop open. Unused, it waits for the next death.
func _bring_back(team: int) -> void:
	if lives[team] <= 0 or fallen[team].is_empty() or over > 0.0:
		return
	lives[team] -= 1
	var who: Node3D = player if player in fallen[team] else fallen[team][0]
	fallen[team].erase(who)
	returning.append({"who": who, "team": team, "left": REDEPLOY})
	if who == player:
		player._weapon.restock(true)   # an empty kit to buy into
		noise._own(SFX.contract, -6.0, 1.0)

func _update_returning(delta: float) -> void:
	for r in returning.duplicate():
		r.left -= delta
		if r.left <= 0.0 and over <= 0.0:
			returning.erase(r)
			_land(r.who, r.team)

func _land(who: Node3D, team: int) -> void:
	if who == player:
		watching = null
		player.revive()
		player.spawn_at(home(0), 0.0)
		buy_spot = home(0)
		buy_until = time + REBUY
		return
	who.record.gun = "Pistol"
	who.record.armour = false
	who.record.kit = false
	who.record.nades = []
	bots.erase(who)
	who.queue_free()
	var b := _make_bot(team, who.index)
	b.position = home(team)
	b.rotation.y = PI if team == 0 else 0.0
	get_parent().add_child(b)
	b.reset_physics_interpolation()
	_shop(b)
	_log("+  %s" % actor_name(b), Color(0.45, 0.75, 1) if team == 0 else Color(1, 0.45, 0.4))

func _coming_back(team: int) -> bool:
	return lives[team] > 0 or returning.any(func(r): return r.team == team)

## The gold closes the round. This is whether it would also win it
func gold_wins(team: int) -> bool:
	return banked[team] + gold_value > banked[1 - team]

## True while enough cash is left for the team to finish its contract
func possible(team: int) -> bool:
	if done[team] or time < OPEN:
		return true
	if job_kind(team) == "wire" or (job_kind(team) == "hit" and is_instance_valid(mark[team]) and mark[team].health > 0):
		return true
	var left: float = progress[team]
	for b in bags:
		if counts(b, team):
			left += b.share
	return left >= deals[choice[team]].need - 0.02

func gold_out() -> bool:
	return is_instance_valid(gold)

func _update_gold(delta: float) -> void:
	if not gold_out():
		return
	var who: Node3D = null   # the drill's own team has no business touching it again
	if is_instance_valid(gold_taker) and gold_taker.team != drill_team and _reaching(gold_taker, gold.position):
		who = gold_taker
	else:
		for a in alive(0) + alive(1):
			if who == null and a.team != drill_team and _reaching(a, gold.position):
				who = a
	if who != gold_taker:
		gold_taken = 0.0
		if who and drill_team >= 0:  # one unmistakable click for whoever is waiting on it. It may be a bluff
			noise.make("jam", SFX.jam, who, gold.position + Vector3.UP * 0.5)
	gold_taker = who
	if who:
		if drill_team < 0:
			_working(who, gold.position)
		elif who == player:
			player.looting = true
		gold_taken += delta
		if gold_taken >= gold_time(who):
			gold_taker = null
			gold_taken = 0.0
			if drill_team >= 0:
				cut(who, CUT_JAM)
				_take_gold(who.team, "You jammed their drill and took the gold" if who.team == 0 else "They jammed your drill and took the gold")
				return
			drill_team = who.team
			_drill_all = DRILL * (DRILL_FAST if done[drill_team] else 1.0)
			drill_left = _drill_all
			_fuse_in = 4.0
			cut(who, CUT_DRILL)
			_drill_beep = 0.0
			_drill.visible = true
			_drill_light.emission = Color(0.2, 0.55, 1) if drill_team == 0 else Color(1, 0.2, 0.12)
			_announce("YOUR DRILL IS IN. GUARD IT" if drill_team == 0 else "THEIR DRILL IS IN. JAM IT", "contract")
			if alive(1 - drill_team).is_empty() and not _coming_back(1 - drill_team):
				_take_gold(drill_team, "Nobody left to stop the drill")
				return
	if drill_team < 0:
		return
	drill_left -= delta
	_drill_beep -= delta
	_fuse_in -= delta
	if _fuse_in <= 0.0:   # it spits a fuse: shoot it to hurry your drill, or to hold theirs up
		_fuse_in = randf_range(3.5, 6.0)
		targets.fuse(gold.position + Vector3.UP * 0.9)
	_drill_light.emission_energy_multiplier = maxf(_drill_light.emission_energy_multiplier - delta * 14.0, 0.3)
	if _drill_beep <= 0.0:  # quicker and higher towards the end. Learn it and you know the time
		var gone := clampf(1.0 - drill_left / _drill_all, 0.0, 1.0)
		_drill_beep = lerpf(1.1, 0.13, pow(gone, 0.8))
		_drill_light.emission_energy_multiplier = 4.0
		noise._placed(SFX.beep, gold.position + Vector3.UP, 60.0, 5.0, lerpf(0.75, 1.25, gone))
	if drill_left <= 0.0:
		_take_gold(drill_team, "Your drill broke the safe" if drill_team == 0 else "Their drill broke the safe")

func _take_gold(team: int, how: String) -> void:
	banked[team] += gold_value
	_pay(team, int(gold_value * PAY))
	var ahead := team if banked[team] >= banked[1 - team] else 1 - team
	_end(ahead, how if ahead == team else how + ", but it was not enough")

## A strongbox with the gold on top, and the drill that goes on its door
func _safe(at: Vector3) -> Node3D:
	var root := Node3D.new()
	root.position = at
	var steel := Looks.metal(Color(0.17, 0.19, 0.22), 0.45)
	var edge := Looks.metal(Color(0.5, 0.51, 0.52), 0.35, 0.9)
	var top := 0.62
	if at == Vector3.ZERO:  # in the vault the machine is the safe
		top = 1.52
	else:
		_block(root, Vector3(0, 0.33, 0), Vector3(0.8, 0.58, 0.6), steel)
		for x in [-1, 1]:
			for z in [-1, 1]:
				_block(root, Vector3(0.39 * x, 0.31, 0.29 * z), Vector3(0.07, 0.62, 0.07), edge)
		for z in [-1, 1]:
			_block(root, Vector3(0, 0.34, 0.305 * z), Vector3(0.6, 0.44, 0.04), edge)
			_block(root, Vector3(0, 0.34, 0.32 * z), Vector3(0.54, 0.38, 0.04), steel)
			for y in [0.24, 0.44]:   # hinges
				_block(root, Vector3(-0.29, y, 0.335 * z), Vector3(0.05, 0.08, 0.05), edge)
			var wheel := MeshInstance3D.new()
			var ring := TorusMesh.new()
			ring.inner_radius = 0.065
			ring.outer_radius = 0.085
			wheel.mesh = ring
			wheel.rotation.x = PI / 2.0
			wheel.position = Vector3(0.12, 0.34, 0.39 * z)
			wheel.material_override = edge
			root.add_child(wheel)
			for turn in 3:
				_block(root, Vector3(0.12, 0.34, 0.38 * z), Vector3(0.15, 0.014, 0.02), edge).rotation.z = turn * PI / 3.0
	var ingot := Looks.bar(Vector3(0.15, 0.065, 0.32))
	for layer in [[4, 0.0], [3, 0.066], [2, 0.132]]:
		for i in layer[0]:
			var bar := MeshInstance3D.new()
			bar.mesh = ingot
			bar.material_override = Looks.gold()
			bar.position = Vector3((i - (layer[0] - 1) / 2.0) * 0.158, top + 0.034 + layer[1], 0.0)
			root.add_child(bar)
	_drill = Node3D.new()
	_drill.visible = false
	root.add_child(_drill)
	_drill_light = StandardMaterial3D.new()
	_drill_light.emission_enabled = true
	_drill_light.albedo_color = Color(0.05, 0.05, 0.05)
	for face in [-1, 1]:  # one on each side, so it reads from anywhere
		var z: float = (0.42 if at == Vector3.ZERO else 0.36) * face
		var tool: Node3D = preload("res://assets/models/props/Drill_01/Drill_01.gltf").instantiate()
		tool.scale = Vector3.ONE * 1.7
		tool.rotation.y = -PI / 2.0 * face
		tool.position = Vector3(-0.08, 0.2, z + 0.24 * face)
		_drill.add_child(tool)
		_block(_drill, Vector3(-0.08, 0.1, z + 0.2 * face), Vector3(0.2, 0.2, 0.24), steel)
	_block(_drill, Vector3(0.36, top + 0.2, 0.2), Vector3(0.03, 0.42, 0.03), edge)
	_block(_drill, Vector3(0.36, top + 0.44, 0.2), Vector3(0.12, 0.09, 0.12), _drill_light)
	get_parent().add_child(root)
	return root

func _block(on: Node3D, at: Vector3, size: Vector3, mat: Material) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	m.mesh = box
	m.material_override = mat
	m.position = at
	on.add_child(m)
	return m

# --- deaths and round end ------------------------------------------------------------------

func actor_name(who: Node3D) -> String:
	return "You" if who == player else who.record.name

func actor_died(who: Node3D, by: Node3D) -> void:
	if who != player and not who in bots:
		return  # left over from the last round

	for bag in bags:
		if bag.holder == who:
			bag.holder = null
			bag.at = who.global_position
			bag.node.transform = Transform3D(Basis(Vector3.UP, randf() * TAU), bag.at)
			bag.node.visible = true
	if who == mark[1 - who.team] and not done[1 - who.team]:  # the contract was on them, and this is what they carried
		_loose(choice[1 - who.team], 1 - who.team, who.global_position)
		mark[1 - who.team] = null
	if who == player:
		player._weapon.drop_all()
	elif who.record.gun != "Pistol":
		drop_gun(who.record.gun, maxi(who._ammo, 1), player._weapon.SPARE[who.record.gun], who.global_position, Vector3(randf_range(-0.6, 0.6), 0, randf_range(-0.6, 0.6)))
	fallen[who.team].append(who)
	_log_kill(by, who)
	if who == player or who == watching:
		watching = null
		watch_next()
	var team: int = who.team
	if over > 0.0 or not alive(team).is_empty() or _coming_back(team):
		return
	var other := 1 - team
	if drill_team == other:
		_take_gold(other, "Nobody left to stop the drill")
		return
	if drill_team == team and not alive(other).is_empty():  # it runs on without them: the others still have to stop it
		wiped = team
		wipe_left = WIPE_CLOCK
		return
	if alive(other).is_empty() and not _coming_back(other):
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
	if done[loser]:
		consolation += LOSS_DONE
	_pay(loser, consolation)
	won = winner == 0
	summary = "%s.   Banked $%d to $%d.   You made $%d.   Their contract: %s" % [why, banked[0], banked[1], earned, deals[choice[1]].name]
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
			r.kit = false
			r.nades = []

func _process(delta: float) -> void:
	event_time = maxf(event_time - delta, 0.0)
	for p in pings.duplicate():
		p.left -= delta
		if p.left <= 0.0:
			pings.erase(p)
	for f in feed:
		f[2] -= delta
	feed = feed.filter(func(f): return f[2] > 0.0)

# --- pings ---------------------------------------------------------------------------------

## Middle mouse or Z marks what you are looking at for the team. Teammates act on it: they check an enemy ping,
## go for a cash ping if they are free, and move up on a plain one. Twice quickly = danger.
func ping_view() -> void:
	if time < 0.0 or over > 0.0 or not player.alive:
		return
	var now := time
	var cam: Camera3D = player._camera
	var from := cam.global_position
	var way := -cam.global_basis.z
	var hit := cam.get_world_3d().direct_space_state.intersect_ray(PhysicsRayQueryParameters3D.create(from, from + way * 120.0, 1, [player.get_rid()]))
	var to: Vector3 = hit.position if hit else from + way * 60.0
	if now - _last_ping < 0.45 and not pings.is_empty() and pings[-1].who == player:
		pings[-1].kind = "danger"
		_ping_sound()
		_ping_bots("enemy", pings[-1].at)
		return
	if now - _last_ping < 0.6:
		return
	_last_ping = now
	var kind := "go"
	for e in alive(1):  # near the crosshair and really in view
		var at: Vector3 = e.global_position + Vector3.UP * 0.8
		if (at - from).normalized().dot(way) > 0.9985 - 0.01 / maxf(from.distance_to(at), 1.0) and from.distance_to(at) < from.distance_to(to) + 0.6 and _spots(e.global_position + Vector3.UP * 0.4):
			kind = "enemy"
			to = at
			seen[e] = [e.global_position, time]
	if kind == "go":
		for bag in bags:
			if bag.holder == null and bag.at.distance_to(to) < 1.9:
				kind = "cash"
				to = bag.at + Vector3.UP * 0.8
		for d in drops:
			if kind == "go" and d.at.distance_to(to) < 1.2:
				kind = "gun"
				to = d.at + Vector3.UP * 0.2
	add_ping(player, kind, to)
	_ping_bots(kind, to)

func add_ping(who: Node3D, kind: String, at: Vector3) -> void:
	for p in pings.duplicate():  # one each
		if p.who == who:
			pings.erase(p)
	pings.append({"who": who, "kind": kind, "at": at, "left": PING_LIFE})
	_ping_sound()

func _ping_sound() -> void:
	noise._own(SFX.beep, -14.0, 1.5)   # radio, so only your team hears it

func _ping_bots(kind: String, at: Vector3) -> void:
	var near := alive(0).filter(func(b): return b != player and b._target == null and not burdened(b))
	near.sort_custom(func(a, b): return a.global_position.distance_to(at) < b.global_position.distance_to(at))
	match kind:
		"enemy":
			for b in near:
				if b.global_position.distance_to(at) < 25.0:
					b.hear(at, 0.0, "ping")
		"cash":
			for bag in bags:
				if bag.holder == null and bag.at.distance_to(at) < 1.5 and not near.is_empty():
					orders[near[0]] = {"pos": bag.at, "bag": bag, "until": time + 14.0}
		"go":
			var spot := NavigationServer3D.map_get_closest_point(arena.get_world_3d().navigation_map, at) * Vector3(1, 0, 1)
			for i in mini(near.size(), 2):
				orders[near[i]] = {"pos": spot + Vector3(i * 0.9, 0, 0), "bag": null, "until": time + 10.0}

## Teammates call out what they see, now and then
func _bots_ping() -> void:
	for b in alive(0):
		if b != player and b._target != null and time - _called > 5.0 and not seen.has(b._target):
			_called = time
			add_ping(b, "enemy", b._target.global_position + Vector3.UP * 0.8)

# --- what the HUD should tell the player ---------------------------------------------------

func headline() -> Array:
	var c: Dictionary = deals[choice[0]]
	if over > 0.0:
		return ["ROUND WON" if won else "ROUND LOST", summary]
	if not player.alive:
		if wiped == 0:
			return ["THEY NEED MORE THAN $%d" % banked[0], "They have $%d. If they are not ahead in %d s, you win" % [banked[1], ceili(wipe_left)]]
		if returning.any(func(r): return r.who == player):
			return ["REINFORCEMENT ON THE WAY", "The contract called you back in. Buy now"]
		return ["YOU ARE DOWN", "Watching %s.  %s" % [actor_name(watching) if watching else "nobody",
			"Finishing the contract sends you back in" if possible(0) and not done[0] else "Click for the next teammate"]]
	if drill_team == 0:
		return ["GUARD YOUR DRILL", "Jamming it takes them %d s, or half that with a jammer. Listen for the click, and mind the bluff" % int(JAM)]
	if drill_team == 1:
		return ["JAM THEIR DRILL", "Hold E at the safe for %.1f s without a break. Tap it to make them look" % gold_time(player)]
	if carried_by(player) > 0:
		var sum := 0
		for bag in bags:
			if bag.holder == player:
				sum += worth(bag, 0)
		return ["BANK THE CASH", "$%d for everyone on your team.  A duffle slows you by a tenth" % sum]
	if wiped == 1:
		return ["BANK $%d MORE IN %d s" % [banked[1] - banked[0] + 1, ceili(wipe_left)], "They are all down but have the cash. Get ahead or they win"]
	var site: String = GOLD_SPOTS[focus[0]].name
	if gold_out():
		if holding(0):
			return ["GOLD IS IN %s" % site, "Team goes in together in %d s   [T] go now" % ceili(go_at[0] - time)]
		return ["SET THE DRILL", "Clear %s, then hold E at the safe for %d s" % [site, DRILL_SET]]
	if time < OPEN and jobs[0].get(player, {}).has("cam"):
		return ["TAKE THE %s CAMERA" % SITE_NAMES[jobs[0][player].cam], "Stand by the console. It shows you enemies who run there, and two of them show you their contract"]
	if time < OPEN:
		var left := bags.filter(func(b): return b.kind == SAFE and b.team == 0).size()
		if left > 0:
			return ["EMPTY YOUR CASH MACHINES", "%d left near your base.  The contract machines open in %d s" % [left, ceili(OPEN - time)]]
		return ["SET UP QUIETLY AT %s" % site, "%s drops in %d s.  Walk, listen, do not give it away" % [c.name, ceili(OPEN - time)]]
	if holding(0) and not done[0] and time < FLARE:
		return ["HIT %s IN %d" % [site, ceili(go_at[0] - time)], "Smokes and flashes first, then everyone goes   [T] go now"]
	if done[0] or time >= FLARE:
		return ["HOLD %s" % spot.name, "Gold lands in %d s" % ceili(GOLD - time)]
	if not possible(0):
		return ["CONTRACT LOST", "Regroup for the gold.  Location shown in %d s" % ceili(FLARE - time)]
	return ["%s: %s" % [c.name.to_upper(), c.goal], "%d%% done.  Finishing pays +$%d, heals your team, shows you theirs, brings one back and speeds up your drill" % [roundi(progress[0] * 100.0 / c.need), int(c.value * melted(c) * BONUS)]]

## Where a point is, in one word, for the map callout
func place(pos: Vector3) -> String:
	if arena.exchange:
		return arena.exchange.place(pos)
	if arena.lanes:
		return arena.lanes.place(pos)
	var z := absf(pos.z)
	if z > 32.0:
		return "YOUR BASE" if pos.z > 0.0 else "THEIR BASE"
	var lane := 0 if absf(pos.x) < 11.0 else 1 if pos.x < 0.0 else 2
	if z > 20.0:
		return ["BANK YARD", "MARKET YARD", "DEPOT YARD"][lane]
	if z > 9.0:
		return ["BANK", "MARKET HALL", "DEPOT HALL"][lane]
	return "ALLEY" if absf(pos.x) > 10.0 and absf(pos.x) < 14.0 else ["VAULT", "MARKET", "DEPOT"][lane]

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
		var mine: bool = counts(bag, 0) or (bag.kind == SAFE and bag.team == 0)
		if mine and bag.holder == null:
			out.append([bag.at, "SAFE $%d" % value(bag) if bag.kind == SAFE else "CONTRACT $%d" % value(bag),
				green if bag.kind == SAFE else orange, job != null and job.bag == bag])
	if wiped == 1:  # they are gone, so everything is up for grabs
		for bag in bags:
			if bag.holder == null and not counts(bag, 0) and not (bag.kind == SAFE and bag.team == 0):
				out.append([bag.at, "$%d" % value(bag), orange, job != null and job.bag == bag])
	if time < OPEN and not burdened(player):
		for i in 3:
			if i in _cam_plan[0] and cam_owner[i] != 0:
				out.append([CAMS[i], "CAM", Color(0.85, 0.92, 1), job != null and job.get("cam", -1) == i])
	if job != null and job.bag == null and not job.has("cam") and holding(0) and not burdened(player):
		out.append([job.pos, "SET UP HERE", Color.WHITE, true])
	if time < OPEN:
		if job_kind(0) != "wire":
			for pos in goals(0):
				out.append([pos, "%d s" % ceili(OPEN - time), orange, false])
	elif not done[0]:
		if job_kind(0) == "wire":
			for i in 3:
				if cam_owner[i] != 0:
					out.append([CAMS[i], "CAM", orange, job != null and job.get("cam", -1) == i])
		elif job_kind(0) == "hit" and is_instance_valid(mark[0]) and mark[0].health > 0:
			out.append([mark_at[0], "MARK", Color(1, 0.3, 0.25), true])
	if gold_out():
		out.append([gold.position, "GOLD", yellow if drill_team < 0 else Color(0.36, 0.68, 1) if drill_team == 0 else Color(1, 0.36, 0.3), not holding(0) or drill_team >= 0])
	elif done[0] or time >= FLARE:
		out.append([gold_spot, "GOLD IN %d" % ceili(GOLD - time), yellow, false])
	return out

## A second of black at the start, with every effect played behind it, so nothing stutters mid-fight
func _warm_up() -> void:
	var layer := CanvasLayer.new()
	layer.layer = 50
	var cover := ColorRect.new()
	cover.color = Color(0.02, 0.025, 0.035)
	cover.set_anchors_preset(Control.PRESET_FULL_RECT)
	layer.add_child(cover)
	var name := Label.new()
	name.text = "CONTRACT"
	name.add_theme_font_override("font", preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf"))
	name.add_theme_font_size_override("font_size", 92)
	name.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	name.grow_horizontal = Control.GROW_DIRECTION_BOTH
	cover.add_child(name)
	add_child(layer)
	AudioServer.set_bus_mute(0, true)
	for i in 3:
		await get_tree().process_frame
	var g := preload("res://grenade.gd").new()
	g.kind = "HE"
	g.thrower = player
	g.game = self
	g.position = player.global_position + Basis(Vector3.UP, player._yaw) * Vector3(0, 1.0, -5.0)
	get_tree().current_scene.add_child(g)
	g.rehearse()
	fx.burst(g.position, 1.0, Color.WHITE, 0.2)
	fx.blood(g.position, Vector3.UP, true)
	fx.impact(g.position, Vector3.UP)
	await get_tree().create_timer(1.1).timeout
	fx.clear()
	AudioServer.set_bus_mute(0, false)
	layer.queue_free()

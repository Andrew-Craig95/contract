extends Node
## Round loop: buy + contract vote, contracts for cash, gold, overtime, score.

const Bot := preload("res://bot.gd")
const BUY := 10.0
const FLARE := 30.0
const GOLD := 45.0
const LIMIT := 120.0
const DRAIN := 40.0       # unbanked $ lost per second in overtime
const WIN_SCORE := 7
const HOME := Vector3(0, 0, 21)
const ENEMY_HOME := Vector3(0, 0, -21)
const GOLD_SPOTS := [Vector3(-16, 0, 0), Vector3(3, 0, 0), Vector3(16, 0, 0)]
const CONTRACTS := [
	{"name": "Fast cash", "value": 1200, "bags": [Vector3(10, 0, 14)]},
	{"name": "Quota", "value": 2700, "bags": [Vector3(-13, 0, 9), Vector3(14, 0, 3), Vector3(-13, 0, -7)]},
	{"name": "Heavy haul", "value": 4200, "bags": [Vector3(8, 0, -17)]},
]

var player: CharacterBody3D
var score := [0, 0]
var time := 0.0          # negative during the buy phase
var choice := 0
var bots: Array = []
var bags: Array = []     # cash still on the map
var carried := 0         # unbanked bags
var share := 0.0         # value of one bag
var gold: Node3D
var flare: Node3D
var gold_spot := Vector3.ZERO
var gold_holder: Node3D
var message := ""
var _label: Label
var _red: ColorRect
var _from := ""

func _ready() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	_label = Label.new()
	_label.position = Vector2(500, 16)
	_label.add_theme_font_size_override("font_size", 24)
	layer.add_child(_label)
	_red = ColorRect.new()
	_red.set_anchors_preset(Control.PRESET_FULL_RECT)
	_red.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_red.color = Color(1, 0, 0, 0)
	layer.add_child(_red)
	_tag(_marker(HOME, Color(0.2, 0.5, 1), Vector3(5, 0.05, 3)), "YOUR BANK")
	_marker(ENEMY_HOME, Color(1, 0.3, 0.2), Vector3(5, 0.05, 3))
	player.died.connect(_on_died)
	_new_round(false)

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

func _tag(node: Node3D, text: String) -> void:
	var l := Label3D.new()
	l.text = text
	l.font_size = 64
	l.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	l.no_depth_test = true
	l.fixed_size = true
	l.pixel_size = 0.0006
	l.position.y = 1.0
	node.add_child(l)

func _new_round(died: bool) -> void:
	for n in bots + bags + [gold, flare]:
		if is_instance_valid(n):
			n.queue_free()
	bots.clear()
	bags.clear()
	gold = null
	flare = null
	gold_holder = null
	carried = 0
	time = -BUY
	gold_spot = GOLD_SPOTS.pick_random()
	player._reset()
	player.frozen = true
	player._has_bag = false
	player._weapon.restock(died)
	for x in [-6.0, 0.0, 6.0]:
		var b := Bot.new()
		b.position = Vector3(x, 0, -20)
		b.game = self
		get_parent().add_child.call_deferred(b)
		bots.append(b)

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and not event.echo:
		if time < 0.0 and event.physical_keycode in [KEY_F1, KEY_F2, KEY_F3]:
			choice = event.physical_keycode - KEY_F1
		elif event.physical_keycode == KEY_F4:
			player.money += 16000  # testing cheat

func hurt(from: Vector3) -> void:
	var local: Vector3 = (from - player.global_position).rotated(Vector3.UP, -player._yaw)
	var angle := atan2(local.x, -local.z)
	_from = "AHEAD" if absf(angle) < 0.8 else "BEHIND" if absf(angle) > 2.3 else "RIGHT" if angle > 0 else "LEFT"
	_red.color.a = 0.3

## Contract values rise with the deficit (capped at 3). Set to 1.0 for ranked.
func _mult() -> float:
	return 1.0 + 0.2 * clampi(score[1] - score[0], 0, 3)

func _start() -> void:
	player.frozen = false
	message = ""
	var c: Dictionary = CONTRACTS[choice]
	share = c.value * _mult() / c.bags.size()
	for pos in c.bags:
		var bag := _marker(pos, Color(0.2, 0.9, 0.3), Vector3(0.5, 0.4, 0.5))
		_tag(bag, "CASH")
		bags.append(bag)

func _near(a: Vector3, b: Vector3, r := 1.4) -> bool:
	return Vector2(a.x - b.x, a.z - b.z).length() < r

func _physics_process(delta: float) -> void:
	var was := time
	time += delta
	if was < 0.0 and time >= 0.0:
		_start()
	if time < 0.0:
		return
	var pos := player.global_position
	for bag in bags.duplicate():
		if _near(pos, bag.position):
			bags.erase(bag)
			bag.queue_free()
			carried += 1
	if carried > 0 and _near(pos, HOME, 2.5):
		player.money += int(share * carried)
		carried = 0
	if was < FLARE and time >= FLARE:
		flare = _marker(gold_spot, Color(1, 0.1, 0.1), Vector3(0.15, 25, 0.15))
	if was < GOLD and time >= GOLD:
		gold = _marker(gold_spot, Color(1, 0.8, 0.1), Vector3(0.6, 0.35, 0.4))
		_tag(gold, "GOLD")
	if time > LIMIT:
		share = maxf(share - DRAIN * delta, 0.0)
	_update_gold(pos)
	# Bag weight; gold is much heavier
	var has_gold := gold_holder == player
	player._has_bag = has_gold or carried > 0
	player.bag_speed_mult = 0.6 if has_gold else 0.8
	player.bag_jump_mult = 0.7 if has_gold else 0.9

func _update_gold(pos: Vector3) -> void:
	if not is_instance_valid(gold):
		return
	if gold_holder == null:
		if _near(pos, gold.position):
			gold_holder = player
		for b in bots:
			if gold_holder == null and b.health > 0 and _near(b.position, gold.position):
				gold_holder = b
	if gold_holder:
		gold.position = gold_holder.global_position + Vector3.UP * 1.6
		if gold_holder == player and _near(pos, HOME, 2.5):
			_end(true, "Gold secured")
		elif gold_holder != player and _near(gold_holder.position, ENEMY_HOME, 2.5):
			_end(false, "They secured the gold")

func bot_died(bot: Node3D) -> void:
	if gold_holder == bot:
		gold_holder = null
		gold.position = bot.position + Vector3.UP * 0.2
	if bots.all(func(b): return b.health <= 0):
		_end(true, "Enemy team wiped")

func _on_died() -> void:
	_end(false, "You died", true)

func _end(won: bool, why: String, died := false) -> void:
	score[0 if won else 1] += 1
	message = why
	if score[0 if won else 1] >= WIN_SCORE:
		message = "MATCH %s. New match." % ["WON" if won else "LOST"]
		score = [0, 0]
		player.money = 800
		died = true
	_new_round(died)

func _process(delta: float) -> void:
	_red.color.a = maxf(_red.color.a - delta, 0.0)
	var text := "%d : %d    %s\n" % [score[0], score[1], message]
	if time < 0.0:
		text += "BUY [B]  %d s\n" % ceili(-time)
		for i in CONTRACTS.size():
			var c: Dictionary = CONTRACTS[i]
			text += "%s F%d %s  $%d\n" % [">" if i == choice else " ", i + 1, c.name, int(c.value * _mult())]
	else:
		var state := "gold at %d s" % int(GOLD - time) if time < GOLD else "GOLD IS OUT"
		if time > LIMIT:
			state = "OVERTIME: revealed, cash draining"
		text += "%s   %s\nunbanked $%d" % [CONTRACTS[choice].name, state, int(share * carried)]
	if _red.color.a > 0.0:
		text += "\nHIT FROM " + _from
	_label.text = text

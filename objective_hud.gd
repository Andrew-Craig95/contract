extends Control
## The HUD. Shapes, colours and places instead of sentences, so a glance is enough once you know the game:
## top = time, who is up, the race, the three sites. Left = map, health. Right = kills, guns.
## Anything that needs words lives behind Tab.

const PANEL := Color(0.03, 0.04, 0.055, 0.62)
const DIM := Color(1, 1, 1, 0.55)
const BLUE := Color(0.36, 0.68, 1)
const RED := Color(1, 0.36, 0.3)
const GOOD := Color(0.45, 0.95, 0.5)
const ORANGE := Color(1, 0.6, 0.18)
const YELLOW := Color(1, 0.86, 0.25)
const MAP_SCALE := 2.9    # minimap pixels per metre
const EDGE := 70.0        # how far off-screen markers stay from the edge
const SITES := [1, 0, 2]  # left to right, as on the map
const LETTERS := ["V", "M", "D"]
const BOLD := preload("res://assets/fonts/BarlowCondensed-SemiBold.ttf")
const BODY := preload("res://assets/fonts/BarlowCondensed-Medium.ttf")
const GUN_ICONS := {
	"Knife": preload("res://assets/icons/knife.png"), "Pistol": preload("res://assets/icons/pistol.png"),
	"Deagle": preload("res://assets/icons/deagle.png"), "SMG": preload("res://assets/icons/smg.png"),
	"AK": preload("res://assets/icons/ak.png"), "M4": preload("res://assets/icons/m4.png"),
	"LMG": preload("res://assets/icons/lmg.png"), "Sniper": preload("res://assets/icons/sniper.png")}
const NADE_TINT := {"HE": Color(0.55, 0.85, 0.4), "Flash": Color(0.95, 0.97, 1), "Smoke": Color(0.65, 0.68, 0.74), "Fire": Color(1, 0.5, 0.15)}

var game: Node
var _health_shown := 100.0
var _job := ""
var _job_time := 0

func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE

func _process(delta: float) -> void:
	_health_shown = move_toward(_health_shown, game.player.health, 60.0 * delta)
	queue_redraw()

# --- drawing helpers -----------------------------------------------------------------------

func _width(text: String, font_size: int, bold := true) -> float:
	return (BOLD if bold else BODY).get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x

## align: 0 left, 0.5 centred, 1 right
func _text(pos: Vector2, text: String, font_size: int, colour := Color.WHITE, align := 0.0, bold := true) -> void:
	pos.x -= _width(text, font_size, bold) * align
	var font: Font = BOLD if bold else BODY
	draw_string_outline(font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, 5, Color(0, 0, 0, 0.55 * colour.a))
	draw_string(font, pos, text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, colour)

func _poly(at: Vector2, size_px: float, points: Array, colour: Color) -> void:
	var out := PackedVector2Array()
	for p in points:
		out.append(at + Vector2(p[0], p[1]) * size_px)
	draw_colored_polygon(out, colour)

func _ring(at: Vector2, r: float, share: float, colour: Color, thick := 3.0) -> void:
	if share > 0.005:
		draw_arc(at, r, -PI / 2.0, -PI / 2.0 + TAU * minf(share, 1.0), 40, colour, thick, true)

## Little pictures, r = half their size
func _icon(kind: String, at: Vector2, r: float, c: Color) -> void:
	match kind:
		"safe":  # cash bag
			draw_circle(at + Vector2(0, r * 0.25), r * 0.72, c)
			_poly(at, r, [[-0.45, -0.95], [0.45, -0.95], [0.25, -0.45], [-0.25, -0.45]], c)
			_text(at + Vector2(0, r * 0.62), "$", int(r * 1.15), Color(0, 0, 0, 0.8 * c.a), 0.5)
		"contract":  # briefcase
			draw_rect(Rect2(at + Vector2(-0.95, -0.4) * r, Vector2(1.9, 1.25) * r), c)
			draw_rect(Rect2(at + Vector2(-0.38, -0.8) * r, Vector2(0.76, 0.42) * r), c, false, maxf(r * 0.2, 1.5))
			draw_line(at + Vector2(-0.95, 0.15) * r, at + Vector2(0.95, 0.15) * r, Color(0, 0, 0, 0.6 * c.a), maxf(r * 0.14, 1.0))
		"gold":  # ingot
			_poly(at, r, [[-0.6, -0.45], [0.6, -0.45], [1.0, 0.55], [-1.0, 0.55]], c)
			_poly(at, r, [[-0.42, -0.25], [0.42, -0.25], [0.52, 0.0], [-0.52, 0.0]], Color(1, 1, 1, 0.55 * c.a))
		"cam":
			_poly(at, r, [[-1.0, -0.5], [0.4, -0.5], [0.4, 0.4], [-1.0, 0.4]], c)
			_poly(at, r, [[0.45, -0.1], [1.0, -0.45], [1.0, 0.4], [0.45, 0.05]], c)
			draw_circle(at + Vector2(-0.35, -0.05) * r, r * 0.2, Color(0, 0, 0, 0.65 * c.a))
		"bank":
			_poly(at, r, [[-1.0, -0.3], [0.0, -0.95], [1.0, -0.3]], c)
			for x in [-0.7, -0.12, 0.46]:
				draw_rect(Rect2(at + Vector2(x, -0.2) * r, Vector2(0.24, 0.7) * r), c)
			draw_rect(Rect2(at + Vector2(-1.0, 0.58) * r, Vector2(2.0, 0.25) * r), c)
		"hold":
			_poly(at, r, [[-0.8, -0.5], [0.0, 0.1], [0.8, -0.5], [0.8, 0.0], [0.0, 0.65], [-0.8, 0.0]], c)
		"skull":
			draw_circle(at + Vector2(0, -0.15) * r, r * 0.72, c)
			draw_rect(Rect2(at + Vector2(-0.38, 0.3) * r, Vector2(0.76, 0.5) * r), c)
			for x in [-0.28, 0.28]:
				draw_circle(at + Vector2(x, -0.1) * r, r * 0.19, Color(0, 0, 0, 0.8 * c.a))
		"head":  # headshot
			draw_circle(at, r * 0.6, c)
			draw_arc(at, r * 0.95, 0, TAU, 24, c, maxf(r * 0.16, 1.2), true)
			draw_circle(at, r * 0.22, Color(0, 0, 0, 0.8 * c.a))
		"health":
			draw_rect(Rect2(at + Vector2(-0.28, -0.9) * r, Vector2(0.56, 1.8) * r), c)
			draw_rect(Rect2(at + Vector2(-0.9, -0.28) * r, Vector2(1.8, 0.56) * r), c)
		"shield":
			_poly(at, r, [[0.0, -1.0], [0.85, -0.65], [0.75, 0.2], [0.0, 1.0], [-0.75, 0.2], [-0.85, -0.65]], c)
		"nade":
			draw_circle(at + Vector2(0, 0.2) * r, r * 0.68, c)
			draw_rect(Rect2(at + Vector2(-0.22, -0.85) * r, Vector2(0.44, 0.5) * r), c)
			draw_line(at + Vector2(0.2, -0.75) * r, at + Vector2(0.75, -0.1) * r, c, maxf(r * 0.18, 1.2))

func _gun_icon(name: String, at: Vector2, height: float, c: Color, align := 0.0, flip := false) -> float:
	var tex: Texture2D = GUN_ICONS[name]
	var s := tex.get_size() * height / 76.0
	var pos := at - Vector2(s.x * align, s.y / 2.0)
	draw_texture_rect(tex, Rect2(pos + (Vector2(s.x, 0) if flip else Vector2.ZERO), Vector2(-s.x if flip else s.x, s.y)), false, c)
	return s.x

func _key(at: Vector2, key: String) -> void:
	var w := maxf(_width(key, 16) + 12.0, 22.0)
	draw_rect(Rect2(at - Vector2(w / 2.0, 11), Vector2(w, 22)), Color(0.92, 0.94, 0.97, 0.92))
	draw_string(BOLD, at + Vector2(-_width(key, 16) / 2.0, 6), key, HORIZONTAL_ALIGNMENT_LEFT, -1, 16, Color(0.05, 0.06, 0.08))

func _draw() -> void:
	_damage()
	var live: bool = game.time >= 0.0
	if live:
		_markers()
	_top()
	_minimap()
	_feed()
	if game.player.alive:
		_vitals()
		_weapons()
	if not live and game.over <= 0.0:
		_buy_phase()
	elif game.over > 0.0:
		_round_end()
	else:
		_contract_strip()
		_centre()
	if Input.is_physical_key_pressed(KEY_TAB):
		_scoreboard()

# --- top: time, who is up, the race, the sites ---------------------------------------------

## [seconds, colour, icon]: what the clock is counting to
func _clock() -> Array:
	if game.over > 0.0:
		return [game.over, Color.WHITE, ""]
	if game.wiped >= 0:
		return [game.wipe_left, RED, "skull"]
	if game.time < 0.0:
		return [-game.time, Color.WHITE, ""]
	if game.time < game.OPEN:
		return [game.OPEN - game.time, Color.WHITE, "cam"]
	if game.time < game.GOLD:
		return [game.GOLD - game.time, ORANGE, "contract"]
	if game.time < game.LIMIT:
		return [game.LIMIT - game.time, YELLOW, "gold"]
	return [0.0, RED, "gold"]

func _top() -> void:
	var mid := size.x / 2.0
	var clock := _clock()
	var left := ceili(clock[0])
	draw_rect(Rect2(mid - 54, 8, 108, 58), PANEL)
	var tint: Color = RED if left <= 5 and game.over <= 0.0 else Color.WHITE
	_text(Vector2(mid, 44), "%d:%02d" % [left / 60, left % 60], 38, tint, 0.5)
	# What comes next in the round: cameras, contract, gold
	for i in 3:
		var kind: String = ["cam", "contract", "gold"][i]
		_icon(kind, Vector2(mid - 26 + i * 26, 56), 6.0, [Color.WHITE, ORANGE, YELLOW][i] if kind == clock[2] else Color(1, 1, 1, 0.22))
	for team in 2:
		var way := -1.0 if team == 0 else 1.0
		var colour := BLUE if team == 0 else RED
		draw_rect(Rect2(mid + way * 78 - 22, 8, 44, 44), Color(colour, 0.26))
		_text(Vector2(mid + way * 78, 41), str(game.score[team]), 32, colour, 0.5)
		_team(mid + way * 126, way, team, colour)
	_race(mid)
	_sites(mid)

## One tile a player: name letter, health for your own side, a mark for whoever carries cash
func _team(x: float, way: float, team: int, colour: Color) -> void:
	var people: Array = game.bots.filter(func(b): return b.team == team)
	if team == 0:
		people.push_front(game.player)
	for who in people:
		if not is_instance_valid(who):
			continue
		var up: bool = who.health > 0
		var r := Rect2(x - 19, 8, 38, 36)
		draw_rect(r, Color(colour, 0.32) if up else Color(0, 0, 0, 0.4))
		var title: String = "YOU" if who == game.player else who.record.name.left(3).to_upper()
		if up:
			_text(Vector2(x, 32), title, 17, Color.WHITE, 0.5)
			if who == game.player or who == game.watching:
				draw_rect(r, Color.WHITE, false, 1.5)
			if team == 0:
				draw_rect(Rect2(x - 19, 46, 38, 5), Color(0, 0, 0, 0.5))
				draw_rect(Rect2(x - 19, 46, 38 * clampf(who.health / 100.0, 0, 1), 5), GOOD if who.health > 35 else RED)
		else:
			_icon("skull", Vector2(x, 26), 9, Color(1, 1, 1, 0.3))
		if up and (team == 0 or game.seen.has(who)) and game.burdened(who):
			_icon("gold" if game.gold_holder == who else "contract", Vector2(x, 62), 7, YELLOW if game.gold_holder == who else ORANGE)
		x += way * 42

## Both sides fill towards the middle. Reaching it wins. Pale = on its way home
func _race(mid: float) -> void:
	var carried := 0
	for bag in game.bags:
		if bag.holder != null and bag.holder.team == 0:
			carried += game.value(bag)
	if game.gold_out() and game.gold_holder != null and game.gold_holder.team == 0:
		carried += game.GOLD_VALUE
	var y := 74.0
	draw_rect(Rect2(mid - 200, y, 400, 9), PANEL)
	for team in 2:
		var tint := BLUE if team == 0 else RED
		var full := 199.0 * clampf(float(game.banked[team]) / game.TARGET, 0.0, 1.0)
		var ghost := 199.0 * clampf(float(game.banked[0] + carried) / game.TARGET, 0.0, 1.0) if team == 0 else full
		for part in [[ghost, 0.35], [full, 1.0]]:
			draw_rect(Rect2(mid - 200 if team == 0 else mid + 200 - part[0], y, part[0], 9), Color(tint, part[1]))
		_text(Vector2(mid + (-208 if team == 0 else 208), y + 12), "$%d" % game.banked[team], 21, tint, 1.0 if team == 0 else 0.0)
	draw_rect(Rect2(mid - 1.5, y - 3, 3, 15), Color.WHITE)

## Market, vault, depot. Ring colour = whose camera. Below it = what is there for you
func _sites(mid: float) -> void:
	if game.time < 0.0:
		return
	var blink := 0.5 + 0.5 * sin(Time.get_ticks_msec() * 0.012)
	for n in 3:
		var i: int = SITES[n]
		var at := Vector2(mid + (n - 1) * 62, 109)
		var owned: int = game.cam_owner[i]
		var tint: Color = [Color(0.8, 0.84, 0.9), BLUE, RED][owned + 1]
		draw_circle(at, 17, Color(tint, 0.3) if owned >= 0 else PANEL)
		draw_arc(at, 17, 0, TAU, 40, Color(tint, 0.9 if owned >= 0 else 0.35), 2.0, true)
		if game.cam_fight[i]:
			draw_arc(at, 21, 0, TAU, 40, Color(YELLOW, blink), 3.0, true)
		elif game.cam_done[i] > 0.0:
			_ring(at, 21, game.cam_done[i], BLUE if game.cam_by[i] == 0 else RED, 4.0)
		_text(at + Vector2(0, 8), LETTERS[i], 23, Color.WHITE, 0.5)
		var below := at + Vector2(0, 32)
		if (game.done[0] or game.time >= game.FLARE) and game.GOLD_SPOTS[i] == game.spot:
			_icon("gold", below, 8, YELLOW)
		elif not game.done[0] and _contract_here(i):
			_icon("contract", below, 7, ORANGE)
	if game.holding(0) and game.time >= game.OPEN - 4.0:
		var at := Vector2(mid + (SITES.find(game.focus[0]) - 1) * 62, 170)
		_text(at, "GO %d" % maxi(ceili(game.go_at[0] - game.time), 0), 20, Color.WHITE, 0.5)
		if game.time >= game.OPEN:
			_key(at + Vector2(0, 16), "G")

func _contract_here(site: int) -> bool:
	if game.time < game.OPEN:
		return game.CONTRACTS[game.choice[0]].bags.any(func(p): return game.site_of(p) == site)
	return game.bags.any(func(b): return b.kind == game.choice[0] and b.holder == null and game.site_of(b.node.position) == site)

# --- bottom --------------------------------------------------------------------------------

func _vitals() -> void:
	var p: Node = game.player
	var y := size.y - 34.0
	var low: bool = p.health <= 35
	var tint := RED if low else Color.WHITE
	draw_rect(Rect2(20, y - 34, 300, 48), PANEL)
	_icon("health", Vector2(42, y - 10), 10, tint)
	_text(Vector2(60, y + 4), str(p.health), 40, tint)
	draw_rect(Rect2(124, y - 14, 80, 8), Color(1, 1, 1, 0.15))
	draw_rect(Rect2(124, y - 14, 0.8 * _health_shown, 8), Color(RED, 0.9))
	draw_rect(Rect2(124, y - 14, 0.8 * p.health, 8), tint)
	var has: bool = p.armor > 0
	_icon("shield", Vector2(230, y - 10), 10, BLUE if has else Color(1, 1, 1, 0.2))
	if p.helmet and has:
		draw_arc(Vector2(230, y - 12), 15, PI, TAU, 20, BLUE, 3.0, true)
	_text(Vector2(250, y + 2), str(p.armor), 30, Color.WHITE if has else DIM)
	_text(Vector2(22, y - 44), "$%d" % p.money, 26, GOOD)
	if p.immortal:
		_text(Vector2(120, y - 44), "PRACTICE", 18, YELLOW)

func _weapons() -> void:
	var w: Node = game.player._weapon
	var right := size.x - 24.0
	var y := size.y - 34.0
	var held: bool = w.nade == ""
	draw_rect(Rect2(right - 250, y - 34, 254, 48), PANEL)
	if held:
		_gun_icon(w.current, Vector2(right - 240, y - 10), 38, Color.WHITE)
		if w.current != "Knife":
			var mag: int = w.gun().mag
			var few: bool = w.ammo <= mag / 4
			_text(Vector2(right - 34, y + 5), str(w.ammo), 44, RED if few else Color.WHITE, 1.0)
			_text(Vector2(right, y + 3), str(mag), 21, DIM, 1.0)
			if w._reload > 0.0:
				draw_rect(Rect2(right - 250, y + 10, 254 * w.reload_phase(), 4), Color.WHITE)
	else:
		_icon("nade", Vector2(right - 224, y - 10), 14, NADE_TINT[w.nade])
		_text(Vector2(right - 200, y + 1), w.nade.to_upper(), 28)
	# Everything else you carry, small, with its key
	var row := y - 54.0
	for i in 3:
		var name: String = w.slots[i]
		if name == "" or (held and name == w.current):
			continue
		_gun_icon(name, Vector2(right - 22, row), 20, Color(1, 1, 1, 0.6), 1.0)
		_text(Vector2(right, row + 6), str(i + 1), 15, DIM, 1.0)
		row -= 26
	var x := right - 8.0
	for kind in ["Fire", "Smoke", "Flash", "HE"]:
		var n: int = w.nades.count(kind)
		if n == 0:
			continue
		_icon("nade", Vector2(x, row), 9, NADE_TINT[kind])
		_text(Vector2(x, row - 14), str(5 + w.NADES.keys().find(kind)), 14, DIM, 0.5)
		if n > 1:
			_text(Vector2(x + 8, row + 12), str(n), 14, Color.WHITE)
		x -= 30

## Your contract as a row of cases to fill, and what you know of theirs
func _contract_strip() -> void:
	var c: Dictionary = game.CONTRACTS[game.choice[0]]
	var mid := size.x / 2.0
	var y := size.y - 44.0
	var wide: float = 58.0 + c.need * 30.0 + 110.0
	draw_rect(Rect2(mid - wide / 2.0, y - 24, wide, 48), PANEL)
	var x := mid - wide / 2.0 + 28.0
	var lost: bool = not game.possible(0)
	for i in c.need:
		var got: bool = i < game.progress[0]
		_icon("contract", Vector2(x, y), 11, GOOD if got or game.done[0] else Color(RED, 0.5) if lost else Color(ORANGE, 0.95 if game.time >= game.OPEN else 0.4))
		x += 30
	_text(Vector2(x - 6, y + 9), "$%d" % int(c.value * (1.0 + game.BONUS)), 26, GOOD if game.done[0] else DIM if lost else Color.WHITE)
	# Theirs: a question mark until somebody finds out
	var tx := mid + wide / 2.0 - 46.0
	draw_line(Vector2(tx - 12, y - 16), Vector2(tx - 12, y + 16), Color(1, 1, 1, 0.2), 1.0)
	if game.enemy_known:
		for i in game.CONTRACTS[game.choice[1]].need:
			_icon("contract", Vector2(tx + 8 + i * 20, y), 8, RED if not game.done[1] else Color(1, 0.7, 0.65))
	else:
		_text(Vector2(tx + 14, y + 9), "?", 26, RED, 0.5)
	if game.lives[0] > 0:
		_icon("health", Vector2(mid + wide / 2.0 + 18, y), 9, GOOD)

# --- centre: only what you are doing right now ---------------------------------------------

func _centre() -> void:
	var mid := size / 2.0
	var p: Node = game.player
	if game.event_time > 0.0:
		_text(Vector2(mid.x, 252), game.event, 26, Color(1, 1, 1, minf(game.event_time, 1.0)), 0.5)
	if not p.alive:
		if game.watching:
			_text(Vector2(mid.x, size.y - 92), "%s  %d" % [game.watching.record.name.to_upper(), game.watching.health], 24, BLUE, 0.5)
		return
	var state: Array = game.grab_state()
	var at := mid + Vector2(0, 70)
	if not state.is_empty():
		draw_circle(at, 22, PANEL)
		_ring(at, 22, state[1], YELLOW, 5.0)
		_text(at + Vector2(0, 8), "%.1f" % state[0], 21, Color.WHITE, 0.5)
	elif not game.burdened(p) and game.in_reach() > 0.0:
		_key(at, "E")
	else:
		for i in 3:   # taking a camera
			if game._near(p.global_position, game.CAMS[i], game.CAM_RADIUS) and game.cam_owner[i] != 0:
				draw_circle(at, 22, PANEL)
				_ring(at, 22, game.cam_done[i] if game.cam_by[i] == 0 else 0.0, YELLOW if game.cam_fight[i] else BLUE, 5.0)
				_icon("cam", at, 10, YELLOW if game.cam_fight[i] else Color.WHITE)
	# First round only: one short line when the job changes. After that you know the game
	if game.rounds <= 1:
		var now: String = game.headline()[0]
		var key := now.rstrip("0123456789 ")
		if key != _job:
			_job = key
			_job_time = Time.get_ticks_msec()
		var age := (Time.get_ticks_msec() - _job_time) / 1000.0
		if age < 4.0:
			_text(Vector2(mid.x, 222), now, 22, Color(YELLOW, minf(4.0 - age, 1.0)), 0.5)

func _round_end() -> void:
	var mid := size.x / 2.0
	var y := size.y * 0.3
	var tint := BLUE if game.won else RED
	draw_rect(Rect2(0, y - 62, size.x, 128), Color(0.02, 0.03, 0.04, 0.6))
	draw_rect(Rect2(mid - 180, y - 62, 360, 4), tint)
	var parts: PackedStringArray = game.summary.split(".")
	_text(Vector2(mid, y), "ROUND WON" if game.won else "ROUND LOST", 58, tint, 0.5)
	_text(Vector2(mid - 24, y + 36), "$%d" % game.banked[0], 28, BLUE, 1.0)
	_text(Vector2(mid + 24, y + 36), "$%d" % game.banked[1], 28, RED)
	_text(Vector2(mid, y + 58), parts[0], 18, DIM, 0.5, false)

# --- buy phase -----------------------------------------------------------------------------

func _buy_phase() -> void:
	var mid := size.x / 2.0
	var m: float = game.mult(0)
	for i in game.CONTRACTS.size():
		var c: Dictionary = game.CONTRACTS[i]
		var r := Rect2(mid - 375 + i * 254, 104, 242, 118)
		var picked: bool = i == game.choice[0]
		draw_rect(r, Color(0.32, 0.18, 0.03, 0.85) if picked else PANEL)
		if picked:
			draw_rect(Rect2(r.position, Vector2(r.size.x, 4)), ORANGE)
		var p := r.position
		_key(p + Vector2(24, 26), "F%d" % (i + 1))
		_text(p + Vector2(46, 34), c.name.to_upper(), 25, Color.WHITE)
		_text(p + Vector2(14, 74), "$%d" % int(c.value * (1.0 + game.BONUS) * m), 36, GOOD if picked else Color.WHITE)
		for k in c.need:
			_icon("contract", p + Vector2(224 - k * 30, 62), 11, ORANGE)
		# Where it is, and how dangerous
		var x := 26.0
		for site in SITES:
			if c.bags.any(func(b): return game.site_of(b) == site):
				draw_arc(p + Vector2(x, 98), 11, 0, TAU, 28, DIM, 1.5, true)
				_text(p + Vector2(x, 104), LETTERS[site], 16, Color.WHITE, 0.5)
				x += 30
		for k in 3:
			_icon("skull", p + Vector2(226 - k * 22, 98), 8, RED if 2 - k <= i else Color(1, 1, 1, 0.15))
	for i in game.SPAWNS.size():
		var s: Dictionary = game.SPAWNS[i]
		var r := Rect2(mid - 375 + i * 190, 232, 180, 34)
		var picked: bool = i == game.spawn[0]
		draw_rect(r, Color(0.05, 0.2, 0.4, 0.85) if picked else PANEL)
		if picked:
			draw_rect(Rect2(r.position, Vector2(r.size.x, 3)), BLUE)
		_key(r.position + Vector2(22, 17), "F%d" % (i + 5))
		_text(r.position + Vector2(42, 24), s.name.to_upper(), 19)
		_text(r.position + Vector2(170, 24), "" if s.cost == 0 else "$%d" % s.cost, 19, GOOD if game.player.money >= s.cost or picked else RED, 1.0)
	if not game.player._weapon_menu_open():
		_key(Vector2(mid - 60, 292), "B")
		_text(Vector2(mid - 42, 299), "BUY", 20)
		_key(Vector2(mid + 24, 292), "G")
		_text(Vector2(mid + 42, 299), "READY", 20)
	if game.event_time > 0.0:
		_text(Vector2(mid, 336), game.event, 20, RED, 0.5)

# --- Tab: everything in words ---------------------------------------------------------------

func _scoreboard() -> void:
	var mid := size.x / 2.0
	draw_rect(Rect2(mid - 330, 210, 660, 440), Color(0.02, 0.03, 0.045, 0.92))
	var y := 246.0
	for team in 2:
		var tint := BLUE if team == 0 else RED
		_text(Vector2(mid - 306, y), "YOUR TEAM" if team == 0 else "THEIR TEAM", 20, tint)
		for head in [["K", 70], ["D", 120], ["MONEY", 300]]:
			_text(Vector2(mid + head[1], y), head[0], 15, DIM, 1.0)
		y += 8
		var rows: Array = game.bots.filter(func(b): return b.team == team)
		if team == 0:
			rows.push_front(game.player)
		for who in rows:
			var me: bool = who == game.player
			var up: bool = who.health > 0
			var name: String = "You" if me else who.record.name
			var s: Array = game.stats.get(name, [0, 0])
			draw_rect(Rect2(mid - 314, y, 628, 27), Color(tint, 0.2 if me else 0.09))
			var ink := Color(1, 1, 1, 1.0 if up else 0.35)
			_text(Vector2(mid - 304, y + 20), name, 19, ink)
			if team == 0 and up:
				_gun_icon(game.player._weapon.slots[0] if me and game.player._weapon.slots[0] != "" else game.player._weapon.slots[1] if me else who.record.gun, Vector2(mid - 160, y + 13), 17, Color(1, 1, 1, 0.8))
			_text(Vector2(mid + 70, y + 20), str(s[0]), 19, ink, 1.0)
			_text(Vector2(mid + 120, y + 20), str(s[1]), 19, ink, 1.0)
			if team == 0:
				_text(Vector2(mid + 300, y + 20), "$%d" % (game.player.money if me else who.record.money), 19, Color(GOOD, ink.a), 1.0)
			y += 30
		y += 30
	var now: Array = game.headline()
	_text(Vector2(mid, 616), now[0], 22, YELLOW, 0.5)
	_text(Vector2(mid, 638), now[1], 17, DIM, 0.5, false)

# --- markers in the world ------------------------------------------------------------------

func _markers() -> void:
	var cam: Camera3D = game.player._camera
	for b in game.bots:
		if b.team == 0 and b.health > 0 and b != game.watching:
			var head: Vector3 = b.global_position + Vector3.UP * 1.65
			if cam.is_position_in_frustum(head):
				var at := cam.unproject_position(head)
				var tint := Color(BLUE, 0.85)
				draw_colored_polygon([at + Vector2(-6, -9), at + Vector2(6, -9), at], tint)
				if at.distance_to(size / 2.0) < 130.0:  # names only near your crosshair
					_text(at + Vector2(0, -14), b.record.name, 15, tint, 0.5)
	for m in game.markers():
		_marker(cam, m[0] + Vector3.UP * 1.1, m[1], m[2], m[3])

func _marker(cam: Camera3D, world: Vector3, label: String, colour: Color, main: bool) -> void:
	var centre := size / 2.0
	var at := cam.unproject_position(world)
	var behind := cam.is_position_behind(world)
	var inside := Rect2(Vector2(EDGE, 190), size - Vector2(EDGE * 2.0, 190 + 120))
	if behind:
		at = centre - (at - centre)
	var off := behind or not inside.has_point(at)
	if off and not main:
		return  # only your own job follows you around the screen edge
	if off:
		var dir := (at - centre).normalized()
		if behind and dir.y < 0.2:  # behind you reads as down
			dir = Vector2(dir.x, 0.5).normalized()
		var half := inside.size / 2.0
		var mid := inside.get_center()
		at = mid + dir * minf(half.x / maxf(absf(dir.x), 0.001), half.y / maxf(absf(dir.y), 0.001))
		var side := dir.orthogonal()
		draw_colored_polygon([at + dir * 30, at + dir * 20 + side * 9, at + dir * 20 - side * 9], colour)
	# Fades as you look at it, so it never sits on top of somebody you want to shoot
	var ink := Color(colour, clampf(at.distance_to(centre) / 130.0, 0.25, 1.0) * (1.0 if main else 0.6))
	var kind: String = {"BANK": "bank", "CAM": "cam", "GOLD": "gold", "SET UP HERE": "hold"}.get(label,
		"gold" if label.begins_with("GOLD") else "safe" if label.begins_with("SAFE") else "contract")
	var r := 11.0 if main else 7.0
	if main:
		draw_circle(at, r + 6, Color(0, 0, 0, 0.45 * ink.a))
	_icon(kind, at, r, ink)
	if main:
		_text(at + Vector2(0, r + 22), "%d" % roundi(cam.global_position.distance_to(world)), 16, Color(1, 1, 1, 0.8 * ink.a), 0.5)

# --- minimap: the layout, your team, and only what your team knows -------------------------

func _on_map(origin: Vector2, pos: Vector3) -> Vector2:
	return origin + Vector2(pos.x + game.arena.HALF.x, pos.z + game.arena.HALF.y) * MAP_SCALE

func _minimap() -> void:
	var origin := Vector2(20, 14)
	var extent: Vector2 = game.arena.HALF * 2.0 * MAP_SCALE
	draw_rect(Rect2(origin - Vector2(4, 4), extent + Vector2(8, 8)), Color(0.03, 0.04, 0.055, 0.82))
	# Whose eyes are where
	for i in 3:
		var owned: int = game.cam_owner[i]
		var c := _on_map(origin, game.GOLD_SPOTS[i].pos)
		if owned >= 0:
			draw_rect(Rect2(c - Vector2(10, 9) * MAP_SCALE, Vector2(20, 18) * MAP_SCALE), Color(BLUE if owned == 0 else RED, 0.22))
	for b in game.arena.boxes:
		if b[1].x * b[1].z < 1.0 and maxf(b[1].x, b[1].z) < 1.3:
			continue  # small clutter only muddies the map
		var a: Vector2 = Vector2(b[0].x - b[1].x / 2.0, b[0].z - b[1].z / 2.0) + game.arena.HALF
		var r := Rect2(origin + a * MAP_SCALE, Vector2(b[1].x, b[1].z) * MAP_SCALE).intersection(Rect2(origin, extent))
		draw_rect(r, Color(0.78, 0.82, 0.9, 0.7 if b[1].y > 1.4 else 0.25))
	for i in 3:
		_text(_on_map(origin, game.GOLD_SPOTS[i].pos) + Vector2(0, 8), LETTERS[i], 24, Color(1, 1, 1, 0.4), 0.5)
	_icon("bank", _on_map(origin, game.HOME), 6, BLUE)
	_icon("bank", _on_map(origin, -game.HOME), 6, RED)
	if game.time < 0.0:
		# Show where the contract you are looking at takes you
		for pos in game.CONTRACTS[game.choice[0]].bags:
			_icon("contract", _on_map(origin, pos), 6, ORANGE)
	for m in game.markers():
		draw_circle(_on_map(origin, m[0]), 4.5 if m[3] else 3.0, m[2])
	for a in game.alive(0):
		var p := _on_map(origin, a.position)
		var yaw: float = a._yaw if a == game.player else a.rotation.y + PI
		var dir := Vector2(-sin(yaw), -cos(yaw))
		var s := 1.0 if a == game.player else 0.75
		draw_colored_polygon([p + dir * 8 * s, p - dir * 5 * s + dir.orthogonal() * 5 * s, p - dir * 5 * s - dir.orthogonal() * 5 * s], Color.WHITE if a == game.player else BLUE)
	for enemy in game.seen:  # fades out where your team last saw them
		var s: Array = game.seen[enemy]
		draw_circle(_on_map(origin, s[0]), 4.5, Color(RED, clampf(1.2 - (game.time - s[1]) / game.MEMORY, 0.0, 1.0)))
	if game.time > game.LIMIT:
		for a in game.alive(1):
			draw_circle(_on_map(origin, a.position), 4.5, RED)

## Killer, weapon, victim
func _feed() -> void:
	var y := 28.0
	for f in game.feed:
		var fade := minf(f[2], 1.0)
		var right := size.x - 24.0
		if f.size() < 4:
			_text(Vector2(right, y + 7), f[0], 18, Color(f[1], fade), 1.0)
			y += 32
			continue
		var k: Dictionary = f[3]
		var icon_w: float = GUN_ICONS[k.gun].get_width() * 22.0 / 76.0 if GUN_ICONS.has(k.gun) else 22.0
		var wide: float = _width(k.by, 19) + _width(k.who, 19) + icon_w + (24.0 if k.head else 0.0) + 40.0
		var r := Rect2(right - wide, y - 14, wide, 28)
		draw_rect(r, Color(0.03, 0.04, 0.055, 0.7 * fade))
		if k.mine:
			draw_rect(r, Color(RED, fade), false, 1.5)
		var x := r.position.x + 10.0
		_text(Vector2(x, y + 7), k.by, 19, Color(BLUE if k.by_team == 0 else RED, fade))
		x += _width(k.by, 19) + 10.0
		if GUN_ICONS.has(k.gun):
			_gun_icon(k.gun, Vector2(x, y), 22, Color(1, 1, 1, fade))
		else:
			_icon("nade", Vector2(x + 9, y), 9, Color(1, 1, 1, fade))
		x += icon_w + (24.0 if k.head else 0.0) + 10.0
		if k.head:
			_icon("head", Vector2(x - 20, y), 8, Color(1, 1, 1, fade))
		_text(Vector2(x, y + 7), k.who, 19, Color(BLUE if k.team == 0 else RED, fade))
		y += 33

## Red wedge pointing at whoever hit you
func _damage() -> void:
	var p: CharacterBody3D = game.player
	if p.hurt_time <= 0.0:
		return
	draw_rect(Rect2(Vector2.ZERO, size), Color(1, 0, 0, 0.18 * p.hurt_time))
	var to: Vector3 = (p.hurt_from - p.global_position).rotated(Vector3.UP, -p._yaw)
	var dir := Vector2(to.x, to.z).normalized()
	var at := size / 2.0 + dir * 130.0
	var across := dir.orthogonal() * 34.0
	draw_colored_polygon([at + dir * 18, at + across, at - across], Color(1, 0.15, 0.1, p.hurt_time))

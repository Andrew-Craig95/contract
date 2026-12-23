extends "res://economic_hud.gd"
## The building mode at a glance: clock, score, one bank icon in its owner's colour with the capture round it,
## a wave timer when you are down, +$ by the crosshair. Words are behind Tab.

const NONE := Color(0.95, 0.88, 0.7)

static func crew_tint(team: int) -> Color:
	return NONE if team < 0 else BLUE if team == 0 else RED

func _tint(team: int) -> Color:
	return crew_tint(team)

func _clock() -> Array:
	if game.over > 0.0:
		return [game.over, Color.WHITE, ""]
	if game.time < 0.0:
		return [-game.time, Color.WHITE, ""]
	if game.overtime > 0.0:
		return [game.DRules.OVERTIME_CAP - game.overtime, RED, ""]
	return [maxf(0.0, game.round_limit() - game.time), Color.WHITE, ""]

func _top() -> void:
	super()
	var mid := size.x / 2.0
	if game.overtime > 0.0 and game.over <= 0.0:   # overtime: the clock box burns
		var beat := 0.55 + 0.45 * sin(Time.get_ticks_msec() * 0.012)
		draw_rect(Rect2(mid - 54, 8, 108, 58), Color(RED, beat), false, 3.0)
	elif game.time >= 0.0 and game.over <= 0.0 and game.DRules.next_wave(game.time) < 0.0:
		_icon("skull", Vector2(mid, 57), 6.5, RED)     # no more coming back

## The one thing the round is about
func _race(mid: float) -> void:
	var at := Vector2(mid, 104)
	_bank_icon(at, 1.0)
	# Who is in there, one dot a head. Theirs only when somebody of yours is inside to see it
	for i in game.inside[0]:
		draw_circle(at + Vector2(-42 - i * 11, 0), 4.0, BLUE)
	if game.inside[0] > 0:
		for i in game.inside[1]:
			draw_circle(at + Vector2(42 + i * 11, 0), 4.0, RED)

func _bank_icon(at: Vector2, big: float) -> void:
	var state: Dictionary = game.bank_state
	var tint := _tint(state.owner)
	var swell: float = 1.0 + 0.5 * maxf(game.flash - 1.0, 0.0) / 0.6 if big == 1.0 else 1.0
	var r := 25.0 * big * swell
	draw_circle(at, r + 3.0, Color(0.03, 0.04, 0.055, 0.85))
	draw_circle(at, r, Color(tint, 0.85 if state.owner >= 0 else 0.22))
	_icon("bank", at + Vector2(0, r * 0.05), r * 0.56, Color.WHITE if state.owner >= 0 else NONE)
	if game.flash > 0.0 and big == 1.0:
		draw_arc(at, r + (1.6 - game.flash) * 60.0, 0, TAU, 48, Color(tint, game.flash / 1.6), 4.0, true)
	if state.progress > 0.0:
		var share: float = state.progress / game.DRules.CAPTURE_TIME
		var ink := _tint(state.side)
		if state.contested:
			ink = Color(YELLOW, 0.5 + 0.5 * sin(Time.get_ticks_msec() * 0.015))
		draw_arc(at, r + 6.0 * big, 0, TAU, 48, Color(0, 0, 0, 0.5), 6.0 * big, true)
		_ring(at, r + 6.0 * big, share, ink, 6.0 * big)
	elif state.contested:
		draw_arc(at, r + 6.0 * big, 0, TAU, 48, Color(YELLOW, 0.5 + 0.5 * sin(Time.get_ticks_msec() * 0.015)), 3.0, true)

func _sites(_mid: float) -> void:
	pass

func _job_icon(_team: int) -> String:
	return "bank"

func _contract_strip() -> void:
	pass

## Before the round: what the bank is worth to you now, and the two keys that matter
func _buy_phase() -> void:
	var mid := size.x / 2.0
	if game.player._weapon_menu_open():
		return
	_key(Vector2(mid - 52, 168), "B")
	_gun_icon("AK", Vector2(mid - 34, 168), 20, Color.WHITE)
	_key(Vector2(mid + 46, 168), "T")
	draw_colored_polygon([Vector2(mid + 64, 160), Vector2(mid + 78, 168), Vector2(mid + 64, 176)], GOOD)
	if game.event_time > 0.0:
		_text(Vector2(mid, 210), game.event, 20, Color.WHITE, 0.5)

func _centre() -> void:
	var mid := size / 2.0
	if game.event_time > 0.0:
		_text(Vector2(mid.x, 190), game.event, 22, Color(1, 1, 1, minf(game.event_time, 1.0)), 0.5)
	_popups(mid)
	if not game.player.alive:
		return
	if game.Buildings.in_bank(game.player.global_position) and (game.bank_state.progress > 0.0 or game.bank_state.contested):
		_bank_icon(mid + Vector2(0, 96), 0.72)      # you are doing this right now
	elif not game.near_drop().is_empty():
		var at := mid + Vector2(0, 70)
		_key(at + Vector2(-34, 0), "E")
		_gun_icon(game.near_drop().gun, at + Vector2(-14, 0), 26, Color.WHITE)

## +$ just right of the crosshair, rising and gone in a second and a half
func _popups(mid: Vector2) -> void:
	var row := 0
	for i in range(game.pops.size() - 1, -1, -1):
		var p: Dictionary = game.pops[i]
		var age: float = 1.5 - p.left
		var ink := Color(GOOD if p.pay > 0 else DIM, clampf(p.left / 0.5, 0.0, 1.0))
		var big := int(34 + 12.0 * maxf(0.0, 1.0 - age / 0.12))
		_text(mid + Vector2(34, 10 - row * 34 - age * 14.0), p.text, big, ink)
		row += 1

## Down: how long until the next wave, and that you can shop meanwhile. A skull means not this round
func _down() -> void:
	var at := Vector2(size.x / 2.0, size.y * 0.70)
	var left: float = game.wave_left()
	draw_circle(at, 47, PANEL)
	if left < 0.0:
		_icon("skull", at, 24, RED)
		draw_arc(at, 42, 0, TAU, 48, Color(RED, 0.7), 5.0, true)
	else:
		var all := 15.0
		for r in game.returning:
			if r.who == game.player:
				all = maxf(r.all, 0.1)
		draw_arc(at, 42, 0, TAU, 48, Color(1, 1, 1, 0.14), 6.0, true)
		_ring(at, 42, 1.0 - left / all, BLUE, 6.0)
		_icon("person", at + Vector2(0, -18), 11, BLUE)
		_text(at + Vector2(0, 28), str(ceili(left)), 40, Color.WHITE, 0.5)
		if not game.player._weapon_menu_open():
			_key(at + Vector2(-50, 74), "B")
			_gun_icon("AK", at + Vector2(-32, 74), 19, Color.WHITE)
			_text(at + Vector2(28, 81), "$%d" % game.player.money, 21, GOOD)
	if game.watching and is_instance_valid(game.watching):
		_text(at + Vector2(0, 122), game.watching.record.name.to_upper(), 20, BLUE, 0.5)
	_popups(size / 2.0)

func _round_end() -> void:
	var mid := size.x / 2.0
	var y := size.y * 0.30
	var tint := NONE if game.draw_round else BLUE if game.won else RED
	var title := "DRAW" if game.draw_round else "ROUND WON" if game.won else "ROUND LOST"
	if game.match_finished:
		title = "MATCH WON" if game.match_winner == 0 else "MATCH LOST"
	draw_rect(Rect2(0, y - 65, size.x, 142), Color(0.02, 0.03, 0.04, 0.82))
	draw_rect(Rect2(mid - 180, y - 65, 360, 4), tint)
	_bank_icon(Vector2(mid - 200, y + 4), 1.3)
	_text(Vector2(mid, y - 2), title, 56, tint, 0.5)
	_text(Vector2(mid, y + 30), game.summary, 20, DIM, 0.5)
	_text(Vector2(mid, y + 62), game.settlement, 30, GOOD, 0.5)

## Behind Tab: names, kills, money, and the rules in words
func _scoreboard() -> void:
	var mid := size.x / 2.0
	draw_rect(Rect2(mid - 330, 150, 660, 560), Color(0.02, 0.03, 0.045, 0.94))
	var y := 186.0
	for team in 2:
		var tint := BLUE if team == 0 else RED
		_text(Vector2(mid - 306, y), "YOUR CREW" if team == 0 else "THEIR CREW", 20, tint)
		for head in [["K", 70], ["D", 120], ["MONEY", 300]]:
			if team == 0 or head[0] != "MONEY":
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
			var ink := Color(1, 1, 1, 1.0 if up else 0.4)
			draw_rect(Rect2(mid - 314, y, 628, 27), Color(tint, 0.2 if me else 0.09))
			_text(Vector2(mid - 304, y + 20), name, 19, ink)
			if team == 0 and up:
				var slots: Array = game.player._weapon.slots
				_gun_icon((slots[0] if slots[0] != "" else slots[1] if slots[1] != "" else "Knife") if me else who.record.gun, Vector2(mid - 160, y + 13), 17, Color(1, 1, 1, 0.8))
			_text(Vector2(mid + 70, y + 20), str(s[0]), 19, ink, 1.0)
			_text(Vector2(mid + 120, y + 20), str(s[1]), 19, ink, 1.0)
			if team == 0:
				_text(Vector2(mid + 300, y + 20), "$%d" % (game.player.money if me else who.record.money), 19, Color(GOOD, ink.a), 1.0)
			y += 30
		y += 30
	var now: Array = game.headline()
	_text(Vector2(mid, y - 2), now[0], 22, _tint(game.owner_team()), 0.5)
	y += 22
	for line in [now[1], "The holder's side door opens at the start of the next round.",
			"Dead: back with the next wave, every 15 s. After the last one, 20 s before the end, death is final.",
			"A kill pays you half of $100 + a quarter of their kit. Nothing in their own base."]:
		_text(Vector2(mid, y), line, 17, DIM, 0.5, false)
		y += 21

func _minimap() -> void:
	var origin := Vector2(20, 14)
	var extent: Vector2 = game.arena.HALF * 2.0 * MAP_SCALE
	draw_rect(Rect2(origin - Vector2(4, 4), extent + Vector2(8, 8)), Color(0.03, 0.04, 0.055, 0.82))
	for team in 2:     # the bases
		draw_rect(Rect2(origin + Vector2(0, 82.0 * MAP_SCALE if team == 0 else 0.0), Vector2(extent.x, 10.0 * MAP_SCALE)), Color(_tint(team), 0.16))
	for i in 3:        # the plots, the bank in its owner's colour
		var c := _on_map(origin, game.Buildings.PLOTS[i])
		var half: Vector2 = game.Buildings.SIZE * MAP_SCALE / 2.0
		draw_rect(Rect2(c - half, half * 2.0), Color(_tint(game.owner_team()), 0.45) if i == 0 else Color(1, 1, 1, 0.07))
	for b in game.arena.boxes:
		if b[1].x * b[1].z < 1.0 and maxf(b[1].x, b[1].z) < 1.3:
			continue
		var a: Vector2 = Vector2(b[0].x - b[1].x / 2.0, b[0].z - b[1].z / 2.0) + game.arena.HALF
		var r := Rect2(origin + a * MAP_SCALE, Vector2(b[1].x, b[1].z) * MAP_SCALE).intersection(Rect2(origin, extent))
		draw_rect(r, Color(0.78, 0.82, 0.9, 0.7 if b[1].y > 1.4 else 0.25))
	_icon("bank", _on_map(origin, Vector3.ZERO), 9, Color.WHITE)
	for it in game.arena.exchange.bank.shutters:   # the side doors: green = open
		draw_circle(_on_map(origin, it.body.position), 3.0, GOOD if it.open else RED)
	for a in game.alive(0):
		var p := _on_map(origin, a.position)
		var yaw: float = a._yaw if a == game.player else a.rotation.y + PI
		var dir := Vector2(-sin(yaw), -cos(yaw))
		var s := 1.0 if a == game.player else 0.75
		draw_colored_polygon([p + dir * 8 * s, p - dir * 5 * s + dir.orthogonal() * 5 * s, p - dir * 5 * s - dir.orthogonal() * 5 * s], Color.WHITE if a == game.player else BLUE)
	for p in game.pings:
		_ping_shape(_on_map(origin, p.at), 7.0, "go", Color(PING_TINT[p.kind], minf(p.left, 1.0)))
	for enemy in game.seen:
		var s: Array = game.seen[enemy]
		draw_circle(_on_map(origin, s[0]), 4.5, Color(RED, clampf(1.2 - (game.time - s[1]) / game.MEMORY, 0.0, 1.0)))
	var spot: Node3D = game.player if game.player.alive or not is_instance_valid(game.watching) else game.watching
	_text(origin + Vector2(extent.x / 2.0, extent.y + 26), game.place(spot.global_position), 20, Color(1, 1, 1, 0.85), 0.5)
